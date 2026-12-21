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

#ifndef __SIR_SHORTBYTEVECTOR_H__
#define __SIR_SHORTBYTEVECTOR_H__

#include <Core/SIRPCH.h>
#include <Core/Containers/Detail/SIRLifetimeOps.h>
#include <Core/Base/SIRAssertCore.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Memory/Storage/SIRRawStorage.h>
#include <Core/Base/SIRAssertCore.h>

// Move-only short byte sequence. <=16 bytes stored without allocation.
class SIRShortByteVector
{
public:
	explicit SIRShortByteVector( const SIRContainerAllocator *pAllocator ) noexcept
		: m_pAllocator( pAllocator )
	{
	}

	~SIRShortByteVector( void ) noexcept
	{
		release();
	}

	static constexpr bool CAN_FALLIBLE_COPY = true;
	using CopyArgument = typename SIRLifetimeCopyArgument<SIRShortByteVector, CAN_FALLIBLE_COPY>::Type;

	SIRShortByteVector( CopyArgument rOther )
		: SIRShortByteVector( rOther.m_pAllocator )
	{
		SIR_CHECK( try_copy_from( rOther ) );
	}

	SIRShortByteVector( CopyArgument rOther, const SIRContainerAllocator *pAllocator )
		: SIRShortByteVector( pAllocator )
	{
		SIR_CHECK( try_copy_from( rOther ) );
	}

	SIRShortByteVector& operator=( CopyArgument rOther )
	{
		SIR_CHECK( try_copy_from( rOther ) );
		return *this;
	}

	static bool try_clone_construct( SIRShortByteVector *pDestination, const SIRShortByteVector& rSource ) noexcept
	{
		::new ( static_cast<void *>( pDestination ) ) SIRShortByteVector( rSource.m_pAllocator );
		if ( pDestination->try_copy_from( rSource ) ) {
			return true;
		}
		pDestination->~SIRShortByteVector();
		return false;
	}

	bool try_copy_from( const SIRShortByteVector& rOther ) noexcept
	{
		return this == &rOther || assign( rOther.data(), rOther.size() );
	}


	SIRShortByteVector( SIRShortByteVector&& other ) noexcept
		: m_pAllocator( other.m_pAllocator )
	{
		move_from( other );
	}

	SIRShortByteVector& operator=( SIRShortByteVector&& other ) noexcept
	{
		if ( this != &other ) {
			release();
			m_pAllocator = other.m_pAllocator;
			move_from( other );
		}
		return *this;
	}

	constexpr uint32_t size( void ) const noexcept
	{
		return m_nSize;
	}

	constexpr const uint8_t *data( void ) const noexcept
	{
		return m_pHeap == nullptr ? m_inline : m_pHeap;
	}

	constexpr uint8_t *data( void ) noexcept
	{
		return m_pHeap == nullptr ? m_inline : m_pHeap;
	}

	constexpr uint8_t operator[]( uint32_t iIndex ) const
	{
		SIR_ASSERT( ( iIndex < m_nSize ) && "SIRSequenceOps::operator[]: iIndex < m_nSize" );
		return data()[iIndex];
	}

	bool assign( const uint8_t *pBytes, uint32_t nBytes ) noexcept
	{
		if ( nBytes != 0 && pBytes == nullptr ) {
			return false;
		}
		if ( nBytes <= 16 ) {
			if ( nBytes != 0 ) {
				memmove( m_inline, pBytes, nBytes );
			}
			if ( m_pHeap != nullptr ) {
				SIRRawStorage::deallocate( m_pAllocator, m_pHeap, m_nCapacity, alignof( uint8_t ) );
			}
			m_pHeap = nullptr;
			m_nCapacity = 0;
			m_nSize = nBytes;
			return true;
		}
		if ( m_pHeap != nullptr && nBytes <= m_nCapacity ) {
			memmove( m_pHeap, pBytes, nBytes );
			m_nSize = nBytes;
			return true;
		}
		uint32_t nGrowth = 0;
		bool eResult = SIRRawStorage::calculateGrowth( m_pHeap == nullptr ? 16u : m_nCapacity, nBytes, &nGrowth );
		if ( !eResult ) {
			return eResult;
		}
		void *pMemory = nullptr;
		eResult = SIRRawStorage::tryAllocate( m_pAllocator, nGrowth, alignof( uint8_t ), &pMemory );
		if ( !eResult ) {
			return eResult;
		}
		memcpy( pMemory, pBytes, nBytes );
		if ( m_pHeap != nullptr ) {
			SIRRawStorage::deallocate( m_pAllocator, m_pHeap, m_nCapacity, alignof( uint8_t ) );
		}
		m_pHeap = static_cast<uint8_t *>( pMemory );
		m_nCapacity = nGrowth;
		m_nSize = nBytes;
		return true;
	}

private:
	void release( void ) noexcept
	{
		if ( m_pHeap != nullptr ) {
			SIRRawStorage::deallocate( m_pAllocator, m_pHeap, m_nCapacity, alignof( uint8_t ) );
		}
		m_pHeap = nullptr;
		m_nSize = m_nCapacity = 0;
	}

	void move_from( SIRShortByteVector& other ) noexcept
	{
		memcpy( m_inline, other.m_inline, sizeof( m_inline ) );
		m_pHeap = other.m_pHeap;
		m_nSize = other.m_nSize;
		m_nCapacity = other.m_nCapacity;
		other.m_pHeap = nullptr;
		other.m_nSize = other.m_nCapacity = 0;
	}

	const SIRContainerAllocator *m_pAllocator;
	uint8_t *m_pHeap = nullptr;
	uint32_t m_nSize = 0;
	uint32_t m_nCapacity = 0;
	uint8_t m_inline[16]{};
};

#endif // __SIR_SHORTBYTEVECTOR_H__
