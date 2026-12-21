/*
===========================================================================
SIREngine MPLv2 Source Code
Copyright (C) 2023-2027 Noah Van Til

This Source Code Form is subject to the terms of the Mozilla Public
License, v. 2.0. If a copy of the MPL was not distributed with this
file, You can obtain one at https://www.mozilla.org/MPL/2.0/.
===========================================================================
*/

#ifndef __SIR_EDITOR_DIAGNOSTICS_FIXTURE_H__
#define __SIR_EDITOR_DIAGNOSTICS_FIXTURE_H__

#include "SIREditorDiagnosticsPort.h"

class SIREditorDiagnosticsFixture final
{
public:
	SIREditorDiagnosticsFixture() noexcept = default;
	SIREditorDiagnosticsFixture( const SIREditorDiagnosticsFixture& ) = delete;
	SIREditorDiagnosticsFixture& operator=( const SIREditorDiagnosticsFixture& ) = delete;

	// nStorageRows is the capacity of pStorage. The UI owner reserves this
	// storage exclusively for the fixture.
	[[nodiscard]] SIREditorDiagnosticResult initialize( uint64_t nProjectEpoch, SIREditorDiagnosticRow *pStorage, uint32_t nStorageRows ) noexcept;
	[[nodiscard]] SIREditorDiagnosticResult publish(
		SIREditorDiagnosticKind eKind,
		const SIREditorDiagnosticSample& sample,
		const SIREditorDiagnosticRow *pRows,
		uint32_t nCount
	) noexcept;
	[[nodiscard]] SIREditorDiagnosticsProvider provider() noexcept;

private:
	static SIREditorDiagnosticResult sample(
		void *pContext,
		SIREditorDiagnosticKind eKind,
		SIREditorDiagnosticSample& sample,
		SIREditorDiagnosticRow *pRows,
		uint32_t nCapacity,
		uint32_t& nCount
	) noexcept;

	SIREditorDiagnosticRow *m_pStorage{};
	uint64_t m_nProjectEpoch{};
	uint32_t m_nRowsPerKind{};
	SIREditorDiagnosticSample m_Samples[SIR_EDITOR_DIAGNOSTIC_KIND_COUNT]{};
	uint32_t m_Counts[SIR_EDITOR_DIAGNOSTIC_KIND_COUNT]{};
};

#endif
