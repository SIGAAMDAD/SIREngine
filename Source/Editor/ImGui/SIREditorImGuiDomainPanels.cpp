/* MPL-2.0; see repository LICENSE. */
#include "SIREditorImGuiDomainFixture.h"
#include "SIREditorImGuiShell.h"
#include <imgui.h>
#include <cstdio>
#include <cstring>
#include <new>

bool SIREditorImGuiDomainPanels::initialize( const SIREditorImGuiDomainBindings *models, uint64_t epoch ) noexcept
{
	if ( models ) {
		m_Bindings = *models;
		return true;
	}
	void *memory = ImGui::MemAlloc( sizeof( SIREditorImGuiDomainFixture ) );
	if ( !memory ) {
		return false;
	}
	m_Fixture = new ( memory ) SIREditorImGuiDomainFixture{};
	return m_Fixture->initialize( epoch, m_Bindings );
}

SIREditorImGuiDomainPanels::~SIREditorImGuiDomainPanels() noexcept
{
	if ( m_Fixture ) {
		m_Fixture->~SIREditorImGuiDomainFixture();
		ImGui::MemFree( m_Fixture );
	}
}

void SIREditorImGuiDomainPanels::report( SIREditorPersistenceResult result ) noexcept
{
	const char *reasons[] = { "",
		"Invalid value",
		"Invalid editor state",
		"History or clipboard capacity reached",
		"Already exists",
		"Target or history entry missing",
		"Provider unavailable",
		"Read-only property",
		"I/O error",
		"The target changed",
		"Invalid data",
		"Incompatible type or unit",
		"Different project",
		"Provider rejected the edit",
		"Rollback failed",
		"Committed, durability unknown" };
	const unsigned code = static_cast<unsigned>( result );
	std::snprintf( m_Message, sizeof m_Message, "%s", code < sizeof reasons / sizeof *reasons ? reasons[code] : "Edit failed" );
}

void SIREditorImGuiDomainPanels::report( SIREditorServiceResult result ) noexcept
{
	const char *reasons[] = { "",
		"Invalid value",
		"Invalid state",
		"Capacity reached",
		"Already exists",
		"Target missing",
		"Provider unavailable",
		"The target changed",
		"Conflicting edit",
		"Action forbidden",
		"Cancelled",
		"Busy",
		"I/O error" };
	const unsigned code = static_cast<unsigned>( result );
	std::snprintf( m_Message, sizeof m_Message, "%s", code < sizeof reasons / sizeof *reasons ? reasons[code] : "Action failed" );
}

void SIREditorImGuiDomainPanels::status() const noexcept
{
	if ( *m_Message ) {
		ImGui::TextWrapped( "%s", m_Message );
	}
}

void SIREditorImGuiDomainPanels::inspector( SIREditorDemoModel& demo, SIREditorServices *services ) noexcept
{
	SIREditorPropertyEditorModel *model = m_Bindings.inspector;
	if ( !model ) {
		ImGui::TextDisabled( "Property provider unavailable" );
		return;
	}
	if ( m_Fixture ) {
		ImGui::TextDisabled( "Fixture properties" );
		ImGui::Checkbox( "Lock target", &m_LockInspector );
		ImGui::SameLine();
		const bool selectionChanged = ImGui::Checkbox( "Edit all three nodes", &m_EditAll );
		const uint64_t target = m_LockInspector && m_PropertyTarget ? m_PropertyTarget : demo.selectedNode;
		const SIREditorPropertyView view = m_Fixture->Properties.view();
		if ( selectionChanged || target != m_PropertyTarget || view.nRevision != model->revision() || model->needsRefresh() ) {
			const uint64_t ids[]{ 1, 2, 3 };
			const SIREditorPersistenceResult result = model->build( view, m_EditAll ? ids : &target, m_EditAll ? 3 : 1, &m_Fixture->Journal );
			if ( result != SIREditorPersistenceResult::Ok ) {
				model->clear();
				report( result );
				status();
				return;
			}
			m_PropertyTarget = target;
		}
		if ( !m_EditAll ) {
			ImGui::Text( "Node %llu", static_cast<unsigned long long>( target ) );
		}
	} else {
		if ( model->provider() == SIREditorPropertyProvider::Unavailable ) {
			ImGui::TextDisabled( "Property provider unavailable" );
			return;
		}
		ImGui::TextDisabled( model->provider() == SIREditorPropertyProvider::Fixture ? "Fixture properties" : "Document properties" );
	}
	ImGui::InputTextWithHint( "##filter", "Filter properties", m_Filter, sizeof m_Filter );
	ImGui::Checkbox( "Modified only", &m_ModifiedOnly );
	ImGui::SameLine();
	ImGui::Checkbox( "Relative input", &m_Relative );
	const char *axes[]{ "Independent", "Uniform", "Ratio" };
	ImGui::Combo( "Linked axes", &m_AxisMode, axes, 3 );
	// Numeric popups belong to the projection from which the gesture started.
	char projection[80]{};
	std::snprintf(
		projection,
		sizeof projection,
		"%llu/%llu/%d",
		static_cast<unsigned long long>( model->revision() ),
		static_cast<unsigned long long>( m_Bindings.propertySelectionRevision ? m_Bindings.propertySelectionRevision( m_Bindings.context ) : m_PropertyTarget ),
		static_cast<int>( m_EditAll )
	);
	ImGui::PushID( projection );
	for ( uint32_t i = 0; i < model->rowCount(); ++i ) {
		const SIREditorPropertyRow& r = *model->row( i );
		if ( ( m_ModifiedOnly && r.bHasDefaults && !r.bModified ) || !std::strstr( r.Label, m_Filter ) ) {
			continue;
		}
		ImGui::PushID( static_cast<int>( r.Key.nSchema ) );
		ImGui::PushID( static_cast<int>( r.Key.nProperty ) );
		ImGui::SeparatorText( r.Label );
		if ( r.bMixed ) {
			ImGui::TextDisabled( "Mixed values" );
		}
		ImGui::BeginDisabled( !r.bWritable || !model->canEdit() );
		if ( r.Key.Kind == SIRPropertyKind::PropertyBool ) {
			bool checked = r.Value.Lanes[0] != 0;
			if ( r.bMixed ) {
				if ( ImGui::SmallButton( "Set true" ) ) {
					report( model->edit( r.Key, { { 1 } } ) );
				}
				ImGui::SameLine();
				if ( ImGui::SmallButton( "Set false" ) ) {
					report( model->edit( r.Key, { { 0 } } ) );
				}
			} else if ( ImGui::Checkbox( "Enabled", &checked ) ) {
				report( model->edit( r.Key, { { checked ? 1u : 0u } } ) );
			}
		} else if ( r.Key.Kind == SIRPropertyKind::PropertyInt64 || r.Key.Kind == SIRPropertyKind::PropertyUint64 ||
					r.Key.Kind == SIRPropertyKind::PropertyReal64 ) {
			for ( uint32_t axis = 0; axis < r.Key.nComponents; ++axis ) {
				ImGui::PushID( static_cast<int>( axis ) );
				char label[64]{};
				if ( r.bMixed ) {
					std::snprintf( label, sizeof label, "Edit %c", "XYZW"[axis] );
				} else if ( r.Key.Kind == SIRPropertyKind::PropertyReal64 ) {
					std::snprintf( label, sizeof label, "%c  %.9g", "XYZW"[axis], r.Value.component( axis ) );
				} else if ( r.Key.Kind == SIRPropertyKind::PropertyUint64 ) {
					std::snprintf( label, sizeof label, "%llu", static_cast<unsigned long long>( r.Value.Lanes[0] ) );
				} else {
					int64_t v;
					std::memcpy( &v, &r.Value.Lanes[0], sizeof v );
					std::snprintf( label, sizeof label, "%lld", static_cast<long long>( v ) );
				}
				if ( ImGui::SmallButton( label ) ) {
					m_Expression[0] = 0;
					ImGui::OpenPopup( "Expression" );
				}
				if ( ImGui::BeginPopup( "Expression" ) ) {
					const bool enter = ImGui::InputText( "Value or expression", m_Expression, sizeof m_Expression, ImGuiInputTextFlags_EnterReturnsTrue );
					if ( ImGui::Button( "Apply" ) || enter ) {
						const SIREditorPersistenceResult result =
							model->editNumber( r.Key, axis, m_Expression, m_Relative, static_cast<SIREditorPropertyAxisMode>( m_AxisMode ) );
						report( result );
						if ( result == SIREditorPersistenceResult::Ok ) {
							ImGui::CloseCurrentPopup();
						}
					}
					status();
					ImGui::EndPopup();
				}
				ImGui::PopID();
			}
		} else if ( !r.bMixed ) {
			ImGui::Text( "ID %llu", static_cast<unsigned long long>( r.Value.Lanes[0] ) );
		}
		ImGui::BeginDisabled( !r.bHasDefaults );
		if ( ImGui::SmallButton( "Reset" ) ) {
			report( model->reset( r.Key ) );
		}
		ImGui::EndDisabled();
		ImGui::EndDisabled();
		if ( services && services->isClipboardInitialized() ) {
			ImGui::SameLine();
			if ( ImGui::SmallButton( "Copy" ) ) {
				report( model->copy( r.Key, services->getClipboard() ) );
			}
			ImGui::SameLine();
			ImGui::BeginDisabled( !r.bWritable || !model->canEdit() );
			if ( ImGui::SmallButton( "Paste" ) ) {
				report( model->paste( r.Key, services->getClipboard() ) );
			}
			ImGui::EndDisabled();
		}
		ImGui::PopID();
		ImGui::PopID();
	}
	ImGui::PopID();
	if ( m_Fixture && demo.selectedNode >= 1 && demo.selectedNode <= 3 ) {
		const SIREditorPropertyField *fields = m_Fixture->Fields[demo.selectedNode - 1];
		for ( unsigned i = 0; i < 3; ++i ) {
			demo.position[i] = static_cast<float>( fields[0].Value.component( i ) );
		}
		demo.visible = fields[1].Value.Lanes[0] != 0;
	}
	status();
}

void SIREditorImGuiDomainPanels::undoHistory() noexcept
{
	if ( !m_Fixture ) {
		ImGui::TextDisabled( "History viewer requires an active document history" );
		return;
	}
	static const char *names[]{ "Scene properties", "Graph" };
	ImGui::TextDisabled( "Fixture edit history" );
	for ( uint32_t i = 0; i < 2; ++i ) {
		const SIREditorDocumentKey doc{ m_Fixture->epoch, i + 1 };
		uint64_t revision = i == 0 ? m_Fixture->Properties.view().nRevision : m_Fixture->Graph.historyRevision();
		ImGui::PushID( static_cast<int>( i ) );
		ImGui::SeparatorText( names[i] );
		ImGui::Text( "%u edits", m_Fixture->Journal.getEntryCount( doc ) );
		bool canUndo = false, canRedo = false;
		for ( const SIREditorHistoryEntry& entry : m_Fixture->Entries ) {
			if ( !entry.bOccupied || entry.Document.nDocumentId != doc.nDocumentId ) {
				continue;
			}
			canUndo |= entry.bApplied && entry.nRevisionAfter == revision;
			canRedo |= !entry.bApplied && entry.nRevisionBefore == revision;
		}
		ImGui::BeginDisabled( !canUndo );
		if ( ImGui::SmallButton( "Undo" ) ) {
			report( m_Fixture->Journal.undo( doc, revision, &revision ) );
		}
		ImGui::EndDisabled();
		ImGui::SameLine();
		ImGui::BeginDisabled( !canRedo );
		if ( ImGui::SmallButton( "Redo" ) ) {
			report( m_Fixture->Journal.redo( doc, revision, &revision ) );
		}
		ImGui::EndDisabled();
		ImGui::PopID();
	}
	status();
}
