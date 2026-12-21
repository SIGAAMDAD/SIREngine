/*
===========================================================================
SIREngine MPLv2 Source Code
Copyright (C) 2023-2027 Noah Van Til

This Source Code Form is subject to the terms of the Mozilla Public
License, v. 2.0. If a copy of the MPL was not distributed with this
file, You can obtain one at https://www.mozilla.org/MPL/2.0/.
===========================================================================
*/

#include "SIREditorDiagnosticsPort.h"

#include <string.h>

namespace
{
constexpr uint32_t kDiagnosticKinds = ( 1u << SIR_EDITOR_DIAGNOSTIC_KIND_COUNT ) - 1u;

bool allowsRow( SIREditorDiagnosticKind eKind, SIREditorDiagnosticRowKind eRow ) noexcept
{
	switch ( eKind ) {
	case SIREditorDiagnosticKind::ResourceGraph:
		return eRow == SIREditorDiagnosticRowKind::Resource || eRow == SIREditorDiagnosticRowKind::Task || eRow == SIREditorDiagnosticRowKind::Dependency;
	case SIREditorDiagnosticKind::Leases:
		return eRow == SIREditorDiagnosticRowKind::Lease;
	case SIREditorDiagnosticKind::Scheduler:
		return eRow == SIREditorDiagnosticRowKind::Worker || eRow == SIREditorDiagnosticRowKind::Task;
	case SIREditorDiagnosticKind::MemorySegments:
		return eRow == SIREditorDiagnosticRowKind::MemorySegment;
	case SIREditorDiagnosticKind::Allocators:
		return eRow == SIREditorDiagnosticRowKind::Allocator;
	case SIREditorDiagnosticKind::GpuMemory:
		return eRow == SIREditorDiagnosticRowKind::GpuHeap;
	case SIREditorDiagnosticKind::Shaders:
		return eRow == SIREditorDiagnosticRowKind::ShaderVariant;
	case SIREditorDiagnosticKind::RenderPasses:
		return eRow == SIREditorDiagnosticRowKind::RenderPass || eRow == SIREditorDiagnosticRowKind::Dependency;
	case SIREditorDiagnosticKind::RenderTargets:
		return eRow == SIREditorDiagnosticRowKind::RenderTarget;
	case SIREditorDiagnosticKind::VirtualPages:
		return eRow == SIREditorDiagnosticRowKind::VirtualPage;
	case SIREditorDiagnosticKind::CVars:
		return eRow == SIREditorDiagnosticRowKind::CVar;
	case SIREditorDiagnosticKind::History:
		return eRow == SIREditorDiagnosticRowKind::HistoryEntry;
	default:
		return false;
	}
}

SIREditorDiagnosticUnit metricUnit( SIREditorDiagnosticMetricKind eKind ) noexcept
{
	switch ( eKind ) {
	case SIREditorDiagnosticMetricKind::Reserved:
	case SIREditorDiagnosticMetricKind::Committed:
	case SIREditorDiagnosticMetricKind::Budget:
	case SIREditorDiagnosticMetricKind::ResidentBytes:
		return SIREditorDiagnosticUnit::Bytes;
	case SIREditorDiagnosticMetricKind::AllocationCount:
	case SIREditorDiagnosticMetricKind::Readers:
	case SIREditorDiagnosticMetricKind::CompletedWork:
	case SIREditorDiagnosticMetricKind::TotalWork:
		return SIREditorDiagnosticUnit::Count;
	case SIREditorDiagnosticMetricKind::Duration:
		return SIREditorDiagnosticUnit::Nanoseconds;
	case SIREditorDiagnosticMetricKind::Fragmentation:
		return SIREditorDiagnosticUnit::BasisPoints;
	default:
		return SIREditorDiagnosticUnit::None;
	}
}

bool validRow( SIREditorDiagnosticKind eKind, const SIREditorDiagnosticRow& row ) noexcept
{
	if ( row.nId == 0 || !allowsRow( eKind, row.eKind ) || memchr( row.szLabel, '\0', sizeof( row.szLabel ) ) == nullptr ||
		 memchr( row.szCategory, '\0', sizeof( row.szCategory ) ) == nullptr || memchr( row.szText, '\0', sizeof( row.szText ) ) == nullptr ||
		 row.eLeaseAccess > SIREditorDiagnosticLeaseAccess::Write || row.eResidency > SIREditorDiagnosticResidency::Resident ||
		 row.eSeverity >= SIREditorDiagnosticSeverity::Count || row.eTaskState > SIRTaskState::TaskSuspended || isProjectPrivatePath( row.Resource ) ) {
		return false;
	}
	if ( ( row.Texture.nSlot == UINT32_MAX ) != ( row.Texture.nGeneration == 0 ) ||
		 ( row.eKind == SIREditorDiagnosticRowKind::Dependency && ( row.nSourceId == 0 || row.nTargetId == 0 ) ) ) {
		return false;
	}
	uint32_t nMetricsSeen = 0;
	for ( const SIREditorDiagnosticMetric& metric : row.Metrics ) {
		if ( metric.eKind > SIREditorDiagnosticMetricKind::TotalWork || metric.eUnit != metricUnit( metric.eKind ) ||
			 metric.eState > SIREditorDiagnosticValueState::Estimated ||
			 ( metric.eKind == SIREditorDiagnosticMetricKind::None && metric.eState != SIREditorDiagnosticValueState::Unavailable ) ||
			 ( metric.eState == SIREditorDiagnosticValueState::Unavailable && metric.nValue != 0 ) ||
			 ( metric.eUnit == SIREditorDiagnosticUnit::BasisPoints && metric.nValue > 10000 ) ) {
			return false;
		}
		if ( metric.eKind != SIREditorDiagnosticMetricKind::None ) {
			const uint32_t nBit = 1u << static_cast<uint32_t>( metric.eKind );
			if ( ( nMetricsSeen & nBit ) != 0 ) {
				return false;
			}
			nMetricsSeen |= nBit;
		}
	}
	return true;
}
}

bool SIREditorDiagnosticHistoryFilter::matches( const SIREditorDiagnosticRow& row ) const noexcept
{
	if ( row.eKind != SIREditorDiagnosticRowKind::HistoryEntry || row.eSeverity >= SIREditorDiagnosticSeverity::Count ||
		 ( nSeverityMask & ( 1u << static_cast<uint32_t>( row.eSeverity ) ) ) == 0 || ( Resource.isValid() && Resource != row.Resource ) ) {
		return false;
	}
	if ( Category.isEmpty() ) {
		return true;
	}
	const char *pEnd = static_cast<const char *>( memchr( row.szCategory, '\0', sizeof( row.szCategory ) ) );
	return pEnd != nullptr && Category.equals( SIRStringView( row.szCategory, static_cast<uint32_t>( pEnd - row.szCategory ) ) );
}

bool SIREditorDiagnosticLease::getRow( uint32_t iRow, SIREditorDiagnosticRow& row ) const noexcept
{
	if ( iRow >= m_nCount ) {
		return false;
	}
	row = m_Rows[iRow];
	return true;
}

SIREditorDiagnosticResult SIREditorDiagnosticsPort::initialize( const SIREditorDiagnosticsProvider& provider ) noexcept
{
	if ( m_Provider.pfnSample != nullptr ) {
		return SIREditorDiagnosticResult::InvalidState;
	}
	const SIREditorDiagnosticCapabilities caps = provider.Capabilities;
	if ( provider.nProjectEpoch == 0 || provider.pfnSample == nullptr ||
		 ( caps.eSource != SIREditorDiagnosticSource::Live && caps.eSource != SIREditorDiagnosticSource::Fixture ) || caps.nSnapshotKinds == 0 ||
		 ( caps.nSnapshotKinds & ~kDiagnosticKinds ) != 0 || caps.bSetCVar != ( provider.pfnRequest != nullptr ) ||
		 ( caps.bSetCVar && ( caps.nSnapshotKinds & sirEditorDiagnosticKindBit( SIREditorDiagnosticKind::CVars ) ) == 0 ) ) {
		return SIREditorDiagnosticResult::InvalidArgument;
	}
	m_Provider = provider;
	return SIREditorDiagnosticResult::Ok;
}

SIREditorDiagnosticResult SIREditorDiagnosticsPort::validateSnapshot(
	SIREditorDiagnosticKind eKind,
	uint64_t nProjectEpoch,
	const SIREditorDiagnosticSample& sample,
	const SIREditorDiagnosticRow *pRows,
	uint32_t nCount
) noexcept
{
	if ( nCount > SIR_EDITOR_DIAGNOSTIC_MAX_ROWS ) {
		return SIREditorDiagnosticResult::CapacityExceeded;
	}
	if ( sample.nProjectEpoch != nProjectEpoch ) {
		return SIREditorDiagnosticResult::Stale;
	}
	if ( sirEditorDiagnosticKindBit( eKind ) == 0 || sample.nRevision == 0 || sample.eClock > SIREditorDiagnosticClock::Utc ||
		 ( sample.eClock == SIREditorDiagnosticClock::Unavailable && ( sample.nSampleNanoseconds != 0 || sample.nWindowNanoseconds != 0 ) ) ||
		 sample.eCoverage == SIREditorDiagnosticCoverage::Unavailable || sample.eCoverage > SIREditorDiagnosticCoverage::Complete ||
		 ( nCount != 0 && pRows == nullptr ) ) {
		return SIREditorDiagnosticResult::InvalidArgument;
	}
	for ( uint32_t i = 0; i < nCount; ++i ) {
		if ( !validRow( eKind, pRows[i] ) ) {
			return SIREditorDiagnosticResult::InvalidArgument;
		}
		for ( uint32_t j = 0; j < i; ++j ) {
			if ( pRows[j].nId == pRows[i].nId ) {
				return SIREditorDiagnosticResult::InvalidArgument;
			}
		}
	}
	return SIREditorDiagnosticResult::Ok;
}

SIREditorDiagnosticResult SIREditorDiagnosticsPort::acquireSnapshot( SIREditorDiagnosticKind eKind, SIREditorDiagnosticLease& lease ) const noexcept
{
	const uint32_t nKindBit = sirEditorDiagnosticKindBit( eKind );
	if ( nKindBit == 0 ) {
		return SIREditorDiagnosticResult::InvalidArgument;
	}
	if ( ( m_Provider.Capabilities.nSnapshotKinds & nKindBit ) == 0 ) {
		return SIREditorDiagnosticResult::Unavailable;
	}
	SIREditorDiagnosticLease candidate;
	const SIREditorDiagnosticResult eSample =
		m_Provider.pfnSample( m_Provider.pContext, eKind, candidate.m_Sample, candidate.m_Rows, SIR_EDITOR_DIAGNOSTIC_MAX_ROWS, candidate.m_nCount );
	if ( eSample != SIREditorDiagnosticResult::Ok ) {
		return eSample;
	}
	const SIREditorDiagnosticResult eValidity = validateSnapshot( eKind, m_Provider.nProjectEpoch, candidate.m_Sample, candidate.m_Rows, candidate.m_nCount );
	if ( eValidity != SIREditorDiagnosticResult::Ok ) {
		return eValidity;
	}
	uint64_t& nObserved = m_ObservedRevisions[static_cast<uint32_t>( eKind )];
	if ( candidate.m_Sample.nRevision < nObserved ) {
		return SIREditorDiagnosticResult::Stale;
	}
	for ( uint32_t i = 0; i < candidate.m_nCount; ++i ) {
		lease.m_Rows[i] = candidate.m_Rows[i];
	}
	lease.m_Sample = candidate.m_Sample;
	lease.m_nCount = candidate.m_nCount;
	lease.m_eKind = eKind;
	lease.m_eSource = m_Provider.Capabilities.eSource;
	nObserved = candidate.m_Sample.nRevision;
	return SIREditorDiagnosticResult::Ok;
}

SIREditorDiagnosticResult SIREditorDiagnosticsPort::request( const SIREditorDiagnosticAction& action, SIRTaskHandle& task ) noexcept
{
	if ( !m_Provider.Capabilities.bSetCVar ) {
		return SIREditorDiagnosticResult::Unavailable;
	}
	if ( action.nSequence == 0 || action.nExpectedRevision == 0 || action.nTargetId == 0 ||
		 memchr( action.szValue, '\0', sizeof( action.szValue ) ) == nullptr ) {
		return SIREditorDiagnosticResult::InvalidArgument;
	}
	if ( action.nProjectEpoch != m_Provider.nProjectEpoch || action.nSequence <= m_nLastSequence ) {
		return SIREditorDiagnosticResult::Stale;
	}
	SIREditorDiagnosticLease lease;
	const SIREditorDiagnosticResult eSample = acquireSnapshot( SIREditorDiagnosticKind::CVars, lease );
	if ( eSample != SIREditorDiagnosticResult::Ok ) {
		return eSample;
	}
	if ( lease.m_Sample.nRevision != action.nExpectedRevision ) {
		return SIREditorDiagnosticResult::Stale;
	}
	for ( uint32_t i = 0; i < lease.m_nCount; ++i ) {
		const SIREditorDiagnosticRow& row = lease.m_Rows[i];
		if ( row.nId != action.nTargetId ) {
			continue;
		}
		if ( row.bReadOnly ) {
			return SIREditorDiagnosticResult::Forbidden;
		}
		// A dispatched sequence is consumed even if the provider cannot supply
		// a receipt. The caller may reconcile against a newer published sample.
		m_nLastSequence = action.nSequence;
		SIRTaskHandle candidate{ UINT32_MAX, 0 };
		const SIREditorDiagnosticResult eResult = m_Provider.pfnRequest( m_Provider.pContext, action, candidate );
		if ( eResult != SIREditorDiagnosticResult::Ok ) {
			return eResult;
		}
		if ( candidate.nSlot == UINT32_MAX || candidate.nGeneration == 0 ) {
			return SIREditorDiagnosticResult::ProviderError;
		}
		task = candidate;
		return eResult;
	}
	return SIREditorDiagnosticResult::NotFound;
}
