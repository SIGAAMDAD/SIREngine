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

#ifndef __SIR_RAWSTORAGE_H__
#define __SIR_RAWSTORAGE_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Base/SIRArithmeticOps.h>


#include <Core/Memory/Storage/SIRStorageTypes.h>
#include <limits.h>
#include <new>
#include <string.h>
#include <type_traits>
#include <utility>

enum class SIRContainerGrowthPolicy : uint8_t
{
	SIR_CONTAINER_GROWTH_ONE_AND_HALF = 0,
	SIR_CONTAINER_GROWTH_DOUBLE = 1,
	SIR_CONTAINER_GROWTH_EXACT = 2
};

// All allocations use the supplied domain descriptor, including the process-wide default.
class SIRRawStorage
{
public:
	static bool isValidAllocator( const SIRContainerAllocator *pAllocator ) noexcept
	{
		return pAllocator != nullptr && pAllocator->pfnAllocate != nullptr && pAllocator->pfnDeallocate != nullptr;
	}

	static bool tryAllocate( const SIRContainerAllocator *pAllocator, size_t nBytes, size_t nAlignment, void **ppMemory ) noexcept
	{
		if ( ppMemory == nullptr ) {
			return false;
		}
		*ppMemory = nullptr;
		if ( nBytes == 0 ) {
			return true;
		}
		if ( !isValidAllocator( pAllocator ) || !SIRArithmeticOps::isPowerOfTwo( nAlignment ) ) {
			return false;
		}
		void *pMemory = pAllocator->pfnAllocate( pAllocator->pContext, nBytes, nAlignment );
		if ( pMemory == nullptr ) {
			return false;
		}
		if ( ( reinterpret_cast<uintptr_t>( pMemory ) & ( nAlignment - 1 ) ) != 0 ) {
			pAllocator->pfnDeallocate( pAllocator->pContext, pMemory, nBytes, nAlignment );
			return false;
		}
		*ppMemory = pMemory;
		return true;
	}

	static bool tryExpandInPlace( const SIRContainerAllocatorCapabilities *pCapabilities,
		void *pMemory,
		size_t nOldBytes,
		size_t nRequestedBytes,
		size_t nAlignment,
		size_t *pActualBytes ) noexcept
	{
		if ( pActualBytes == nullptr || pMemory == nullptr || pCapabilities == nullptr || pCapabilities->pfnTryExpandInPlace == nullptr ||
			 nRequestedBytes < nOldBytes ) {
			return false;
		}
		size_t nActual = 0;
		if ( !pCapabilities->pfnTryExpandInPlace( pCapabilities->pContext, pMemory, nOldBytes, nRequestedBytes, nAlignment, &nActual ) ||
			 nActual < nRequestedBytes ) {
			return false;
		}
		*pActualBytes = nActual;
		return true;
	}

	static bool tryGetUsableSize( const SIRContainerAllocatorCapabilities *pCapabilities,
		const void *pMemory,
		size_t nRequestedBytes,
		size_t nAlignment,
		size_t *pActualBytes ) noexcept
	{
		if ( pActualBytes == nullptr || pMemory == nullptr || pCapabilities == nullptr || pCapabilities->pfnGetUsableSize == nullptr ) {
			return false;
		}
		size_t nActual = 0;
		if ( !pCapabilities->pfnGetUsableSize( pCapabilities->pContext, pMemory, nRequestedBytes, nAlignment, &nActual ) || nActual < nRequestedBytes ) {
			return false;
		}
		*pActualBytes = nActual;
		return true;
	}

	static void deallocate( const SIRContainerAllocator *pAllocator, void *pMemory, size_t nBytes, size_t nAlignment ) noexcept
	{
		if ( pMemory != nullptr ) {
			pAllocator->pfnDeallocate( pAllocator->pContext, pMemory, nBytes, nAlignment );
		}
	}

	static bool calculateGrowthForPolicy( uint32_t nCurrent, uint32_t nRequired, SIRContainerGrowthPolicy ePolicy, uint32_t *pNewCapacity ) noexcept
	{
		if ( pNewCapacity == nullptr ) {
			return false;
		}
		uint64_t nGrowth = nCurrent;
		switch ( ePolicy ) {
		case SIRContainerGrowthPolicy::SIR_CONTAINER_GROWTH_ONE_AND_HALF:
			nGrowth = nCurrent < 8 ? 8 : static_cast<uint64_t>( nCurrent ) + ( static_cast<uint64_t>( nCurrent ) >> 1 );
			break;
		case SIRContainerGrowthPolicy::SIR_CONTAINER_GROWTH_DOUBLE:
			nGrowth = nCurrent < 8 ? 8 : static_cast<uint64_t>( nCurrent ) * 2;
			break;
		case SIRContainerGrowthPolicy::SIR_CONTAINER_GROWTH_EXACT:
			nGrowth = nRequired;
			break;
		default:
			return false;
		}
		if ( nGrowth < nRequired ) {
			nGrowth = nRequired;
		}
		if ( nGrowth > UINT32_MAX ) {
			nGrowth = UINT32_MAX;
		}
		*pNewCapacity = static_cast<uint32_t>( nGrowth );
		return true;
	}

	static bool calculateGrowth( uint32_t nCurrent, uint32_t nRequired, uint32_t *pNewCapacity ) noexcept
	{
		return calculateGrowthForPolicy( nCurrent, nRequired, SIRContainerGrowthPolicy::SIR_CONTAINER_GROWTH_DOUBLE, pNewCapacity );
	}

	// Alignment is a nonzero power of two. Outputs are unchanged on overflow.
	static bool alignOffset( size_t nBytes, size_t nAlignment, size_t *pOffset ) noexcept
	{
		size_t nPadded;
		if ( !SIRArithmeticOps::checkedAdd( nBytes, nAlignment - 1, &nPadded ) ) {
			return false;
		}
		*pOffset = nPadded & ~( nAlignment - 1 );
		return true;
	}

	struct Layout
	{
		size_t nOffset;
		size_t nBytes;
	};

	template <typename T>
	static bool appendPlane( size_t nPrefix, size_t nCount, Layout& rLayout ) noexcept
	{
		size_t nOffset, nPayload, nTotal;
		if ( !alignOffset( nPrefix, alignof( T ), &nOffset ) || !SIRArithmeticOps::checkedMultiply( nCount, sizeof( T ), &nPayload ) ||
			 !SIRArithmeticOps::checkedAdd( nOffset, nPayload, &nTotal ) ) {
			return false;
		}
		rLayout = { nOffset, nTotal };
		return true;
	}

	struct PlaneLayout
	{
		size_t nSecond;
		size_t nThird;
		size_t nBytes;
	};

	template <typename A, typename B>
	static bool twoPlanes( size_t nFirstCount, size_t nSecondCount, PlaneLayout& rLayout ) noexcept
	{
		size_t nFirstBytes = 0;
		Layout second{};
		if ( !SIRArithmeticOps::checkedMultiply( nFirstCount, sizeof( A ), &nFirstBytes ) || !appendPlane<B>( nFirstBytes, nSecondCount, second ) ) {
			return false;
		}
		rLayout = { second.nOffset, 0, second.nBytes };
		return true;
	}

	template <typename A, typename B, typename C>
	static bool threePlanes( size_t nFirstCount, size_t nSecondCount, size_t nThirdCount, PlaneLayout& rLayout ) noexcept
	{
		PlaneLayout firstTwo{};
		Layout third{};
		if ( !twoPlanes<A, B>( nFirstCount, nSecondCount, firstTwo ) || !appendPlane<C>( firstTwo.nBytes, nThirdCount, third ) ) {
			return false;
		}
		rLayout = { firstTwo.nSecond, third.nOffset, third.nBytes };
		return true;
	}

	// Repeated construction with stable arguments. The caller owns publication and destruction.
	template <typename T, typename... Args>
	static bool tryConstructArray( const SIRContainerAllocator *pAllocator, uint32_t nCount, T *& rpValues, const Args&...rArgs ) noexcept
	{
		static_assert( std::is_nothrow_constructible<T, const Args&...>::value, "Array construction must not throw" );
		size_t nBytes = 0;
		if ( !SIRArithmeticOps::checkedMultiply( nCount, sizeof( T ), &nBytes ) ) {
			return false;
		}
		void *pMemory = nullptr;
		const bool eResult = tryAllocate( pAllocator, nBytes, alignof( T ), &pMemory );
		if ( !eResult ) {
			return eResult;
		}
		T *pValues = static_cast<T *>( pMemory );
		for ( uint32_t i = 0; i < nCount; ++i ) {
			::new ( pValues + i ) T( rArgs... );
		}
		rpValues = pValues;
		return true;
	}

	// The directory owns raw storage only; the caller controls element lifetime.
	template <typename T, uint32_t COUNT, typename Directory>
	static bool appendRawBlock( const SIRContainerAllocator *pAllocator, Directory& rDirectory )
	{
		size_t nBytes = 0;
		if ( !SIRArithmeticOps::checkedMultiply( COUNT, sizeof( T ), &nBytes ) ) {
			return false;
		}
		void *pMemory = nullptr;
		const bool eAllocate = SIRRawStorage::tryAllocate( pAllocator, nBytes, alignof( T ), &pMemory );
		if ( !eAllocate ) {
			return eAllocate;
		}
		const bool eResult = rDirectory.push_back( static_cast<T *>( pMemory ) );
		if ( !eResult ) {
			SIRRawStorage::deallocate( pAllocator, pMemory, nBytes, alignof( T ) );
		}
		return eResult;
	}

	template <typename T, uint32_t COUNT>
	static void releaseRawBlock( const SIRContainerAllocator *pAllocator, T *pBlock ) noexcept
	{
		SIRRawStorage::deallocate( pAllocator, pBlock, static_cast<size_t>( COUNT ) * sizeof( T ), alignof( T ) );
	}

	template <typename Block>
	static bool tryAllocate( const SIRContainerAllocator *pAllocator, Block **ppBlock ) noexcept
	{
		static_assert( std::is_nothrow_default_constructible<Block>::value, "Block construction must not throw" );
		void *pMemory = nullptr;
		const bool eResult = SIRRawStorage::tryAllocate( pAllocator, sizeof( Block ), alignof( Block ), &pMemory );
		*ppBlock = eResult ? ::new ( pMemory ) Block : nullptr;
		return eResult;
	}

	template <typename Block>
	static void release( const SIRContainerAllocator *pAllocator, Block *pBlock ) noexcept
	{
		pBlock->~Block();
		SIRRawStorage::deallocate( pAllocator, pBlock, sizeof( Block ), alignof( Block ) );
	}
};

#endif // __SIR_RAWSTORAGE_H__
