/*
===========================================================================
SIREngine MPLv2 Source Code
Copyright (C) 2023-2027 Noah Van Til

This Source Code Form is subject to the terms of the Mozilla Public
License, v. 2.0. If a copy of the MPL was not distributed with this
file, You can obtain one at https://www.mozilla.org/MPL/2.0/.
===========================================================================
*/

#ifndef __SIR_EDITOR_DIAGNOSTICS_PORT_H__
#define __SIR_EDITOR_DIAGNOSTICS_PORT_H__

#include "SIREditorDiagnosticsTypes.h"

class SIREditorDiagnosticLease final
{
public:
	[[nodiscard]] SIREditorDiagnosticKind kind() const noexcept
	{
		return m_eKind;
	}

	[[nodiscard]] SIREditorDiagnosticSource source() const noexcept
	{
		return m_eSource;
	}

	[[nodiscard]] SIREditorDiagnosticSample sample() const noexcept
	{
		return m_Sample;
	}

	[[nodiscard]] uint32_t rowCount() const noexcept
	{
		return m_nCount;
	}

	[[nodiscard]] bool getRow( uint32_t iRow, SIREditorDiagnosticRow& row ) const noexcept;

private:
	friend class SIREditorDiagnosticsPort;
	SIREditorDiagnosticRow m_Rows[SIR_EDITOR_DIAGNOSTIC_MAX_ROWS]{};
	SIREditorDiagnosticSample m_Sample{};
	uint32_t m_nCount{};
	SIREditorDiagnosticKind m_eKind{ SIREditorDiagnosticKind::Count };
	SIREditorDiagnosticSource m_eSource{};
};

// Copy from the provider's already-published snapshot into the supplied
// buffer. Callbacks are synchronous. The destination belongs to the port.
using SIREditorDiagnosticSampleFn = SIREditorDiagnosticResult ( * )(
	void *pContext,
	SIREditorDiagnosticKind eKind,
	SIREditorDiagnosticSample& sample,
	SIREditorDiagnosticRow *pRows,
	uint32_t nCapacity,
	uint32_t& nCount
) noexcept;
using SIREditorDiagnosticRequestFn = SIREditorDiagnosticResult ( * )( void *pContext, const SIREditorDiagnosticAction& action, SIRTaskHandle& task ) noexcept;

struct SIREditorDiagnosticsProvider
{
	uint64_t nProjectEpoch{};
	SIREditorDiagnosticCapabilities Capabilities{};
	void *pContext{};
	SIREditorDiagnosticSampleFn pfnSample{};
	SIREditorDiagnosticRequestFn pfnRequest{};
};

// UI owner only. Provider context must remain alive while bound. Acquired
// leases own their values and can outlive the port and provider.
class SIREditorDiagnosticsPort final
{
public:
	SIREditorDiagnosticsPort() noexcept = default;
	SIREditorDiagnosticsPort( const SIREditorDiagnosticsPort& ) = delete;
	SIREditorDiagnosticsPort& operator=( const SIREditorDiagnosticsPort& ) = delete;

	[[nodiscard]] SIREditorDiagnosticResult initialize( const SIREditorDiagnosticsProvider& provider ) noexcept;

	[[nodiscard]] SIREditorDiagnosticCapabilities capabilities() const noexcept
	{
		return m_Provider.Capabilities;
	}

	[[nodiscard]] SIREditorDiagnosticResult acquireSnapshot( SIREditorDiagnosticKind eKind, SIREditorDiagnosticLease& lease ) const noexcept;
	[[nodiscard]] SIREditorDiagnosticResult request( const SIREditorDiagnosticAction& action, SIRTaskHandle& task ) noexcept;

private:
	friend class SIREditorDiagnosticsFixture;
	[[nodiscard]] static SIREditorDiagnosticResult validateSnapshot(
		SIREditorDiagnosticKind eKind,
		uint64_t nProjectEpoch,
		const SIREditorDiagnosticSample& sample,
		const SIREditorDiagnosticRow *pRows,
		uint32_t nCount
	) noexcept;

	SIREditorDiagnosticsProvider m_Provider{};
	mutable uint64_t m_ObservedRevisions[SIR_EDITOR_DIAGNOSTIC_KIND_COUNT]{};
	uint64_t m_nLastSequence{};
};

#endif
