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

#include <Resources/SIRResourceMappedFilePool.h>
#include <Core/Memory/Storage/SIRRawStorage.h>
#include <Core/Platform/Shared/Memory/SIRVirtualMemory.h>
#include <Core/Platform/Shared/Threading/SIRScopedLock.h>
#include <Core/Diagnostics/Assertions/SIRAssertCore.h>
#include <new>
#include <stdlib.h>

SIRResourceMappedFilePool::SIRResourceMappedFilePool( const SIRContainerAllocator *pAllocator ) noexcept : m_allocator( pAllocator )
{
}

SIRResourceMappedFilePool::~SIRResourceMappedFilePool( void ) noexcept
{
	if ( m_stats.m_activeViews ) {
		SIR_CHECK( false );
		abort();
	}
	for ( uint32_t i = 0; i < m_capacity; ++i ) {
		m_views[i].~View();
	}
	SIRRawStorage::deallocate( m_allocator, m_views, size_t( m_capacity ) * sizeof( View ), alignof( View ) );
}

bool SIRResourceMappedFilePool::initialize( uint32_t nViews, uint64_t nMappingBudget ) noexcept
{
	if ( m_views || !nViews || !nMappingBudget ) {
		return false;
	}
	m_alignment = SIRVirtualMemory::getAllocationGranularity();
	m_pageBytes = SIRVirtualMemory::getPageSize();
	if ( !m_alignment || !m_pageBytes || uint64_t( nViews ) * sizeof( View ) > SIZE_MAX ) {
		return false;
	}
	void *pStorage = nullptr;
	if ( !SIRRawStorage::tryAllocate( m_allocator, size_t( nViews ) * sizeof( View ), alignof( View ), &pStorage ) ) {
		return false;
	}
	m_views = static_cast<View *>( pStorage );
	for ( uint32_t i = 0; i < nViews; ++i ) {
		new ( m_views + i ) View();
		m_views[i].m_owner = this;
	}
	m_capacity = nViews;
	m_stats.m_budgetBytes = nMappingBudget;
	return true;
}

// Charge the actual aligned mapping range, including the offset prefix required
// by the platform and the final partial page. This bounds mapped address space;
// it is not a count of resident physical pages or filesystem cache bytes.
bool SIRResourceMappedFilePool::chargeFor( const SIRResourceMappedFileRequest& rRequest, uint64_t& rCharge ) const noexcept
{
	if ( !rRequest.m_file || !rRequest.m_bytes || !m_views ) {
		return false;
	}
	uint64_t nFileBytes = 0;
	if ( rRequest.m_file->getSize( &nFileBytes ) != SIRFileResult::FileOk || rRequest.m_offset >= nFileBytes ) {
		return false;
	}
	if ( rRequest.m_bytes > nFileBytes - rRequest.m_offset ) {
		return false;
	}
	const uint64_t nPrefix = rRequest.m_offset % m_alignment;
	if ( rRequest.m_bytes > UINT64_MAX - nPrefix ) {
		return false;
	}
	const uint64_t nBytes = rRequest.m_bytes + nPrefix;
	const uint64_t nTail = ( m_pageBytes - nBytes % m_pageBytes ) % m_pageBytes;
	if ( nBytes > UINT64_MAX - nTail ) {
		return false;
	}
	rCharge = nBytes + nTail;
	return true;
}

// Reserve both a view slot and its byte budget before invoking the OS mapping API.
// The nonzero charge prevents another creator from selecting the same view while
// the pool lock is released. A failed map returns the reservation through retire;
// no incomplete mapping is handed to the resource graph.
SIRResourceMappedFilePool::View *SIRResourceMappedFilePool::create( const SIRResourceMappedFileRequest& rRequest ) noexcept
{
	uint64_t nCharge = 0;
	if ( !chargeFor( rRequest, nCharge ) ) {
		return nullptr;
	}
	View *pView = nullptr;
	{
		SIRScopedLock<SIRMutex> lock( m_mutex );
		if ( nCharge > m_stats.m_budgetBytes - m_stats.m_mappedBytes ) {
			++m_stats.m_capacityFailures;
			return nullptr;
		}
		for ( uint32_t i = 0; i < m_capacity; ++i ) {
			if ( !m_views[i].m_charge ) {
				pView = m_views + i;
				pView->m_charge = nCharge;
				m_stats.m_mappedBytes += nCharge;
				++m_stats.m_activeViews;
				break;
			}
		}
		if ( !pView ) {
			++m_stats.m_capacityFailures;
			return nullptr;
		}
	}
	const SIRFileResult eResult = rRequest.m_file->mapReadOnly( rRequest.m_offset, rRequest.m_bytes, pView->m_mapping );
	if ( eResult != SIRFileResult::FileOk ) {
		retire( *pView );
		return nullptr;
	}
	{
		SIRScopedLock<SIRMutex> lock( m_mutex );
		if ( m_stats.m_activeViews > m_stats.m_peakViews ) {
			m_stats.m_peakViews = m_stats.m_activeViews;
		}
		if ( m_stats.m_mappedBytes > m_stats.m_peakMappedBytes ) {
			m_stats.m_peakMappedBytes = m_stats.m_mappedBytes;
		}
	}
	return pView;
}

// Keep the view charged until unmapping has completed. The graph's representation
// lifetime contract requires all readers to release their leases before this
// callback runs; closing the source file is separate from retiring the view.
void SIRResourceMappedFilePool::retire( View& rView ) noexcept
{
	SIRScopedLock<SIRMutex> lock( m_mutex );
	if ( rView.m_owner != this || !rView.m_charge ) {
		return;
	}
	if ( rView.m_mapping.unmap() != SIRFileResult::FileOk ) {
		SIR_CHECK( false );
		abort();
	}
	m_stats.m_mappedBytes -= rView.m_charge;
	--m_stats.m_activeViews;
	rView.m_charge = 0;
}

SIRResourceMappedFilePool::Stats SIRResourceMappedFilePool::getStats( void ) noexcept
{
	SIRScopedLock<SIRMutex> lock( m_mutex );
	return m_stats;
}

void *SIRResourceMappedFilePool::factory( const void *pSource, void *pContext ) noexcept
{
	if ( pSource || !pContext ) {
		return nullptr;
	}
	FactoryContext& rContext = *static_cast<FactoryContext *>( pContext );
	return rContext.m_pool ? rContext.m_pool->create( rContext.m_request ) : nullptr;
}

void SIRResourceMappedFilePool::destroy( void *pView, void *pPool ) noexcept
{
	if ( pView && pPool ) {
		static_cast<SIRResourceMappedFilePool *>( pPool )->retire( *static_cast<View *>( pView ) );
	}
}
