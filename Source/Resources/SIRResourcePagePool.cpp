/*
===========================================================================
SIREngine MPLv2 Source Code
Copyright (C) 2023-2027 Noah Van Til

This Source Code Form is subject to the terms of the Mozilla Public
License, v2. If a copy of the MPL was not distributed with this
file, You can obtain one at https://mozilla.org/MPL/2.0/.

This software is provided "as is", without warranty of any kind,
express or implied, including but not limited to the warranties
of merchantability, fitness for a particular purpose and noninfringement.
===========================================================================
*/

#include <Resources/SIRResourcePagePool.h>
#include <Core/Diagnostics/Assertions/SIRAssertCore.h>
#include <Core/Algorithms/SIRMemoryOps.h>

SIRResourcePagePool::SIRResourcePagePool( const SIRContainerAllocator *allocator ) noexcept
	: m_allocator( allocator ), m_snapshots( allocator ), m_pins( allocator ), m_freePages( allocator )
{
}

SIRResourcePagePool::~SIRResourcePagePool( void ) noexcept
{
	for ( const Snapshot& s : m_snapshots ) {
		if ( s.m_live ) {
			SIR_CHECK( false );
			std::abort();
		}
	}
	SIRRawStorage::deallocate( m_allocator, m_data, size_t( m_config.physicalPages ) * m_config.pageBytes, 64 );
}

bool SIRResourcePagePool::initialize( const Config& c ) noexcept
{
	if ( m_initialized || !m_snapshots.empty() ) {
		return false;
	}
	if ( !c.virtualPages || !c.physicalPages || !c.pageBytes ) {
		return false;
	}
	if ( !c.snapshots || c.physicalPages == UINT32_MAX || c.snapshots == UINT32_MAX ) {
		return false;
	}
	if ( c.physicalPages > SIZE_MAX / c.pageBytes || ( c.pageBytes & ( c.pageBytes - 1 ) ) || c.pageBytes < 64 ) {
		return false;
	}
	if ( !m_snapshots.reserve( c.snapshots ) || !m_pins.resize( c.physicalPages ) || !m_freePages.reserve( c.physicalPages ) ) {
		return false;
	}
	for ( uint32_t i = 0; i < c.snapshots; ++i ) {
		if ( !m_snapshots.emplace_back( m_allocator ) || !m_snapshots.back().m_table.initialize( c.virtualPages ) || !m_snapshots.back().m_mappedPages.resize( c.virtualPages ) ) {
			return false;
		}
		m_snapshots.back().m_pool = this;
	}
	for ( uint32_t i = 0; i < c.physicalPages; ++i ) {
		m_pins[i] = 0;
		m_freePages.emplace_back( c.physicalPages - i - 1 );
	}
	if ( !SIRRawStorage::tryAllocate( m_allocator, size_t( c.physicalPages ) * c.pageBytes, 64, &m_data ) ) {
		return false;
	}
	m_config = c;
	m_initialized = true;
	return true;
}

void *SIRResourcePagePool::physicalPage( uint32_t physical ) const noexcept
{
	return static_cast<uint8_t *>( m_data ) + size_t( physical ) * m_config.pageBytes;
}

void SIRResourcePagePool::CloneVisitor::operator()( uint32_t iPage ) const noexcept
{
	const uint32_t iPhysical = m_source.m_table.resolve_unchecked( iPage );
	m_destination.m_table.map_new_unchecked( iPage, iPhysical );
	m_destination.m_mappedPages.set_unchecked( iPage );
	++m_pool.m_pins[iPhysical];
}

void SIRResourcePagePool::RetireVisitor::operator()( uint32_t iPage ) const noexcept
{
	const uint32_t iPhysical = m_snapshot.m_table.resolve_unchecked( iPage );
	m_pool.releasePage( iPhysical );
	m_snapshot.m_table.unmap_mapped_unchecked( iPage );
}

// Clone the mapping, not the payload. Each mapped physical page gains one pin
// for the new snapshot; unmapped virtual pages remain absent. The source must
// remain immutable while the destination is constructed. Pool exhaustion leaves
// the source unchanged and is reported as a null snapshot.
SIRResourcePagePool::Snapshot *SIRResourcePagePool::create( const Snapshot *source ) noexcept
{
	SIRScopedLock<SIRMutex> lock( m_mutex );
	if ( !m_initialized ) {
		return nullptr;
	}
	if ( source && ( source->m_pool != this || !source->m_live ) ) {
		return nullptr;
	}
	for ( Snapshot& s : m_snapshots ) {
		if ( s.m_live ) {
			continue;
		}
		if ( source ) {
			const CloneVisitor visitor{ *this, s, *source };
			source->m_mappedPages.for_each_set_bit( visitor );
		}
		s.m_live = true;
		return &s;
	}
	++m_capacityFailures;
	return nullptr;
}

void *SIRResourcePagePool::factory( const void *source, void *context ) noexcept
{
	return context ? static_cast<SIRResourcePagePool *>( context )->create( static_cast<const Snapshot *>( source ) ) : nullptr;
}

void SIRResourcePagePool::destroy( void *snapshot, void *context ) noexcept
{
	if ( !snapshot || !context ) {
		return;
	}
	static_cast<SIRResourcePagePool *>( context )->retire( *static_cast<Snapshot *>( snapshot ) );
}

void SIRResourcePagePool::releasePage( uint32_t physical ) noexcept
{
	if ( --m_pins[physical] == 0 ) {
		m_freePages.emplace_back( physical );
	}
}

// The snapshot owns one physical-page pin for each mapped entry. Retiring it
// releases those pins before clearing the sparse index. Physical storage returns
// to the free list only when no other live snapshot maps it.
void SIRResourcePagePool::retire( Snapshot& snapshot ) noexcept
{
	SIRScopedLock<SIRMutex> lock( m_mutex );
	if ( snapshot.m_pool != this || !snapshot.m_live ) {
		return;
	}
	const RetireVisitor visitor{ *this, snapshot };
	snapshot.m_mappedPages.for_each_set_bit( visitor );
	snapshot.m_mappedPages.clear();
	snapshot.m_live = false;
}

// A read pointer is valid only while the owning immutable snapshot remains live.
// There is no per-read page pin: the enclosing snapshot lease owns those pins.
const void *SIRResourcePagePool::Snapshot::readPage( uint32_t page ) const noexcept
{
	if ( !m_live || page >= m_pool->m_config.virtualPages ) {
		return nullptr;
	}
	const uint32_t physical = m_table.resolve( page );
	return physical == UINT32_MAX ? nullptr : m_pool->physicalPage( physical );
}

// Only an unpublished writer may call this method. A singly owned page can be
// edited in place; a shared page must be copied before replacing its mapping.
// A previously unmapped page starts zeroed. Check capacity before changing any
// mapping so allocation failure leaves the old version intact. The pool mutex
// protects page pins and free-list changes, not arbitrary writes to the payload.
void *SIRResourcePagePool::Snapshot::writePage( uint32_t page ) noexcept
{
	if ( !m_pool ) {
		return nullptr;
	}
	SIRScopedLock<SIRMutex> lock( m_pool->m_mutex );
	if ( !m_live || page >= m_pool->m_config.virtualPages ) {
		return nullptr;
	}
	const uint32_t old = m_table.resolve( page );
	if ( old != UINT32_MAX && m_pool->m_pins[old] == 1 ) {
		return m_pool->physicalPage( old );
	}
	if ( m_pool->m_freePages.empty() ) {
		++m_pool->m_capacityFailures;
		return nullptr;
	}
	const uint32_t physical = m_pool->m_freePages.back();
	m_pool->m_freePages.pop_back();
	m_pool->m_pins[physical] = 1;
	void *data = m_pool->physicalPage( physical );
	if ( old == UINT32_MAX ) {
		memset( data, 0, m_pool->m_config.pageBytes );
		m_table.map_new_unchecked( page, physical );
		m_mappedPages.set_unchecked( page );
	} else {
		SIRMemoryOps::copyBytes( data, m_pool->physicalPage( old ), m_pool->m_config.pageBytes );
		m_pool->m_copiedBytes += m_pool->m_config.pageBytes;
		m_table.replace_mapped_unchecked( page, physical );
		m_pool->releasePage( old );
	}
	const uint32_t active = m_pool->m_config.physicalPages - static_cast<uint32_t>( m_pool->m_freePages.size() );
	if ( active > m_pool->m_peakPages ) {
		m_pool->m_peakPages = active;
	}
	return data;
}

bool SIRResourcePagePool::Snapshot::discardPage( uint32_t page ) noexcept
{
	if ( !m_pool ) {
		return false;
	}
	SIRScopedLock<SIRMutex> lock( m_pool->m_mutex );
	if ( !m_live || page >= m_pool->m_config.virtualPages ) {
		return false;
	}
	const uint32_t physical = m_table.resolve( page );
	if ( physical != UINT32_MAX ) {
		m_table.unmap_mapped_unchecked( page );
		m_mappedPages.reset_unchecked( page );
		m_pool->releasePage( physical );
	}
	return true;
}

uint32_t SIRResourcePagePool::activePages( void ) noexcept
{
	SIRScopedLock<SIRMutex> lock( m_mutex );
	return m_config.physicalPages - static_cast<uint32_t>( m_freePages.size() );
}

uint32_t SIRResourcePagePool::peakPages( void ) noexcept
{
	SIRScopedLock<SIRMutex> lock( m_mutex );
	return m_peakPages;
}

uint64_t SIRResourcePagePool::copiedBytes( void ) noexcept
{
	SIRScopedLock<SIRMutex> lock( m_mutex );
	return m_copiedBytes;
}

SIRResourcePagePool::Stats SIRResourcePagePool::getStats( void ) noexcept
{
	SIRScopedLock<SIRMutex> lock( m_mutex );
	Stats stats{};
	stats.m_capacityPages = m_config.physicalPages;
	stats.m_activePages = m_config.physicalPages - static_cast<uint32_t>( m_freePages.size() );
	stats.m_peakPages = m_peakPages;
	stats.m_copiedBytes = m_copiedBytes;
	stats.m_capacityFailures = m_capacityFailures;
	for ( uint32_t nPins : m_pins ) {
		stats.m_sharedPages += nPins > 1;
	}
	for ( const Snapshot& rSnapshot : m_snapshots ) {
		stats.m_activeSnapshots += rSnapshot.m_live;
	}
	return stats;
}
