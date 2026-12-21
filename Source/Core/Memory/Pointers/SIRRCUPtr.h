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

#ifndef __SIR_RCUPTR_H__
#define __SIR_RCUPTR_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Memory/Pointers/SIRReaderPointer.h>
#include <Core/Memory/Pointers/SIRWriterRetireList.h>

#include <Core/Base/SIRAssertCore.h>

#include <stdint.h>
#include <stdlib.h>
#include <atomic>

class SIRRCUReaderRecord
{
public:
	constexpr SIRRCUReaderRecord( void ) noexcept
		: m_nEpoch( 0 )
	{
	}

	SIRRCUReaderRecord( const SIRRCUReaderRecord& ) = delete;
	SIRRCUReaderRecord& operator=( const SIRRCUReaderRecord& ) = delete;

	std::atomic<uint64_t> m_nEpoch;
};

struct SIRRCURetiredEntry
{
	void *pObject;
	uint64_t nEpoch;
};

// One publishing writer; arbitrarily many readers up to the fixed capacity.
// The caller retains and frees retired objects ONLY after canReclaim().
class SIRRCUDomain
{
public:
	constexpr SIRRCUDomain( SIRRCUReaderRecord *pReaders, uint32_t nCapacity ) noexcept
		: m_pReaders( pReaders ),
		  m_nCapacity( pReaders != nullptr ? nCapacity : 0 ),
		  m_nClaimCursor( 0 ),
		  m_nEpoch( 1 )
	{
	}

	~SIRRCUDomain( void );

	SIRRCUDomain( const SIRRCUDomain& ) = delete;
	SIRRCUDomain& operator=( const SIRRCUDomain& ) = delete;

	SIRRCUReaderRecord *claim( void ) noexcept;

	uint64_t currentEpoch( void ) const noexcept
	{
		return m_nEpoch.load();
	}

	bool canReclaim( uint64_t nRetiredEpoch ) const noexcept;

	template <typename T>
	SIRRCURetiredEntry publish( std::atomic<T *>& rSource, T *pReplacement );

private:
	SIRRCUReaderRecord *m_pReaders;
	uint32_t m_nCapacity;
	std::atomic<uint32_t> m_nClaimCursor;
	std::atomic<uint64_t> m_nEpoch;
};

inline SIRRCUDomain::~SIRRCUDomain( void )
{
	for ( uint32_t iReader = 0; iReader < m_nCapacity; ++iReader ) {
		if ( m_pReaders[iReader].m_nEpoch.load() != 0 ) {
			SIR_CHECK( false && "SIRRCUDomain: invalid lifetime or epoch" );
		}
	}
}

inline SIRRCUReaderRecord *SIRRCUDomain::claim( void ) noexcept
{
	if ( m_nCapacity == 0 ) {
		return nullptr;
	}

	const uint32_t nNext = m_nClaimCursor.fetch_add( 1, std::memory_order_relaxed );
	const uint32_t nMask = m_nCapacity - 1;
	const uint32_t iReaderStart = ( ( m_nCapacity & nMask ) == 0 ) ? ( nNext & nMask ) : ( nNext % m_nCapacity );
	uint32_t iReader = iReaderStart;
	for ( uint32_t nAttempt = 0; nAttempt < m_nCapacity; ++nAttempt ) {
		uint64_t nEmpty = 0;
		if ( m_pReaders[iReader].m_nEpoch.compare_exchange_strong( nEmpty, UINT64_MAX ) ) {
			return &m_pReaders[iReader];
		}
		++iReader;
		if ( iReader == m_nCapacity ) {
			iReader = 0;
		}
	}
	return nullptr;
}

inline bool SIRRCUDomain::canReclaim( uint64_t nRetiredEpoch ) const noexcept
{
	if ( nRetiredEpoch == 0 ) {
		return false;
	}
	for ( uint32_t iReader = 0; iReader < m_nCapacity; ++iReader ) {
		const uint64_t nReaderEpoch = m_pReaders[iReader].m_nEpoch.load();
		if ( nReaderEpoch == UINT64_MAX ) {
			return false;
		}
		if ( nReaderEpoch != 0 && nReaderEpoch <= nRetiredEpoch ) {
			return false;
		}
	}
	return true;
}

template <typename T>
inline SIRRCURetiredEntry SIRRCUDomain::publish( std::atomic<T *>& rSource, T *pReplacement )
{
	const uint64_t nOldEpoch = m_nEpoch.load();
	if ( nOldEpoch >= UINT64_MAX - 1 ) {
		SIR_CHECK( false && "SIRRCUDomain: invalid lifetime or epoch" );
	}
	T *pOld = rSource.exchange( pReplacement );
	m_nEpoch.store( nOldEpoch + 1 );
	return { pOld, nOldEpoch };
}

struct SIRRCURetirementEntry
{
	SIRRCURetiredEntry retired;
	void *pContext;
	void ( *pDestroy )( void *pContext, void *pObject ) noexcept;
};

// Writer-owned bounded retirement queue for RCU. Reader epochs protect each
// retained object, and callbacks run only after the corresponding grace period.
class SIRRCURetireList : public SIRWriterRetireList<SIRRCURetirementEntry, SIRRCUDomain, SIRRCURetireList>
{
public:
	constexpr SIRRCURetireList( SIRRCUDomain& rDomain, SIRRCURetirementEntry *pEntries, uint32_t nCapacity ) noexcept
		: SIRWriterRetireList<SIRRCURetirementEntry, SIRRCUDomain, SIRRCURetireList>( rDomain, pEntries, nCapacity )
	{
	}

private:
	friend SIRWriterRetireList<SIRRCURetirementEntry, SIRRCUDomain, SIRRCURetireList>;

	static constexpr bool validEntry( const SIRRCURetirementEntry& rEntry ) noexcept
	{
		return rEntry.retired.pObject != nullptr && rEntry.retired.nEpoch != 0;
	}

	static bool eligible( SIRRCUDomain& rDomain, const SIRRCURetirementEntry& rEntry ) noexcept
	{
		return rDomain.canReclaim( rEntry.retired.nEpoch );
	}

	static constexpr void *object( const SIRRCURetirementEntry& rEntry ) noexcept
	{
		return rEntry.retired.pObject;
	}
};

template <typename T>
class SIRRCUPtr : public SIRReaderPointer<T, SIRRCUReaderRecord, SIRRCUPtr<T>>
{
public:
	constexpr SIRRCUPtr( void ) noexcept
	{
	}

	bool read( SIRRCUDomain& rDomain, const std::atomic<T *>& rSource ) noexcept;

	bool try_read( SIRRCUDomain& rDomain, const std::atomic<T *>& rSource ) noexcept
	{
		return read( rDomain, rSource );
	}

	void read_checked( SIRRCUDomain& rDomain, const std::atomic<T *>& rSource )
	{
		SIR_CHECK( try_read( rDomain, rSource ) && "SIRRCUPtr: no reader record available" );
	}

private:
	friend SIRReaderPointer<T, SIRRCUReaderRecord, SIRRCUPtr<T>>;

	static void releaseRecord( SIRRCUReaderRecord *pRecord ) noexcept
	{
		pRecord->m_nEpoch.store( 0 );
	}
};

template <typename T>
inline bool SIRRCUPtr<T>::read( SIRRCUDomain& rDomain, const std::atomic<T *>& rSource ) noexcept
{
	this->reset();
	SIRRCUReaderRecord *pReader = rDomain.claim();
	if ( pReader == nullptr ) {
		return false;
	}
	T *pObject = nullptr;
	for ( ;; ) {
		const uint64_t nEpoch = rDomain.currentEpoch();
		pReader->m_nEpoch.store( nEpoch );
		pObject = rSource.load();
		if ( nEpoch == rDomain.currentEpoch() ) {
			break;
		}
		pReader->m_nEpoch.store( UINT64_MAX );
	}
	this->m_pRecord = pReader;
	this->m_pObject = pObject;
	return true;
}

#endif // __SIR_RCUPTR_H__
