/*
===========================================================================
SIREngine MPLv2 Source Code
Copyright (C) 2023-2027 Noah Van Til

This Source Code Form is subject to the terms of the Mozilla Public
License, v. 2.0. If a copy of the MPL was not distributed with this
file, You can obtain one at https://www.mozilla.org/MPL/2.0/.
===========================================================================
*/

#include "SIREditorDiagnosticsFixture.h"

#include <string.h>
#include <type_traits>

static_assert( std::is_trivially_copyable<SIREditorDiagnosticRow>::value, "Diagnostic rows must have owned value semantics" );

SIREditorDiagnosticResult SIREditorDiagnosticsFixture::initialize( uint64_t nProjectEpoch, SIREditorDiagnosticRow *pStorage, uint32_t nStorageRows ) noexcept
{
	if ( m_pStorage != nullptr ) {
		return SIREditorDiagnosticResult::InvalidState;
	}
	const uint32_t nRowsPerKind = nStorageRows / SIR_EDITOR_DIAGNOSTIC_KIND_COUNT;
	if ( nProjectEpoch == 0 || pStorage == nullptr || nRowsPerKind == 0 || nRowsPerKind > SIR_EDITOR_DIAGNOSTIC_MAX_ROWS ) {
		return SIREditorDiagnosticResult::InvalidArgument;
	}
	m_nProjectEpoch = nProjectEpoch;
	m_pStorage = pStorage;
	m_nRowsPerKind = nRowsPerKind;
	return SIREditorDiagnosticResult::Ok;
}

SIREditorDiagnosticResult SIREditorDiagnosticsFixture::publish(
	SIREditorDiagnosticKind eKind,
	const SIREditorDiagnosticSample& sample,
	const SIREditorDiagnosticRow *pRows,
	uint32_t nCount
) noexcept
{
	if ( m_pStorage == nullptr ) {
		return SIREditorDiagnosticResult::InvalidState;
	}
	if ( nCount > m_nRowsPerKind ) {
		return SIREditorDiagnosticResult::CapacityExceeded;
	}
	const SIREditorDiagnosticResult eValidity = SIREditorDiagnosticsPort::validateSnapshot( eKind, m_nProjectEpoch, sample, pRows, nCount );
	if ( eValidity != SIREditorDiagnosticResult::Ok ) {
		return eValidity;
	}
	const uint32_t iKind = static_cast<uint32_t>( eKind );
	const SIREditorDiagnosticSample& previous = m_Samples[iKind];
	if ( sample.nRevision <= previous.nRevision || ( sample.eClock != SIREditorDiagnosticClock::Unavailable && sample.eClock != SIREditorDiagnosticClock::Utc &&
													   sample.eClock == previous.eClock && sample.nSampleNanoseconds < previous.nSampleNanoseconds ) ) {
		return SIREditorDiagnosticResult::Stale;
	}
	if ( nCount != 0 ) {
		memmove( m_pStorage + iKind * m_nRowsPerKind, pRows, nCount * sizeof( *pRows ) );
	}
	m_Samples[iKind] = sample;
	m_Counts[iKind] = nCount;
	return SIREditorDiagnosticResult::Ok;
}

SIREditorDiagnosticsProvider SIREditorDiagnosticsFixture::provider() noexcept
{
	if ( m_pStorage == nullptr ) {
		return {};
	}
	return { m_nProjectEpoch,
		{ SIREditorDiagnosticSource::Fixture, ( 1u << SIR_EDITOR_DIAGNOSTIC_KIND_COUNT ) - 1u, false },
		this,
		&SIREditorDiagnosticsFixture::sample,
		nullptr };
}

SIREditorDiagnosticResult SIREditorDiagnosticsFixture::sample(
	void *pContext,
	SIREditorDiagnosticKind eKind,
	SIREditorDiagnosticSample& sample,
	SIREditorDiagnosticRow *pRows,
	uint32_t nCapacity,
	uint32_t& nCount
) noexcept
{
	const SIREditorDiagnosticsFixture& fixture = *static_cast<const SIREditorDiagnosticsFixture *>( pContext );
	const uint32_t iKind = static_cast<uint32_t>( eKind );
	if ( iKind >= SIR_EDITOR_DIAGNOSTIC_KIND_COUNT ) {
		return SIREditorDiagnosticResult::InvalidArgument;
	}
	if ( fixture.m_Samples[iKind].nRevision == 0 ) {
		return SIREditorDiagnosticResult::Unavailable;
	}
	const uint32_t nRows = fixture.m_Counts[iKind];
	if ( nRows > nCapacity ) {
		return SIREditorDiagnosticResult::CapacityExceeded;
	}
	if ( nRows != 0 ) {
		memcpy( pRows, fixture.m_pStorage + iKind * fixture.m_nRowsPerKind, nRows * sizeof( *pRows ) );
	}
	sample = fixture.m_Samples[iKind];
	nCount = nRows;
	return SIREditorDiagnosticResult::Ok;
}
