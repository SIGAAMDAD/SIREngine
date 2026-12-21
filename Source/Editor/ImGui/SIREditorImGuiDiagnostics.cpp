/* MPL-2.0; see repository LICENSE. */
#include "SIREditorImGuiDomainPanels.h"
#include <imgui.h>
#include <cstdio>
#include <cstring>

void SIREditorImGuiDomainPanels::diagnostics() noexcept
{
	SIREditorDiagnosticsPort *port = m_Bindings.diagnostics;
	if ( !port ) {
		ImGui::TextDisabled( "Diagnostics provider unavailable" );
		return;
	}
	const char *names[]{ "Resource graph",
		"Leases",
		"Scheduler",
		"Memory segments",
		"Allocators",
		"GPU memory",
		"Shaders",
		"Render passes",
		"Render targets",
		"Virtual pages",
		"CVars",
		"History" };
	ImGui::Combo( "Diagnostic view", &m_DiagnosticKind, names, SIR_EDITOR_DIAGNOSTIC_KIND_COUNT );
	const SIREditorDiagnosticKind kind = static_cast<SIREditorDiagnosticKind>( m_DiagnosticKind );
	const SIREditorDiagnosticResult result = port->acquireSnapshot( kind, m_Lease );
	if ( result != SIREditorDiagnosticResult::Ok ) {
		ImGui::TextDisabled( result == SIREditorDiagnosticResult::Unavailable ? "No published sample" : "Sample rejected" );
		return;
	}
	const SIREditorDiagnosticSample sample = m_Lease.sample();
	ImGui::Text(
		"%s sample, revision %llu, %s coverage",
		m_Lease.source() == SIREditorDiagnosticSource::Fixture ? "Fixture" : "Live",
		static_cast<unsigned long long>( sample.nRevision ),
		sample.eCoverage == SIREditorDiagnosticCoverage::Complete ? "complete" : "partial"
	);
	const char *clockNames[]{ "Unavailable", "CPU monotonic", "GPU monotonic", "UTC" };
	if ( sample.eClock != SIREditorDiagnosticClock::Unavailable ) {
		ImGui::Text(
			"%s: %llu ns (window %llu ns)",
			clockNames[static_cast<unsigned>( sample.eClock )],
			static_cast<unsigned long long>( sample.nSampleNanoseconds ),
			static_cast<unsigned long long>( sample.nWindowNanoseconds )
		);
	}
	if ( m_Lease.rowCount() == 0 ) {
		ImGui::TextDisabled( "No records in sample" );
	}
	const char *metricNames[]{ "", "Reserved", "Committed", "Allocations", "Fragmentation", "Budget", "Resident", "Duration", "Readers", "Completed", "Total" };
	const char *units[]{ "", "count", "bytes", "basis points", "ns" };
	SIREditorDiagnosticHistoryFilter filter{};
	if ( kind == SIREditorDiagnosticKind::History ) {
		const char *severities[]{ "All levels", "Trace", "Info", "Warning", "Error", "Fatal" };
		ImGui::Combo( "Severity", &m_Severity, severities, 6 );
		ImGui::InputText( "Category", m_DiagnosticCategory, sizeof m_DiagnosticCategory );
		if ( m_Severity ) {
			filter.nSeverityMask = 1u << ( m_Severity - 1 );
		}
		filter.Category = SIRStringView::fromCString( m_DiagnosticCategory, sizeof m_DiagnosticCategory );
	}
	// Rows can contain several metrics and lines of text. Draw their natural heights.
	for ( uint32_t i = 0; i < m_Lease.rowCount(); ++i ) {
		SIREditorDiagnosticRow row{};
		if ( !m_Lease.getRow( i, row ) ) {
			continue;
		}
		if ( kind == SIREditorDiagnosticKind::History && !filter.matches( row ) ) {
			continue;
		}
		ImGui::SeparatorText( row.szLabel );
		if ( row.szCategory[0] ) {
			ImGui::TextUnformatted( row.szCategory );
		}
		if ( row.szText[0] ) {
			ImGui::TextWrapped( "%s", row.szText );
		}
		if ( row.Resource.isValid() ) {
			const SIRStringView path = row.Resource.getView();
			ImGui::TextUnformatted( path.data(), path.data() + path.size() );
		}
		if ( row.eKind == SIREditorDiagnosticRowKind::Dependency ) {
			ImGui::Text( "%llu -> %llu", static_cast<unsigned long long>( row.nSourceId ), static_cast<unsigned long long>( row.nTargetId ) );
		}
		if ( row.eKind == SIREditorDiagnosticRowKind::Lease ) {
			const char *modes[]{ "Unknown", "None", "Read", "Write" };
			ImGui::Text(
				"%s access, backing revision %llu", modes[static_cast<unsigned>( row.eLeaseAccess )], static_cast<unsigned long long>( row.nBackingRevision )
			);
		}
		if ( row.eKind == SIREditorDiagnosticRowKind::CVar ) {
			char id[72]{};
			std::snprintf( id, sizeof id, "%llu/%llu", static_cast<unsigned long long>( row.nId ), static_cast<unsigned long long>( sample.nRevision ) );
			ImGui::PushID( id );
			ImGui::BeginDisabled( row.bReadOnly || !port->capabilities().bSetCVar || !m_Bindings.nextSequence );
			if ( ImGui::SmallButton( "Edit value" ) ) {
				m_CVarValue[0] = 0;
				ImGui::OpenPopup( "CVar value" );
			}
			if ( ImGui::BeginPopup( "CVar value" ) ) {
				ImGui::InputText( "New value", m_CVarValue, sizeof m_CVarValue );
				if ( ImGui::Button( "Apply" ) ) {
					SIREditorDiagnosticAction action{};
					action.nProjectEpoch = sample.nProjectEpoch;
					action.nExpectedRevision = sample.nRevision;
					action.nTargetId = row.nId;
					action.nSequence = m_Bindings.nextSequence( m_Bindings.context );
					std::memcpy( action.szValue, m_CVarValue, sizeof m_CVarValue );
					SIRTaskHandle task{};
					const SIREditorDiagnosticResult edit = port->request( action, task );
					if ( edit == SIREditorDiagnosticResult::Ok ) {
						std::snprintf( m_Message, sizeof m_Message, "Submitted task %u", task.nSlot );
						ImGui::CloseCurrentPopup();
					} else {
						std::snprintf( m_Message, sizeof m_Message, "Variable update rejected (status %u)", static_cast<unsigned>( edit ) );
					}
				}
				ImGui::EndPopup();
			}
			ImGui::EndDisabled();
			ImGui::PopID();
		}
		for ( const SIREditorDiagnosticMetric& metric : row.Metrics ) {
			if ( metric.eKind == SIREditorDiagnosticMetricKind::None ) {
				continue;
			}
			const char *name = metricNames[static_cast<unsigned>( metric.eKind )];
			if ( metric.eState == SIREditorDiagnosticValueState::Unavailable ) {
				ImGui::TextDisabled( "%s unavailable", name );
			} else {
				ImGui::Text(
					"%s %llu %s%s",
					name,
					static_cast<unsigned long long>( metric.nValue ),
					units[static_cast<unsigned>( metric.eUnit )],
					metric.eState == SIREditorDiagnosticValueState::Estimated ? " (estimate)" : ""
				);
			}
		}
	}
	status();
}
