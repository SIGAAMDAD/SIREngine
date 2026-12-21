#include "SIREditorSystem.h"
#include "Core/Memory/Storage/SIRStorageTypes.h"
#include "ImGui/SIREditorImGuiAllocator.h"
#include "SIRImGuiEditorThemes.h"
#include <imgui.h>

SIR_DEFINE_LOG_CATEGORY( LogEditor );

SIREditorSystem::SIREditorSystem( void ) noexcept
	: m_pContext( nullptr )
{
}

SIRSystemResult SIREditorSystem::initialize( void ) noexcept
{
	if ( m_pContext != nullptr ) {
		return SIRSystemResult::SystemError;
	}

	IMGUI_CHECKVERSION();
	ImGui::SetAllocatorFunctions( ImGui_MemAlloc, ImGui_MemFree, nullptr );
	m_pContext = ImGui::CreateContext();
	if ( m_pContext == nullptr ) {
		return SIRSystemResult::SystemError;
	}

	ImGuiIO& rIO = ImGui::GetIO();
	rIO.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
	rIO.ConfigFlags |= ImGuiConfigFlags_DockingEnable;
	rIO.ConfigFlags |= ImGuiConfigFlags_ViewportsEnable;

	EditorThemes::Apply( EditorThemes::Preset::Godot4Classic );

	return SIRSystemResult::SystemOk;
}

void SIREditorSystem::update( float fDeltaSeconds ) noexcept
{
	static_cast<void>( fDeltaSeconds );

	ImGui::NewFrame();

	ImGui::Render();
}

void SIREditorSystem::fixedUpdate( float fFixedDeltaSeconds ) noexcept
{
	static_cast<void>( fFixedDeltaSeconds );
}

SIRSystemResult SIREditorSystem::shutdown( void ) noexcept
{
	if ( m_pContext != nullptr ) {
		ImGui::SetCurrentContext( m_pContext );
		ImGui::DestroyContext( m_pContext );
		m_pContext = nullptr;
	}

	return SIRSystemResult::SystemOk;
}
