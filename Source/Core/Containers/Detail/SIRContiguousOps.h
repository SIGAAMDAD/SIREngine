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

#ifndef __SIR_CONTIGUOUSOPS_H__
#define __SIR_CONTIGUOUSOPS_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Base/SIRArithmeticOps.h>
#include <Core/Algorithms/SIRMemoryOps.h>
#include <Core/SIMD/SIRSIMDInline.h>
#include <Core/Base/SIRSpan.h>
#include <Core/Containers/Detail/SIRContainerValidation.h>

class SIRContiguousOps final
{
public:
	// Byte-copy callers establish non-overlap; move supports overlap.

	// Short contiguous key planes: combine masks without branching on hits.
	static SIR_FORCEINLINE bool contains_small_u32( const uint32_t *pKeys, uint32_t nCount, uint32_t nKey ) noexcept
	{
		uint32_t nMatches = 0;
		uint32_t i = 0;
		for ( ; nCount - i >= 4; i += 4 ) {
			nMatches |= SIRSIMDInline::matchU32Mask4( pKeys + i, nKey );
		}
		for ( ; i < nCount; ++i ) {
			nMatches |= uint32_t( pKeys[i] == nKey );
		}
		return nMatches != 0;
	}

	// Equal-length, disjoint arrays. Check all metadata before writing any result.
	template <typename Key, typename Value>
	static bool validate_lookup_batch( const SIRSpan<const Key>& rKeys, const SIRSpan<Value>& rValues ) noexcept
	{
		if ( rKeys.size() != rValues.size() ) {
			return false;
		}
		if ( rKeys.empty() ) {
			return true;
		}
		size_t nKeyBytes, nValueBytes;
		if ( !SIRArithmeticOps::checkedMultiply( rKeys.size(), sizeof( Key ), &nKeyBytes ) ||
			 !SIRArithmeticOps::checkedMultiply( rValues.size(), sizeof( Value ), &nValueBytes ) ) {
			return false;
		}
		if ( !rKeys.data() || !rValues.data() || SIRMemoryOps::rangesOverlap( rKeys.data(), nKeyBytes, rValues.data(), nValueBytes ) ) {
			return false;
		}
		return true;
	}

	template <typename Reader, typename Key, typename Value>
	static SIR_FORCEINLINE constexpr void lookup_batch( const Reader& rReader, const Key *pKeys, Value *pValues, size_t nCount ) noexcept
	{
		size_t i = 0;
		for ( ; nCount - i >= 4; i += 4 ) {
			const Value a = rReader.resolve( pKeys[i] );
			const Value b = rReader.resolve( pKeys[i + 1] );
			const Value c = rReader.resolve( pKeys[i + 2] );
			const Value d = rReader.resolve( pKeys[i + 3] );
			pValues[i] = a;
			pValues[i + 1] = b;
			pValues[i + 2] = c;
			pValues[i + 3] = d;
		}
		for ( ; i < nCount; ++i ) {
			pValues[i] = rReader.resolve( pKeys[i] );
		}
	}

	// Indices are positions in the original sequence. Insertions may repeat
	// positions; erasure positions must be strictly increasing.
	template <bool INSERT>
	static constexpr bool validate_indices( const uint32_t *pIndices, uint32_t nCount, uint32_t nSize ) noexcept
	{
		if ( nCount == 0 ) {
			return true;
		}
		if ( pIndices == nullptr ) {
			return false;
		}
		if ( INSERT ? pIndices[nCount - 1] > nSize : pIndices[nCount - 1] >= nSize ) {
			return false;
		}
		for ( uint32_t i = 1; i < nCount; ++i ) {
			if ( INSERT ? pIndices[i] < pIndices[i - 1] : pIndices[i] <= pIndices[i - 1] ) {
				return false;
			}
		}
		return true;
	}

	template <typename T>
	static bool validate_indexed_insert( const SIRSpan<const T>& rStorage, uint32_t nSize, const SIRSpan<const uint32_t>& rIndices, const T *pValues ) noexcept
	{
		static_assert( std::is_trivially_copyable<T>::value, "Indexed insertion requires trivial values" );
		if ( rIndices.size() > UINT32_MAX - nSize ) {
			return false;
		}
		const uint32_t nCount = static_cast<uint32_t>( rIndices.size() );
		if ( nCount == 0 ) {
			return true;
		}
		if ( nCount > SIZE_MAX / sizeof( uint32_t ) || nCount > SIZE_MAX / sizeof( T ) ) {
			return false;
		}
		const size_t nStorageBytes = rStorage.size() * sizeof( T );
		SIR_CONTAINER_TRY_REQUIRE( pValues != nullptr && rIndices.data() != nullptr, false );
		SIR_CONTAINER_TRY_REQUIRE( !SIRMemoryOps::rangesOverlap( rStorage.data(), nStorageBytes, rIndices.data(), size_t( nCount ) * sizeof( uint32_t ) ) &&
								   !SIRMemoryOps::rangesOverlap( rStorage.data(), nStorageBytes, pValues, size_t( nCount ) * sizeof( T ) ),
			false );
		SIR_CONTAINER_TRY_REQUIRE( validate_indices<true>( rIndices.data(), nCount, nSize ), false );
		return true;
	}

	// Capacity and disjoint input have been validated before entering this merge.
	template <typename T>
	static void insert_indexed( T *pData, uint32_t nSize, const SIRSpan<const uint32_t>& rIndices, const T *pValues ) noexcept
	{
		const uint32_t nCount = static_cast<uint32_t>( rIndices.size() );
		if ( rIndices[0] == rIndices[nCount - 1] ) {
			// A batch at a single position needs only one suffix move and copy.
			const uint32_t iPosition = rIndices[0];
			if ( iPosition != nSize ) {
				memmove( pData + iPosition + nCount, pData + iPosition, size_t( nSize - iPosition ) * sizeof( T ) );
			}
			if ( nCount == 1 ) {
				memcpy( pData + iPosition, pValues, sizeof( T ) );
			} else {
				memcpy( pData + iPosition, pValues, size_t( nCount ) * sizeof( T ) );
			}
			return;
		}
		uint32_t iRead = nSize;
		for ( uint32_t i = nCount; i != 0; --i ) {
			const uint32_t iPosition = rIndices[i - 1];
			const uint32_t nMove = iRead - iPosition;
			if ( nMove != 0 ) {
				if ( nMove == 1 ) {
					memcpy( pData + iPosition + i, pData + iPosition, sizeof( T ) );
				} else {
					memmove( pData + iPosition + i, pData + iPosition, size_t( nMove ) * sizeof( T ) );
				}
			}
			memcpy( pData + iPosition + i - 1, pValues + i - 1, sizeof( T ) );
			iRead = iPosition;
		}
	}

	// Destination is a distinct allocation. Input positions were already validated.
	template <typename T>
	static void copy_indexed( T *pNew, const SIRSpan<const T>& rOld, const SIRSpan<const uint32_t>& rIndices, const T *pValues ) noexcept
	{
		uint32_t iRead = 0;
		uint32_t i = 0;
		const uint32_t nCount = static_cast<uint32_t>( rIndices.size() );
		while ( i < nCount ) {
			const uint32_t iPosition = rIndices[i];
			const uint32_t nMove = iPosition - iRead;
			if ( nMove != 0 ) {
				memcpy( pNew + iRead + i, rOld.data() + iRead, size_t( nMove ) * sizeof( T ) );
			}
			uint32_t iEnd = i + 1;
			while ( iEnd < nCount && rIndices[iEnd] == iPosition ) {
				++iEnd;
			}
			memcpy( pNew + iPosition + i, pValues + i, size_t( iEnd - i ) * sizeof( T ) );
			iRead = iPosition;
			i = iEnd;
		}
		if ( iRead < rOld.size() ) {
			memcpy( pNew + iRead + nCount, rOld.data() + iRead, ( rOld.size() - iRead ) * sizeof( T ) );
		}
	}

	// The caller has established one spare slot and a valid insertion point.
	// Stage the value before shifting because it may alias the moved suffix.
	template <typename T>
	static void insert_one( T *pTarget, T *pEnd, const T& rValue ) noexcept
	{
		static_assert( std::is_trivially_copyable<T>::value, "Trivial insertion requires trivially copyable elements" );
		alignas( T ) unsigned char szStaged[sizeof( T )];
		memcpy( szStaged, &rValue, sizeof( T ) );
		if ( pTarget != pEnd ) {
			const size_t nBytes = reinterpret_cast<uintptr_t>( pEnd ) - reinterpret_cast<uintptr_t>( pTarget );
			memmove( pTarget + 1, pTarget, nBytes );
		}
		memcpy( pTarget, szStaged, sizeof( T ) );
	}

	template <typename T>
	static bool insert( T *pData, uint32_t nSize, uint32_t iIndex, const T *pValues, uint32_t nCount ) noexcept
	{
		static_assert( std::is_trivially_copyable<T>::value, "Trivial insertion requires a trivially copyable type" );
		const uintptr_t nBegin = reinterpret_cast<uintptr_t>( pData );
		const uintptr_t nSource = reinterpret_cast<uintptr_t>( pValues );
		const bool bAliased = nSource >= nBegin && nSource - nBegin < static_cast<size_t>( nSize ) * sizeof( T );
		uint32_t iSource = 0;

		if ( bAliased ) {
			const size_t nOffset = nSource - nBegin;
			if ( nOffset % sizeof( T ) != 0 || nCount > nSize - nOffset / sizeof( T ) ) {
				return false;
			}
			iSource = static_cast<uint32_t>( nOffset / sizeof( T ) );
		}

		if constexpr ( sizeof( T ) <= 64 ) {
			if ( nCount == 1 ) {
				insert_one( pData + iIndex, pData + nSize, *pValues );
				return true;
			}
		}
		const uint32_t nTail = nSize - iIndex;
		if ( nTail != 0 ) {
			memmove( pData + iIndex + nCount, pData + iIndex, static_cast<size_t>( nTail ) * sizeof( T ) );
		}

		if ( !bAliased ) {
			if ( nCount != 0 ) {
				memmove( pData + iIndex, pValues, static_cast<size_t>( nCount ) * sizeof( T ) );
			}
		} else {
			const uint32_t nPrefix = iSource < iIndex ? ( iIndex - iSource < nCount ? iIndex - iSource : nCount ) : 0;
			if ( nPrefix != 0 ) {
				memmove( pData + iIndex, pData + iSource, static_cast<size_t>( nPrefix ) * sizeof( T ) );
			}
			const uint32_t nSuffix = nCount - nPrefix;
			if ( nSuffix != 0 ) {
				memmove( pData + iIndex + nPrefix, pData + iSource + nPrefix + nCount, static_cast<size_t>( nSuffix ) * sizeof( T ) );
			}
		}
		return true;
	}
};

#endif // __SIR_CONTIGUOUSOPS_H__
