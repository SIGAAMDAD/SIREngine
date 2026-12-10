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

#include <Resources/SIRFrameExecutionPlan.h>
#include <Core/Diagnostics/Assertions/SIRAssertCore.h>

SIRFrameExecutionPlan::SIRFrameExecutionPlan( SIRResourceGraph& rResources, const SIRContainerAllocator *pAllocator ) noexcept
	: m_resources( rResources ), m_pAllocator( pAllocator ), m_passes( pAllocator ), m_contexts( pAllocator ), m_accesses( pAllocator ), m_auxiliary( pAllocator ),
	  m_readerHeads( pAllocator ), m_readerNext( pAllocator ), m_readerOwner( pAllocator ), m_readerRanges( pAllocator ), m_compileAccesses( pAllocator ),
	  m_conflicts( pAllocator ), m_lifetimes( pAllocator ), m_offsets( pAllocator ), m_scratchPasses( pAllocator ), m_levels( pAllocator )
{
}

SIRFrameExecutionPlan::~SIRFrameExecutionPlan( void ) noexcept
{
	if ( isBorrowed() ) {
		std::abort();
	}
	reset();
}

bool SIRFrameExecutionPlan::initialize( const SIRFrameExecutionConfig& rConfig ) noexcept
{
	m_capacity = { rConfig.passes, rConfig.accesses, rConfig.edges, true };
	m_bSchedulerAvailable = rConfig.scheduler != nullptr;
	m_nScratchCapacity = rConfig.scratchBytes;
	const uint32_t nPasses = rConfig.passes;
	const uint32_t nAccesses = rConfig.accesses;
	if ( !m_passes.reserve( nPasses ) || !m_accesses.reserve( nAccesses ) || !m_compileAccesses.reserve( nAccesses ) ) {
		return false;
	}
	if ( !m_auxiliary.reserve( nAccesses ) || !m_contexts.reserve( nPasses ) ) {
		return false;
	}
	if ( !m_readerHeads.resize( nAccesses ) || !m_readerNext.resize( nAccesses ) || !m_readerOwner.resize( nAccesses ) ) {
		return false;
	}
	if ( !m_readerRanges.resize( nAccesses ) || !m_conflicts.reserve( nAccesses ) ) {
		return false;
	}
	if ( !m_lifetimes.reserve( nPasses ) || !m_offsets.reserve( nPasses ) || !m_scratchPasses.reserve( nPasses ) ) {
		return false;
	}
	if ( !m_levels.resize( nPasses ) ) {
		return false;
	}
	return m_graph.init( *m_pAllocator, m_capacity );
}

void SIRFrameExecutionPlan::reset( void ) noexcept
{
	if ( isBorrowed() ) {
		std::abort();
	}
	for ( const CompiledAccess& rAccess : m_accesses ) {
		if ( !rAccess.isExclusive() ) {
			m_resources.release( rAccess.m_handle );
		}
	}
	m_auxiliary.clear();
	m_accesses.clear();
	m_passes.clear();
	m_contexts.clear();
	m_conflicts.clear();
	m_graph.reset();
	m_bCompiled = false;
	m_bHasSimulation = false;
	m_bHasRegeneration = false;
	m_nScratchUsage = 0;
}

bool SIRFrameExecutionPlan::retainAccesses( SIRSpan<const Access> rAccesses ) noexcept
{
	uint32_t nRetained = 0;
	for ( const Access& rAccess : rAccesses ) {
		if ( !rAccess.m_access.isExclusive() && !m_resources.retain( rAccess.m_access.m_handle ) ) {
			releaseAccesses( SIRSpan<const Access>( rAccesses.data(), nRetained ) );
			return false;
		}
		++nRetained;
	}
	return true;
}

void SIRFrameExecutionPlan::releaseAccesses( SIRSpan<const Access> rAccesses ) noexcept
{
	for ( const Access& rAccess : rAccesses ) {
		if ( !rAccess.m_access.isExclusive() ) {
			m_resources.release( rAccess.m_access.m_handle );
		}
	}
}

SIRFrameExecutionPlan::Result SIRFrameExecutionPlan::validateExclusiveAccess( const Access& x, SIRSpan<const Access> a, const SIRFrameExecutionPass& p ) noexcept
{
	if ( !( x.m_payload.m_exclusive.m_key.nHigh & ( UINT64_C( 1 ) << 63 ) ) || !x.m_access.m_pTypeTag || x.m_access.m_handle ) {
		return Result::Invalid;
	}
	if ( !x.m_payload.m_exclusive.m_pData ) {
		return Result::Invalid;
	}
	if ( !x.m_payload.m_exclusive.m_range.m_size || x.m_payload.m_exclusive.m_range.m_offset > x.m_payload.m_exclusive.m_nExtent ||
		 x.m_payload.m_exclusive.m_range.m_size > x.m_payload.m_exclusive.m_nExtent - x.m_payload.m_exclusive.m_range.m_offset ) {
		return Result::Invalid;
	}
	if ( x.m_payload.m_exclusive.m_nExtent > SIZE_MAX ) {
		return Result::Invalid;
	}
	// Identical keys must describe identical backing regions across the plan.
	for ( const CompiledAccess& rPrior : m_accesses ) {
		if ( !rPrior.isExclusive() || m_auxiliary[rPrior.m_nSelector].m_exclusive.m_key.nHigh != x.m_payload.m_exclusive.m_key.nHigh ||
			 m_auxiliary[rPrior.m_nSelector].m_exclusive.m_key.nLow != x.m_payload.m_exclusive.m_key.nLow ) {
			continue;
		}
		if ( m_auxiliary[rPrior.m_nSelector].m_exclusive.m_pData != x.m_payload.m_exclusive.m_pData ||
			 m_auxiliary[rPrior.m_nSelector].m_exclusive.m_nExtent != x.m_payload.m_exclusive.m_nExtent ) {
			return Result::Invalid;
		}
	}
	if ( p.m_eExecutor != SIRTaskExecutor::TaskExecCpu ) {
		return Result::Invalid;
	}
	for ( uint32_t j = 0; j < a.size(); ++j ) {
		if ( a[j].m_access.isExclusive() && a[j].m_payload.m_exclusive.m_key.nHigh == x.m_payload.m_exclusive.m_key.nHigh &&
			 a[j].m_payload.m_exclusive.m_key.nLow == x.m_payload.m_exclusive.m_key.nLow ) {
			return Result::Invalid;
		}
	}
	const SIRTaskGraphAccessMode eMode = x.m_access.mode() == Mode::Read ? SIRTaskGraphAccessMode::TaskGraphRead : SIRTaskGraphAccessMode::TaskGraphWrite;
	if ( !m_compileAccesses.emplace_back(
			 SIRTaskGraphAccess{ x.m_payload.m_exclusive.m_key, x.m_payload.m_exclusive.m_range.m_offset, x.m_payload.m_exclusive.m_range.m_size, eMode } ) ) {
		return Result::Capacity;
	}
	return Result::Ok;
}

bool SIRFrameExecutionPlan::AccessIndexLess::operator()( uint32_t iLeft, uint32_t iRight ) const noexcept
{
	const SIRResourceHandle a = m_pAccesses[iLeft].m_access.m_handle;
	const SIRResourceHandle b = m_pAccesses[iRight].m_access.m_handle;
	if ( a.nSlot != b.nSlot ) {
		return a.nSlot < b.nSlot;
	}
	if ( a.nGeneration != b.nGeneration ) {
		return a.nGeneration < b.nGeneration;
	}
	return a.nType < b.nType;
}

// Reuse producer-reader scratch before compilation. Sort indices, never
// reorder the declarations (callback access indices are part of the API).
bool SIRFrameExecutionPlan::validateVersionedDuplicates( SIRSpan<const Access> rAccesses ) noexcept
{
	uint32_t nCount = 0;
	for ( uint32_t i = 0; i < rAccesses.size(); ++i ) {
		if ( !rAccesses[i].m_access.isExclusive() ) {
			m_readerHeads[nCount++] = i;
		}
	}
	if ( nCount < 2 ) {
		return true;
	}
	SIRAlgorithms::sort( m_readerHeads.data(), nCount, AccessIndexLess{ rAccesses.data() } );
	for ( uint32_t i = 1; i < nCount; ++i ) {
		const CompiledAccess& a = rAccesses[m_readerHeads[i - 1]].m_access;
		const CompiledAccess& b = rAccesses[m_readerHeads[i]].m_access;
		if ( a.m_handle != b.m_handle ) {
			continue;
		}
		const bool bPreviousPair = ( a.isPrevious() && b.mode() == Mode::Write ) || ( b.isPrevious() && a.mode() == Mode::Write );
		if ( !bPreviousPair ) {
			return false;
		}
		if ( i + 1 < nCount && rAccesses[m_readerHeads[i + 1]].m_access.m_handle == b.m_handle ) {
			return false;
		}
	}
	return true;
}

SIRFrameExecutionPlan::Result SIRFrameExecutionPlan::validateVersionedAccess( const Access& x, const SIRFrameExecutionPass& p ) noexcept
{
	if ( !x.m_access.m_handle || !x.m_access.m_pTypeTag ) {
		return Result::Invalid;
	}
	if ( x.m_access.m_eKind > SIRFrameAccessType::Modify || ( x.m_access.m_eKind == SIRFrameAccessType::ReadProduced && x.m_access.m_nSelector >= UINT32_MAX ) ) {
		return Result::Invalid;
	}

	if ( x.m_access.producer() != UINT32_MAX ) {
		if ( x.m_access.producer() >= m_passes.size() ) {
			return Result::Invalid;
		}
		const Pass& producer = m_passes[x.m_access.producer()];
		bool found = false;
		for ( uint32_t j = producer.m_iFirstAccess; j < producer.m_iFirstAccess + producer.m_nAccesses; ++j ) {
			const CompiledAccess& prior = m_accesses[j];
			if ( prior.mode() == Mode::Write && prior.m_handle == x.m_access.m_handle && prior.m_pTypeTag == x.m_access.m_pTypeTag ) {
				found = true;
				break;
			}
		}
		if ( !found ) {
			return Result::Invalid;
		}
	}
	if ( x.m_access.mode() == Mode::Write && bool( x.m_payload.m_factory.m_pFactory ) == m_resources.fixedBacking( x.m_access.m_handle ) ) {
		return Result::Invalid;
	}
	if ( !m_resources.validateAccess( x.m_access.m_handle, p.m_nGroup, x.m_access.mode() == Mode::Read ? SIRResourceAccess::Read : SIRResourceAccess::Write, x.m_access.m_pTypeTag ) ) {
		return Result::Invalid;
	}
	// Versioned readers consume a separately pinned representation, not a mutable interval.
	if ( !x.m_access.isSnapshot() && x.m_access.producer() == UINT32_MAX &&
		 !m_compileAccesses.emplace_back(
			 SIRTaskGraphAccess{ { ( uint64_t( x.m_access.m_handle.nGeneration ) << 32 ) | x.m_access.m_handle.nSlot, x.m_access.m_handle.nType },
								 0,
								 1,
								 x.m_access.mode() == Mode::Read ? SIRTaskGraphAccessMode::TaskGraphRead : SIRTaskGraphAccessMode::TaskGraphWrite } ) ) {
		return Result::Capacity;
	}
	return Result::Ok;
}

SIRFrameExecutionPlan::Result SIRFrameExecutionPlan::addPass( const SIRFrameExecutionPass& rPass, SIRSpan<const Access> rAccesses, uint32_t& rId ) noexcept
{
	if ( m_bCompiled || isBorrowed() || !rPass.m_pFunction ) {
		return Result::Invalid;
	}
	if ( !m_bSchedulerAvailable && rPass.m_eExecutor != SIRTaskExecutor::TaskExecCpu ) {
		return Result::Invalid;
	}
	if ( rAccesses.size() && !rAccesses.data() ) {
		return Result::Invalid;
	}
	if ( m_passes.size() >= m_capacity.nPassCapacity || rAccesses.size() > m_capacity.nAccessCapacity - m_accesses.size() ) {
		return Result::Capacity;
	}
	const uint64_t nAlignment = rPass.m_nScratchAlignment;
	if ( rPass.m_nScratchBytes && ( !nAlignment || nAlignment > 64 ) ) {
		return Result::Invalid;
	}
	if ( rPass.m_nScratchBytes && ( nAlignment & ( nAlignment - 1 ) ) ) {
		return Result::Invalid;
	}

	if ( !validateVersionedDuplicates( rAccesses ) ) {
		return Result::Invalid;
	}
	m_compileAccesses.clear();
	for ( uint32_t i = 0; i < rAccesses.size(); ++i ) {
		const Access& rAccess = rAccesses[i];
		const SIRSpan<const Access> earlier( rAccesses.data(), i );
		const Result eResult = rAccess.m_access.isExclusive() ? validateExclusiveAccess( rAccess, earlier, rPass ) : validateVersionedAccess( rAccess, rPass );
		if ( eResult != Result::Ok ) {
			return eResult;
		}
	}
	if ( !retainAccesses( rAccesses ) ) {
		return Result::Invalid;
	}

	if ( !m_graph.addPass( { nullptr, nullptr, rPass.m_ePriority, rPass.m_eExecutor }, m_compileAccesses.data(), static_cast<uint32_t>( m_compileAccesses.size() ), &rId ) ) {
		releaseAccesses( rAccesses );
		return Result::Capacity;
	}
	Pass pass;
	pass.m_pFunction = rPass.m_pFunction;
	pass.m_nGroup = rPass.m_nGroup;
	pass.m_nScratchBytes = rPass.m_nScratchBytes;
	pass.m_nScratchAlignment = rPass.m_nScratchBytes ? static_cast<uint8_t>( nAlignment ) : 16;
	pass.m_ePriority = rPass.m_ePriority;
	pass.m_eExecutor = rPass.m_eExecutor;
	pass.m_bCullable = rPass.m_bCullable;
	pass.m_iFirstAccess = static_cast<uint32_t>( m_accesses.size() );
	pass.m_nAccesses = static_cast<uint32_t>( rAccesses.size() );
	for ( const Access& rAccess : rAccesses ) {
		CompiledAccess access = rAccess.m_access;
		access.m_bRegenerateOutput = false;
		if ( access.isExclusive() ) {
			access.m_nSelector = m_auxiliary.size();
			m_auxiliary.emplace_back( rAccess.m_payload );
		} else if ( access.mode() == Mode::Write && rAccess.m_payload.m_factory.m_pFactory ) {
			access.m_nSelector = m_auxiliary.size();
			m_auxiliary.emplace_back( rAccess.m_payload );
		} else if ( access.mode() == Mode::Write ) {
			access.m_nSelector = UINT64_MAX;
		}
		m_accesses.emplace_back( access );
	}
	m_passes.emplace_back( pass );
	m_contexts.emplace_back( rPass.m_pContext );
	return Result::Ok;
}

SIRFrameExecutionPlan::Result SIRFrameExecutionPlan::addSimulationPass( const SIRSimulationPassDesc& rPass, uint32_t& rId ) noexcept
{
	if ( !m_bSchedulerAvailable || !rPass.pass.pFunction ) {
		return Result::Invalid;
	}
	if ( m_bCompiled || isBorrowed() ) {
		return Result::Invalid;
	}
	if ( m_passes.size() >= m_capacity.nPassCapacity ) {
		return Result::Capacity;
	}
	if ( !SIRSimulationSchedule::appendPass( m_graph, rPass, rId ) ) {
		return Result::Invalid;
	}
	Pass pass;
	pass.m_pSimulation = rPass.pass.pFunction;
	pass.m_ePriority = rPass.pass.ePriority;
	pass.m_eExecutor = rPass.pass.eExecutor;
	m_passes.emplace_back( pass );
	m_contexts.emplace_back( rPass.pass.pContext );
	m_bHasSimulation = true;
	return Result::Ok;
}

SIRFrameExecutionPlan::Result SIRFrameExecutionPlan::addDependency( uint32_t before, uint32_t after ) noexcept
{
	if ( m_bCompiled || isBorrowed() ) {
		return Result::Invalid;
	}
	if ( before >= m_passes.size() || after >= m_passes.size() || before == after ) {
		return Result::Invalid;
	}
	return m_graph.addDependency( before, after ) ? Result::Ok : Result::Capacity;
}

SIRFrameExecutionPlan::Result SIRFrameExecutionPlan::setProducer( SIRResourceHandle handle, uint32_t nPass ) noexcept
{
	if ( m_bCompiled || isBorrowed() || nPass >= m_passes.size() ) {
		return Result::Invalid;
	}
	for ( const CompiledAccess& rAccess : m_accesses ) {
		if ( rAccess.m_handle == handle && rAccess.m_bRegenerateOutput ) {
			return Result::Invalid;
		}
	}
	Pass& rPass = m_passes[nPass];
	for ( uint32_t i = rPass.m_iFirstAccess; i < rPass.m_iFirstAccess + rPass.m_nAccesses; ++i ) {
		CompiledAccess& rAccess = m_accesses[i];
		if ( rAccess.m_handle == handle && rAccess.mode() == Mode::Write ) {
			rAccess.m_bRegenerateOutput = true;
			rPass.m_bRegenerate = true;
			m_bHasRegeneration = true;
			return Result::Ok;
		}
	}
	return Result::Invalid;
}

// First derive a conservative logical lifetime from the longest dependency level.
// The memory planner may then assign the same physical byte range to different
// passes. A topological level is not a synchronization primitive, so every
// physical overlap receives an explicit ordering edge before final compilation.
// Scratch addresses belong to this context and are valid only for the pass's
// CPU execution; external resource retention does not extend scratch lifetime.
bool SIRFrameExecutionPlan::planScratch( void ) noexcept
{
	m_lifetimes.clear();
	m_scratchPasses.clear();
	m_offsets.clear();
	for ( uint32_t i = 0; i < m_passes.size(); ++i ) {
		m_levels[i] = 0;
	}
	for ( uint32_t n = 0; n < m_passes.size(); ++n ) {
		uint32_t id = 0;
		if ( !m_graph.getTopologicalPass( n, &id ) ) {
			return false;
		}
		Pass& p = m_passes[id];
		if ( p.m_nScratchBytes ) {
			m_lifetimes.emplace_back( SIRLifetimeLayoutEntry{ p.m_nScratchBytes, p.m_nScratchAlignment, m_levels[id], m_levels[id] + 1 } );
			m_scratchPasses.emplace_back( id );
		}
		for ( uint32_t e = m_graph.firstOutgoing( id ); e != UINT32_MAX; e = m_graph.nextOutgoing( e ) ) {
			SIRTaskGraphEdge edge{};
			m_graph.getEdge( e, &edge );
			if ( m_levels[edge.nAfter] <= m_levels[id] ) {
				m_levels[edge.nAfter] = m_levels[id] + 1;
			}
		}
	}
	m_offsets.resize( static_cast<uint32_t>( m_lifetimes.size() ) );
	SIRLifetimeLayout layout{};
	if ( !SIRMemoryLayoutPlanner::planLifetimes( m_lifetimes.data(), static_cast<uint32_t>( m_lifetimes.size() ), m_offsets.data(), &layout ) ||
		 layout.nBytes > m_nScratchCapacity ) {
		return false;
	}
	// A topological level alone is not an execution barrier. Add explicit edges for physical aliases.
	for ( uint32_t i = 0; i < m_lifetimes.size(); ++i ) {
		m_passes[m_scratchPasses[i]].m_nScratchOffset = m_offsets[i];
		for ( uint32_t j = 0; j < i; ++j ) {
			if ( m_offsets[i] >= m_offsets[j] + m_lifetimes[j].nBytes || m_offsets[j] >= m_offsets[i] + m_lifetimes[i].nBytes ) {
				continue;
			}
			if ( !m_graph.addDependency( m_scratchPasses[j], m_scratchPasses[i] ) ) {
				return false;
			}
		}
	}
	m_nScratchUsage = layout.nBytes;
	return true;
}

// Each produced-version read identifies a particular writer pass, not whichever
// version happens to be current when the reader runs. Build a reverse list of
// consumer access indices for every producer access and add producer->consumer
// edges. Assign disjoint ranges in the publication-reader scratch array so
// parallel producers never overwrite one another's lease-transfer descriptors.
bool SIRFrameExecutionPlan::buildVersionEdges( void ) noexcept
{
	for ( uint32_t i = 0; i < m_accesses.size(); ++i ) {
		m_readerHeads[i] = UINT32_MAX;
		m_readerNext[i] = UINT32_MAX;
	}
	for ( uint32_t iPass = 0; iPass < m_passes.size(); ++iPass ) {
		const Pass& rPass = m_passes[iPass];
		for ( uint32_t i = rPass.m_iFirstAccess; i < rPass.m_iFirstAccess + rPass.m_nAccesses; ++i ) {
			m_readerOwner[i] = iPass;
		}
	}
	for ( uint32_t iPass = 0; iPass < m_passes.size(); ++iPass ) {
		const Pass& p = m_passes[iPass];
		for ( uint32_t i = p.m_iFirstAccess; i < p.m_iFirstAccess + p.m_nAccesses; ++i ) {
			const CompiledAccess& a = m_accesses[i];
			if ( a.producer() == UINT32_MAX ) {
				continue;
			}
			const Pass& producer = m_passes[a.producer()];
			for ( uint32_t j = producer.m_iFirstAccess; j < producer.m_iFirstAccess + producer.m_nAccesses; ++j ) {
				if ( m_accesses[j].m_handle != a.m_handle || m_accesses[j].mode() != Mode::Write ) {
					continue;
				}
				m_readerNext[i] = m_readerHeads[j];
				m_readerHeads[j] = i;
				if ( !m_graph.addDependency( a.producer(), iPass ) ) {
					return false;
				}
				break;
			}
		}
	}
	uint32_t nReaders = 0;
	for ( uint32_t i = 0; i < m_accesses.size(); ++i ) {
		ReaderRange& rRange = m_readerRanges[i];
		rRange.m_first = nReaders;
		for ( uint32_t iReader = m_readerHeads[i]; iReader != UINT32_MAX; iReader = m_readerNext[iReader] ) {
			++nReaders;
		}
		rRange.m_count = nReaders - rRange.m_first;
	}
	return true;
}

// Compress the accesses that require inter-frame ordering into a sorted set of
// canonical resource keys and write flags. Explicit version and snapshot rules
// are handled by this function rather than comparing every possible pass pair.
// The summary is immutable after compilation and is shared with borrowed plans.
void SIRFrameExecutionPlan::buildConflictSummary( void ) noexcept
{
	m_conflicts.clear();
	for ( const CompiledAccess& rAccess : m_accesses ) {
		SIRTaskGraphResourceKey key{};
		if ( !rAccess.isExclusive() ) {
			key.nLow = ( uint64_t( rAccess.m_handle.nGeneration ) << 32 ) | rAccess.m_handle.nSlot;
			key.nHigh = rAccess.m_handle.nType;
		} else {
			key = m_auxiliary[rAccess.m_nSelector].m_exclusive.m_key;
		}
		m_conflicts.emplace_back( Conflict{ key, rAccess.mode() == Mode::Write } );
	}
	const ConflictLess less{};
	SIRAlgorithms::sort( m_conflicts.data(), m_conflicts.size(), less );
	uint32_t nUnique = 0;
	for ( uint32_t i = 0; i < m_conflicts.size(); ++i ) {
		const Conflict& rConflict = m_conflicts[i];
		if ( nUnique && !less( m_conflicts[nUnique - 1], rConflict ) ) {
			m_conflicts[nUnique - 1].m_write |= rConflict.m_write;
		} else {
			m_conflicts[nUnique++] = rConflict;
		}
	}
	m_conflicts.resize( nUnique );
}

// Merge the two sorted conflict sets. A shared key is only a conflict when at
// least one side writes. This check supplements, rather than replaces, the
// registry's writer reservations and shared-version capacity checks.
bool SIRFrameExecutionPlan::canOverlap( const SIRFrameExecutionPlan& rOther ) const noexcept
{
	if ( !m_bCompiled || !rOther.m_bCompiled ) {
		return false;
	}
	if ( m_bHasSimulation || rOther.m_bHasSimulation ) {
		return false;
	}
	const ConflictLess less{};
	uint32_t iLeft = 0;
	uint32_t iRight = 0;
	while ( iLeft < m_conflicts.size() && iRight < rOther.m_conflicts.size() ) {
		const Conflict& rLeft = m_conflicts[iLeft];
		const Conflict& rRight = rOther.m_conflicts[iRight];
		if ( less( rLeft, rRight ) ) {
			++iLeft;
			continue;
		}
		if ( less( rRight, rLeft ) ) {
			++iRight;
			continue;
		}
		const bool bSameDomain = &m_resources == &rOther.m_resources || ( rLeft.m_key.nHigh >> 63 ) != 0;
		if ( bSameDomain && ( rLeft.m_write || rRight.m_write ) ) {
			return false;
		}
		++iLeft;
		++iRight;
	}
	return true;
}

// Compile hazard ordering first, then add physical scratch alias constraints and
// rebuild the topology. Each pass is represented once, even in shared frames.
SIRFrameExecutionPlan::Result SIRFrameExecutionPlan::compile( void ) noexcept
{
	if ( m_bCompiled || isBorrowed() ) {
		return Result::Invalid;
	}
	if ( !buildVersionEdges() ) {
		return Result::Capacity;
	}
	SIRTaskGraphStatus eStatus = m_graph.compile();
	if ( eStatus == SIRTaskGraphStatus::TaskGraphCycle ) {
		return Result::Cycle;
	}
	if ( eStatus != SIRTaskGraphStatus::TaskGraphOk || !planScratch() ) {
		return Result::Capacity;
	}
	if ( !m_lifetimes.empty() ) {
		eStatus = m_graph.compile();
	}
	if ( eStatus != SIRTaskGraphStatus::TaskGraphOk || !buildInitialCounts() ) {
		return Result::Failed;
	}
	buildConflictSummary();
	m_bCompiled = true;
	return Result::Ok;
}

// The task graph's topological traversal consumes its compile-time indegrees.
// Reconstruct immutable initial prerequisite counts from the final edge list,
// including scratch aliases and exact producer edges, for subsequent frames.
bool SIRFrameExecutionPlan::buildInitialCounts( void ) noexcept
{
	for ( uint32_t iPass = 0; iPass < m_passes.size(); ++iPass ) {
		m_passes[iPass].m_nPrerequisites = 0;
	}
	for ( uint32_t iEdge = 0; iEdge < m_graph.getEdgeCount(); ++iEdge ) {
		SIRTaskGraphEdge edge{};
		if ( !m_graph.getEdge( iEdge, &edge ) ) {
			return false;
		}
		++m_passes[edge.nAfter].m_nPrerequisites;
	}
	return true;
}

bool SIRFrameExecutionPlan::ConflictLess::operator()( const Conflict& rLeft, const Conflict& rRight ) const noexcept
{
	if ( rLeft.m_key.nHigh != rRight.m_key.nHigh ) {
		return rLeft.m_key.nHigh < rRight.m_key.nHigh;
	}
	return rLeft.m_key.nLow < rRight.m_key.nLow;
}

bool SIRFrameExecutionPlan::borrow( void ) noexcept
{
	if ( !m_bCompiled || m_nBorrowers == UINT32_MAX ) {
		return false;
	}
	++m_nBorrowers;
	return true;
}

void SIRFrameExecutionPlan::releaseBorrow( void ) noexcept
{
	SIR_CHECK( m_nBorrowers != 0 );
	--m_nBorrowers;
}
