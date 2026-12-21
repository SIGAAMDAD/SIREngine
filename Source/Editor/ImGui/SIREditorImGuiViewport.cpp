/* MPL-2.0; see repository LICENSE. */
#include "SIREditorImGuiDomainFixture.h"
#include "SIREditorImGuiShell.h"
#include <imgui.h>

void SIREditorImGuiDomainPanels::viewport( SIREditorDemoModel& demo ) noexcept
{
	SIREditorViewportModel *view = m_Bindings.viewport;
	if ( !view ) {
		ImGui::TextDisabled( "Viewport provider unavailable" );
		return;
	}
	if ( m_Fixture ) {
		m_Fixture->updateBounds( demo.selectedNode );
	}
	ImGui::TextDisabled( view->isFixture() ? "Fixture camera" : "Viewport camera" );
	const uint64_t caps = view->capabilities();
	const bool canCommand = m_Bindings.nextSequence != nullptr;
	ImGui::BeginDisabled( !( caps & SIREditorViewportCapabilityCamera ) || !canCommand );
	const char *presets[]{ "Perspective", "Orthographic", "Top", "Front", "Side" };
	if ( ImGui::BeginCombo( "Camera preset", "Choose a view" ) ) {
		for ( int i = 0; i < 5; ++i ) {
			if ( ImGui::Selectable( presets[i] ) ) {
				report( view->setPreset( view->target(), m_Bindings.nextSequence( m_Bindings.context ), static_cast<SIREditorViewPreset>( i ) ) );
			}
		}
		ImGui::EndCombo();
	}
	ImGui::EndDisabled();
	ImGui::BeginDisabled( !( caps & SIREditorViewportCapabilityFrame ) || !canCommand );
	for ( unsigned i = 0; i < 2; ++i ) {
		if ( i ) {
			ImGui::SameLine();
		}
		if ( ImGui::SmallButton( i ? "Frame all" : "Frame selection" ) ) {
			SIREditorViewportAction action{};
			action.Target = view->target();
			action.nSequence = m_Bindings.nextSequence( m_Bindings.context );
			action.nSceneRevision = m_Bindings.sceneRevision ? m_Bindings.sceneRevision( m_Bindings.context ) : 0;
			action.Kind = i ? SIREditorViewportActionKind::FrameAll : SIREditorViewportActionKind::FrameSelection;
			SIREditorViewportReceipt receipt{};
			report( view->execute( action, receipt ) );
		}
	}
	ImGui::EndDisabled();
	ImGui::SliderInt( "Bookmark slot", &m_Bookmark, 1, SIR_EDITOR_VIEWPORT_MAX_BOOKMARKS );
	if ( m_Bookmark < 1 ) {
		m_Bookmark = 1;
	}
	ImGui::BeginDisabled( !view->hasCamera() );
	if ( ImGui::SmallButton( "Save camera" ) ) {
		report( view->saveBookmark( view->target(), static_cast<uint32_t>( m_Bookmark - 1 ) ) );
	}
	ImGui::EndDisabled();
	ImGui::SameLine();
	ImGui::BeginDisabled( !( caps & SIREditorViewportCapabilityCamera ) || !canCommand );
	if ( ImGui::SmallButton( "Restore camera" ) ) {
		report( view->restoreBookmark( view->target(), m_Bindings.nextSequence( m_Bindings.context ), static_cast<uint32_t>( m_Bookmark - 1 ) ) );
	}
	ImGui::EndDisabled();
	const SIREditorViewportOptions& opts = view->options();
	int coordinates = static_cast<int>( opts.Coordinates ), pivot = static_cast<int>( opts.Pivot );
	const char *coordinateNames[]{ "World", "Local" };
	const char *pivotNames[]{ "Individual", "Median", "Cursor", "Bounds center" };
	const bool coordinateChanged = ImGui::Combo( "Coordinates", &coordinates, coordinateNames, 2 );
	if ( ImGui::Combo( "Pivot", &pivot, pivotNames, 4 ) || coordinateChanged ) {
		report(
			view->setGizmoOptions( view->target(), static_cast<SIREditorViewportCoordinates>( coordinates ), static_cast<SIREditorViewportPivot>( pivot ) )
		);
	}
	float speed = static_cast<float>( opts.CameraSpeed );
	if ( ImGui::DragFloat( "Camera speed", &speed, 0.05f, 0.01f, 100.0f ) ) {
		report( view->setCameraSpeed( view->target(), speed, ImGui::IsWindowFocused( ImGuiFocusedFlags_RootAndChildWindows ) ) );
	}
	if ( ImGui::TreeNode( "Snapping" ) ) {
		SIREditorViewportSnapSettings snap = opts.Snap;
		bool changed = ImGui::Checkbox( "Translate", &snap.bTranslate );
		changed |= ImGui::InputDouble( "Distance", &snap.Translation, 0, 0, "%.3f", ImGuiInputTextFlags_EnterReturnsTrue );
		changed |= ImGui::Checkbox( "Rotate", &snap.bRotate );
		changed |= ImGui::InputDouble( "Angle", &snap.RotationDegrees, 0, 0, "%.3f", ImGuiInputTextFlags_EnterReturnsTrue );
		changed |= ImGui::Checkbox( "Scale", &snap.bScale );
		changed |= ImGui::InputDouble( "Factor", &snap.Scale, 0, 0, "%.3f", ImGuiInputTextFlags_EnterReturnsTrue );
		if ( changed ) {
			report( view->setSnap( view->target(), snap ) );
		}
		ImGui::TreePop();
	}
	if ( view->hasCamera() ) {
		const SIREditorCameraPose& pose = view->camera();
		ImGui::Text( "Center (%.2f, %.2f, %.2f), distance %.2f", pose.Center.x, pose.Center.y, pose.Center.z, pose.Distance );
	}
	status();
}
