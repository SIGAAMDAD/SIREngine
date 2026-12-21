/* MPL-2.0; see repository LICENSE. */
#pragma once
#include "SIREditorImGuiDomainPanels.h"

struct SIREditorImGuiDomainFixture final
{
	static constexpr uint32_t Capacity = 24;
	static constexpr uint32_t SlotBytes = sizeof( SIREditorGraphData ) + 64;
	SIREditorHistory Journal;
	SIREditorHistoryEntry Entries[Capacity]{};
	uint8_t Payloads[Capacity][2][SlotBytes]{};
	SIREditorPropertyEditorModel Inspector;
	SIREditorPropertyEditorFixture Properties;
	SIREditorPropertyField Fields[3][2]{};
	SIREditorGraphEditorModel Graph;
	SIREditorGraphTemplate Template{};
	SIREditorViewportModel Viewport;
	SIREditorDiagnosticsPort Diagnostics;
	SIREditorDiagnosticsFixture Samples;
	SIREditorDiagnosticRow SampleRows[SIR_EDITOR_DIAGNOSTIC_KIND_COUNT]{};
	uint64_t epoch{}, sequence{};
	bool initialize( uint64_t project, SIREditorImGuiDomainBindings& bindings ) noexcept;
	void updateBounds( uint32_t selected ) noexcept;
	uint64_t lastSceneRevision{};
	uint32_t lastSelection{};
};
