/*
===========================================================================
SIREngine MPLv2 Source Code
Copyright (C) 2023-2027 Noah Van Til

This Source Code Form is subject to the terms of the Mozilla Public
License, v. 2.0. If a copy of the MPL was not distributed with this
file, You can obtain one at https://mozilla.org/MPL/2.0/.

This software is provided "as is", without warranty of any kind,
express or implied, including but not limited to the warranties
of merchantability, fitness for a particular purpose and noninfringement.
===========================================================================
*/

#ifndef __SIR_CONCURRENTEPOCHSNAPSHOT_H__
#define __SIR_CONCURRENTEPOCHSNAPSHOT_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Base/SIRAssertCore.h>
#include <Core/Containers/Detail/SIRConcurrentStorage.h>
#include <Core/Containers/Detail/SIRConcurrentRingOps.h>
#include <Core/Containers/Detail/SIRContainerValidation.h>



// One publisher, pre-registered exclusive reader IDs. Three owner slots.
// A reader announces a full generation before confirming publication. SC
// ordering prevents reclaiming a confirmed generation until its reader exits.
// The release unpin follows every protected read; the writer scans with acquire.
// No object is accessed on a failed confirmation; no generation wrap allowed.
template <typename T>
class SIRConcurrentEpochSnapshot
{
	static_assert( std::is_nothrow_constructible<T, const SIRContainerAllocator *>::value, "Noexcept allocator owner required" );
	static_assert( std::is_nothrow_swappable<T>::value, "Noexcept swap required" );
	static constexpr uint64_t INACTIVE = UINT64_MAX;

public:
	class ReadGuard
	{
	public:
		ReadGuard( const ReadGuard& ) = delete;
		ReadGuard& operator=( const ReadGuard& ) = delete;

		ReadGuard( ReadGuard&& rOther ) noexcept
			: m_pEpoch( rOther.m_pEpoch ),
			  m_pValue( rOther.m_pValue )
		{
			rOther.m_pEpoch = nullptr;
			rOther.m_pValue = nullptr;
		}

		ReadGuard& operator=( ReadGuard&& ) = delete;

		~ReadGuard() noexcept
		{
			if ( m_pEpoch != nullptr ) {
				m_pEpoch->store( INACTIVE, std::memory_order_release );
			}
		}

		const T& get( void ) const
		{
			SIR_ASSERT( ( m_pEpoch != nullptr ) && "SIRConcurrentEpochSnapshot::get: m_pEpoch != nullptr" );
			return *m_pValue;
		}

		const T *operator->( void ) const noexcept
		{
			return &get();
		}

	private:
		friend class SIRConcurrentEpochSnapshot;

		ReadGuard( std::atomic<uint64_t>& rEpoch, const T& rValue ) noexcept
			: m_pEpoch( &rEpoch ),
			  m_pValue( &rValue )
		{
		}

		std::atomic<uint64_t> *m_pEpoch;
		const T *m_pValue;
	};

	explicit SIRConcurrentEpochSnapshot( const SIRContainerAllocator *pAllocator = getDefaultAllocator() ) noexcept
		: m_Slots( pAllocator ),
		  m_Readers( pAllocator )
	{
	}

	SIRConcurrentEpochSnapshot( const SIRConcurrentEpochSnapshot& ) = delete;
	SIRConcurrentEpochSnapshot& operator=( const SIRConcurrentEpochSnapshot& ) = delete;
	SIRConcurrentEpochSnapshot( SIRConcurrentEpochSnapshot&& ) = delete;
	SIRConcurrentEpochSnapshot& operator=( SIRConcurrentEpochSnapshot&& ) = delete;
	~SIRConcurrentEpochSnapshot( void ) = default;

	bool initialize( uint32_t nReaders ) noexcept
	{
		bool eResult = m_Readers.initialize( nReaders );
		if ( !eResult ) {
			return eResult;
		}
		eResult = m_Slots.initialize( 3, m_Slots.get_allocator() );
		if ( !eResult ) {
			m_Readers.clear();
			return eResult;
		}
		m_Slots[0].nEpoch = 0;
		return true;
	}

	// Exactly one outstanding guard per reader ID, valid until destruction.
	ReadGuard acquire_read( uint32_t iReader ) const
	{
		SIR_ASSERT( ( iReader < m_Readers.size() ) && "SIRConcurrentEpochSnapshot::acquire_read: iReader < m_Readers.size()" );
		std::atomic<uint64_t>& rEpoch = m_Readers[iReader].nEpoch;
		SIR_ASSERT(
			( rEpoch.load( std::memory_order_relaxed ) == INACTIVE ) &&
			"SIRConcurrentEpochSnapshot::acquire_read: rEpoch.load( std::memory_order_relaxed ) == INACTIVE" );
		for ( ;; ) {
			const uint64_t nEpoch = m_nPublished.load( std::memory_order_seq_cst );
			rEpoch.store( nEpoch, std::memory_order_seq_cst );
			if ( m_nPublished.load( std::memory_order_seq_cst ) == nEpoch ) {
				return ReadGuard( rEpoch, m_Slots[( uint32_t )nEpoch & 3].Value );
			}
		}
	}

	// Single publisher. BUSY preserves replacement and current publication.
	// Retired slot contents are swapped back into the caller on reuse.
	bool try_publish( T& rReplacement ) noexcept
	{
		SIR_CONTAINER_TRY_REQUIRE( m_Slots.size() == 3, false );
		const uint64_t nCurrent = m_nPublished.load( std::memory_order_seq_cst );
		if ( nCurrent >= UINT64_MAX - 8 ) {
			return false;
		}
		for ( uint32_t i = 0; i < 3; ++i ) {
			if ( i == ( nCurrent & 3 ) || pinned( m_Slots[i].nEpoch ) ) {
				continue;
			}
			using std::swap;
			swap( m_Slots[i].Value, rReplacement );
			const uint64_t nNext = ( ( nCurrent & ~uint64_t( 3 ) ) + 4 ) | i;
			m_Slots[i].nEpoch = nNext;
			m_nPublished.store( nNext, std::memory_order_seq_cst );
			return true;
		}
		return false;
	}

private:
	struct Slot
	{
		explicit Slot( const SIRContainerAllocator *pAllocator ) noexcept
			: Value( pAllocator )
		{
		}
		Slot( const Slot& ) = delete;
		Slot& operator=( const Slot& ) = delete;
		Slot( Slot&& ) = delete;
		Slot& operator=( Slot&& ) = delete;
		~Slot( void ) = default;

		T Value;
		uint64_t nEpoch = INACTIVE;
	};

	struct alignas( SIRConcurrentRingOps::CACHE_LINE ) Reader
	{
		Reader( void ) noexcept = default;
		Reader( const Reader& ) = delete;
		Reader& operator=( const Reader& ) = delete;
		Reader( Reader&& ) = delete;
		Reader& operator=( Reader&& ) = delete;
		~Reader( void ) = default;

		mutable std::atomic<uint64_t> nEpoch{ INACTIVE };
	};

	bool pinned( uint64_t nEpoch ) const noexcept
	{
		if ( nEpoch == INACTIVE ) {
			return false;
		}
		for ( uint32_t i = 0; i < m_Readers.size(); ++i ) {
			if ( m_Readers[i].nEpoch.load( std::memory_order_seq_cst ) == nEpoch ) {
				return true;
			}
		}
		return false;
	}

	SIRConcurrentStorage<Slot> m_Slots;
	SIRConcurrentStorage<Reader> m_Readers;
	alignas( SIRConcurrentRingOps::CACHE_LINE ) std::atomic<uint64_t> m_nPublished{ 0 };
};

#endif // __SIR_CONCURRENTEPOCHSNAPSHOT_H__
