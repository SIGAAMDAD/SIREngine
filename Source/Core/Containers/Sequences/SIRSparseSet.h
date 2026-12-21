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

#ifndef __SIR_SPARSESET_H__
#define __SIR_SPARSESET_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <cstdlib>

#include <Core/Containers/Sequences/SIRVector.h>

#include <Core/Base/SIRAssertCore.h>
#include <Core/Containers/Sequences/SIRInlineVector.h>
#include <Core/Containers/Associative/Hashed/SIRFlatHashMap.h>
#include <type_traits>
#include <cstring>
#include <limits>
#include <utility>

// Dense values and O(1) indexed membership. Keys are nonnegative uint32_t IDs.
// Index is the one-based dense slot, not the key. Narrow storage is opt-in.
template <typename T, typename Index = uint32_t>
class SIRSparseSet
{
	static_assert( std::is_same<Index, uint16_t>::value || std::is_same<Index, uint32_t>::value, "Dense index must be uint16_t or uint32_t" );

public:
	struct Entry
	{
		uint32_t iKey;
		T value;

		static constexpr bool CAN_FALLIBLE_COPY = SIRLifetimeCopyTraits<T>::CAN_COPY && std::is_nothrow_move_constructible<T>::value;

		static bool try_clone_construct( Entry *pDestination, const Entry& rSource ) noexcept
		{
			alignas( T ) unsigned char szValue[sizeof( T )];
			T *pValue = reinterpret_cast<T *>( szValue );
			if ( !SIRLifetimeCopyTraits<T>::try_construct( pValue, rSource.value ) ) {
				return false;
			}
			::new ( static_cast<void *>( pDestination ) ) Entry{ rSource.iKey, std::move( *pValue ) };
			pValue->~T();
			return true;
		}
	};

	explicit SIRSparseSet( const SIRContainerAllocator *pAllocator = getDefaultAllocator() ) noexcept
		: m_sparse( pAllocator ),
		  m_dense( pAllocator ),
		  m_sparseFar( pAllocator )
	{
		static_assert( std::is_nothrow_move_assignable<T>::value, "Sparse erase needs noexcept moves" );
	}

	static constexpr bool CAN_FALLIBLE_COPY = Entry::CAN_FALLIBLE_COPY;
	using CopyArgument = typename SIRLifetimeCopyArgument<SIRSparseSet, CAN_FALLIBLE_COPY>::Type;

	SIRSparseSet( CopyArgument rOther )
		: SIRSparseSet( rOther.m_dense.get_allocator() )
	{
		SIR_CHECK( try_copy_from( rOther ) );
	}

	SIRSparseSet( CopyArgument rOther, const SIRContainerAllocator *pAllocator )
		: SIRSparseSet( pAllocator )
	{
		SIR_CHECK( try_copy_from( rOther ) );
	}

	SIRSparseSet& operator=( CopyArgument rOther )
	{
		SIR_CHECK( try_copy_from( rOther ) );
		return *this;
	}

	static bool try_clone_construct( SIRSparseSet *pDestination, const SIRSparseSet& rSource ) noexcept
	{
		::new ( static_cast<void *>( pDestination ) ) SIRSparseSet( rSource.m_dense.get_allocator() );
		if ( pDestination->try_copy_from( rSource ) ) {
			return true;
		}
		pDestination->~SIRSparseSet();
		return false;
	}

	bool try_copy_from( const SIRSparseSet& rOther ) noexcept
	{
		static_assert( CAN_FALLIBLE_COPY, "Storage cannot be cloned" );
		if ( this == &rOther ) {
			return true;
		}
		SIRSparseSet replacement( m_dense.get_allocator() );
		if ( !replacement.m_sparse.try_copy_from( rOther.m_sparse ) ) {
			return false;
		}
		if ( !replacement.m_dense.try_copy_from( rOther.m_dense ) ) {
			return false;
		}
		if ( !replacement.m_sparseFar.try_copy_from( rOther.m_sparseFar ) ) {
			return false;
		}
		replacement.m_nKeyCapacity = rOther.m_nKeyCapacity;
		*this = std::move( replacement );
		return true;
	}
	SIRSparseSet( SIRSparseSet&& rOther ) noexcept
		: SIRSparseSet( rOther.m_dense.get_allocator() )
	{
		*this = std::move( rOther );
	}

	SIRSparseSet& operator=( SIRSparseSet&& rOther ) noexcept
	{
		if ( this != &rOther ) {
			m_sparse = std::move( rOther.m_sparse );
			m_dense = std::move( rOther.m_dense );
			m_sparseFar = std::move( rOther.m_sparseFar );
			m_nKeyCapacity = std::exchange( rOther.m_nKeyCapacity, 0u );
		}
		return *this;
	}

	~SIRSparseSet( void ) noexcept = default;


	uint32_t size( void ) const noexcept
	{
		return m_dense.size();
	}

	bool empty( void ) const noexcept
	{
		return m_dense.empty();
	}

	constexpr uint32_t key_capacity( void ) const noexcept
	{
		return m_nKeyCapacity;
	}

	const Entry *begin( void ) const noexcept
	{
		return m_dense.data();
	}

	const Entry *end( void ) const noexcept
	{
		return m_dense.data() == nullptr ? nullptr : m_dense.data() + m_dense.size();
	}

	bool contains( uint32_t iKey ) const noexcept
	{
		if ( iKey < 65536u || m_sparseFar.empty() ) {
			return iKey < m_sparse.size() && m_sparse[iKey] != 0;
		}
		return ( iKey < m_sparse.size() && m_sparse[iKey] != 0 ) || m_sparseFar.find( iKey ) != nullptr;
	}

	T *find( uint32_t iKey ) noexcept
	{
		const uint32_t nDenseIndex = dense_index( iKey );
		return nDenseIndex != 0 ? &m_dense[nDenseIndex - 1].value : nullptr;
	}

	const T *find( uint32_t iKey ) const noexcept
	{
		const uint32_t nDenseIndex = dense_index( iKey );
		return nDenseIndex != 0 ? &m_dense[nDenseIndex - 1].value : nullptr;
	}

	T& at( uint32_t iKey )
	{
		T *pValue = find( iKey );
		if ( pValue == nullptr ) {
			SIR_ASSERT( pValue != nullptr && "SIRSparseSet::at: key not found" );
			std::abort();
		}
		return *pValue;
	}

	const T& at( uint32_t iKey ) const
	{
		const T *pValue = find( iKey );
		if ( pValue == nullptr ) {
			SIR_ASSERT( pValue != nullptr && "SIRSparseSet::at: key not found" );
			std::abort();
		}
		return *pValue;
	}

	T get_or( uint32_t iKey, const T& rFallback ) const
	{
		const T *pValue = find( iKey );
		return pValue != nullptr ? *pValue : rFallback;
	}

	T& operator[]( uint32_t iKey )
	{
		T *pValue = nullptr;
		const bool bResult = try_get_or_insert( iKey, &pValue );
		if ( !bResult ) {
			SIR_ASSERT( bResult && "SIRSparseSet::operator[]: insertion failed" );
			std::abort();
		}
		return *pValue;
	}

	bool insert_or_assign( uint32_t iKey, const T& rValue )
	{
		T *pValue = find( iKey );
		if ( pValue != nullptr ) {
			*pValue = rValue;
			return true;
		}
		return try_emplace( iKey, rValue );
	}

	using key_type = uint32_t;
	using mapped_type = T;
	using value_type = Entry;
	using size_type = uint32_t;
	using const_iterator = const Entry *;
	using iterator = const_iterator;

	const_iterator cbegin( void ) const noexcept
	{
		return begin();
	}

	const_iterator cend( void ) const noexcept
	{
		return end();
	}

	uint32_t count( uint32_t iKey ) const noexcept
	{
		return contains( iKey ) ? 1u : 0u;
	}

	template <typename... Args>
	bool try_emplace( uint32_t iKey, Args&&...rArgs ) noexcept
	{
		static_assert( std::is_nothrow_constructible<T, Args&&...>::value && std::is_nothrow_move_constructible<Entry>::value && std::is_nothrow_destructible<Entry>::value,
			"Sparse insertion requires nonthrowing construction and destruction" );
		return emplace( iKey, std::forward<Args>( rArgs )... );
	}

	bool try_get_or_insert( uint32_t iKey, T **ppValue ) noexcept
	{
		if ( ppValue == nullptr ) {
			return false;
		}
		*ppValue = find( iKey );
		if ( *ppValue != nullptr ) {
			return true;
		}
		if ( !try_emplace( iKey ) ) {
			return false;
		}
		*ppValue = find( iKey );
		return *ppValue != nullptr;
	}

	template <typename... Args>
	bool emplace( uint32_t iKey, Args&&...args )
	{
		if constexpr ( sizeof( Index ) < sizeof( uint32_t ) ) {
			if ( m_dense.size() == std::numeric_limits<Index>::max() ) {
				return false;
			}
		}
		// Preserve the original direct-index fast path for compact IDs.
		// Hash-index bookkeeping is confined to large, sparse ID domains.
		if ( iKey < 65536u ) {
			if ( iKey < m_sparse.size() ) {
				if ( m_sparse[iKey] != 0 ) {
					return false;
				}
			} else {
				const bool eResize = expand_compact_plane( iKey + 1 );
				if ( !eResize ) {
					return eResize;
				}
			}
			const bool eResult = m_dense.emplace_back( Entry{ iKey, T( std::forward<Args>( args )... ) } );
			if ( !eResult ) {
				return eResult;
			}
			m_sparse.data()[iKey] = static_cast<Index>( m_dense.size() );
			if ( iKey + 1 > m_nKeyCapacity ) {
				m_nKeyCapacity = iKey + 1;
			}
			return true;
		}
		return try_emplace_large( iKey, std::forward<Args>( args )... );
	}

	bool erase( uint32_t iKey ) noexcept
	{
		if ( iKey < m_sparse.size() ) {
			const Index iStored = m_sparse[iKey];
			if ( iStored != 0 ) {
				erase_dense_index( iStored );
				m_sparse[iKey] = 0;
				return true;
			}
		}
		return iKey >= 65536u && erase_far( iKey );
	}

	void clear( void ) noexcept
	{
		const uint32_t nSparse = m_sparse.size();
		const uint32_t nDense = m_dense.size();
		if ( nDense >= nSparse / 4u ) {
			if ( nSparse != 0 ) {
				memset( m_sparse.data(), 0, static_cast<size_t>( nSparse ) * sizeof( Index ) );
			}
		} else {
			for ( uint32_t i = 0; i < nDense; ++i ) {
				const uint32_t iKey = m_dense[i].iKey;
				if ( iKey < nSparse ) {
					m_sparse[iKey] = 0;
				}
			}
		}
		m_sparseFar.clear();
		m_dense.clear();
	}

private:
	SIR_FORCEINLINE void erase_dense_index( Index iStored )
	{
		const uint32_t iDense = iStored - 1;
		const uint32_t iLast = m_dense.size() - 1;
		if ( iDense != iLast ) {
			m_dense[iDense] = std::move( m_dense[iLast] );
			const uint32_t iMovedKey = m_dense[iDense].iKey;
			if ( iMovedKey < m_sparse.size() && m_sparse[iMovedKey] != 0 ) {
				m_sparse[iMovedKey] = iStored;
			} else {
				Index *pFar = m_sparseFar.find( iMovedKey );
				SIR_ASSERT( ( pFar != nullptr ) && "SIRSparseSet::erase_dense_index: pFar != nullptr" );
				*pFar = iStored;
			}
		}
		( void )m_dense.pop_back();
	}

	SIR_FORCEINLINE bool erase_far( uint32_t iKey ) noexcept
	{
		Index iStored = 0;
		if ( !m_sparseFar.erase_scalar( iKey, &iStored ) ) {
			return false;
		}
		erase_dense_index( iStored );
		return true;
	}

	template <typename... Args>
#if defined( __GNUC__ ) || defined( __clang__ )
	__attribute__( ( noinline, cold ) )
#endif
	bool
	try_emplace_large( uint32_t iKey, Args&&...args ) noexcept
	{
		static_assert( std::is_nothrow_constructible<T, Args&&...>::value && std::is_nothrow_move_constructible<Entry>::value && std::is_nothrow_destructible<Entry>::value,
			"Sparse insertion must construct, move and destroy without throwing" );
		if ( iKey == UINT32_MAX ) {
			return false;
		}
		const size_t nMixed = m_sparseFar.mixed_hash( iKey );
		if ( iKey < m_sparse.size() && m_sparse[iKey] != 0 ) {
			return false;
		}
		if ( iKey >= 65536u && !m_sparseFar.empty() && m_sparseFar.find_mixed( iKey, nMixed ) != nullptr ) {
			return false;
		}
		// Only grow the direct table when the key domain is reasonably dense.
		// Widely distributed keys use a sparse index without initializing every ID.
		const bool bFarKey = iKey >= 65536u && static_cast<uint64_t>( iKey ) > ( static_cast<uint64_t>( m_dense.size() ) + 1u ) * 8u;
		if ( !bFarKey && iKey >= m_sparse.size() ) {
			bool eResize = m_sparse.resize( iKey + 1 );
			if ( !eResize ) {
				return eResize;
			}
		}

		bool eResult = m_dense.emplace_back( Entry{ iKey, T( std::forward<Args>( args )... ) } );
		if ( !eResult ) {
			return eResult;
		}

		if ( bFarKey ) {
			eResult = m_sparseFar.try_insert_mixed( iKey, static_cast<Index>( m_dense.size() ), nMixed );
			if ( !eResult ) {
				( void )m_dense.pop_back();
				return eResult;
			}
		} else {
			m_sparse[iKey] = static_cast<Index>( m_dense.size() );
		}
		const uint32_t nRequired = iKey + 1;
		if ( nRequired > m_nKeyCapacity ) {
			m_nKeyCapacity = nRequired;
		}
		return true;
	}

#if defined( __GNUC__ ) || defined( __clang__ )
	__attribute__( ( noinline ) )
#endif
	bool
	expand_compact_plane( uint32_t nRequired )
	{
		uint32_t nCapacity = m_sparse.capacity();
		if ( nCapacity < nRequired ) {
			const bool eResult = SIRRawStorage::calculateGrowth( nCapacity, nRequired, &nCapacity );
			if ( !eResult ) {
				return eResult;
			}
		}
		const uint32_t nInitialized = nCapacity < 65536u ? nCapacity : 65536u;
		return m_sparse.resize( nInitialized );
	}

	SIR_FORCEINLINE uint32_t dense_index( uint32_t iKey ) const noexcept
	{
		if constexpr ( sizeof( Index ) == sizeof( uint16_t ) ) {
			const uint32_t iStored = iKey < m_sparse.size() ? m_sparse.data()[iKey] : 0;
			if ( iStored != 0 || iKey < 65536u ) {
				return iStored;
			}
			return dense_index_far( iKey );
		}
		if ( iKey < m_sparse.size() ) {
			const uint32_t iStored = m_sparse[iKey];
			if ( iStored != 0 ) {
				return iStored;
			}
		}
		if ( iKey < 65536u || m_sparseFar.empty() ) {
			return 0;
		}
		const Index *pFar = m_sparseFar.find( iKey );
		return pFar != nullptr ? *pFar : 0;
	}

	SIR_NOINLINE uint32_t dense_index_far( uint32_t iKey ) const noexcept
	{
		if ( m_sparseFar.empty() ) {
			return 0;
		}
		const Index *pFar = m_sparseFar.find( iKey );
		return pFar != nullptr ? *pFar : 0;
	}

	SIRInlineVector<Index, 128> m_sparse;
	SIRVector<Entry> m_dense;
	SIRFlatHashMap<uint32_t, Index> m_sparseFar;
	uint32_t m_nKeyCapacity = 0;
};
#endif // __SIR_SPARSESET_H__
