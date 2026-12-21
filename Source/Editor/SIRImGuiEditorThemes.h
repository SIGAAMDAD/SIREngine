#pragma once

#include "imgui.h"

// Editor-inspired presets for Dear ImGui 1.93.2 WIP (docking).
// Apply outside an active frame, after CreateContext().
// All dimensions are expressed at 100% UI scale.
namespace EditorThemes
{
enum class Preset
{
	Unreal5,
	Godot4Classic,
	Godot4Neutral
};

struct Palette
{
	unsigned int background, panel, recessed, control, hover;
	unsigned int border, accent, selected, text, disabled;
};

inline ImVec4 MakeColor( unsigned int nRGB, float fAlpha = 1.0f )
{
	return ImVec4( ( ( nRGB >> 16 ) & 255u ) / 255.0f, ( ( nRGB >> 8 ) & 255u ) / 255.0f, ( nRGB & 255u ) / 255.0f, fAlpha );
}

inline ImVec4 Mix( const ImVec4& a, const ImVec4& b, float t )
{
	return ImVec4( a.x + ( b.x - a.x ) * t, a.y + ( b.y - a.y ) * t, a.z + ( b.z - a.z ) * t, a.w + ( b.w - a.w ) * t );
}

inline void Apply( Preset preset, float fScale = 1.0f )
{
	const bool bUnreal = preset == Preset::Unreal5;
	const Palette palette = bUnreal ? Palette{ 0x171717, 0x262626, 0x1A1A1A, 0x333333, 0x454545, 0x101010, 0x0070E0, 0x164C80, 0xD9D9D9, 0x777777 }
							: preset == Preset::Godot4Classic
								? Palette{ 0x242831, 0x363D4A, 0x292E38, 0x414A59, 0x505D70, 0x20242C, 0x70BAFA, 0x3C5E80, 0xE0E3E8, 0x7E8795 }
								: Palette{ 0x202020, 0x292929, 0x222222, 0x383838, 0x494949, 0x191919, 0x569EFF, 0x304F78, 0xE0E0E0, 0x808080 };

	ImGuiStyle& s = ImGui::GetStyle();
	// Reset first to avoid accumulating scale factors on theme changes.
	// Preserve externally configured font scale factors.
	const float fFontScaleMain = s.FontScaleMain;
	const float fFontScaleDpi = s.FontScaleDpi;
	s = ImGuiStyle();
	s.FontScaleMain = fFontScaleMain;
	s.FontScaleDpi = fFontScaleDpi;
	s.FontSizeBase = bUnreal ? 13.0f : 14.0f;
	s.WindowPadding = bUnreal ? ImVec2( 6, 6 ) : ImVec2( 8, 8 );
	s.FramePadding = bUnreal ? ImVec2( 6, 3 ) : ImVec2( 6, 4 );
	s.ItemSpacing = bUnreal ? ImVec2( 6, 4 ) : ImVec2( 8, 4 );
	s.ItemInnerSpacing = ImVec2( 4, 4 );
	s.CellPadding = ImVec2( 6, 3 );
	s.IndentSpacing = bUnreal ? 16.0f : 18.0f;
	s.WindowRounding = 0.0f;
	s.ChildRounding = 0.0f;
	s.PopupRounding = bUnreal ? 4.0f : 5.0f;
	s.FrameRounding = bUnreal ? 3.0f : 4.0f;
	s.GrabRounding = 3.0f;
	s.TabRounding = bUnreal ? 3.0f : 4.0f;
	s.MenuItemRounding = 3.0f;
	s.ScrollbarRounding = 4.0f;
	s.WindowBorderSize = 1.0f;
	s.ChildBorderSize = 0.0f;
	s.PopupBorderSize = 1.0f;
	s.FrameBorderSize = bUnreal ? 1.0f : 0.0f;
	s.TabBorderSize = 0.0f;
	s.TabBarBorderSize = 1.0f;
	s.TabBarOverlineSize = 2.0f;
	s.TabCloseButtonMinWidthSelected = -1.0f;
	s.TabCloseButtonMinWidthUnselected = 0.0f;
	s.ScrollbarSize = bUnreal ? 10.0f : 12.0f;
	s.ScrollbarPadding = 2.0f;
	s.GrabMinSize = 10.0f;
	s.DockingSeparatorSize = bUnreal ? 2.0f : 4.0f;
	s.DockingNodeHasCloseButton = false;
	s.WindowMenuButtonPosition = ImGuiDir_None;
	s.TreeLinesFlags = bUnreal ? ImGuiTreeNodeFlags_DrawLinesNone : ImGuiTreeNodeFlags_DrawLinesFull;
	s.TreeLinesSize = 1.0f;
	s.TreeLinesRounding = 2.0f;
	s.SeparatorTextBorderSize = 1.0f;
	s.SeparatorTextPadding = ImVec2( 6, 3 );

	const ImVec4 bg = MakeColor( palette.background );
	const ImVec4 panel = MakeColor( palette.panel );
	const ImVec4 recessed = MakeColor( palette.recessed );
	const ImVec4 control = MakeColor( palette.control );
	const ImVec4 hover = MakeColor( palette.hover );
	const ImVec4 border = MakeColor( palette.border );
	const ImVec4 accent = MakeColor( palette.accent );
	const ImVec4 selected = MakeColor( palette.selected );
	const ImVec4 text = MakeColor( palette.text );
	const ImVec4 disabled = MakeColor( palette.disabled );
	const ImVec4 pressed = Mix( control, accent, 0.35f );
	const ImVec4 transparent = ImVec4( 0, 0, 0, 0 );

	// Every ImGuiCol slot in the supplied version is explicitly assigned.
	ImVec4 *c = s.Colors;
	c[ImGuiCol_Text] = text;
	c[ImGuiCol_TextDisabled] = disabled;
	c[ImGuiCol_WindowBg] = panel;
	c[ImGuiCol_ChildBg] = panel;
	c[ImGuiCol_PopupBg] = control;
	c[ImGuiCol_Border] = border;
	c[ImGuiCol_BorderShadow] = transparent;
	c[ImGuiCol_FrameBg] = recessed;
	c[ImGuiCol_FrameBgHovered] = control;
	c[ImGuiCol_FrameBgActive] = hover;
	c[ImGuiCol_TitleBg] = bg;
	c[ImGuiCol_TitleBgActive] = panel;
	c[ImGuiCol_TitleBgCollapsed] = bg;
	c[ImGuiCol_MenuBarBg] = bg;
	c[ImGuiCol_ScrollbarBg] = recessed;
	c[ImGuiCol_ScrollbarGrab] = hover;
	c[ImGuiCol_ScrollbarGrabHovered] = Mix( hover, text, 0.15f );
	c[ImGuiCol_ScrollbarGrabActive] = Mix( hover, text, 0.30f );
	c[ImGuiCol_CheckMark] = bUnreal ? MakeColor( 0xFFFFFF ) : accent;
	c[ImGuiCol_CheckboxSelectedBg] = bUnreal ? accent : recessed;
	c[ImGuiCol_SliderGrab] = disabled;
	c[ImGuiCol_SliderGrabActive] = accent;
	c[ImGuiCol_Button] = control;
	c[ImGuiCol_ButtonHovered] = hover;
	c[ImGuiCol_ButtonActive] = pressed;
	c[ImGuiCol_Header] = selected;
	c[ImGuiCol_HeaderHovered] = hover;
	c[ImGuiCol_HeaderActive] = Mix( selected, accent, 0.35f );
	c[ImGuiCol_Separator] = border;
	c[ImGuiCol_SeparatorHovered] = accent;
	c[ImGuiCol_SeparatorActive] = accent;
	c[ImGuiCol_ResizeGrip] = transparent;
	c[ImGuiCol_ResizeGripHovered] = MakeColor( palette.accent, 0.55f );
	c[ImGuiCol_ResizeGripActive] = accent;
	c[ImGuiCol_InputTextCursor] = text;
	c[ImGuiCol_TabHovered] = hover;
	c[ImGuiCol_Tab] = bg;
	c[ImGuiCol_TabSelected] = panel;
	c[ImGuiCol_TabSelectedOverline] = accent;
	c[ImGuiCol_TabDimmed] = bg;
	c[ImGuiCol_TabDimmedSelected] = recessed;
	c[ImGuiCol_TabDimmedSelectedOverline] = Mix( panel, accent, 0.30f );
	c[ImGuiCol_DockingPreview] = MakeColor( palette.accent, 0.45f );
	c[ImGuiCol_DockingEmptyBg] = bg;
	c[ImGuiCol_PlotLines] = disabled;
	c[ImGuiCol_PlotLinesHovered] = accent;
	c[ImGuiCol_PlotHistogram] = accent;
	c[ImGuiCol_PlotHistogramHovered] = Mix( accent, text, 0.30f );
	c[ImGuiCol_TableHeaderBg] = control;
	c[ImGuiCol_TableBorderStrong] = border;
	c[ImGuiCol_TableBorderLight] = Mix( border, panel, 0.60f );
	c[ImGuiCol_TableRowBg] = transparent;
	c[ImGuiCol_TableRowBgAlt] = MakeColor( 0xFFFFFF, 0.025f );
	c[ImGuiCol_TextLink] = accent;
	c[ImGuiCol_TextSelectedBg] = MakeColor( palette.accent, 0.40f );
	c[ImGuiCol_TreeLines] = MakeColor( palette.disabled, 0.45f );
	c[ImGuiCol_DragDropTarget] = accent;
	c[ImGuiCol_DragDropTargetBg] = MakeColor( palette.accent, 0.12f );
	c[ImGuiCol_UnsavedMarker] = MakeColor( 0xE6B450 );
	c[ImGuiCol_NavCursor] = accent;
	c[ImGuiCol_NavWindowingHighlight] = MakeColor( palette.text, 0.70f );
	c[ImGuiCol_NavWindowingDimBg] = MakeColor( 0x000000, 0.45f );
	c[ImGuiCol_ModalWindowDimBg] = MakeColor( 0x000000, 0.60f );

	// Geometry scale only. Configure FontScaleDpi separately if needed.
	s.ScaleAllSizes( fScale );
}
}
