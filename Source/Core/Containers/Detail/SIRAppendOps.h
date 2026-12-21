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

#ifndef __SIR_APPENDOPS_H__
#define __SIR_APPENDOPS_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Base/SIRAssertCore.h>
#include <Core/Base/SIRArithmeticOps.h>
#include <Core/Base/SIRSpan.h>
#include <Core/Memory/Storage/SIRRawStorage.h>
#include <Core/Containers/Detail/SIRLifetimeOps.h>
#include <Core/Containers/Detail/SIRContiguousOps.h>
#include <Core/Containers/Detail/SIRContainerValidation.h>

template <typename T>
struct SIRAppendState
{
	constexpr SIRAppendState( void ) noexcept = default;
	SIRAppendState( const SIRAppendState& ) = delete;
	SIRAppendState( SIRAppendState&& ) = delete;
	SIRAppendState& operator=( const SIRAppendState& ) = delete;
	SIRAppendState& operator=( SIRAppendState&& ) = delete;
	~SIRAppendState( void ) = default;

	constexpr void reset( void ) noexcept
	{
		pBegin = nullptr;
		pEnd = nullptr;
		pLimit = nullptr;
		bActive = false;
	}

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
			memcpy( rpEnd, pValues, size_t( nCount ) * sizeof( T ) );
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
		SIR_CONTAINER_TRY_REQUIRE( !( rpEnd == pData ), false );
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
	static SIR_NOINLINE GrowthResult<T> grow_indexed( GrowthState<T> state,
		const SIRContainerAllocator *pAllocator,
		const SIRSpan<const uint32_t>& rIndices,
		const T *pValues )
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
	static constexpr bool publish_growth( const GrowthResult<T>& rResult, T *& rpData, T *& rpEnd, T *& rpLimit ) noexcept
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
	static GrowthResult<T>
	grow( GrowthState<T> state, const SIRContainerAllocator *pAllocator, Args&&...args )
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

			PendingAllocation( const SIRContainerAllocator *pInAllocator, void *pInMemory, size_t nInBytes ) noexcept
				: pAllocator( pInAllocator ), pMemory( pInMemory ), nBytes( nInBytes )
			{
			}
			PendingAllocation( const PendingAllocation& ) = delete;
			PendingAllocation( PendingAllocation&& ) = delete;
			PendingAllocation& operator=( const PendingAllocation& ) = delete;
			PendingAllocation& operator=( PendingAllocation&& ) = delete;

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
	static constexpr bool prepare( const SIRAppendState<T>& rState, uint32_t nSize, uint32_t nCount ) noexcept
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
	static bool try_begin_borrow( SIRAppendState<T>& rState, Owner& rOwner, T *& rpEnd, uint32_t nCount ) noexcept
	{
		static_assert( SIRLifetimeOps<T>::CAN_RELOCATE && std::is_nothrow_destructible<T>::value,
			"Append reserve requires nonthrowing relocation and destruction" );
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
	static constexpr void begin( SIRAppendState<T>& rState, T *pBegin, uint32_t nCount ) noexcept
	{
		rState.pBegin = pBegin;
		rState.pEnd = pBegin;
		rState.pLimit = nCount == 0 ? pBegin : pBegin + nCount;
		rState.bActive = true;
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
	static constexpr bool commit( SIRAppendState<T>& rState, T *& rpEnd )
	{
		if ( !rState.bActive || rState.pEnd != rState.pLimit ) {
			return false;
		}
		SIR_ASSERT( ( rpEnd == rState.pBegin ) && "SIRSequenceOps::commit: rpEnd == rState.pBegin" );
		rpEnd = rState.pEnd;
		rState.reset();
		return true;
	}

	template <typename T>
	static void rollback( SIRAppendState<T>& rState ) noexcept
	{
		if ( rState.bActive ) {
			if ( rState.pEnd != rState.pBegin ) {
				SIRLifetimeOps<T>::destroy( rState.pBegin, static_cast<uint32_t>( rState.pEnd - rState.pBegin ) );
			}
			rState.reset();
		}
	}
};

#endif // __SIR_APPENDOPS_H__
