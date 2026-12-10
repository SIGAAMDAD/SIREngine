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

#include <Resources/SIRResourceGraph.h>
#include <Resources/SIRResourceLease.h>
#include <Resources/SIRResourcePtr.h>
#include <Core/Algorithms/SIRMemoryOps.h>
#include <algorithm>
#include <limits>
#include <new>

template <typename T>
static bool growScratch( SIRVector<T>& rVector, uint64_t nRequired ) noexcept
{
	if ( nRequired > UINT32_MAX ) {
		return false;
	}
	if ( nRequired <= rVector.capacity() ) {
		return true;
	}
	uint32_t nCapacity = 0;
	if ( !SIRRawStorage::calculateGrowth( rVector.capacity(), static_cast<uint32_t>( nRequired ), &nCapacity ) ) {
		return false;
	}
	return rVector.reserve( nCapacity ) || ( nCapacity != nRequired && rVector.reserve( static_cast<uint32_t>( nRequired ) ) );
}

SIRResourceLease::SIRResourceLease( SIRResourceLease&& o ) noexcept
{
	*this = std::move( o );
}

SIRResourceLease& SIRResourceLease::operator=( SIRResourceLease&& o ) noexcept
{
	if ( this != &o ) {
		reset();
		m_graph = o.m_graph;
		m_handle = o.m_handle;
		m_slot = o.m_slot;
		m_version = o.m_version;
		o.m_graph = nullptr;
	}
	return *this;
}

void SIRResourceLease::reset( void ) noexcept
{
	if ( m_graph ) {
		m_graph->unlease( m_handle, m_slot, m_version );
	}
	m_graph = nullptr;
	m_handle = {};
	m_slot = UINT32_MAX;
	m_version = 0;
}

SIRResourceGraph::~SIRResourceGraph( void ) noexcept
{
	if ( !shutdown() ) {
		SIR_CHECK( false );
		std::abort();
	}
}

// Initialize an empty registry. Metadata pages grow independently on demand.
bool SIRResourceGraph::initialize( void ) noexcept
{
	SIRScopedLock<SIRReadMostlyMutex> lock( m_mutex );
	if ( m_everInitialized || !SIRRawStorage::isValidAllocator( m_pAllocator ) ) {
		return false;
	}
	m_initialized = m_everInitialized = true;
	return true;
}

bool SIRResourceGraph::shutdown( void ) noexcept
{
	// Drains only pending work, never scans the registry. Active owners and
	// externally retained versions still prevent shutdown.
	collect( UINT32_MAX );
	SIRScopedLock<SIRReadMostlyMutex> lock( m_mutex );
	if ( !m_initialized ) {
		return true;
	}
	if ( m_live ) {
		return false;
	}
	m_records.clear();
	m_versions.clear();
	m_auxiliary.clear();
	m_types.clear();
	m_edges.clear();
	m_fixedRanges.clear();
	m_batchSlots.clear();
	m_batchLeases.clear();
	m_types.shrink_to_fit();
	m_batchSlots.shrink_to_fit();
	m_batchLeases.shrink_to_fit();
	m_initialized = false;
	return true;
}

uint64_t SIRResourceGraph::metadataBytes( void ) const noexcept
{
	SIRReadMostlyScopedLock lock( m_mutex );
	return sizeof( *this ) + m_records.bytes() + m_versions.bytes() + m_auxiliary.bytes() + m_edges.bytes() + m_fixedRanges.bytes() +
		uint64_t( m_types.capacity() ) * sizeof( Type ) + uint64_t( m_batchSlots.capacity() ) * sizeof( uint32_t ) +
		uint64_t( m_batchLeases.capacity() ) * sizeof( SIRResourceLease * );
}

SIRResourceGraph::Record *SIRResourceGraph::find( SIRResourceHandle h ) noexcept
{
	if ( !m_initialized || !m_records.contains( h.nSlot ) ) {
		return nullptr;
	}
	Record& r = m_records[h.nSlot];
	if ( r.type == INVALID || r.generation != h.nGeneration ) {
		return nullptr;
	}
	return m_types[r.type].id == h.nType ? &r : nullptr;
}

const SIRResourceGraph::Record *SIRResourceGraph::find( SIRResourceHandle h ) const noexcept
{
	if ( !m_initialized || !m_records.contains( h.nSlot ) ) {
		return nullptr;
	}
	const Record& r = m_records[h.nSlot];
	if ( r.type == INVALID || r.generation != h.nGeneration ) {
		return nullptr;
	}
	return m_types[r.type].id == h.nType ? &r : nullptr;
}

SIRResourceGraph::Auxiliary *SIRResourceGraph::aux( Record& r ) noexcept
{
	return r.auxiliary == INVALID ? nullptr : &m_auxiliary[r.auxiliary];
}

const SIRResourceGraph::Auxiliary *SIRResourceGraph::aux( const Record& r ) const noexcept
{
	return r.auxiliary == INVALID ? nullptr : &m_auxiliary[r.auxiliary];
}

SIRResourceGraph::Auxiliary *SIRResourceGraph::ensureAux( Record& r ) noexcept
{
	if ( r.auxiliary == INVALID ) {
		r.auxiliary = m_auxiliary.take();
		if ( r.auxiliary == INVALID ) {
			return nullptr;
		}
		m_auxiliary[r.auxiliary].readiness = ++m_readiness;
	}
	return &m_auxiliary[r.auxiliary];
}

void SIRResourceGraph::freeAux( Record& r ) noexcept
{
	if ( r.auxiliary != INVALID ) {
		m_auxiliary.release( r.auxiliary );
		r.auxiliary = INVALID;
	}
}

void SIRResourceGraph::trimAux( Record& r ) noexcept
{
	const Auxiliary *a = aux( r );
	if ( !a || a->fixedBase || a->customContext ) {
		return;
	}
	if ( a->incoming != INVALID || a->outgoing != INVALID || a->writerSlot != INVALID ) {
		return;
	}
	if ( a->waiters || a->busy || a->dirty ) {
		return;
	}
	if ( a->destroying || a->parkedHead != INVALID ) {
		return;
	}
	if ( r.current != INVALID && m_versions[r.current].next != INVALID ) {
		return;
	}
	freeAux( r );
}

uint32_t SIRResourceGraph::typeIndex( const Registration& r ) noexcept
{
	const uint32_t i = m_types.size();
	return m_types.push_back( { r.tag, r.destroy, r.context, r.type } ) ? i : INVALID;
}

// Fixed storage is indexed by disjoint address intervals. The paged
// AVL nodes grow in the graph's indexed page pool. Unlike the sorted vector
// alternative, arbitrary insertion/removal never shifts a million entries.
bool SIRResourceGraph::fixedOverlap( uintptr_t nBegin, uintptr_t nEnd ) const noexcept
{
	uint32_t i = m_rangeRoot;
	while ( i != INVALID ) {
		const FixedRange& r = m_fixedRanges[i];
		if ( nEnd <= r.begin ) {
			i = r.left;
		} else if ( nBegin >= r.end ) {
			i = r.right;
		} else {
			return true;
		}
	}
	return false;
}

uint32_t SIRResourceGraph::rangeHeight( uint32_t i ) const noexcept
{
	return i == INVALID ? 0 : m_fixedRanges[i].height;
}

uint32_t SIRResourceGraph::rotateRange( uint32_t i, bool bLeft ) noexcept
{
	FixedRange& r = m_fixedRanges[i];
	const uint32_t j = bLeft ? r.right : r.left;
	FixedRange& q = m_fixedRanges[j];
	if ( bLeft ) {
		r.right = q.left;
		q.left = i;
	} else {
		r.left = q.right;
		q.right = i;
	}
	r.height = 1 + std::max( rangeHeight( r.left ), rangeHeight( r.right ) );
	q.height = 1 + std::max( rangeHeight( q.left ), rangeHeight( q.right ) );
	return j;
}

uint32_t SIRResourceGraph::balanceRange( uint32_t i ) noexcept
{
	FixedRange& r = m_fixedRanges[i];
	const uint32_t nLeft = rangeHeight( r.left ), nRight = rangeHeight( r.right );
	r.height = 1 + std::max( nLeft, nRight );
	if ( nLeft > nRight + 1 ) {
		const FixedRange& q = m_fixedRanges[r.left];
		if ( rangeHeight( q.right ) > rangeHeight( q.left ) ) {
			r.left = rotateRange( r.left, true );
		}
		return rotateRange( i, false );
	}
	if ( nRight > nLeft + 1 ) {
		const FixedRange& q = m_fixedRanges[r.right];
		if ( rangeHeight( q.left ) > rangeHeight( q.right ) ) {
			r.right = rotateRange( r.right, false );
		}
		return rotateRange( i, true );
	}
	return i;
}

uint32_t SIRResourceGraph::insertRange( uint32_t iRoot, uint32_t iNew ) noexcept
{
	if ( iRoot == INVALID ) {
		return iNew;
	}
	FixedRange& r = m_fixedRanges[iRoot];
	if ( m_fixedRanges[iNew].begin < r.begin ) {
		r.left = insertRange( r.left, iNew );
	} else {
		r.right = insertRange( r.right, iNew );
	}
	return balanceRange( iRoot );
}

uint32_t SIRResourceGraph::eraseRange( uint32_t iRoot, uintptr_t nBegin ) noexcept
{
	if ( iRoot == INVALID ) {
		return INVALID;
	}
	FixedRange& r = m_fixedRanges[iRoot];
	if ( nBegin < r.begin ) {
		r.left = eraseRange( r.left, nBegin );
	} else if ( nBegin > r.begin ) {
		r.right = eraseRange( r.right, nBegin );
	} else if ( r.left == INVALID || r.right == INVALID ) {
		const uint32_t iChild = r.left == INVALID ? r.right : r.left;
		m_fixedRanges.release( iRoot );
		return iChild;
	} else {
		uint32_t iNext = r.right;
		while ( m_fixedRanges[iNext].left != INVALID ) {
			iNext = m_fixedRanges[iNext].left;
		}
		r.begin = m_fixedRanges[iNext].begin;
		r.end = m_fixedRanges[iNext].end;
		r.right = eraseRange( r.right, r.begin );
	}
	return balanceRange( iRoot );
}

uint32_t SIRResourceGraph::takeVersion( uint32_t iOwner ) noexcept
{
	uint32_t nGeneration = 0;
	const uint32_t i = m_versions.take( &nGeneration );
	if ( i != INVALID ) {
		m_versions[i].owner = iOwner;
		m_versions[i].generation = nGeneration;
	}
	return i;
}

void SIRResourceGraph::freeVersion( Record& r, uint32_t iVersion ) noexcept
{
	VersionEntry& v = m_versions[iVersion];
	if ( v.prev == INVALID ) {
		r.current = v.next;
	} else {
		m_versions[v.prev].next = v.next;
	}
	if ( v.next != INVALID ) {
		m_versions[v.next].prev = v.prev;
	}
	m_versions.release( iVersion );
	signalReadiness( r );
}

uint32_t SIRResourceGraph::versionCount( const Record& r ) const noexcept
{
	uint32_t nCount = 0;
	for ( uint32_t i = r.current; i != INVALID; i = m_versions[i].next ) {
		++nCount;
	}
	return nCount;
}

SIRResourceGraph::Result SIRResourceGraph::registerResource( const Registration& x, SIRResourceHandle& h ) noexcept
{
	SIRScopedLock<SIRReadMostlyMutex> lock( m_mutex );
	if ( !m_initialized || !x.initial || !x.type ) {
		return Result::Invalid;
	}
	if ( !x.tag ) {
		return Result::Invalid;
	}
	FixedRange range{};
	if ( x.fixedBase ) {
		range.begin = reinterpret_cast<uintptr_t>( x.fixedBase );
		if ( !x.fixedStride || !x.versions || x.versions > ( UINTPTR_MAX - range.begin ) / x.fixedStride ) {
			return Result::Invalid;
		}
		range.end = range.begin + x.versions * x.fixedStride;
		if ( fixedOverlap( range.begin, range.end ) ) {
			return Result::Invalid;
		}
	} else if ( !x.destroy ) {
		return Result::Invalid;
	}
	uint32_t nGeneration = 0;
	const uint32_t i = m_records.take( &nGeneration );
	if ( i == INVALID ) {
		return Result::Capacity;
	}
	const uint32_t iVersion = takeVersion( i );
	if ( iVersion == INVALID ) {
		m_records.release( i );
		return Result::Capacity;
	}
	Record& r = m_records[i];
	// Reserve only auxiliary storage actually needed by this resource.
	const uint32_t iRange = x.fixedBase ? m_fixedRanges.take() : INVALID;
	uint32_t iType = INVALID;
	for ( uint32_t j = 0; j < m_types.size(); ++j ) {
		const Type& t = m_types[j];
		if ( t.id == x.type && t.tag == x.tag && t.destroy == x.destroy ) {
			iType = j;
			break;
		}
	}
	const bool bCustomContext = iType != INVALID && x.context != m_types[iType].context;
	const bool bNeedsAux = x.fixedBase || bCustomContext;
	Auxiliary *a = bNeedsAux ? ensureAux( r ) : nullptr;
	if ( ( !bNeedsAux || a ) && ( !x.fixedBase || iRange != INVALID ) ) {
		if ( iType == INVALID ) {
			iType = typeIndex( x );
		}
	} else {
		iType = INVALID;
	}
	if ( iType == INVALID ) {
		if ( iRange != INVALID ) {
			m_fixedRanges.release( iRange );
		}
		freeAux( r );
		m_versions.release( iVersion );
		m_records.release( i );
		return Result::Capacity;
	}
	if ( x.fixedBase ) {
		m_fixedRanges[iRange] = range;
		m_rangeRoot = insertRange( m_rangeRoot, iRange );
	}
	r.generation = nGeneration;
	r.type = iType;
	r.references = 1;
	r.readMask = x.permissions.m_nReadMask;
	r.writeMask = x.permissions.m_nWriteMask;
	r.current = iVersion;
	if ( a ) {
		a->context = x.context;
		a->customContext = bCustomContext;
		a->fixedBase = x.fixedBase;
		a->fixedStride = x.fixedStride;
		a->fixedCount = x.versions;
	}
	VersionEntry& v = m_versions[iVersion];
	v.data = x.initial;
	v.version = 1;
	v.fixedSlot = x.fixedBase ? 0 : INVALID;
	v.state = VersionState::Published;
	trimAux( r );
	++m_live;
	h = { i, r.generation, x.type };
	return Result::Ok;
}

bool SIRResourceGraph::fixedBacking( SIRResourceHandle h ) const noexcept
{
	SIRReadMostlyScopedLock lock( m_mutex );
	const Record *r = find( h );
	const Auxiliary *a = r ? aux( *r ) : nullptr;
	return a && a->fixedBase;
}

bool SIRResourceGraph::permitted( const Record& r, Group g, uint8_t nAccess ) noexcept
{
	if ( g >= 32 || !nAccess ) {
		return false;
	}
	if ( nAccess & ~uint8_t( Access::ReadWrite ) ) {
		return false;
	}
	const uint32_t nBit = UINT32_C( 1 ) << g;
	return ( !( nAccess & uint8_t( Access::Read ) ) || ( r.readMask & nBit ) ) && ( !( nAccess & uint8_t( Access::Write ) ) || ( r.writeMask & nBit ) );
}

bool SIRResourceGraph::setPermission( SIRResourceHandle h, Group g, uint8_t nAccess ) noexcept
{
	SIRScopedLock<SIRReadMostlyMutex> lock( m_mutex );
	Record *r = find( h );
	if ( !r || g >= 32 || ( nAccess & ~uint8_t( Access::ReadWrite ) ) ) {
		return false;
	}
	const uint32_t nBit = UINT32_C( 1 ) << g;
	const uint32_t nRead = ( r->readMask & ~nBit ) | ( ( nAccess & uint8_t( Access::Read ) ) ? nBit : 0 );
	const uint32_t nWrite = ( r->writeMask & ~nBit ) | ( ( nAccess & uint8_t( Access::Write ) ) ? nBit : 0 );
	if ( nRead != r->readMask || nWrite != r->writeMask ) {
		r->readMask = nRead;
		r->writeMask = nWrite;
		signalReadiness( *r );
	}
	return true;
}

bool SIRResourceGraph::canAccess( SIRResourceHandle h, Group g, uint8_t nAccess ) const noexcept
{
	SIRReadMostlyScopedLock lock( m_mutex );
	const Record *r = find( h );
	return r && r->references && permitted( *r, g, nAccess );
}

bool SIRResourceGraph::validateAccessLocked( SIRResourceHandle h, Group g, Access eAccess, const void *pTag ) const noexcept
{
	const Record *r = find( h );
	return r && r->references && m_types[r->type].tag == pTag && permitted( *r, g, uint8_t( eAccess ) );
}

bool SIRResourceGraph::validateAccess( SIRResourceHandle h, Group g, Access eAccess, const void *pTag ) const noexcept
{
	SIRReadMostlyScopedLock lock( m_mutex );
	return validateAccessLocked( h, g, eAccess, pTag );
}

bool SIRResourceGraph::retain( SIRResourceHandle h ) noexcept
{
	SIRScopedLock<SIRReadMostlyMutex> lock( m_mutex );
	Record *r = find( h );
	if ( !r || !r->references || r->references == UINT32_MAX ) {
		return false;
	}
	++r->references;
	return true;
}

void SIRResourceGraph::enqueue( uint32_t i ) noexcept
{
	Record& r = m_records[i];
	if ( r.next != INVALID ) {
		return;
	}
	r.next = QUEUE_END;
	if ( m_queueTail == INVALID ) {
		m_queueHead = i;
	} else {
		m_records[m_queueTail].next = i;
	}
	m_queueTail = i;
}

void SIRResourceGraph::scheduleRetirement( uint32_t i ) noexcept
{
	Record& r = m_records[i];
	const Auxiliary *a = aux( r );
	if ( r.references || ( a && a->writerSlot != INVALID ) ) {
		return;
	}
	if ( r.current != INVALID ) {
		VersionEntry& v = m_versions[r.current];
		if ( v.state == VersionState::Published ) {
			v.state = VersionState::Retired;
		}
		enqueueVersion( r.current );
	} else if ( !a || !a->waiters ) {
		enqueue( i );
	}
}

void SIRResourceGraph::enqueueVersion( uint32_t i ) noexcept
{
	VersionEntry& v = m_versions[i];
	if ( v.state != VersionState::Retired || v.queue != INVALID || v.leases.load( std::memory_order_relaxed ) ) {
		return;
	}
	v.queue = QUEUE_END;
	if ( m_versionTail == INVALID ) {
		m_versionHead = i;
	} else {
		m_versions[m_versionTail].queue = i;
	}
	m_versionTail = i;
}

void SIRResourceGraph::resumeRetirement( Record& r ) noexcept
{
	Auxiliary *a = aux( r );
	if ( !a || a->parkedHead == INVALID ) {
		return;
	}
	if ( a->destroying || ( a->writerSlot != INVALID && m_versions[a->writerSlot].state == VersionState::Preparing ) ) {
		return;
	}
	if ( m_versionTail == INVALID ) {
		m_versionHead = a->parkedHead;
	} else {
		m_versions[m_versionTail].queue = a->parkedHead;
	}
	m_versionTail = a->parkedTail;
	a->parkedHead = a->parkedTail = INVALID;
}

bool SIRResourceGraph::trimPage( void ) noexcept
{
	return m_records.trim() || m_versions.trim() || m_auxiliary.trim() || m_edges.trim() || m_fixedRanges.trim();
}

void SIRResourceGraph::release( SIRResourceHandle h ) noexcept
{
	SIRScopedLock<SIRReadMostlyMutex> lock( m_mutex );
	Record *r = find( h );
	if ( !r || !r->references ) {
		return;
	}
	if ( --r->references == 0 ) {
		signalReadiness( *r );
		scheduleRetirement( h.nSlot );
	}
}

// Each dequeue claims at most one backing entry, outgoing edge or logical
// identity, or releases one empty page. Re-pinned versions are requeued by
// their last pin; callback-blocked versions wait on a per-resource parked list.
// Metadata never calls a destructor while holding the registry guard.
uint32_t SIRResourceGraph::collect( uint32_t nBudget ) noexcept
{
	if ( !nBudget ) {
		return 0;
	}
	{
		SIRScopedLock<SIRReadMostlyMutex> lock( m_mutex );
		m_records.advanceMaintenance();
		m_versions.advanceMaintenance();
		m_auxiliary.advanceMaintenance();
		m_edges.advanceMaintenance();
		m_fixedRanges.advanceMaintenance();
	}

	uint32_t nDone = 0;
	while ( nDone < nBudget ) {
		uint32_t iResource = INVALID, iVersion = INVALID;
		Destroy pDestroy = nullptr;
		void *pData = nullptr, *pContext = nullptr;
		{
			SIRScopedLock<SIRReadMostlyMutex> lock( m_mutex );
			const uint32_t nTurn = m_collectTurn;
			m_collectTurn = ( m_collectTurn + 1 ) % 3;
			if ( nTurn == 2 && trimPage() ) {
				++nDone;
				continue;
			}
			if ( m_versionHead != INVALID && ( nTurn != 1 || m_queueHead == INVALID ) ) {
				iVersion = m_versionHead;
				VersionEntry& v = m_versions[iVersion];
				m_versionHead = v.queue == QUEUE_END ? INVALID : v.queue;
				if ( m_versionHead == INVALID ) {
					m_versionTail = INVALID;
				}
				v.queue = INVALID;
				++nDone;
				if ( v.state != VersionState::Retired || v.leases.load( std::memory_order_relaxed ) ) {
					continue;
				}
				iResource = v.owner;
				Record& r = m_records[iResource];
				Auxiliary *a = aux( r );
				if ( a && ( a->destroying || ( a->writerSlot != INVALID && m_versions[a->writerSlot].state == VersionState::Preparing ) ) ) {
					v.queue = QUEUE_END;
					if ( a->parkedTail == INVALID ) {
						a->parkedHead = iVersion;
					} else {
						m_versions[a->parkedTail].queue = iVersion;
					}
					a->parkedTail = iVersion;
					continue;
				}
				v.state = VersionState::Destroying;
				if ( a ) {
					a->destroying = true;
				}
				pData = v.data;
				pDestroy = m_types[r.type].destroy;
				pContext = a && a->customContext ? a->context : m_types[r.type].context;
			} else if ( m_queueHead != INVALID ) {
				iResource = m_queueHead;
				Record& r = m_records[iResource];
				m_queueHead = r.next == QUEUE_END ? INVALID : r.next;
				if ( m_queueHead == INVALID ) {
					m_queueTail = INVALID;
				}
				r.next = INVALID;
				++nDone;
				Auxiliary *a = aux( r );
				if ( !r.references && r.current == INVALID ) {
					if ( a && a->outgoing != INVALID ) {
						unlinkEdge( a->outgoing );
						scheduleRetirement( iResource );
					} else if ( !a || !a->waiters ) {
						if ( a && a->fixedBase ) {
							m_rangeRoot = eraseRange( m_rangeRoot, reinterpret_cast<uintptr_t>( a->fixedBase ) );
						}
						freeAux( r );
						m_records.release( iResource );
						--m_live;
					}
				}
				continue;
			} else {
				if ( !trimPage() ) {
					break;
				}
				++nDone;
				continue;
			}
		}
		if ( pDestroy && pData ) {
			pDestroy( pData, pContext );
		}
		{
			SIRScopedLock<SIRReadMostlyMutex> lock( m_mutex );
			Record& r = m_records[iResource];
			freeVersion( r, iVersion );
			Auxiliary *a = aux( r );
			if ( a ) {
				a->destroying = false;
			}
			resumeRetirement( r );
			trimAux( r );
			scheduleRetirement( iResource );
		}
	}
	return nDone;
}

SIRResourceGraph::Result SIRResourceGraph::addDependency( SIRResourceHandle hDependent, SIRResourceHandle hPrerequisite ) noexcept
{
	SIRScopedLock<SIRReadMostlyMutex> lock( m_mutex );
	Record *pFrom = find( hDependent ), *pTo = find( hPrerequisite );
	if ( !pFrom || !pTo || hDependent == hPrerequisite ) {
		return Result::Invalid;
	}
	if ( !pFrom->references || !pTo->references ) {
		return Result::Invalid;
	}
	Auxiliary *pA = aux( *pFrom );
	for ( uint32_t i = pA ? pA->outgoing : INVALID; i != INVALID; i = m_edges[i].nextOutgoing ) {
		if ( m_edges[i].to == hPrerequisite.nSlot ) {
			return Result::Ok;
		}
	}
	if ( pTo->references == UINT32_MAX || m_visit == UINT64_MAX ) {
		return Result::Capacity;
	}
	pA = ensureAux( *pFrom );
	Auxiliary *pB = ensureAux( *pTo );
	if ( !pA || !pB ) {
		trimAux( *pFrom );
		trimAux( *pTo );
		return Result::Capacity;
	}
	++m_visit;
	uint32_t iWork = hPrerequisite.nSlot;
	pB->visit = m_visit;
	bool bCycle = false;
	while ( iWork != INVALID ) {
		const uint32_t n = iWork;
		Auxiliary& a = *aux( m_records[n] );
		iWork = a.next;
		a.next = INVALID;
		if ( n == hDependent.nSlot ) {
			bCycle = true;
		}
		if ( bCycle ) {
			continue;
		}
		for ( uint32_t i = a.outgoing; i != INVALID; i = m_edges[i].nextOutgoing ) {
			const uint32_t nTarget = m_edges[i].to;
			Auxiliary& q = *aux( m_records[nTarget] );
			if ( q.visit != m_visit ) {
				q.visit = m_visit;
				q.next = iWork;
				iWork = nTarget;
			}
		}
	}
	const uint32_t i = bCycle ? INVALID : m_edges.take();
	if ( i == INVALID ) {
		trimAux( *pFrom );
		trimAux( *pTo );
		return bCycle ? Result::Invalid : Result::Capacity;
	}
	Edge& e = m_edges[i];
	e = { hDependent.nSlot, hPrerequisite.nSlot, pB->incoming, INVALID, pA->outgoing, INVALID };
	if ( e.nextIncoming != INVALID ) {
		m_edges[e.nextIncoming].prevIncoming = i;
	}
	if ( e.nextOutgoing != INVALID ) {
		m_edges[e.nextOutgoing].prevOutgoing = i;
	}
	pB->incoming = i;
	pA->outgoing = i;
	++pTo->references;
	return Result::Ok;
}

void SIRResourceGraph::unlinkEdge( uint32_t i ) noexcept
{
	Edge& e = m_edges[i];
	const uint32_t iFrom = e.from, iTo = e.to;
	Record& rFrom = m_records[iFrom];
	Record& rTo = m_records[iTo];
	Auxiliary& a = *aux( rFrom );
	Auxiliary& b = *aux( rTo );
	if ( e.prevOutgoing != INVALID ) {
		m_edges[e.prevOutgoing].nextOutgoing = e.nextOutgoing;
	} else {
		a.outgoing = e.nextOutgoing;
	}
	if ( e.nextOutgoing != INVALID ) {
		m_edges[e.nextOutgoing].prevOutgoing = e.prevOutgoing;
	}
	if ( e.prevIncoming != INVALID ) {
		m_edges[e.prevIncoming].nextIncoming = e.nextIncoming;
	} else {
		b.incoming = e.nextIncoming;
	}
	if ( e.nextIncoming != INVALID ) {
		m_edges[e.nextIncoming].prevIncoming = e.prevIncoming;
	}
	m_edges.release( i );
	trimAux( rFrom );
	trimAux( rTo );
	if ( --rTo.references == 0 ) {
		signalReadiness( rTo );
		scheduleRetirement( iTo );
	}
}

bool SIRResourceGraph::removeDependency( SIRResourceHandle a, SIRResourceHandle b ) noexcept
{
	{
		SIRScopedLock<SIRReadMostlyMutex> lock( m_mutex );
		Record *r = find( a );
		if ( !r || !find( b ) ) {
			return false;
		}
		const Auxiliary *pAux = aux( *r );
		uint32_t i = pAux ? pAux->outgoing : INVALID;
		for ( ; i != INVALID; i = m_edges[i].nextOutgoing ) {
			if ( m_edges[i].to == b.nSlot ) {
				break;
			}
		}
		if ( i == INVALID ) {
			return false;
		}
		unlinkEdge( i );
	}
	return true;
}

void SIRResourceGraph::invalidate( SIRSpan<const Publication> publications ) noexcept
{
	++m_visit;
	const uint64_t nRevision = ++m_revision;
	uint32_t iWork = INVALID;
	for ( const Publication& p : publications ) {
		Auxiliary *a = aux( m_records[p.handle.nSlot] );
		if ( a && a->incoming != INVALID ) {
			a->visit = m_visit;
			a->next = iWork;
			iWork = p.handle.nSlot;
		}
	}
	while ( iWork != INVALID ) {
		Auxiliary& a = *aux( m_records[iWork] );
		iWork = a.next;
		a.next = INVALID;
		for ( uint32_t e = a.incoming; e != INVALID; e = m_edges[e].nextIncoming ) {
			const uint32_t nChild = m_edges[e].from;
			Auxiliary& q = *aux( m_records[nChild] );
			q.dirty = true;
			q.invalidation = nRevision;
			if ( q.visit != m_visit ) {
				q.visit = m_visit;
				q.next = iWork;
				iWork = nChild;
			}
		}
	}
}

bool SIRResourceGraph::invalidated( SIRResourceHandle h ) const noexcept
{
	return invalidationRevision( h ) != 0;
}

uint64_t SIRResourceGraph::invalidationRevision( SIRResourceHandle h ) const noexcept
{
	SIRReadMostlyScopedLock lock( m_mutex );
	const Record *r = find( h );
	const Auxiliary *a = r ? aux( *r ) : nullptr;
	return a && a->dirty ? a->invalidation : 0;
}

bool SIRResourceGraph::clearInvalidation( SIRResourceHandle h ) noexcept
{
	SIRScopedLock<SIRReadMostlyMutex> lock( m_mutex );
	Record *r = find( h );
	if ( !r ) {
		return false;
	}
	Auxiliary *a = aux( *r );
	if ( a ) {
		a->dirty = false;
	}
	return true;
}

void SIRResourceGraph::signalReadiness( Record& r ) noexcept
{
	Auxiliary *a = aux( r );
	if ( !a ) {
		return;
	}
	a->readiness = ++m_readiness;
	for ( ReadinessWait *p = a->waiters; p; p = p->m_next ) {
		if ( !p->m_signaled.exchange( true, std::memory_order_acq_rel ) && p->m_event ) {
			const SIRSemaphoreResult e = p->m_event->post();
			SIR_CHECK( e == SIRSemaphoreResult::SemaphoreOk );
			( void )e;
		}
	}
}

void SIRResourceGraph::subscribeReadiness( SIRResourceHandle h, uint64_t nObserved, ReadinessWait& rWait ) noexcept
{
	SIRScopedLock<SIRReadMostlyMutex> lock( m_mutex );
	Record *r = find( h );
	Auxiliary *a = r ? aux( *r ) : nullptr;
	rWait.m_handle = h;
	rWait.m_signaled.store( !a || a->readiness != nObserved, std::memory_order_relaxed );
	if ( a ) {
		rWait.m_next = a->waiters;
		a->waiters = &rWait;
	}
	rWait.m_waiting.store( true, std::memory_order_release );
	if ( rWait.m_signaled.load( std::memory_order_relaxed ) && rWait.m_event ) {
		const SIRSemaphoreResult e = rWait.m_event->post();
		SIR_CHECK( e == SIRSemaphoreResult::SemaphoreOk );
		( void )e;
	}
}

void SIRResourceGraph::unsubscribeReadiness( ReadinessWait& rWait ) noexcept
{
	{
		SIRScopedLock<SIRReadMostlyMutex> lock( m_mutex );
		Record *r = find( rWait.m_handle );
		Auxiliary *a = r ? aux( *r ) : nullptr;
		if ( a ) {
			ReadinessWait **pp = &a->waiters;
			while ( *pp && *pp != &rWait ) {
				pp = &( *pp )->m_next;
			}
			if ( *pp ) {
				*pp = rWait.m_next;
			}
			trimAux( *r );
			scheduleRetirement( rWait.m_handle.nSlot );
		}
		rWait.m_next = nullptr;
		if ( rWait.m_signaled.load( std::memory_order_relaxed ) && rWait.m_event ) {
			( void )rWait.m_event->tryWait();
		}
		rWait.m_waiting.store( false, std::memory_order_release );
	}
}

void SIRResourceGraph::attachLease( SIRResourceHandle h, uint32_t iSlot, SIRResourceLease& rLease ) noexcept
{
	rLease.m_graph = this;
	rLease.m_handle = h;
	rLease.m_slot = iSlot;
	rLease.m_version = m_versions[iSlot].version;
}

SIRResourceGraph::Result SIRResourceGraph::leaseLocked( const ExecutionGrant& g, uint64_t nVersion, SIRResourceLease& rOut, const void **ppData, const void *pTag ) noexcept
{
	if ( rOut || !ppData ) {
		return Result::Invalid;
	}
	if ( g.access != Access::Read ) {
		return Result::Denied;
	}
	Record *r = find( g.handle );
	if ( !r || !r->references || ( pTag && m_types[r->type].tag != pTag ) ) {
		return Result::Invalid;
	}
	if ( !permitted( *r, g.group, uint8_t( g.access ) ) ) {
		return Result::Denied;
	}
	uint32_t i = r->current;
	if ( nVersion ) {
		while ( i != INVALID && m_versions[i].version != nVersion ) {
			i = m_versions[i].next;
		}
	}
	if ( i == INVALID ) {
		return Result::Invalid;
	}
	VersionEntry& v = m_versions[i];
	if ( v.state != VersionState::Published && v.state != VersionState::Retired ) {
		return Result::Invalid;
	}
	uint32_t nPins = v.leases.load( std::memory_order_relaxed );
	for ( ;; ) {
		if ( nPins == UINT32_MAX ) {
			return Result::Capacity;
		}
		if ( v.leases.compare_exchange_weak( nPins, nPins + 1, std::memory_order_relaxed ) ) {
			break;
		}
	}
	attachLease( g.handle, i, rOut );
	*ppData = v.data;
	return Result::Ok;
}

SIRResourceGraph::Result SIRResourceGraph::leaseInternal( const ExecutionGrant& g, uint64_t nVersion, SIRResourceLease& rOut, const void **ppData ) noexcept
{
	SIRReadMostlyScopedLock lock( m_mutex );
	return leaseLocked( g, nVersion, rOut, ppData );
}

SIRResourceGraph::Result SIRResourceGraph::lease( SIRResourceHandle h, Group g, uint64_t nVersion, SIRResourceLease& rOut, const void **ppData ) noexcept
{
	return leaseInternal( { h, g, Access::Read }, nVersion, rOut, ppData );
}

SIRResourceGraph::Result SIRResourceGraph::readBatch( Group g, SIRSpan<const SIRResourceReadRequest> requests, SIRSpan<SIRResourceReadGrant> grants ) noexcept
{
	if ( requests.size() != grants.size() || requests.size() > UINT32_MAX ) {
		return Result::Invalid;
	}
	if ( requests.size() && ( !requests.data() || !grants.data() ) ) {
		return Result::Invalid;
	}
	for ( const SIRResourceReadGrant& grant : grants ) {
		if ( grant.m_lease || grant.m_pData ) {
			return Result::Invalid;
		}
	}
	uint32_t i = 0;
	Result e = Result::Ok;
	{
		SIRReadMostlyScopedLock lock( m_mutex );
		for ( ; i < requests.size(); ++i ) {
			const SIRResourceReadRequest& x = requests[i];
			if ( !x.m_pTypeTag ) {
				e = Result::Invalid;
				break;
			}
			e = leaseLocked( { x.m_handle, g, Access::Read }, x.m_nVersion, grants[i].m_lease, &grants[i].m_pData, x.m_pTypeTag );
			if ( e != Result::Ok ) {
				break;
			}
		}
	}
	if ( e != Result::Ok ) {
		while ( i ) {
			grants[--i].m_lease.reset();
			grants[i].m_pData = nullptr;
		}
	}
	return e;
}

void SIRResourceGraph::unlease( SIRResourceHandle h, uint32_t iSlot, uint64_t nVersion ) noexcept
{
	bool bLastRetired = false;
	{
		SIRReadMostlyScopedLock lock( m_mutex );
		if ( !find( h ) || !m_versions.contains( iSlot ) ) {
			return;
		}
		VersionEntry& v = m_versions[iSlot];
		if ( v.owner != h.nSlot || v.version != nVersion || !v.leases.load( std::memory_order_relaxed ) ) {
			return;
		}
		bLastRetired = v.leases.fetch_sub( 1, std::memory_order_acq_rel ) == 1 && v.state == VersionState::Retired;
	}
	if ( bLastRetired ) {
		SIRScopedLock<SIRReadMostlyMutex> lock( m_mutex );
		Record *r = find( h );
		if ( !r || !m_versions.contains( iSlot ) ) {
			return;
		}
		VersionEntry& v = m_versions[iSlot];
		if ( v.owner != h.nSlot || v.version != nVersion || v.state != VersionState::Retired ) {
			return;
		}
		if ( v.leases.load( std::memory_order_relaxed ) ) {
			return;
		}
		const Auxiliary *a = aux( *r );
		if ( a && a->fixedBase && v.queue == INVALID && r->current != iSlot ) {
			freeVersion( *r, iSlot );
			trimAux( *r );
			scheduleRetirement( h.nSlot );
		} else {
			enqueueVersion( iSlot );
		}
	}
}

SIRResourceGraph::Result SIRResourceGraph::beginReservation( const ExecutionGrant& g, const void *pTag, Factory pFactory, SIRResourceReservation& rOut, uint64_t *pObserved ) noexcept
{
	Record *r = find( g.handle );
	if ( !r || !r->references || m_types[r->type].tag != pTag ) {
		return Result::Invalid;
	}
	if ( g.access != Access::Write || !permitted( *r, g.group, uint8_t( g.access ) ) ) {
		return Result::Denied;
	}
	const Auxiliary *pOld = aux( *r );
	const bool bFixed = pOld && pOld->fixedBase;
	if ( bool( pFactory ) == bFixed ) {
		return Result::Invalid;
	}
	Auxiliary *a = ensureAux( *r );
	if ( !a ) {
		return Result::Capacity;
	}
	if ( pObserved ) {
		*pObserved = a->readiness;
	}
	if ( a->writerSlot != INVALID || a->destroying ) {
		++a->busy;
		return Result::Busy;
	}
	if ( bFixed && versionCount( *r ) >= a->fixedCount ) {
		++a->busy;
		return Result::Busy;
	}
	const uint32_t iSlot = takeVersion( g.handle.nSlot );
	if ( iSlot == INVALID ) {
		trimAux( *r );
		return Result::Capacity;
	}
	VersionEntry& v = m_versions[iSlot];
	v.state = VersionState::Preparing;
	if ( bFixed ) {
		// Fixed backing indices and pooled version indices are separate.
		uint32_t iFixed = 0;
		for ( ; iFixed < a->fixedCount; ++iFixed ) {
			uint32_t i = r->current;
			while ( i != INVALID && m_versions[i].fixedSlot != iFixed ) {
				i = m_versions[i].next;
			}
			if ( i == INVALID ) {
				break;
			}
		}
		v.fixedSlot = iFixed;
		v.data = static_cast<uint8_t *>( a->fixedBase ) + size_t( iFixed ) * a->fixedStride;
	}
	v.next = m_versions[r->current].next;
	v.prev = r->current;
	if ( v.next != INVALID ) {
		m_versions[v.next].prev = iSlot;
	}
	m_versions[r->current].next = iSlot;
	a->writerSlot = iSlot;
	a->writer = g.group;
	rOut = { iSlot, v.generation };
	return Result::Ok;
}

bool SIRResourceGraph::validReservation( SIRResourceHandle h, SIRResourceReservation token, Group g, VersionState eState ) const noexcept
{
	const Record *r = find( h );
	if ( !r || !token || !m_versions.contains( token.m_iVersion ) ) {
		return false;
	}
	const Auxiliary *a = aux( *r );
	if ( !a || a->writerSlot != token.m_iVersion || a->writer != g ) {
		return false;
	}
	const VersionEntry& v = m_versions[token.m_iVersion];
	return v.owner == h.nSlot && v.generation == token.m_nGeneration && v.state == eState;
}

// Only the owner of a Preparing reservation may enter here. Preparation
// pins the record, current entry, staging entry and auxiliary record against
// structural changes; neither publication nor collection can recycle them.
void *SIRResourceGraph::buildRepresentation( SIRResourceHandle h, SIRResourceReservation token, Factory pFactory, void *pContext, bool bModify ) noexcept
{
	const void *pSource = nullptr;
	void *pFixed = nullptr;
	size_t nStride = 0;
	{
		SIRReadMostlyScopedLock lock( m_mutex );
		const Record& r = m_records[h.nSlot];
		pSource = bModify ? m_versions[r.current].data : nullptr;
		pFixed = m_versions[token.m_iVersion].data;
		nStride = m_auxiliary[r.auxiliary].fixedStride;
	}
	if ( !pFixed ) {
		return pFactory( pSource, pContext );
	}
	if ( bModify ) {
		SIRMemoryOps::copyBytes( pFixed, pSource, nStride );
	}
	return pFixed;
}

SIRResourceGraph::Result SIRResourceGraph::finishReservationLocked( SIRResourceHandle h, SIRResourceReservation token, Group g, void *&pData ) noexcept
{
	if ( !validReservation( h, token, g, VersionState::Preparing ) ) {
		return Result::Invalid;
	}
	Record& r = m_records[h.nSlot];
	VersionEntry& v = m_versions[token.m_iVersion];
	Result e = Result::Ok;
	if ( !pData ) {
		e = Result::Failed;
	} else if ( !v.data ) {
		for ( uint32_t i = r.current; i != INVALID; i = m_versions[i].next ) {
			if ( i != token.m_iVersion && m_versions[i].data == pData ) {
				e = Result::Invalid;
				break;
			}
		}
	}
	if ( e == Result::Ok ) {
		v.data = pData;
		v.state = VersionState::Writing;
		resumeRetirement( r );
	} else {
		cancelLocked( h, token, g, true );
		pData = nullptr;
	}
	scheduleRetirement( h.nSlot );
	return e;
}

SIRResourceGraph::Result SIRResourceGraph::reserveInternal( const ExecutionGrant& g, const void *pTag, Factory pFactory, void *pContext, bool bModify,
		SIRResourceReservation& rOut, void *&pData, uint64_t *pObserved ) noexcept
{
	SIRResourceReservation token{};
	{
		SIRScopedLock<SIRReadMostlyMutex> lock( m_mutex );
		const Result e = beginReservation( g, pTag, pFactory, token, pObserved );
		if ( e != Result::Ok ) {
			return e;
		}
	}
	pData = buildRepresentation( g.handle, token, pFactory, pContext, bModify );
	Result e;
	{
		SIRScopedLock<SIRReadMostlyMutex> lock( m_mutex );
		e = finishReservationLocked( g.handle, token, g.group, pData );
	}
	if ( e == Result::Ok ) {
		rOut = token;
	}
	return e;
}

SIRResourceGraph::Result SIRResourceGraph::reserve( SIRResourceHandle h, Group g, const void *pTag, Factory pFactory, void *pContext, bool bModify,
		SIRResourceReservation& rOut, void *&pData ) noexcept
{
	return reserveInternal( { h, g, Access::Write }, pTag, pFactory, pContext, bModify, rOut, pData );
}

SIRResourceGraph::Result SIRResourceGraph::reserveBatch( Group g, SIRSpan<const SIRResourceWriteRequest> requests, SIRSpan<SIRResourceWriteGrant> grants ) noexcept
{
	if ( requests.size() != grants.size() || requests.size() > UINT32_MAX ) {
		return Result::Invalid;
	}
	if ( requests.size() && ( !requests.data() || !grants.data() ) ) {
		return Result::Invalid;
	}
	for ( const SIRResourceWriteGrant& grant : grants ) {
		if ( grant.m_reservation || grant.m_pData ) {
			return Result::Invalid;
		}
	}
	Result e = Result::Ok;
	uint32_t nReserved = 0;
	{
		SIRScopedLock<SIRReadMostlyMutex> lock( m_mutex );
		if ( !growScratch( m_batchSlots, requests.size() ) ) {
			return Result::Capacity;
		}
		m_batchSlots.clear();
		for ( const SIRResourceWriteRequest& x : requests ) {
			if ( !m_batchSlots.push_back( x.m_handle.nSlot ) ) {
				return Result::Capacity;
			}
		}
		if ( m_batchSlots.size() > 1 ) {
			std::sort( m_batchSlots.begin(), m_batchSlots.end() );
		}
		for ( uint32_t i = 1; i < m_batchSlots.size(); ++i ) {
			if ( m_batchSlots[i - 1] == m_batchSlots[i] ) {
				return Result::Invalid;
			}
		}
		for ( ; nReserved < requests.size(); ++nReserved ) {
			const SIRResourceWriteRequest& x = requests[nReserved];
			e = beginReservation( { x.m_handle, g, Access::Write }, x.m_pTypeTag, x.m_pFactory, grants[nReserved].m_reservation, nullptr );
			if ( e != Result::Ok ) {
				break;
			}
		}
		if ( e != Result::Ok ) {
			for ( uint32_t i = 0; i < nReserved; ++i ) {
				cancelLocked( requests[i].m_handle, grants[i].m_reservation, g, true );
				grants[i] = {};
			}
		}
	}
	if ( e == Result::Ok ) {
		uint32_t nBuilt = 0;
		while ( nBuilt < nReserved ) {
			const SIRResourceWriteRequest& x = requests[nBuilt];
			SIRResourceWriteGrant& rGrant = grants[nBuilt++];
			rGrant.m_pData = buildRepresentation( x.m_handle, rGrant.m_reservation, x.m_pFactory, x.m_pContext, x.m_bModify );
			if ( !rGrant.m_pData ) {
				break;
			}
		}
		SIRScopedLock<SIRReadMostlyMutex> lock( m_mutex );
		for ( uint32_t i = 0; i < nBuilt; ++i ) {
			const Result eBuilt = finishReservationLocked( requests[i].m_handle, grants[i].m_reservation, g, grants[i].m_pData );
			if ( eBuilt != Result::Ok ) {
				grants[i] = {};
				if ( e == Result::Ok ) {
					e = eBuilt;
				}
			}
		}
		if ( e != Result::Ok ) {
			for ( uint32_t i = 0; i < nReserved; ++i ) {
				if ( grants[i].m_reservation ) {
					cancelLocked( requests[i].m_handle, grants[i].m_reservation, g, i >= nBuilt );
				}
				grants[i] = {};
			}
		}
	}
	return e;
}

void SIRResourceGraph::cancelLocked( SIRResourceHandle h, SIRResourceReservation token, Group g, bool bPreparing ) noexcept
{
	if ( !validReservation( h, token, g, bPreparing ? VersionState::Preparing : VersionState::Writing ) ) {
		return;
	}
	Record& r = *find( h );
	Auxiliary& a = *aux( r );
	a.writerSlot = INVALID;
	a.writer = SIRResourceGroupInvalid;
	if ( bPreparing || a.fixedBase ) {
		freeVersion( r, token.m_iVersion );
	} else {
		m_versions[token.m_iVersion].state = VersionState::Retired;
		enqueueVersion( token.m_iVersion );
		signalReadiness( r );
	}
	resumeRetirement( r );
	trimAux( r );
	scheduleRetirement( h.nSlot );
}

void SIRResourceGraph::cancel( SIRResourceHandle h, SIRResourceReservation token, Group g ) noexcept
{
	{
		SIRScopedLock<SIRReadMostlyMutex> lock( m_mutex );
		cancelLocked( h, token, g, false );
	}
}

SIRResourceGraph::Result SIRResourceGraph::validatePublication( const Publication& p ) noexcept
{
	if ( !validReservation( p.handle, p.reservation, p.group, VersionState::Writing ) ) {
		return Result::Invalid;
	}
	const Record& r = m_records[p.handle.nSlot];
	if ( m_versions[r.current].version >= UINT64_MAX - 1 ) {
		return Result::Capacity;
	}
	if ( ( p.lease && *p.lease ) || ( p.readerCount && !p.readers ) || p.readerCount >= UINT32_MAX - 1 ) {
		return Result::Invalid;
	}
	if ( p.lease ) {
		if ( !m_batchLeases.push_back( p.lease ) ) {
			return Result::Capacity;
		}
	}
	for ( uint32_t i = 0; i < p.readerCount; ++i ) {
		const PublicationReader& reader = p.readers[i];
		if ( !reader.lease || *reader.lease || reader.grant.handle != p.handle ) {
			return Result::Denied;
		}
		if ( reader.grant.access != Access::Read || !permitted( r, reader.grant.group, uint8_t( reader.grant.access ) ) ) {
			return Result::Denied;
		}
		if ( !m_batchLeases.push_back( reader.lease ) ) {
			return Result::Capacity;
		}
	}
	return Result::Ok;
}

void SIRResourceGraph::commitPublication( const Publication& p ) noexcept
{
	Record& r = m_records[p.handle.nSlot];
	Auxiliary& a = *aux( r );
	const uint32_t iOld = r.current;
	const uint32_t iNew = p.reservation.m_iVersion;
	VersionEntry& old = m_versions[iOld];
	VersionEntry& next = m_versions[iNew];
	// The one writer is inserted directly after current; swap it to the head.
	old.next = next.next;
	if ( old.next != INVALID ) {
		m_versions[old.next].prev = iOld;
	}
	old.prev = iNew;
	next.prev = INVALID;
	next.next = iOld;
	old.state = VersionState::Retired;
	next.version = old.version + 1;
	next.state = VersionState::Published;
	r.current = iNew;
	a.writerSlot = INVALID;
	a.writer = SIRResourceGroupInvalid;
	if ( p.m_expectedInvalidation == UINT64_MAX || p.m_expectedInvalidation == ( a.dirty ? a.invalidation : 0 ) ) {
		a.dirty = false;
	}
	next.leases.store( p.readerCount + ( p.lease ? 1u : 0u ), std::memory_order_relaxed );
	if ( p.lease ) {
		attachLease( p.handle, iNew, *p.lease );
	}
	for ( uint32_t i = 0; i < p.readerCount; ++i ) {
		attachLease( p.handle, iNew, *p.readers[i].lease );
	}
	// Fixed backing can be returned immediately without a destructor or a
	// queue step, keeping fixed-ring writer readiness independent of collection.
	if ( a.fixedBase && !old.leases.load( std::memory_order_relaxed ) ) {
		freeVersion( r, iOld );
	} else {
		enqueueVersion( iOld );
	}
	signalReadiness( r );
	scheduleRetirement( p.handle.nSlot );
}

SIRResourceGraph::Result SIRResourceGraph::publish( SIRResourceHandle h, SIRResourceReservation token, Group g ) noexcept
{
	const Publication p{ h, token, g };
	return publishBatch( SIRSpan<const Publication>( &p, 1 ) );
}

SIRResourceGraph::Result SIRResourceGraph::publishBatch( SIRSpan<const Publication> publications ) noexcept
{
	if ( publications.empty() ) {
		return Result::Ok;
	}
	if ( !publications.data() ) {
		return Result::Invalid;
	}
	{
		SIRScopedLock<SIRReadMostlyMutex> lock( m_mutex );
		if ( m_revision == UINT64_MAX - 1 || m_visit == UINT64_MAX ) {
			return Result::Capacity;
		}
		uint64_t nTransfers = 0;
		for ( const Publication& p : publications ) {
			nTransfers += uint64_t( p.readerCount ) + ( p.lease ? 1 : 0 );
			if ( nTransfers >= UINT32_MAX ) {
				return Result::Capacity;
			}
		}
		if ( !growScratch( m_batchSlots, publications.size() ) || !growScratch( m_batchLeases, nTransfers ) ) {
			return Result::Capacity;
		}
		m_batchSlots.clear();
		m_batchLeases.clear();
		for ( const Publication& p : publications ) {
			const Result e = validatePublication( p );
			if ( e != Result::Ok ) {
				return e;
			}
			if ( !m_batchSlots.push_back( p.handle.nSlot ) ) {
				return Result::Capacity;
			}
		}
		if ( m_batchSlots.size() > 1 ) {
			std::sort( m_batchSlots.begin(), m_batchSlots.end() );
		}
		if ( m_batchLeases.size() > 1 ) {
			std::sort( m_batchLeases.begin(), m_batchLeases.end(), std::less<SIRResourceLease *>{} );
		}
		for ( uint32_t i = 1; i < m_batchSlots.size(); ++i ) {
			if ( m_batchSlots[i] == m_batchSlots[i - 1] ) {
				return Result::Invalid;
			}
		}
		for ( uint32_t i = 1; i < m_batchLeases.size(); ++i ) {
			if ( m_batchLeases[i] == m_batchLeases[i - 1] ) {
				return Result::Invalid;
			}
		}
		for ( const Publication& p : publications ) {
			commitPublication( p );
		}
		invalidate( publications );
		for ( const Publication& p : publications ) {
			Record& r = m_records[p.handle.nSlot];
			Auxiliary *a = aux( r );
			if ( a && p.m_expectedInvalidation == UINT64_MAX ) {
				a->dirty = false;
			}
			trimAux( r );
		}
	}
	return Result::Ok;
}

bool SIRResourceGraph::getStats( SIRResourceHandle h, Stats& rOut ) const noexcept
{
	SIRReadMostlyScopedLock lock( m_mutex );
	const Record *r = find( h );
	if ( !r ) {
		return false;
	}
	rOut = {};
	const Auxiliary *a = aux( *r );
	rOut.m_fixedCapacity = a ? a->fixedCount : 0;
	rOut.m_busyReservations = a ? a->busy : 0;
	if ( r->current != INVALID ) {
		const uint64_t nVersion = m_versions[r->current].version;
		rOut.m_publications = nVersion ? nVersion - 1 : 0;
	}
	for ( uint32_t i = r->current; i != INVALID; i = m_versions[i].next ) {
		const VersionEntry& v = m_versions[i];
		if ( v.state == VersionState::Published ) {
			++rOut.m_published;
		} else if ( v.state == VersionState::Retired ) {
			++rOut.m_retired;
		} else {
			++rOut.m_reserved;
		}
		rOut.m_readerPins += v.leases.load( std::memory_order_relaxed );
	}
	return true;
}
