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

#ifndef __SIR_CONCURRENTSTORAGE_H__
#define __SIR_CONCURRENTSTORAGE_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Base/SIRArithmeticOps.h>
#include <Core/Base/SIRAssertCore.h>
#include <Core/Memory/Storage/SIRRawStorage.h>

// Fixed, allocator-owned arrays for nonmovable atomic slots and shard objects.
// Initialize and destroy only while all participants are quiescent.
template <typename T>
class SIRConcurrentStorage
{
public:
	explicit SIRConcurrentStorage( const SIRContainerAllocator *pAllocator ) noexcept
		: m_pAllocator( pAllocator )
	{
	}

	SIRConcurrentStorage( const SIRConcurrentStorage& ) = delete;
	SIRConcurrentStorage& operator=( const SIRConcurrentStorage& ) = delete;
	SIRConcurrentStorage( SIRConcurrentStorage&& ) = delete;
	SIRConcurrentStorage& operator=( SIRConcurrentStorage&& ) = delete;

	~SIRConcurrentStorage() noexcept
	{
		clear();
	}

	template <typename... Args>
	bool initialize( uint32_t nCount, const Args&...args ) noexcept
	{
		static_assert( std::is_nothrow_constructible<T, const Args&...>::value, "Concurrent storage construction must not throw" );
		static_assert( std::is_nothrow_destructible<T>::value, "Concurrent storage destruction must not throw" );
		if ( m_pData != nullptr || nCount == 0 ) {
			return false;
		}
		size_t nBytes = 0;
		if ( !SIRArithmeticOps::checkedMultiply( nCount, sizeof( T ), &nBytes ) ) {
			return false;
		}
		void *pMemory = nullptr;
		const bool eResult = SIRRawStorage::tryAllocate( m_pAllocator, nBytes, alignof( T ), &pMemory );
		if ( !eResult ) {
			return eResult;
		}
		m_pData = ( T * )pMemory;
		if constexpr ( sizeof...( Args ) == 0 && std::is_trivially_default_constructible<T>::value && std::is_trivially_destructible<T>::value ) {
			::new ( static_cast<void *>( m_pData ) ) T[nCount]();
		} else {
			for ( uint32_t i = 0; i < nCount; ++i ) {
				new ( m_pData + i ) T( args... );
			}
		}
		m_nCount = nCount;
		return true;
	}

	// Caller must guarantee no participant holds a reference to either storage.
	void swap_quiescent( SIRConcurrentStorage& rOther ) noexcept
	{
		std::swap( m_pAllocator, rOther.m_pAllocator );
		std::swap( m_pData, rOther.m_pData );
		std::swap( m_nCount, rOther.m_nCount );
	}

	void clear( void ) noexcept
	{
		if constexpr ( !std::is_trivially_destructible<T>::value ) {
			for ( uint32_t i = m_nCount; i != 0; --i ) {
				m_pData[i - 1].~T();
			}
		}
		SIRRawStorage::deallocate( m_pAllocator, m_pData, size_t( m_nCount ) * sizeof( T ), alignof( T ) );
		m_pData = nullptr;
		m_nCount = 0;
	}

	constexpr uint32_t size( void ) const noexcept
	{
		return m_nCount;
	}

	constexpr T *data( void ) noexcept
	{
		return m_pData;
	}

	constexpr const T *data( void ) const noexcept
	{
		return m_pData;
	}

	constexpr T& operator[]( uint32_t iIndex )
	{
		SIR_ASSERT( ( iIndex < m_nCount ) && "SIRConcurrentRingOps::operator[]: iIndex < m_nCount" );
		return m_pData[iIndex];
	}

	constexpr const T& operator[]( uint32_t iIndex ) const
	{
		SIR_ASSERT( ( iIndex < m_nCount ) && "SIRConcurrentRingOps::operator[]: iIndex < m_nCount" );
		return m_pData[iIndex];
	}

	constexpr const SIRContainerAllocator *get_allocator( void ) const noexcept
	{
		return m_pAllocator;
	}

private:
	const SIRContainerAllocator *m_pAllocator;
	T *m_pData = nullptr;
	uint32_t m_nCount = 0;
};

#endif // __SIR_CONCURRENTSTORAGE_H__
