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

#ifndef __SIR_LIFETIMEOPS_H__
#define __SIR_LIFETIMEOPS_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Algorithms/SIRAlgorithms.h>
#include <Core/Base/SIRBitOps.h>
#include <Core/Algorithms/SIRMemoryOps.h>
#include <Core/Containers/Detail/SIRContiguousOps.h>
#include <Core/Containers/Detail/SIRContainerValidation.h>

// A custom bytewise relocation contract must be separately verified for its
// object lifetime and destructor behavior. The default is deliberately narrow.
template <typename T>
struct SIRRelocationTraits
{
	static constexpr bool CAN_BYTE_RELOCATE = std::is_trivially_copyable<T>::value;
};

// A checked copy may fail fatally on budget exhaustion. Such owners opt in
// through an exact fallible placement-construction hook instead.
template <typename T, typename = void>
struct SIRLifetimeCopyTraits
{
	static constexpr bool CAN_COPY = std::is_nothrow_copy_constructible<T>::value && std::is_nothrow_destructible<T>::value;

	static bool try_construct( T *pDestination, const T& rSource ) noexcept
	{
		static_assert( CAN_COPY, "Copy requires a non-failing element or a fallible clone hook" );
		::new ( static_cast<void *>( pDestination ) ) T( rSource );
		return true;
	}
};

template <typename T, bool ( *pfnClone )( T *, const T& ) noexcept>
struct SIRLifetimeCopyHook {};

template <typename T>
struct SIRLifetimeCopyTraits<T, std::void_t<SIRLifetimeCopyHook<T, &T::try_clone_construct>>>
{
	static constexpr bool CAN_COPY = T::CAN_FALLIBLE_COPY;

	static bool try_construct( T *pDestination, const T& rSource ) noexcept
	{
		static_assert( CAN_COPY, "Element does not support fallible copy" );
		return T::try_clone_construct( pDestination, rSource );
	}
};

// Paired entries may contain independently budgeted owning elements.
template <typename A, typename B>
struct SIRLifetimeCopyTraits<std::pair<A, B>, void>
{
	static constexpr bool CAN_COPY = SIRLifetimeCopyTraits<A>::CAN_COPY && SIRLifetimeCopyTraits<B>::CAN_COPY && std::is_nothrow_move_constructible<A>::value && std::is_nothrow_move_constructible<B>::value;

	static bool try_construct( std::pair<A, B> *pDestination, const std::pair<A, B>& rSource ) noexcept
	{
		static_assert( CAN_COPY, "Pair cannot be cloned" );
		alignas( A ) unsigned char szFirst[sizeof( A )];
		alignas( B ) unsigned char szSecond[sizeof( B )];
		A *pFirst = reinterpret_cast<A *>( szFirst );
		B *pSecond = reinterpret_cast<B *>( szSecond );
		if ( !SIRLifetimeCopyTraits<A>::try_construct( pFirst, rSource.first ) ) {
			return false;
		}
		if ( !SIRLifetimeCopyTraits<B>::try_construct( pSecond, rSource.second ) ) {
			pFirst->~A();
			return false;
		}
		::new ( static_cast<void *>( pDestination ) ) std::pair<A, B>( std::move( *pFirst ), std::move( *pSecond ) );
		pSecond->~B();
		pFirst->~A();
		return true;
	}
};

// For a noncopyable specialization the argument is not a copy constructor.
// A declared move then suppresses the implicit copy constructor/assignment.
template <typename T, bool bCopy>
struct SIRLifetimeCopyArgument
{
	struct Disabled {};
	using Type = typename std::conditional<bCopy, const T&, Disabled>::type;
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
		SIR_CONTAINER_TRY_REQUIRE( !( static_cast<uint64_t>( iFirst ) + nCount > nSize ), false );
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
		SIR_CONTAINER_TRY_REQUIRE(
			!SIRMemoryOps::rangesOverlap( pData, size_t( nSize ) * sizeof( T ), pIndices, size_t( nCount ) * sizeof( uint32_t ) ) &&
				SIRContiguousOps::validate_indices<false>( pIndices, nCount, nSize ),
			false );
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
				memmove( pDestination, pSource, size_t( nCount ) * sizeof( T ) );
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
		SIR_CONTAINER_TRY_REQUIRE( !( iIndex >= nSize ), false );
		T *pLast = rpEnd - 1;
		erase_ordered( pData + iIndex, pLast );
		rpEnd = pLast;
		return true;
	}

	static bool try_erase_swap( T *pData, T *& rpEnd, uint32_t iIndex ) noexcept
	{
		const uint32_t nSize = static_cast<uint32_t>( ( reinterpret_cast<uintptr_t>( rpEnd ) - reinterpret_cast<uintptr_t>( pData ) ) / sizeof( T ) );
		SIR_CONTAINER_TRY_REQUIRE( !( iIndex >= nSize ), false );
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
	static T *construct( Destination *pDestination, Args&&...args ) noexcept( noexcept( new( pDestination ) T( std::forward<Args>( args )... ) ) )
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
				memmove( pTarget, pTarget + 1, nBytes );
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
			std::is_nothrow_move_constructible<T>::value || std::is_nothrow_copy_constructible<T>::value, "Opening a gap requires nonthrowing construction" );
		static_assert(
			std::is_nothrow_move_assignable<T>::value || std::is_nothrow_copy_assignable<T>::value, "Opening a gap requires nonthrowing assignment" );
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
				memmove( pTarget, pRead, nBytes );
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
		static_assert( std::is_nothrow_invocable_r<T, Producer&, uint32_t>::value && std::is_nothrow_move_constructible<T>::value,
			"Producer and value construction must be nonthrowing" );
		for ( uint32_t i = 0; i < nCount; ++i ) {
			construct( pData + i, rProducer( iBase + i ) );
		}
	}

	template <bool bReverse = false, typename Consumer>
	static constexpr void consume_generated( T *pData, uint32_t nCount, Consumer& rConsumer ) noexcept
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
				memmove( pDestination, pSource, static_cast<size_t>( nCount ) * sizeof( T ) );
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
		static_assert( std::is_trivially_default_constructible<T>::value && std::is_trivially_destructible<T>::value,
			"Overwrite construction is restricted to trivial types" );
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
				memcpy( pDestination, pSource, static_cast<size_t>( nCount * sizeof( T ) ) );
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
