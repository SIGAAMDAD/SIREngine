// SPDX-License-Identifier: MPL-2.0
// Copyright (C) 2023-2027 Noah Van Til

#ifndef __SIR_CONTIGUOUSOPS_H__
#define __SIR_CONTIGUOUSOPS_H__

#include <Core/Algorithms/SIRBitOps.h>

#include <Core/Diagnostics/Assertions/SIRAssertCore.h>
#include <Core/Algorithms/SIRAlgorithms.h>
#include <Core/Algorithms/SIRMemoryOps.h>
#include <Core/Containers/Detail/SIRContainerValidation.h>
#include <Core/SIMD/SIRSIMD.h>
#include <Core/Containers/Views/SIRSpan.h>
#include <Core/Memory/Storage/SIRStorageTypes.h>
#include <Core/Algorithms/SIRArithmeticOps.h>
#include <type_traits>
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <utility>

class SIRContiguousOps final
{
public:
	// Byte-copy callers establish non-overlap; move supports overlap.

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
	static SIR_FORCEINLINE void lookup_batch( const Reader& rReader, const Key *pKeys, Value *pValues, size_t nCount ) noexcept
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
	static bool validate_indices( const uint32_t *pIndices, uint32_t nCount, uint32_t nSize ) noexcept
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
		SIR_CONTAINER_REQUIRE( pValues != nullptr && rIndices.data() != nullptr, false );
		SIR_CONTAINER_REQUIRE(
			!SIRMemoryOps::rangesOverlap( rStorage.data(), nStorageBytes, rIndices.data(), size_t( nCount ) * sizeof( uint32_t ) ) &&
				!SIRMemoryOps::rangesOverlap( rStorage.data(), nStorageBytes, pValues, size_t( nCount ) * sizeof( T ) ),
			false
		);
		SIR_CONTAINER_REQUIRE_EXPENSIVE( validate_indices<true>( rIndices.data(), nCount, nSize ), false );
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
				SIRMemoryOps::moveBytes( pData + iPosition + nCount, pData + iPosition, size_t( nSize - iPosition ) * sizeof( T ) );
			}
			if ( nCount == 1 ) {
				memcpy( pData + iPosition, pValues, sizeof( T ) );
			} else {
				SIRMemoryOps::copyBytes( pData + iPosition, pValues, size_t( nCount ) * sizeof( T ) );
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
					SIRMemoryOps::moveRight( pData + iPosition + i, pData + iPosition, size_t( nMove ) * sizeof( T ) );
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
				SIRMemoryOps::copyBytes( pNew + iRead + i, rOld.data() + iRead, size_t( nMove ) * sizeof( T ) );
			}
			uint32_t iEnd = i + 1;
			while ( iEnd < nCount && rIndices[iEnd] == iPosition ) {
				++iEnd;
			}
			SIRMemoryOps::copyBytes( pNew + iPosition + i, pValues + i, size_t( iEnd - i ) * sizeof( T ) );
			iRead = iPosition;
			i = iEnd;
		}
		if ( iRead < rOld.size() ) {
			SIRMemoryOps::copyBytes( pNew + iRead + nCount, rOld.data() + iRead, ( rOld.size() - iRead ) * sizeof( T ) );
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
			SIRMemoryOps::moveRight( pTarget + 1, pTarget, nBytes );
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
			SIRMemoryOps::moveBytes( pData + iIndex + nCount, pData + iIndex, static_cast<size_t>( nTail ) * sizeof( T ) );
		}

		if ( !bAliased ) {
			SIRMemoryOps::moveBytes( pData + iIndex, pValues, static_cast<size_t>( nCount ) * sizeof( T ) );
		} else {
			const uint32_t nPrefix = iSource < iIndex ? ( iIndex - iSource < nCount ? iIndex - iSource : nCount ) : 0;
			if ( nPrefix != 0 ) {
				SIRMemoryOps::moveBytes( pData + iIndex, pData + iSource, static_cast<size_t>( nPrefix ) * sizeof( T ) );
			}
			const uint32_t nSuffix = nCount - nPrefix;
			if ( nSuffix != 0 ) {
				SIRMemoryOps::moveBytes( pData + iIndex + nPrefix, pData + iSource + nPrefix + nCount, static_cast<size_t>( nSuffix ) * sizeof( T ) );
			}
		}
		return true;
	}
};
#endif // __SIR_CONTIGUOUSOPS_H__

#ifndef __SIR_LIFETIMEOPS_H__
#define __SIR_LIFETIMEOPS_H__

#include <new>
#include <stdint.h>
#include <type_traits>
#include <utility>

// A custom bytewise relocation contract must be separately verified for its
// object lifetime and destructor behavior. The default is deliberately narrow.
template <typename T>
struct SIRRelocationTraits
{
	static constexpr bool CAN_BYTE_RELOCATE = std::is_trivially_copyable<T>::value;
};

// The relocation path provides the strong failure guarantee for reserve.
template <typename T>
class SIRLifetimeOps
{
public:
	template <bool FORWARD_DESTROY = false>
	static bool erase_range( T *pData, T *& rpEnd, uint32_t iFirst, uint32_t nCount ) noexcept
	{
		static_assert( std::is_nothrow_move_assignable<T>::value, "Range erase requires nothrow move assignment" );
		const uint32_t nSize = static_cast<uint32_t>( ( reinterpret_cast<uintptr_t>( rpEnd ) - reinterpret_cast<uintptr_t>( pData ) ) / sizeof( T ) );
		SIR_CONTAINER_REQUIRE( !( static_cast<uint64_t>( iFirst ) + nCount > nSize ), false );
		if ( nCount == 1 ) {
			T *pLast = rpEnd - 1;
			erase_ordered( pData + iFirst, pLast );
			rpEnd = pLast;
		} else if ( nCount != 0 ) {
			rpEnd = erase_range<FORWARD_DESTROY>( pData + iFirst, rpEnd, nCount );
		}
		return true;
	}

	// Compact each surviving interval once. Validation precedes mutation.
	template <bool FORWARD_DESTROY = false>
	static bool try_erase_indices( T *pData, T *& rpEnd, const uint32_t *pIndices, uint32_t nCount ) noexcept
	{
		static_assert( std::is_nothrow_move_assignable<T>::value, "Indexed erase requires nothrow move assignment" );
		if ( nCount == 0 ) {
			return true;
		}
		const uint32_t nSize = static_cast<uint32_t>( ( reinterpret_cast<uintptr_t>( rpEnd ) - reinterpret_cast<uintptr_t>( pData ) ) / sizeof( T ) );
		if ( nCount > nSize || nCount > SIZE_MAX / sizeof( uint32_t ) || pIndices == nullptr ) {
			return false;
		}
		SIR_CONTAINER_REQUIRE_EXPENSIVE(
			!SIRMemoryOps::rangesOverlap( pData, size_t( nSize ) * sizeof( T ), pIndices, size_t( nCount ) * sizeof( uint32_t ) ) &&
				SIRContiguousOps::validate_indices<false>( pIndices, nCount, nSize ),
			false
		);
		if ( nCount == 1 ) {
			T *pLast = rpEnd - 1;
			erase_ordered( pData + pIndices[0], pLast );
			rpEnd = pLast;
			return true;
		}
		if ( nCount > 1 && pIndices[nCount - 1] - pIndices[0] == nCount - 1 ) {
			rpEnd = erase_range<FORWARD_DESTROY>( pData + pIndices[0], rpEnd, nCount );
			return true;
		}
		uint32_t iWrite = pIndices[0];
		uint32_t iRead = iWrite + 1;
		for ( uint32_t i = 1; i < nCount; ++i ) {
			const uint32_t nMove = pIndices[i] - iRead;
			move_assign_range( pData + iWrite, pData + iRead, nMove );
			iWrite += nMove;
			iRead = pIndices[i] + 1;
		}
		move_assign_range( pData + iWrite, pData + iRead, nSize - iRead );
		T *pNewEnd = rpEnd - nCount;
		if constexpr ( !std::is_trivially_destructible<T>::value ) {
			if constexpr ( FORWARD_DESTROY ) {
				for ( T *pDestroy = pNewEnd; pDestroy != rpEnd; ++pDestroy ) {
					destroy_one( pDestroy );
				}
			} else {
				destroy( pNewEnd, nCount );
			}
		}
		rpEnd = pNewEnd;
		return true;
	}

	// One bit per original element; set bits remove elements. Padding bits
	// must be zero. The mask must not overlap the live sequence.
	template <bool FORWARD_DESTROY = false>
	static bool try_erase_mask( T *pData, T *& rpEnd, const uint64_t *pMask, uint32_t nWords ) noexcept
	{
		static_assert( std::is_nothrow_move_assignable<T>::value, "Mask erase requires nothrow move assignment" );
		const uint32_t nSize = static_cast<uint32_t>( ( reinterpret_cast<uintptr_t>( rpEnd ) - reinterpret_cast<uintptr_t>( pData ) ) / sizeof( T ) );
		const uint32_t nRequired = nSize / 64 + ( nSize % 64 != 0 );
		if ( nWords != nRequired || ( nWords != 0 && pMask == nullptr ) ) {
			return false;
		}
		if ( nWords == 0 ) {
			return true;
		}
		if ( SIRMemoryOps::rangesOverlap( pData, size_t( nSize ) * sizeof( T ), pMask, size_t( nWords ) * sizeof( uint64_t ) ) ) {
			return false;
		}
		const uint32_t nTail = nSize % 64;
		if ( nTail != 0 && ( pMask[nWords - 1] >> nTail ) != 0 ) {
			return false;
		}
		uint32_t iWrite = 0;
		for ( uint32_t iWord = 0; iWord < nWords; ++iWord ) {
			const uint32_t iRead = iWord * 64;
			const uint32_t nCount = nSize - iRead < 64 ? nSize - iRead : 64;
			const uint64_t nValid = nCount == 64 ? UINT64_MAX : ( uint64_t( 1 ) << nCount ) - 1;
			const uint64_t nKeep = ~pMask[iWord] & nValid;
			if ( nKeep == 0 ) {
				continue;
			}
			if ( nKeep == nValid ) {
				if ( iWrite != iRead ) {
					move_assign_range( pData + iWrite, pData + iRead, nCount );
				}
				iWrite += nCount;
				continue;
			}
			const uint32_t nKept = SIRBitOps::count( nKeep );
			if ( nCount - nKept <= 8 ) {
				uint64_t nRemove = pMask[iWord];
				uint32_t iSource = 0;
				while ( nRemove != 0 ) {
					const uint32_t iRemoved = SIRBitOps::firstBit( nRemove );
					const uint32_t nMove = iRemoved - iSource;
					if ( iWrite != iRead + iSource ) {
						move_assign_range( pData + iWrite, pData + iRead + iSource, nMove );
					}
					iWrite += nMove;
					iSource = iRemoved + 1;
					nRemove &= nRemove - 1;
				}
				if ( iWrite != iRead + iSource ) {
					move_assign_range( pData + iWrite, pData + iRead + iSource, nCount - iSource );
				}
				iWrite += nCount - iSource;
				continue;
			}
			if ( nKept <= 8 ) {
				uint64_t nRemaining = nKeep;
				while ( nRemaining != 0 ) {
					const uint32_t iKept = iRead + SIRBitOps::firstBit( nRemaining );
					if ( iWrite != iKept ) {
						pData[iWrite] = std::move( pData[iKept] );
					}
					++iWrite;
					nRemaining &= nRemaining - 1;
				}
				continue;
			}
			if constexpr ( std::is_integral<T>::value && sizeof( T ) == 4 && !std::is_volatile<T>::value ) {
				// Forward compaction never overwrites an unread element.
				for ( uint32_t i = 0; i < nCount; ++i ) {
					pData[iWrite] = pData[iRead + i];
					iWrite += static_cast<uint32_t>( ( nKeep >> i ) & 1u );
				}
			} else {
				for ( uint32_t i = 0; i < nCount; ++i ) {
					if ( ( nKeep & ( uint64_t( 1 ) << i ) ) != 0 ) {
						if ( iWrite != iRead + i ) {
							pData[iWrite] = std::move( pData[iRead + i] );
						}
						++iWrite;
					}
				}
			}
		}
		T *pNewEnd = pData + iWrite;
		if constexpr ( !std::is_trivially_destructible<T>::value ) {
			if constexpr ( FORWARD_DESTROY ) {
				for ( T *pDestroy = pNewEnd; pDestroy != rpEnd; ++pDestroy ) {
					destroy_one( pDestroy );
				}
			} else {
				destroy( pNewEnd, nSize - iWrite );
			}
		}
		rpEnd = pNewEnd;
		return true;
	}

	static void move_assign_range( T *pDestination, T *pSource, uint32_t nCount ) noexcept
	{
		if ( nCount == 0 ) {
			return;
		}
		if constexpr ( std::is_trivially_copyable<T>::value ) {
			if ( nCount == 1 ) {
				memcpy( pDestination, pSource, sizeof( T ) );
			} else {
				SIRMemoryOps::moveLeft( pDestination, pSource, size_t( nCount ) * sizeof( T ) );
			}
		} else {
			for ( uint32_t i = 0; i < nCount; ++i ) {
				pDestination[i] = std::move( pSource[i] );
			}
		}
	}

	static bool try_erase_ordered( T *pData, T *& rpEnd, uint32_t iIndex ) noexcept
	{
		const uint32_t nSize = static_cast<uint32_t>( ( reinterpret_cast<uintptr_t>( rpEnd ) - reinterpret_cast<uintptr_t>( pData ) ) / sizeof( T ) );
		SIR_CONTAINER_REQUIRE( !( iIndex >= nSize ), false );
		T *pLast = rpEnd - 1;
		erase_ordered( pData + iIndex, pLast );
		rpEnd = pLast;
		return true;
	}

	static bool try_erase_swap( T *pData, T *& rpEnd, uint32_t iIndex ) noexcept
	{
		const uint32_t nSize = static_cast<uint32_t>( ( reinterpret_cast<uintptr_t>( rpEnd ) - reinterpret_cast<uintptr_t>( pData ) ) / sizeof( T ) );
		SIR_CONTAINER_REQUIRE( !( iIndex >= nSize ), false );
		SIRAlgorithms::replaceWithLast( pData + iIndex, rpEnd - 1 );
		destroy_one( rpEnd - 1 );
		--rpEnd;
		return true;
	}

	// Capacity is already available; preserve reverse destruction order on shrink.
	static void resize_within_capacity( T *pData, T *& rpEnd, uint32_t nOldSize, uint32_t nSize )
	{
		if ( nSize < nOldSize ) {
			destroy( pData + nSize, nOldSize - nSize );
		} else if ( nSize > nOldSize ) {
			value_construct_range( rpEnd, nSize - nOldSize );
		}
		rpEnd = nSize == 0 ? pData : pData + nSize;
	}

	template <typename Destination, typename... Args>
	static T *construct( Destination *pDestination, Args&&...args ) noexcept( noexcept( new ( pDestination ) T( std::forward<Args>( args )... ) ) )
	{
		return new ( pDestination ) T( std::forward<Args>( args )... );
	}

	// Scalar erase shares one pointer-based suffix movement across all vector layouts.
	// pLast is the final live element; the caller publishes its new end cursor.
	static void erase_ordered( T *pTarget, T *pLast ) noexcept
	{
		static_assert( std::is_nothrow_move_assignable<T>::value, "Ordered erase requires nothrow move assignment" );
		if constexpr ( std::is_trivially_copyable<T>::value ) {
			if ( pTarget != pLast ) {
				const size_t nBytes = reinterpret_cast<uintptr_t>( pLast ) - reinterpret_cast<uintptr_t>( pTarget );
				SIRMemoryOps::moveLeft( pTarget, pTarget + 1, nBytes );
			}
		} else {
			for ( T *pMove = pTarget; pMove != pLast; ++pMove ) {
				*pMove = std::move( *( pMove + 1 ) );
			}
		}
		destroy_one( pLast );
	}

	// Create a gap without destroying existing objects. The caller has reserved
	// capacity and established that all suffix and subsequent gap operations
	// are nonthrowing. Return the number of already-live objects in the gap.
	static uint32_t open_insertion( T *pTarget, T *pEnd, uint32_t nCount ) noexcept
	{
		static_assert(
			std::is_nothrow_move_constructible<T>::value || std::is_nothrow_copy_constructible<T>::value, "Opening a gap requires nonthrowing construction"
		);
		static_assert(
			std::is_nothrow_move_assignable<T>::value || std::is_nothrow_copy_assignable<T>::value, "Opening a gap requires nonthrowing assignment"
		);
		const uint32_t nTail = static_cast<uint32_t>( pEnd - pTarget );
		const uint32_t nOverwrite = nTail < nCount ? nTail : nCount;
		T *pRead = pEnd - nOverwrite;
		for ( uint32_t i = 0; i < nOverwrite; ++i ) {
			if constexpr ( std::is_nothrow_move_constructible<T>::value ) {
				new ( pRead + nCount + i ) T( std::move( pRead[i] ) );
			} else {
				new ( pRead + nCount + i ) T( pRead[i] );
			}
		}
		while ( pRead != pTarget ) {
			--pRead;
			if constexpr ( std::is_nothrow_move_assignable<T>::value ) {
				pRead[nCount] = std::move( *pRead );
			} else {
				pRead[nCount] = *pRead;
			}
		}
		return nOverwrite;
	}

	// The caller has validated the nonempty erased range and owns publication.
	template <bool FORWARD_DESTROY = false>
	static T *erase_range( T *pTarget, T *pEnd, uint32_t nCount ) noexcept
	{
		static_assert( std::is_nothrow_move_assignable<T>::value, "Range erase requires nothrow move assignment" );
		T *pNewEnd = pEnd - nCount;
		T *pRead = pTarget + nCount;
		if constexpr ( std::is_trivially_copyable<T>::value ) {
			if ( pRead != pEnd ) {
				const size_t nBytes = reinterpret_cast<uintptr_t>( pEnd ) - reinterpret_cast<uintptr_t>( pRead );
				SIRMemoryOps::moveLeft( pTarget, pRead, nBytes );
			}
		} else {
			while ( pRead != pEnd ) {
				*pTarget = std::move( *pRead );
				++pTarget;
				++pRead;
			}
		}
		if constexpr ( FORWARD_DESTROY ) {
			if constexpr ( !std::is_trivially_destructible<T>::value ) {
				for ( T *pDestroy = pNewEnd; pDestroy != pEnd; ++pDestroy ) {
					destroy_one( pDestroy );
				}
			}
		} else {
			destroy( pNewEnd, nCount );
		}
		return pNewEnd;
	}

	template <typename Producer>
	static void construct_generated( T *pData, uint32_t nCount, uint32_t iBase, Producer& rProducer ) noexcept
	{
		static_assert(
			std::is_nothrow_invocable_r<T, Producer&, uint32_t>::value && std::is_nothrow_move_constructible<T>::value,
			"Producer and value construction must be nonthrowing"
		);
		for ( uint32_t i = 0; i < nCount; ++i ) {
			construct( pData + i, rProducer( iBase + i ) );
		}
	}

	template <bool bReverse = false, typename Consumer>
	static void consume_generated( T *pData, uint32_t nCount, Consumer& rConsumer ) noexcept
	{
		static_assert( std::is_nothrow_invocable<Consumer&, const T&>::value, "Consumer must be nonthrowing" );
		for ( uint32_t i = 0; i < nCount; ++i ) {
			T *pValue = pData + ( bReverse ? nCount - 1 - i : i );
			rConsumer( static_cast<const T&>( *pValue ) );
			destroy_one( pValue );
		}
	}

	static void destroy_one( T *pValue ) noexcept
	{
		pValue->~T();
	}

	// Placement construction (not byte relocation); callers publish progress
	// separately when partial construction is part of their failure contract.
	static void construct_copy_range( T *pDestination, const T *pSource, uint32_t nCount )
	{
		for ( uint32_t i = 0; i < nCount; ++i ) {
			construct( pDestination + i, pSource[i] );
		}
	}

	static constexpr bool CAN_RELOCATE =
		SIRRelocationTraits<T>::CAN_BYTE_RELOCATE || std::is_nothrow_move_constructible<T>::value || std::is_nothrow_copy_constructible<T>::value;

	static constexpr bool DESTROY_SOURCE_AFTER_RELOCATE = !SIRRelocationTraits<T>::CAN_BYTE_RELOCATE;

	static void destroy_source_after_relocate( T *pData, uint32_t nCount ) noexcept
	{
		if constexpr ( DESTROY_SOURCE_AFTER_RELOCATE ) {
			destroy( pData, nCount );
		}
	}

	static void copy_construct_range( T *pDestination, const T *pSource, uint32_t nCount ) noexcept
	{
		static_assert( std::is_nothrow_copy_constructible<T>::value, "Copy construction must be noexcept" );
		if constexpr ( std::is_trivially_copyable<T>::value && std::is_trivially_copy_constructible<T>::value ) {
			if ( nCount != 0 ) {
				SIRMemoryOps::moveBytes( pDestination, pSource, static_cast<size_t>( nCount ) * sizeof( T ) );
			}
		} else {
			for ( uint32_t iElement = 0; iElement < nCount; ++iElement ) {
				new ( pDestination + iElement ) T( pSource[iElement] );
			}
		}
	}

	// Non-allocating placement array construction starts every object lifetime
	// without a source-level scalar loop for trivial default construction.
	static void value_construct_range( T *pData, uint32_t nCount )
	{
		if ( nCount == 0 ) {
			return;
		}
		if constexpr ( std::is_trivially_default_constructible<T>::value && std::is_trivially_destructible<T>::value ) {
			::new ( static_cast<void *>( pData ) ) T[nCount]();
		} else {
			for ( uint32_t i = 0; i < nCount; ++i ) {
				::new ( static_cast<void *>( pData + i ) ) T();
			}
		}
	}

	static void default_construct_range( T *pData, uint32_t nCount )
	{
		static_assert(
			std::is_trivially_default_constructible<T>::value && std::is_trivially_destructible<T>::value,
			"Overwrite construction is restricted to trivial types"
		);
		if ( nCount != 0 ) {
			::new ( static_cast<void *>( pData ) ) T[nCount];
		}
	}

	static void destroy( T *pData, uint32_t nCount ) noexcept
	{
		if constexpr ( !std::is_trivially_destructible<T>::value ) {
			for ( uint32_t iElement = nCount; iElement > 0; --iElement ) {
				pData[iElement - 1].~T();
			}
		}
	}

	static void relocate( T *pDestination, T *pSource, uint32_t nCount ) noexcept
	{
		static_assert( CAN_RELOCATE, "Relocation requires trivial, noexcept move, or noexcept copy construction" );
		if constexpr ( SIRRelocationTraits<T>::CAN_BYTE_RELOCATE ) {
			if ( nCount != 0 ) {
				SIRMemoryOps::copyBytes( pDestination, pSource, static_cast<size_t>( nCount * sizeof( T ) ) );
			}
			return;
		}
		for ( uint32_t iElement = 0; iElement < nCount; ++iElement ) {
			if constexpr ( std::is_nothrow_move_constructible<T>::value ) {
				new ( pDestination + iElement ) T( std::move( pSource[iElement] ) );
			} else {
				new ( pDestination + iElement ) T( pSource[iElement] );
			}
		}
	}
};

#endif // __SIR_LIFETIMEOPS_H__

#ifndef __SIR_APPENDOPS_H__
#define __SIR_APPENDOPS_H__

#include <Core/SIRPCH.h>
#include <Core/Memory/Storage/SIRRawStorage.h>

template <typename T>
struct SIRAppendState
{
	T *pBegin = nullptr;
	T *pEnd = nullptr;
	T *pLimit = nullptr;
	bool bActive = false;
};

class SIRAppendOps final
{
public:
	// Caller has established that the requested size exceeds current capacity.
	template <SIRContainerGrowthPolicy POLICY = SIRContainerGrowthPolicy::SIR_CONTAINER_GROWTH_DOUBLE, typename Owner>
	static bool reserve_for_growth( Owner& rOwner, uint32_t nRequired )
	{
		uint32_t nGrowth = 0;
		const bool eResult = SIRRawStorage::calculateGrowthForPolicy( rOwner.capacity(), nRequired, POLICY, &nGrowth );
		return eResult ? rOwner.reserve( nGrowth ) : eResult;
	}

	template <SIRContainerGrowthPolicy POLICY, typename Owner, typename T>
	static bool resize( Owner& rOwner, T *& rpEnd, uint32_t nSize )
	{
		if ( nSize > rOwner.capacity() ) {
			const bool eResult = reserve_for_growth<POLICY>( rOwner, nSize );
			if ( !eResult ) {
				return eResult;
			}
		}
		SIRLifetimeOps<T>::resize_within_capacity( rOwner.data(), rpEnd, rOwner.size(), nSize );
		return true;
	}

	template <typename T>
	static bool owns_live_address( const T *pData, uint32_t nSize, const T *pValue ) noexcept
	{
		const uintptr_t nStart = reinterpret_cast<uintptr_t>( pData );
		const uintptr_t nAddress = reinterpret_cast<uintptr_t>( pValue );
		return nAddress >= nStart && nAddress - nStart < size_t( nSize ) * sizeof( T );
	}

	template <SIRContainerGrowthPolicy POLICY, bool CopyBytes, typename Owner, typename T>
	static bool append_disjoint( Owner& rOwner, T *& rpEnd, const T *pValues, uint32_t nCount )
	{
		if ( nCount == 0 ) {
			return true;
		}
		const uint32_t nSize = rOwner.size();
		if ( !pValues || nCount > UINT32_MAX - nSize || owns_live_address( rOwner.data(), nSize, pValues ) ) {
			return false;
		}
		const uint32_t nRequired = nSize + nCount;
		if ( nRequired > rOwner.capacity() ) {
			const bool eResult = reserve_for_growth<POLICY>( rOwner, nRequired );
			if ( !eResult ) {
				return eResult;
			}
		}
		if constexpr ( CopyBytes && std::is_trivially_copyable<T>::value ) {
			SIRMemoryOps::copyBytes( rpEnd, pValues, size_t( nCount ) * sizeof( T ) );
		} else {
			SIRLifetimeOps<T>::copy_construct_range( rpEnd, pValues, nCount );
		}
		rpEnd += nCount;
		return true;
	}

	template <typename Owner, typename T>
	static bool push_aliased( Owner& rOwner, T&& rValue )
	{
		if ( rOwner.size() == rOwner.capacity() && owns_live_address( rOwner.data(), rOwner.size(), &rValue ) ) {
			if constexpr ( std::is_copy_constructible<T>::value ) {
				T staged( rValue );
				return rOwner.emplace_back( std::move( staged ) );
			}
			return false;
		}
		return rOwner.emplace_back( std::move( rValue ) );
	}

	template <typename T>
	static bool try_pop_cursor( T *pData, T *& rpEnd ) noexcept
	{
		SIR_CONTAINER_REQUIRE( !( rpEnd == pData ), false );
		pop_cursor( rpEnd );
		return true;
	}

	// The caller has established storage for this object. Publish the count
	// only after construction succeeds, including potentially throwing types.
	template <typename T, typename... Args>
	static T& append_reserved( T *pDestination, uint32_t& nSize, Args&&...args )
	{
		SIRLifetimeOps<T>::construct( pDestination, std::forward<Args>( args )... );
		++nSize;
		return *pDestination;
	}

	// Cursor owner publishes exactly one pointer after successful construction.
	template <typename T, typename... Args>
	static SIR_FORCEINLINE T& append_cursor( T *& rpEnd, Args&&...args )
	{
		T *pDestination = rpEnd;
		SIRLifetimeOps<T>::construct( pDestination, std::forward<Args>( args )... );
		rpEnd = pDestination + 1;
		return *pDestination;
	}

	// The caller has established a nonempty live range. Destroy before publishing.
	template <typename T>
	static SIR_FORCEINLINE void pop_cursor( T *& rpEnd ) noexcept
	{
		T *pLast = rpEnd - 1;
		SIRLifetimeOps<T>::destroy_one( pLast );
		rpEnd = pLast;
	}

	// An expansion never relocates elements and is only permitted for heap storage.
	template <typename T>
	static bool try_expand_storage( const SIRContainerAllocator *pAllocator, T *pData, uint32_t nCapacity, uint32_t nRequired ) noexcept
	{
		if ( pAllocator == nullptr || pData == nullptr || pAllocator->pCapabilities == nullptr ) {
			return false;
		}
		size_t nBytes = 0;
		if ( !SIRArithmeticOps::checkedMultiply( nRequired, sizeof( T ), &nBytes ) || nBytes > static_cast<size_t>( PTRDIFF_MAX ) ) {
			return false;
		}
		size_t nActualBytes = 0;
		return SIRRawStorage::tryExpandInPlace( pAllocator->pCapabilities, pData, size_t( nCapacity ) * sizeof( T ), nBytes, alignof( T ), &nActualBytes );
	}

	// Cold growth receives a value snapshot, never the owning vector. The caller
	// publishes the resulting cursors, so the common loop can retain them in registers.
	template <typename T>
	struct GrowthState
	{
		T *pData;
		uint32_t nSize;
		uint32_t nCapacity;
		bool bRelease;
	};

	template <typename T>
	struct GrowthResult
	{
		T *pData;
		T *pEnd;
		T *pLimit;
		bool eResult;
	};

	template <typename T, SIRContainerGrowthPolicy POLICY>
	static SIR_NOINLINE GrowthResult<T> grow_indexed(
		GrowthState<T> state,
		const SIRContainerAllocator *pAllocator,
		const SIRSpan<const uint32_t>& rIndices,
		const T *pValues
	)
	{
		const uint32_t nRequired = state.nSize + static_cast<uint32_t>( rIndices.size() );
		uint32_t nCapacity = 0;
		const bool eGrowth = SIRRawStorage::calculateGrowthForPolicy( state.nCapacity, nRequired, POLICY, &nCapacity );
		if ( !eGrowth ) {
			return { nullptr, nullptr, nullptr, eGrowth };
		}
		size_t nBytes = 0;
		if ( !SIRArithmeticOps::checkedMultiply( nCapacity, sizeof( T ), &nBytes ) || nBytes > static_cast<size_t>( PTRDIFF_MAX ) ) {
			return { nullptr, nullptr, nullptr, false };
		}
		if ( state.bRelease && try_expand_storage( pAllocator, state.pData, state.nCapacity, nCapacity ) ) {
			SIRContiguousOps::insert_indexed( state.pData, state.nSize, rIndices, pValues );
			return { state.pData, state.pData + nRequired, state.pData + nCapacity, true };
		}
		void *pMemory = nullptr;
		const bool eAllocate = SIRRawStorage::tryAllocate( pAllocator, nBytes, alignof( T ), &pMemory );
		if ( !eAllocate ) {
			return { nullptr, nullptr, nullptr, eAllocate };
		}
		T *pNew = static_cast<T *>( pMemory );
		SIRContiguousOps::copy_indexed( pNew, SIRSpan<const T>( state.pData, state.nSize ), rIndices, pValues );
		if ( state.bRelease ) {
			SIRRawStorage::deallocate( pAllocator, state.pData, size_t( state.nCapacity ) * sizeof( T ), alignof( T ) );
		}
		return { pNew, pNew + nRequired, pNew + nCapacity, true };
	}

	template <typename T>
	static bool publish_growth( const GrowthResult<T>& rResult, T *& rpData, T *& rpEnd, T *& rpLimit ) noexcept
	{
		if ( rResult.eResult ) {
			rpData = rResult.pData;
			rpEnd = rResult.pEnd;
			rpLimit = rResult.pLimit;
		}
		return rResult.eResult;
	}

	template <typename T>
	static GrowthResult<T> relocate_storage( GrowthState<T> state, const SIRContainerAllocator *pAllocator, uint32_t nCapacity )
	{
		static_assert( SIRLifetimeOps<T>::CAN_RELOCATE, "Storage relocation requires copy or nothrow move construction" );
		size_t nBytes = 0;
		if ( !SIRArithmeticOps::checkedMultiply( nCapacity, sizeof( T ), &nBytes ) ) {
			return { nullptr, nullptr, nullptr, false };
		}
		if ( nBytes > static_cast<size_t>( PTRDIFF_MAX ) ) {
			return { nullptr, nullptr, nullptr, false };
		}
		if ( state.bRelease && nCapacity > state.nCapacity && try_expand_storage( pAllocator, state.pData, state.nCapacity, nCapacity ) ) {
			return { state.pData, state.pData + state.nSize, state.pData + nCapacity, true };
		}
		void *pMemory = nullptr;
		const bool eResult = SIRRawStorage::tryAllocate( pAllocator, nBytes, alignof( T ), &pMemory );
		if ( !eResult ) {
			return { nullptr, nullptr, nullptr, eResult };
		}
		T *pNew = static_cast<T *>( pMemory );
		SIRLifetimeOps<T>::relocate( pNew, state.pData, state.nSize );
		SIRLifetimeOps<T>::destroy_source_after_relocate( state.pData, state.nSize );
		if ( state.bRelease ) {
			SIRRawStorage::deallocate( pAllocator, state.pData, static_cast<size_t>( state.nCapacity ) * sizeof( T ), alignof( T ) );
		}
		return { pNew, pNew + state.nSize, pNew + nCapacity, true };
	}

	template <typename T, SIRContainerGrowthPolicy POLICY, typename... Args>
#if defined( __GNUC__ ) || defined( __clang__ )
	__attribute__( ( noinline ) )
#elif defined( _MSC_VER )
	__declspec( noinline )
#endif
	static GrowthResult<T> grow( GrowthState<T> state, const SIRContainerAllocator *pAllocator, Args&&...args )
	{
		if ( state.nSize == UINT32_MAX ) {
			return { nullptr, nullptr, nullptr, false };
		}
		static_assert( SIRLifetimeOps<T>::CAN_RELOCATE, "Growth requires copy or nothrow move construction" );
		uint32_t nGrowth = 0;
		bool eResult = SIRRawStorage::calculateGrowthForPolicy( state.nCapacity, state.nSize + 1, POLICY, &nGrowth );
		if ( !eResult ) {
			return { nullptr, nullptr, nullptr, eResult };
		}
		const uint32_t nMinimum = nGrowth;
		if constexpr ( POLICY == SIRContainerGrowthPolicy::SIR_CONTAINER_GROWTH_DOUBLE && std::is_trivially_copyable<T>::value ) {
			if ( state.nCapacity == 0 && sizeof( T ) <= 16 && nGrowth < 32 ) {
				nGrowth = 32;
			}
		}
		size_t nBytes = 0;
		if ( !SIRArithmeticOps::checkedMultiply( nGrowth, sizeof( T ), &nBytes ) || nBytes > static_cast<size_t>( PTRDIFF_MAX ) ) {
			return { nullptr, nullptr, nullptr, false };
		}
		if constexpr ( std::is_nothrow_constructible<T, Args...>::value ) {
			if ( state.bRelease && try_expand_storage( pAllocator, state.pData, state.nCapacity, nGrowth ) ) {
				SIRLifetimeOps<T>::construct( state.pData + state.nSize, std::forward<Args>( args )... );
				return { state.pData, state.pData + state.nSize + 1, state.pData + nGrowth, true };
			}
		}
		void *pMemory = nullptr;
		eResult = SIRRawStorage::tryAllocate( pAllocator, nBytes, alignof( T ), &pMemory );
		if ( !eResult && nGrowth != nMinimum ) {
			nGrowth = nMinimum;
			nBytes = static_cast<size_t>( nGrowth ) * sizeof( T );
			eResult = SIRRawStorage::tryAllocate( pAllocator, nBytes, alignof( T ), &pMemory );
		}
		if ( !eResult ) {
			return { nullptr, nullptr, nullptr, eResult };
		}

		struct PendingAllocation
		{
			const SIRContainerAllocator *pAllocator;
			void *pMemory;
			size_t nBytes;

			~PendingAllocation( void ) noexcept
			{
				if ( pMemory != nullptr ) {
					SIRRawStorage::deallocate( pAllocator, pMemory, nBytes, alignof( T ) );
				}
			}
		} pending{ pAllocator, pMemory, nBytes };

		T *pNew = static_cast<T *>( pMemory );
		// Preserve aliases: construct the incoming object before moving old elements.
		SIRLifetimeOps<T>::construct( pNew + state.nSize, std::forward<Args>( args )... );
		SIRLifetimeOps<T>::relocate( pNew, state.pData, state.nSize );
		SIRLifetimeOps<T>::destroy_source_after_relocate( state.pData, state.nSize );
		if ( state.bRelease ) {
			SIRRawStorage::deallocate( pAllocator, state.pData, static_cast<size_t>( state.nCapacity ) * sizeof( T ), alignof( T ) );
		}
		pending.pMemory = nullptr;
		return { pNew, pNew + state.nSize + 1, pNew + nGrowth, true };
	}

	template <typename T>
	static bool prepare( const SIRAppendState<T>& rState, uint32_t nSize, uint32_t nCount ) noexcept
	{
		if ( rState.bActive ) {
			return false;
		}
		if ( nCount > UINT32_MAX - nSize ) {
			return false;
		}
		return true;
	}

	// The owner grants a borrowed append range; the reference to its end member
	// remains valid even if reservation moves the underlying element storage.
	// Dynamic vectors use their growth policy; inline vectors reserve the exact size.
	template <bool GEOMETRIC, SIRContainerGrowthPolicy POLICY, typename T, typename Owner>
	static bool try_begin_borrow( SIRAppendState<T>& rState, Owner& rOwner, T *& rpEnd, uint32_t nCount )
	{
		const bool ePrepare = prepare( rState, rOwner.size(), nCount );
		if ( !ePrepare ) {
			return ePrepare;
		}

		uint32_t nRequired = rOwner.size() + nCount;
		if constexpr ( GEOMETRIC ) {
			if ( nRequired <= rOwner.capacity() ) {
				begin( rState, rpEnd, nCount );
				return true;
			}
			const bool eGrowth = SIRRawStorage::calculateGrowthForPolicy( rOwner.capacity(), nRequired, POLICY, &nRequired );
			if ( !eGrowth ) {
				return eGrowth;
			}
		}
		const bool eReserve = rOwner.reserve( nRequired );
		if ( !eReserve ) {
			return eReserve;
		}

		begin( rState, rpEnd, nCount );
		return true;
	}

	template <typename T>
	static void begin( SIRAppendState<T>& rState, T *pBegin, uint32_t nCount ) noexcept
	{
		rState = { pBegin, pBegin, nCount == 0 ? pBegin : pBegin + nCount, true };
	}

	template <typename T, typename... Args>
	static SIR_FORCEINLINE T& emplace_reserved( SIRAppendState<T>& rState, Args&&...args )
	{
		return append_cursor( rState.pEnd, std::forward<Args>( args )... );
	}

	template <typename T, typename... Args>
	static SIR_FORCEINLINE bool emplace( SIRAppendState<T>& rState, Args&&...args )
	{
		if ( !rState.bActive || rState.pEnd == rState.pLimit ) {
			return false;
		}
		emplace_reserved( rState, std::forward<Args>( args )... );
		return true;
	}

	template <typename T>
	static void append_range_reserved( SIRAppendState<T>& rState, const T *pSource, uint32_t nCount )
	{
		if ( nCount == 0 ) {
			return;
		}
		if constexpr ( std::is_nothrow_copy_constructible<T>::value ) {
			SIRLifetimeOps<T>::copy_construct_range( rState.pEnd, pSource, nCount );
			rState.pEnd += nCount;
		} else {
			for ( uint32_t iElement = 0; iElement < nCount; ++iElement ) {
				emplace_reserved( rState, pSource[iElement] );
			}
		}
	}

	template <typename T>
	static bool commit( SIRAppendState<T>& rState, T *& rpEnd ) noexcept
	{
		if ( !rState.bActive || rState.pEnd != rState.pLimit ) {
			return false;
		}
		SIR_ASSERT( rpEnd == rState.pBegin );
		rpEnd = rState.pEnd;
		rState = {};
		return true;
	}

	template <typename T>
	static void rollback( SIRAppendState<T>& rState ) noexcept
	{
		if ( rState.bActive ) {
			if ( rState.pEnd != rState.pBegin ) {
				SIRLifetimeOps<T>::destroy( rState.pBegin, static_cast<uint32_t>( rState.pEnd - rState.pBegin ) );
			}
			rState = {};
		}
	}
};
#endif // __SIR_APPENDOPS_H__

#ifndef __SIRSHORTBYTEVECTOR_H__
#define __SIRSHORTBYTEVECTOR_H__

#include <string.h>
#include <assert.h>
#include <stdint.h>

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

	SIRShortByteVector( const SIRShortByteVector& ) = delete;
	SIRShortByteVector& operator=( const SIRShortByteVector& ) = delete;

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

	uint32_t size( void ) const noexcept
	{
		return m_nSize;
	}

	const uint8_t *data( void ) const noexcept
	{
		return m_pHeap == nullptr ? m_inline : m_pHeap;
	}

	uint8_t *data( void ) noexcept
	{
		return m_pHeap == nullptr ? m_inline : m_pHeap;
	}

	uint8_t operator[]( uint32_t iIndex ) const noexcept
	{
		SIR_ASSERT( iIndex < m_nSize );
		return data()[iIndex];
	}

	bool assign( const uint8_t *pBytes, uint32_t nBytes ) noexcept
	{
		if ( nBytes != 0 && pBytes == nullptr ) {
			return false;
		}
		if ( nBytes <= 16 ) {
			if ( nBytes != 0 ) {
				SIRMemoryOps::moveBytes( m_inline, pBytes, nBytes );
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
			SIRMemoryOps::moveBytes( m_pHeap, pBytes, nBytes );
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
		SIRMemoryOps::copyBytes( pMemory, pBytes, nBytes );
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
		SIRMemoryOps::copyBytes( m_inline, other.m_inline, sizeof( m_inline ) );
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
#endif // __SIRSHORTBYTEVECTOR_H__
