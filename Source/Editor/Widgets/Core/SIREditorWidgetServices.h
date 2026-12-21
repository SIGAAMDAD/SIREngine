/*
===========================================================================
SIREngine MPLv2 Source Code
Copyright (C) 2023-2027 Noah Van Til
===========================================================================
*/

#ifndef __SIR_EDITOR_WIDGET_SERVICES_H__
#define __SIR_EDITOR_WIDGET_SERVICES_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifndef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include "SIREditorWidgetTree.h"

enum class SIREditorThemePreset : uint32_t
{
	GodotClassic = 0,
	GodotNeutral,
	UnrealInspired
};
enum class SIREditorColorToken : uint32_t
{
	Background = 0,
	Panel,
	Recessed,
	Control,
	Hover,
	Border,
	Accent,
	Selected,
	Text,
	Disabled,
	Success,
	Warning,
	Error,
	Count
};

struct SIREditorColor
{
	float r;
	float g;
	float b;
	float a;
};

struct SIREditorThemeMetrics
{
	float fontPixels;
	float windowPadding;
	float controlPaddingX;
	float controlPaddingY;
	float itemSpacingX;
	float itemSpacingY;
	float controlRounding;
	float indentSpacing;
};

class SIREditorTheme
{
public:
	SIREditorTheme( void ) noexcept;
	bool apply( SIREditorThemePreset preset, float scale ) noexcept;
	SIREditorColor getColor( SIREditorColorToken token ) const noexcept;
	const SIREditorThemeMetrics& getMetrics( void ) const noexcept;
	float getScale( void ) const noexcept;

private:
	SIREditorColor m_Colors[static_cast<uint32_t>( SIREditorColorToken::Count )];
	SIREditorThemeMetrics m_Metrics;
	float m_fScale;
};

enum class SIREditorAnimationEasing : uint32_t
{
	Linear = 0,
	SmoothStep,
	EaseOut
};

struct SIREditorAnimationKey
{
	SIREditorWidgetHandle widget;
	uint64_t nSubcontrolKey;
	uint32_t nChannel;
};

struct SIREditorAnimationSpec
{
	float durationSeconds;
	SIREditorAnimationEasing easing;
};

struct SIREditorAnimationEntry
{
	SIREditorAnimationKey key;
	float fStart;
	float fCurrent;
	float fTarget;
	float fElapsed;
	float fDuration;
	uint64_t nLastSeenFrame;
	uint64_t nLastSampleFrame;
	SIREditorAnimationEasing eEasing;
	bool bOccupied;
};

class SIREditorAnimationStore
{
public:
	SIREditorAnimationStore( void ) noexcept;
	bool initialize( SIREditorAnimationEntry *pEntries, uint32_t capacity ) noexcept;
	void shutdown( void ) noexcept;
	void beginFrame( float deltaSeconds ) noexcept;
	float sample( const SIREditorAnimationKey& key, float target, const SIREditorAnimationSpec& spec ) noexcept;
	void removeWidget( SIREditorWidgetHandle widget ) noexcept;
	void sweep( void ) noexcept;
	uint32_t getActiveCount( void ) const noexcept;

private:
	bool sameKey( const SIREditorAnimationKey& left, const SIREditorAnimationKey& right ) const noexcept;
	SIREditorAnimationEntry *find( const SIREditorAnimationKey& key ) noexcept;
	SIREditorAnimationEntry *findFree( void ) noexcept;
	float evaluate( const SIREditorAnimationEntry& entry ) const noexcept;
	SIREditorAnimationEntry *m_pEntries;
	uint32_t m_nCapacity;
	uint32_t m_nActiveCount;
	uint64_t m_nFrame;
	float m_fDeltaSeconds;
};

#endif // __SIR_EDITOR_WIDGET_SERVICES_H__
