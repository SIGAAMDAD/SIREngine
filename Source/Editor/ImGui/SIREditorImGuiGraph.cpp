/* MPL-2.0; see repository LICENSE. */
#include "SIREditorImGuiDomainPanels.h"
#include <imgui.h>
#include <cstdio>

void SIREditorImGuiDomainPanels::graph() noexcept
{
	SIREditorGraphEditorModel *graph = m_Bindings.graph;
	if ( !graph || !graph->view() ) {
		ImGui::TextDisabled( "Graph provider unavailable" );
		return;
	}
	const SIREditorGraphData& view = *graph->view();
	ImGui::TextDisabled( graph->isFixture() ? "Fixture graph" : "Document graph" );
	const SIREditorGraphNode *selected = nullptr;
	for ( uint32_t i = 0; i < view.nNodes; ++i ) {
		if ( view.Nodes[i].nId == m_GraphSelected ) {
			selected = &view.Nodes[i];
			break;
		}
	}
	if ( !selected ) {
		m_GraphSelected = 0;
	}
	SIREditorGraphEdit edit{};
	bool submit = false;
	ImGui::BeginDisabled( !m_Bindings.nextSequence );
	ImGui::BeginDisabled( !m_Bindings.graphTemplate );
	if ( ImGui::SmallButton( "Add node" ) ) {
		edit.Op = SIREditorGraphOperation::Create;
		submit = true;
	}
	ImGui::SameLine();
	uint32_t output = UINT32_MAX, input = UINT32_MAX;
	const SIREditorGraphTemplate *shape = m_Bindings.graphTemplate;
	if ( selected && shape && shape->nPins <= SIR_EDITOR_GRAPH_PINS ) {
		for ( uint32_t from = 0; from < selected->Type.nPins && output == UINT32_MAX; ++from ) {
			const SIREditorGraphPin& pin = selected->Type.Pins[from];
			if ( pin.Direction != SIREditorGraphDirection::Output ) {
				continue;
			}
			bool occupied = false;
			for ( uint32_t k = 0; k < view.nLinks; ++k ) {
				occupied |= view.Links[k].From.nNode == selected->nId && view.Links[k].From.nSlot == from;
			}
			if ( !pin.bMultiple && occupied ) {
				continue;
			}
			for ( uint32_t to = 0; to < shape->nPins; ++to ) {
				if ( shape->Pins[to].Direction == SIREditorGraphDirection::Input && pin.nType == shape->Pins[to].nType ) {
					output = from;
					input = to;
					break;
				}
			}
		}
	}
	ImGui::BeginDisabled( output == UINT32_MAX );
	if ( ImGui::SmallButton( "Add connected node" ) ) {
		edit.Op = SIREditorGraphOperation::CreateAndConnect;
		edit.From = { m_GraphSelected, output };
		edit.nNewPin = input;
		submit = true;
	}
	ImGui::EndDisabled();
	if ( submit ) {
		edit.NewNode.Type = *m_Bindings.graphTemplate;
		edit.NewNode.Position = { float( view.nNodes % 4 ) * 160.0f, float( view.nNodes / 4 ) * 90.0f };
	}
	ImGui::EndDisabled();
	ImGui::SameLine();
	ImGui::BeginDisabled( view.nNodes == 0 );
	if ( ImGui::SmallButton( "Arrange" ) ) {
		edit.Op = SIREditorGraphOperation::Arrange;
		for ( uint32_t i = 0; i < view.nNodes; ++i ) {
			edit.Selection.Ids[edit.Selection.nCount++] = view.Nodes[i].nId;
		}
		submit = true;
	}
	ImGui::EndDisabled();
	ImGui::SameLine();
	ImGui::BeginDisabled( !m_GraphSelected );
	if ( ImGui::SmallButton( "Remove" ) ) {
		edit.Op = SIREditorGraphOperation::Remove;
		edit.Selection.Ids[edit.Selection.nCount++] = m_GraphSelected;
		submit = true;
	}
	ImGui::EndDisabled();
	ImGui::EndDisabled();
	if ( submit ) {
		edit.Target = graph->stamp();
		edit.nSequence = m_Bindings.nextSequence( m_Bindings.context );
		SIREditorGraphReceipt receipt{};
		const SIREditorServiceResult result = graph->commit( edit, receipt );
		report( result );
		if ( result == SIREditorServiceResult::Ok && receipt.nCreatedNode ) {
			m_GraphSelected = receipt.nCreatedNode;
		}
	}
	ImGui::Text( "%u nodes, %u connections", view.nNodes, view.nLinks );
	if ( ImGui::BeginChild( "Graph nodes", ImVec2( 0, 160 ) ) ) {
		for ( uint32_t i = 0; i < view.nNodes; ++i ) {
			const SIREditorGraphNode& node = view.Nodes[i];
			if ( !graph->nodeVisible( node.nId ) ) {
				continue;
			}
			char id[40];
			std::snprintf( id, sizeof id, "%llu", static_cast<unsigned long long>( node.nId ) );
			ImGui::PushID( id );
			if ( ImGui::Selectable( node.Type.szLabel, m_GraphSelected == node.nId ) ) {
				m_GraphSelected = node.nId;
			}
			if ( node.nId == m_GraphSelected ) {
				ImGui::Text( "Position %.1f, %.1f", static_cast<double>( node.Position.x ), static_cast<double>( node.Position.y ) );
				for ( uint32_t j = 0; j < view.nLinks; ++j ) {
					const SIREditorGraphLink& link = view.Links[j];
					if ( link.From.nNode == node.nId || link.To.nNode == node.nId ) {
						ImGui::BulletText(
							"%llu[%u] -> %llu[%u]",
							static_cast<unsigned long long>( link.From.nNode ),
							link.From.nSlot,
							static_cast<unsigned long long>( link.To.nNode ),
							link.To.nSlot
						);
					}
				}
			}
			ImGui::PopID();
		}
	}
	ImGui::EndChild();
	status();
}
