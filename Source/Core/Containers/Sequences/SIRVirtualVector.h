// SPDX-License-Identifier: MPL-2.0
// Copyright (C) 2023-2027 Noah Van Til

#ifndef __SIR_VIRTUALVECTOR_H__
#define __SIR_VIRTUALVECTOR_H__

#include <Core/Containers/Detail/SIRContainerValidation.h>
#include <Core/Containers/Detail/SIRSequenceOps.h>
#include <Core/Containers/Detail/SIRSequenceAccess.h>
#include <Core/SIRPCH.h>
#include <iterator>
#include <stddef.h>
#include <assert.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Diagnostics/Assertions/SIRAssertCore.h>

#include <Core/Memory/Storage/SIRRawStorage.h>
#include <Core/Containers/Views/SIRReadOnlyVectorView.h>
#include <Core/Platform/Shared/Memory/SIRVirtualMemory.h>
#include <Core/Memory/SIRMemorySegment.h>

// Fixed maximum address reservation. Not thread-safe. The caller is responsible
// for selecting an OS reservation policy permitted by its memory budget.
template <typename T>
class SIRVirtualVector : public SIRVectorAccess<SIRVirtualVector<T>, T>
{
public:
	using Access = SIRVectorAccess<SIRVirtualVector<T>, T>;
	using Access::begin;
	using Access::empty;

	using Access::try_at;
	using Access::try_back;
	using Access::try_front;
	using typename Access::size_type;

	T *end( void ) noexcept
	{
		return data() == nullptr ? nullptr : data() + size();
	}

	const T *end( void ) const noexcept
	{
		return data() == nullptr ? nullptr : data() + size();
	}

	explicit SIRVirtualVector( void ) noexcept = default;

	~SIRVirtualVector() noexcept
	{
		release();
	}

	SIRVirtualVector( const SIRVirtualVector& ) = delete;
	SIRVirtualVector& operator=( const SIRVirtualVector& ) = delete;

	bool initialize( uint32_t nMaximum ) noexcept
	{
		if ( m_pData != nullptr || nMaximum == 0 ) {
			return false;
		}
		const size_t nPage = SIRVirtualMemory::getPageSize();
		if ( nPage == 0 || alignof( T ) > nPage ) {
			return false;
		}
		size_t nBytes = 0;
		size_t nRounded = 0;
		if ( !SIRArithmeticOps::checkedMultiply( nMaximum, sizeof( T ), &nBytes ) || !round_up( nBytes, nPage, &nRounded ) ) {
			return false;
		}
		void *pMemory = SIRVirtualMemory::reserve( nRounded );
		if ( pMemory == nullptr ) {
			return false;
		}
		m_pData = static_cast<T *>( pMemory );
		m_nMaximum = nMaximum;
		m_nPageBytes = nPage;
		m_nReservationBytes = nRounded;
		return true;
	}

	// The segment is exclusively owned for this vector's lifetime. GRDG and
	// other allocators must not commit into the same range.
	bool initialize( SIRMemorySegment& rSegment, uint32_t nMaximum ) noexcept
	{
		if ( m_pData != nullptr || nMaximum == 0 || rSegment.getBase() == nullptr || rSegment.getCommittedBytes() != 0 ) {
			return false;
		}
		const size_t nPage = static_cast<size_t>( rSegment.getPageSize() );
		if ( nPage == 0 || alignof( T ) > nPage ) {
			return false;
		}
		size_t nBytes = 0;
		size_t nRounded = 0;
		if ( !SIRArithmeticOps::checkedMultiply( nMaximum, sizeof( T ), &nBytes ) || !round_up( nBytes, nPage, &nRounded ) ) {
			return false;
		}
		if ( nRounded > rSegment.getReservedBytes() || nRounded > rSegment.getCommitLimitBytes() ) {
			return false;
		}
		m_pData = static_cast<T *>( rSegment.getBase() );
		m_pSegment = &rSegment;
		m_nMaximum = nMaximum;
		m_nPageBytes = nPage;
		m_nReservationBytes = nRounded;
		return true;
	}

	bool reserve( uint32_t nCapacity ) noexcept
	{
		if ( m_pData == nullptr || nCapacity > m_nMaximum ) {
			return false;
		}
		size_t nBytes = 0;
		size_t nRounded = 0;
		if ( !SIRArithmeticOps::checkedMultiply( nCapacity, sizeof( T ), &nBytes ) || !round_up( nBytes, m_nPageBytes, &nRounded ) ) {
			return false;
		}
		if ( nRounded <= m_nCommittedBytes ) {
			return true;
		}
		if ( m_pSegment != nullptr ? !m_pSegment->commit( m_nCommittedBytes, nRounded - m_nCommittedBytes )
								   : !SIRVirtualMemory::commit( reinterpret_cast<uint8_t *>( m_pData ) + m_nCommittedBytes, nRounded - m_nCommittedBytes ) ) {
			return false;
		}
		m_nCommittedBytes = nRounded;
		return true;
	}

	template <typename... Args>
	bool emplace_back( Args&&...args )
	{
		SIR_CONTAINER_REQUIRE( !( m_nSize == m_nMaximum ), false );
		const uint64_t nRequiredBytes = ( static_cast<uint64_t>( m_nSize ) + 1 ) * sizeof( T );
		if ( nRequiredBytes > m_nCommittedBytes ) {
			const bool eResult = try_reserve_for_growth( m_nSize + 1 );
			if ( !eResult ) {
				return eResult;
			}
		}
		SIRAppendOps::append_reserved( m_pData + m_nSize, m_nSize, std::forward<Args>( args )... );
		return true;
	}

	// One VM commit for the entire append rather than one check per element.
	// The reserved address never moves; overlapping existing source elements
	// remain valid while committed backing storage grows.
	bool append_range( const T *pValues, uint32_t nCount )
	{
		if ( nCount == 0 ) {
			return true;
		}
		if ( pValues == nullptr ) {
			return false;
		}
		if ( nCount > m_nMaximum - m_nSize ) {
			return false;
		}

		const uint32_t nRequired = m_nSize + nCount;
		const uint64_t nRequiredBytes = static_cast<uint64_t>( nRequired ) * sizeof( T );
		if ( nRequiredBytes > m_nCommittedBytes ) {
			const bool eResult = try_reserve_for_growth( nRequired );
			if ( !eResult ) {
				return eResult;
			}
		}

		if constexpr ( std::is_nothrow_copy_constructible<T>::value ) {
			SIRLifetimeOps<T>::copy_construct_range( m_pData + m_nSize, pValues, nCount );
			m_nSize = nRequired;
		} else {
			for ( uint32_t iValue = 0; iValue < nCount; ++iValue ) {
				SIRAppendOps::append_reserved( m_pData + m_nSize, m_nSize, pValues[iValue] );
			}
		}
		return true;
	}

	bool pop_back( void ) noexcept
	{
		SIR_CONTAINER_REQUIRE( !( m_nSize == 0 ), false );
		SIRLifetimeOps<T>::destroy_one( m_pData + --m_nSize );
		return true;
	}

	// Optional retained page budget avoids repeated decommit/recommit for oscillating workloads.
	bool try_decommit_tail( uint32_t nRetainPages = 0 ) noexcept
	{
		if ( m_pData == nullptr ) {
			return false;
		}
		size_t nKeep = 0;
		if ( !round_up( static_cast<size_t>( m_nSize * sizeof( T ) ), m_nPageBytes, &nKeep ) ) {
			return false;
		}
		if ( nKeep < m_nCommittedBytes ) {
			const size_t nAvailablePages = ( m_nCommittedBytes - nKeep ) / m_nPageBytes;
			const size_t nRetained = nRetainPages < nAvailablePages ? nRetainPages : nAvailablePages;
			nKeep += nRetained * m_nPageBytes;
		}
		if ( nKeep >= m_nCommittedBytes ) {
			return true;
		}
		if ( m_pSegment != nullptr ? !m_pSegment->decommit( nKeep, m_nCommittedBytes - nKeep )
								   : !SIRVirtualMemory::decommit( reinterpret_cast<uint8_t *>( m_pData ) + nKeep, m_nCommittedBytes - nKeep ) ) {
			return false;
		}
		m_nCommittedBytes = nKeep;
		return true;
	}

	void clear( void ) noexcept
	{
		if constexpr ( std::is_trivially_destructible<T>::value ) {
			m_nSize = 0;
		} else {
			while ( m_nSize != 0 ) {
				SIRLifetimeOps<T>::destroy_one( m_pData + --m_nSize );
			}
		}
	}

	void release( void ) noexcept
	{
		clear();
		if ( m_pData != nullptr ) {
			if ( m_pSegment != nullptr ) {
				if ( m_nCommittedBytes != 0 && !m_pSegment->decommit( 0, m_nCommittedBytes ) ) {
					SIR_CHECK( false ); // Unable to return exclusive pages to their memory manager.
				}
			} else {
				SIRVirtualMemory::release( m_pData, m_nReservationBytes );
			}
		}
		m_pData = nullptr;
		m_nReservationBytes = 0;
		m_nCommittedBytes = 0;
		m_nMaximum = 0;
		m_pSegment = nullptr;
	}

	uint32_t size( void ) const noexcept
	{
		return m_nSize;
	}

	uint32_t max_size( void ) const noexcept
	{
		return m_nMaximum;
	}

	uint32_t capacity( void ) const noexcept
	{
		const size_t nCapacity = m_nCommittedBytes / sizeof( T );
		return nCapacity < m_nMaximum ? static_cast<uint32_t>( nCapacity ) : m_nMaximum;
	}

	size_t reserved_bytes( void ) const noexcept
	{
		return m_nReservationBytes;
	}

	size_t committed_bytes( void ) const noexcept
	{
		return m_nCommittedBytes;
	}

	const T *data( void ) const noexcept
	{
		return m_pData;
	}

	T *data( void ) noexcept
	{
		return m_pData;
	}

private:
	bool try_reserve_for_growth( uint32_t nRequired ) noexcept
	{
		const uint64_t nCommitted = capacity();
		uint64_t nTarget = nCommitted + ( nCommitted / 2 );
		if ( nTarget < nRequired ) {
			nTarget = nRequired;
		}
		if ( nTarget > m_nMaximum ) {
			nTarget = m_nMaximum;
		}
		const bool eResult = reserve( static_cast<uint32_t>( nTarget ) );
		if ( !eResult && nTarget > nRequired ) {
			return reserve( nRequired );
		}
		return eResult;
	}

	T *m_pData = nullptr;
	uint32_t m_nSize = 0;
	uint32_t m_nMaximum = 0;
	// Append checks committed bytes; reservation/page state is cold.
	size_t m_nCommittedBytes = 0;
	size_t m_nReservationBytes = 0;
	size_t m_nPageBytes = 0;
	SIRMemorySegment *m_pSegment = nullptr;

	static bool round_up( size_t nBytes, size_t nPage, size_t *pRounded ) noexcept
	{
		if ( nPage == 0 || nBytes > SIZE_MAX - nPage + 1 ) {
			return false;
		}
		*pRounded = ( nBytes + nPage - 1 ) / nPage * nPage;
		return true;
	}
};

#endif // __SIR_VIRTUALVECTOR_H__
