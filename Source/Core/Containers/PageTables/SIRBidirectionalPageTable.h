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

#ifndef __SIR_BIDIRECTIONALPAGETABLE_H__
#define __SIR_BIDIRECTIONALPAGETABLE_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Containers/PageTables/SIRPageTable.h>
#include <Core/Containers/PageTables/SIRPageTableOps.h>

// Exclusive physical-page ownership. Only this object mutates its two planes.
// The forward table owns the count; the reverse plane has no redundant count.
template <typename VirtualPageType = uint32_t, typename PhysicalPageType = uint16_t>
class SIRBidirectionalPageTable
{
public:
	static_assert( SIRPageTableOps::is_page_integer<VirtualPageType>() && SIRPageTableOps::is_page_integer<PhysicalPageType>(), "Unsigned IDs required" );
	static constexpr PhysicalPageType INVALID_PAGE = PhysicalPageType( -1 );
	static constexpr VirtualPageType INVALID_OWNER = VirtualPageType( -1 );

	explicit SIRBidirectionalPageTable( const SIRContainerAllocator *pAllocator = getDefaultAllocator() ) noexcept
		: m_pAllocator( pAllocator ),
		  m_forward( pAllocator ),
		  m_reverse( pAllocator )
	{
	}

	static constexpr bool CAN_FALLIBLE_COPY = true;
	using CopyArgument = typename SIRLifetimeCopyArgument<SIRBidirectionalPageTable, CAN_FALLIBLE_COPY>::Type;

	SIRBidirectionalPageTable( CopyArgument rOther )
		: SIRBidirectionalPageTable( rOther.m_pAllocator )
	{
		SIR_CHECK( try_copy_from( rOther ) );
	}

	SIRBidirectionalPageTable( CopyArgument rOther, const SIRContainerAllocator *pAllocator )
		: SIRBidirectionalPageTable( pAllocator )
	{
		SIR_CHECK( try_copy_from( rOther ) );
	}

	SIRBidirectionalPageTable& operator=( CopyArgument rOther )
	{
		SIR_CHECK( try_copy_from( rOther ) );
		return *this;
	}

	static bool try_clone_construct( SIRBidirectionalPageTable *pDestination, const SIRBidirectionalPageTable& rSource ) noexcept
	{
		::new ( static_cast<void *>( pDestination ) ) SIRBidirectionalPageTable( rSource.m_pAllocator );
		if ( pDestination->try_copy_from( rSource ) ) {
			return true;
		}
		pDestination->~SIRBidirectionalPageTable();
		return false;
	}

	bool try_copy_from( const SIRBidirectionalPageTable& rOther ) noexcept
	{
		static_assert( CAN_FALLIBLE_COPY, "Storage cannot be cloned" );
		if ( this == &rOther ) {
			return true;
		}
		SIRBidirectionalPageTable replacement( m_pAllocator );
		if ( !replacement.m_forward.try_copy_from( rOther.m_forward ) ) {
			return false;
		}
		if ( !replacement.m_reverse.try_copy_from( rOther.m_reverse ) ) {
			return false;
		}
		*this = std::move( replacement );
		return true;
	}
	SIRBidirectionalPageTable( SIRBidirectionalPageTable&& rOther ) noexcept
		: SIRBidirectionalPageTable( rOther.m_pAllocator )
	{
		*this = std::move( rOther );
	}

	SIRBidirectionalPageTable& operator=( SIRBidirectionalPageTable&& rOther ) noexcept
	{
		if ( this != &rOther ) {
			m_forward = std::move( rOther.m_forward );
			m_reverse = std::move( rOther.m_reverse );
			m_pAllocator = rOther.m_pAllocator;
		}
		return *this;
	}

	~SIRBidirectionalPageTable( void ) noexcept = default;


	bool initialize( uint32_t nVirtualPages, uint32_t nPhysicalPages ) noexcept
	{
		if ( m_forward.capacity() || !nVirtualPages || !nPhysicalPages ) {
			return false;
		}
		if ( uint64_t( nVirtualPages ) > uint64_t( INVALID_OWNER ) || uint64_t( nPhysicalPages ) > uint64_t( INVALID_PAGE ) ) {
			return false;
		}
		SIRPageTable<PhysicalPageType> forward( m_pAllocator );
		SIRPageTableOps::ExactVector<VirtualPageType> reverse( m_pAllocator );
		bool eResult = forward.initialize( nVirtualPages );
		if ( !eResult ) {
			return eResult;
		}
		eResult = SIRPageTableOps::initialize_sentinel( reverse, nPhysicalPages );
		if ( !eResult ) {
			return eResult;
		}
		m_forward = std::move( forward );
		m_reverse = std::move( reverse );
		return eResult;
	}

	SIR_FORCEINLINE PhysicalPageType operator[]( VirtualPageType iKey ) const noexcept
	{
		return resolve( iKey );
	}

	SIR_FORCEINLINE PhysicalPageType resolve( VirtualPageType iKey ) const noexcept
	{
		if ( !m_forward.capacity() ) {
			return INVALID_PAGE;
		}
		const uint32_t nMask = 0u - uint32_t( uint64_t( iKey ) < m_forward.capacity() );
		return PhysicalPageType(
			m_forward.resolve_unchecked( uint32_t( iKey ) & nMask ) | PhysicalPageType( PhysicalPageType( 0 ) - PhysicalPageType( nMask == 0 ) ) );
	}

	SIR_FORCEINLINE VirtualPageType resolve_owner( PhysicalPageType iPage ) const noexcept
	{
		return uint64_t( iPage ) < m_reverse.size() ? m_reverse.data()[uint32_t( iPage )] : INVALID_OWNER;
	}

	SIR_FORCEINLINE VirtualPageType resolve_owner_unchecked( PhysicalPageType iPage ) const noexcept
	{
		return m_reverse.data()[uint32_t( iPage )];
	}

	bool is_mapped( VirtualPageType iKey ) const noexcept
	{
		return resolve( iKey ) != INVALID_PAGE;
	}

	SIR_FORCEINLINE bool try_map( VirtualPageType iKey, PhysicalPageType iPage ) noexcept
	{
		if ( uint64_t( iKey ) >= m_forward.capacity() || uint64_t( iPage ) >= m_reverse.size() ) {
			return false;
		}
		VirtualPageType& rOwner = m_reverse.data()[uint32_t( iPage )];
		if ( rOwner == iKey ) {
			return true;
		}
		if ( rOwner != INVALID_OWNER ) {
			return false;
		}
		const PhysicalPageType iOld = m_forward.exchange_unchecked( uint32_t( iKey ), iPage );
		if ( iOld != INVALID_PAGE ) {
			m_reverse.data()[uint32_t( iOld )] = INVALID_OWNER;
		}
		rOwner = iKey;
		return true;
	}

	SIR_FORCEINLINE bool unmap( VirtualPageType iKey ) noexcept
	{
		if ( uint64_t( iKey ) >= m_forward.capacity() ) {
			return false;
		}
		const PhysicalPageType iOld = m_forward.exchange_unchecked( uint32_t( iKey ), INVALID_PAGE );
		if ( iOld == INVALID_PAGE ) {
			return false;
		}
		m_reverse.data()[uint32_t( iOld )] = INVALID_OWNER;
		return true;
	}

	SIR_FORCEINLINE VirtualPageType evict_physical( PhysicalPageType iPage ) noexcept
	{
		if ( uint64_t( iPage ) >= m_reverse.size() ) {
			return INVALID_OWNER;
		}
		VirtualPageType& rOwner = m_reverse.data()[uint32_t( iPage )];
		const VirtualPageType iOwner = rOwner;
		if ( iOwner != INVALID_OWNER ) {
			m_forward.unmap_mapped_unchecked( uint32_t( iOwner ) );
			rOwner = INVALID_OWNER;
		}
		return iOwner;
	}

	bool resolve_batch( const SIRSpan<const VirtualPageType>& rKeys, const SIRSpan<PhysicalPageType>& rValues ) const noexcept
	{
		return SIRPageTableOps::resolve_batch( *this, rKeys, rValues );
	}

	constexpr uint32_t size( void ) const noexcept
	{
		return m_forward.size();
	}

	SIRContainerFootprint footprint( void ) const noexcept
	{
		return SIRPageTableOps::footprint( m_forward.footprint().nLiveDomainBytes + uint64_t( m_reverse.capacity() ) * sizeof( VirtualPageType ),
			uint64_t( size() ) * ( sizeof( VirtualPageType ) + sizeof( PhysicalPageType ) ) );
	}

	void clear( void ) noexcept
	{
		m_forward.clear();
		if ( m_reverse.size() ) {
			SIRPageTableOps::clear_sentinel( m_reverse, m_reverse.size() );
		}
	}

private:
	const SIRContainerAllocator *m_pAllocator;
	SIRPageTable<PhysicalPageType> m_forward;
	SIRPageTableOps::ExactVector<VirtualPageType> m_reverse;
};
#endif // __SIR_BIDIRECTIONALPAGETABLE_H__
