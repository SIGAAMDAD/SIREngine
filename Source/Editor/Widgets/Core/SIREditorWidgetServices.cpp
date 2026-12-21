/*
===========================================================================
SIREngine MPLv2 Source Code
Copyright (C) 2023-2027 Noah Van Til
===========================================================================
*/

#include "SIREditorWidgetServices.h"

#include <math.h>

static SIREditorColor sirEditorColorFromRGB( uint32_t rgb, float alpha = 1.0f ) noexcept
{
	return { static_cast<float>( ( rgb >> 16 ) & 0xffu ) / 255.0f,
		static_cast<float>( ( rgb >> 8 ) & 0xffu ) / 255.0f,
		static_cast<float>( rgb & 0xffu ) / 255.0f,
		alpha };
}

SIREditorTheme::SIREditorTheme( void ) noexcept
	: m_Colors{},
	  m_Metrics{},
	  m_fScale( 1.0f )
{
	apply( SIREditorThemePreset::GodotClassic, 1.0f );
}

bool SIREditorTheme::apply( SIREditorThemePreset preset, float scale ) noexcept
{
	if ( !isfinite( scale ) || scale <= 0.0f || preset > SIREditorThemePreset::UnrealInspired ) {
		return false;
	}
	const bool bUnreal = preset == SIREditorThemePreset::UnrealInspired;
	const bool bClassic = preset == SIREditorThemePreset::GodotClassic;
	const uint32_t palette[10] = { bUnreal	  ? 0x171717u
								   : bClassic ? 0x242831u
											  : 0x202020u,
		bUnreal	   ? 0x262626u
		: bClassic ? 0x363D4Au
				   : 0x292929u,
		bUnreal	   ? 0x1A1A1Au
		: bClassic ? 0x292E38u
				   : 0x222222u,
		bUnreal	   ? 0x333333u
		: bClassic ? 0x414A59u
				   : 0x383838u,
		bUnreal	   ? 0x454545u
		: bClassic ? 0x505D70u
				   : 0x494949u,
		bUnreal	   ? 0x101010u
		: bClassic ? 0x20242Cu
				   : 0x191919u,
		bUnreal	   ? 0x0070E0u
		: bClassic ? 0x70BAFAu
				   : 0x569EFFu,
		bUnreal	   ? 0x164C80u
		: bClassic ? 0x3C5E80u
				   : 0x304F78u,
		bUnreal ? 0xD9D9D9u : 0xE0E3E8u,
		bUnreal	   ? 0x777777u
		: bClassic ? 0x7E8795u
				   : 0x808080u };
	for ( uint32_t i = 0; i < 10; ++i ) {
		m_Colors[i] = sirEditorColorFromRGB( palette[i] );
	}
	m_Colors[static_cast<uint32_t>( SIREditorColorToken::Success )] = sirEditorColorFromRGB( 0x62C370u );
	m_Colors[static_cast<uint32_t>( SIREditorColorToken::Warning )] = sirEditorColorFromRGB( 0xE6B450u );
	m_Colors[static_cast<uint32_t>( SIREditorColorToken::Error )] = sirEditorColorFromRGB( 0xE46A6A );
	m_fScale = scale;
	m_Metrics = { ( bUnreal ? 13.0f : 14.0f ) * scale,
		( bUnreal ? 6.0f : 8.0f ) * scale,
		6.0f * scale,
		( bUnreal ? 3.0f : 4.0f ) * scale,
		( bUnreal ? 6.0f : 8.0f ) * scale,
		4.0f * scale,
		( bUnreal ? 3.0f : 4.0f ) * scale,
		( bUnreal ? 16.0f : 18.0f ) * scale };
	return true;
}

SIREditorColor SIREditorTheme::getColor( SIREditorColorToken token ) const noexcept
{
	const uint32_t nIndex = static_cast<uint32_t>( token );
	return nIndex < static_cast<uint32_t>( SIREditorColorToken::Count ) ? m_Colors[nIndex] : SIREditorColor{ 0.0f, 0.0f, 0.0f, 0.0f };
}

const SIREditorThemeMetrics& SIREditorTheme::getMetrics( void ) const noexcept
{
	return m_Metrics;
}

float SIREditorTheme::getScale( void ) const noexcept
{
	return m_fScale;
}

SIREditorAnimationStore::SIREditorAnimationStore( void ) noexcept
	: m_pEntries( nullptr ),
	  m_nCapacity( 0 ),
	  m_nActiveCount( 0 ),
	  m_nFrame( 0 ),
	  m_fDeltaSeconds( 0.0f )
{
}

bool SIREditorAnimationStore::initialize( SIREditorAnimationEntry *entries, uint32_t capacity ) noexcept
{
	if ( m_pEntries != nullptr || entries == nullptr || capacity == 0 ) {
		return false;
	}
	m_pEntries = entries;
	m_nCapacity = capacity;
	m_nActiveCount = 0;
	m_nFrame = 0;
	m_fDeltaSeconds = 0.0f;
	for ( uint32_t i = 0; i < capacity; ++i ) {
		m_pEntries[i] = {};
	}
	return true;
}

void SIREditorAnimationStore::shutdown( void ) noexcept
{
	if ( m_pEntries != nullptr ) {
		for ( uint32_t i = 0; i < m_nCapacity; ++i ) {
			m_pEntries[i] = {};
		}
	}
	m_pEntries = nullptr;
	m_nCapacity = 0;
	m_nActiveCount = 0;
	m_nFrame = 0;
	m_fDeltaSeconds = 0.0f;
}

void SIREditorAnimationStore::beginFrame( float deltaSeconds ) noexcept
{
	if ( m_pEntries == nullptr ) {
		return;
	}
	if ( m_nFrame == UINT64_MAX ) {
		m_nFrame = 1;
		for ( uint32_t i = 0; i < m_nCapacity; ++i ) {
			if ( m_pEntries[i].bOccupied ) {
				m_pEntries[i].nLastSeenFrame = 0;
				m_pEntries[i].nLastSampleFrame = 0;
			}
		}
	} else {
		++m_nFrame;
	}
	m_fDeltaSeconds = isfinite( deltaSeconds ) && deltaSeconds > 0.0f ? deltaSeconds : 0.0f;
	for ( uint32_t i = 0; i < m_nCapacity; ++i ) {
		SIREditorAnimationEntry *entry = m_pEntries + i;
		if ( entry->bOccupied && entry->fCurrent != entry->fTarget ) {
			const float fRemaining = entry->fDuration - entry->fElapsed;
			entry->fElapsed = m_fDeltaSeconds >= fRemaining ? entry->fDuration : entry->fElapsed + m_fDeltaSeconds;
			entry->fCurrent = evaluate( *entry );
		}
	}
}

float SIREditorAnimationStore::sample( const SIREditorAnimationKey& key, float target, const SIREditorAnimationSpec& spec ) noexcept
{
	if ( !isfinite( target ) ) {
		target = 0.0f;
	}
	SIREditorAnimationEntry *entry = find( key );
	if ( entry == nullptr ) {
		entry = findFree();
		if ( entry == nullptr ) {
			return target;
		}
		entry->key = key;
		entry->fStart = target;
		entry->fCurrent = target;
		entry->fTarget = target;
		entry->fElapsed = 0.0f;
		entry->fDuration = 0.0f;
		entry->eEasing = spec.easing;
		entry->bOccupied = true;
		++m_nActiveCount;
	}
	entry->nLastSeenFrame = m_nFrame;
	if ( entry->nLastSampleFrame == m_nFrame ) {
		if ( entry->fTarget != target ) {
			entry->fStart = entry->fCurrent;
			entry->fTarget = target;
			entry->fElapsed = 0.0f;
			entry->fDuration = isfinite( spec.durationSeconds ) && spec.durationSeconds > 0.0f ? spec.durationSeconds : 0.0f;
			entry->eEasing = spec.easing;
			if ( entry->fDuration == 0.0f ) {
				entry->fCurrent = target;
			}
		}
		return entry->fCurrent;
	}
	entry->nLastSampleFrame = m_nFrame;
	if ( entry->fTarget != target ) {
		entry->fStart = entry->fCurrent;
		entry->fTarget = target;
		entry->fElapsed = 0.0f;
		entry->fDuration = isfinite( spec.durationSeconds ) && spec.durationSeconds > 0.0f ? spec.durationSeconds : 0.0f;
		entry->eEasing = spec.easing;
		if ( entry->fDuration == 0.0f ) {
			entry->fCurrent = target;
		}
	}
	return entry->fCurrent;
}

void SIREditorAnimationStore::removeWidget( SIREditorWidgetHandle widget ) noexcept
{
	if ( m_pEntries == nullptr ) {
		return;
	}
	for ( uint32_t i = 0; i < m_nCapacity; ++i ) {
		SIREditorAnimationEntry *entry = m_pEntries + i;
		if ( entry->bOccupied && entry->key.widget.nSlot == widget.nSlot && entry->key.widget.nGeneration == widget.nGeneration ) {
			entry->bOccupied = false;
			--m_nActiveCount;
		}
	}
}

void SIREditorAnimationStore::sweep( void ) noexcept
{
	if ( m_pEntries == nullptr ) {
		return;
	}
	for ( uint32_t i = 0; i < m_nCapacity; ++i ) {
		SIREditorAnimationEntry *entry = m_pEntries + i;
		if ( entry->bOccupied && entry->fCurrent == entry->fTarget && entry->nLastSeenFrame + 1 < m_nFrame ) {
			entry->bOccupied = false;
			--m_nActiveCount;
		}
	}
}

uint32_t SIREditorAnimationStore::getActiveCount( void ) const noexcept
{
	return m_nActiveCount;
}

bool SIREditorAnimationStore::sameKey( const SIREditorAnimationKey& left, const SIREditorAnimationKey& right ) const noexcept
{
	return left.widget.nSlot == right.widget.nSlot && left.widget.nGeneration == right.widget.nGeneration && left.nSubcontrolKey == right.nSubcontrolKey &&
		   left.nChannel == right.nChannel;
}

SIREditorAnimationEntry *SIREditorAnimationStore::find( const SIREditorAnimationKey& key ) noexcept
{
	for ( uint32_t i = 0; i < m_nCapacity; ++i ) {
		if ( m_pEntries[i].bOccupied && sameKey( m_pEntries[i].key, key ) ) {
			return m_pEntries + i;
		}
	}
	return nullptr;
}

SIREditorAnimationEntry *SIREditorAnimationStore::findFree( void ) noexcept
{
	for ( uint32_t i = 0; i < m_nCapacity; ++i ) {
		if ( !m_pEntries[i].bOccupied ) {
			return m_pEntries + i;
		}
	}
	return nullptr;
}

float SIREditorAnimationStore::evaluate( const SIREditorAnimationEntry& entry ) const noexcept
{
	if ( entry.fDuration <= 0.0f ) {
		return entry.fTarget;
	}
	float t = entry.fElapsed / entry.fDuration;
	if ( t < 0.0f ) {
		t = 0.0f;
	}
	if ( t > 1.0f ) {
		t = 1.0f;
	}
	if ( entry.eEasing == SIREditorAnimationEasing::SmoothStep ) {
		t = t * t * ( 3.0f - 2.0f * t );
	} else if ( entry.eEasing == SIREditorAnimationEasing::EaseOut ) {
		const float inverse = 1.0f - t;
		t = 1.0f - inverse * inverse;
	}
	return entry.fStart * ( 1.0f - t ) + entry.fTarget * t;
}
