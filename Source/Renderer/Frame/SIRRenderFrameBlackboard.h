/*
===========================================================================
SIREngine MPLv2 Source Code
Copyright (C) 2023-2027 Noah Van Til

This Source Code Form is subject to the terms of the Mozilla Public
License, v. 2.0. If a copy of the MPL was not distributed with this
file, You can obtain one at https://mozilla.org/MPL/2.0/.

This software is provided "as is", without warranty of any kind,
express or implied, including but not limited to the warranties
of merchantability, fitness for a particular purpose and noninfringement.
===========================================================================
*/

#ifndef __SIR_RENDER_FRAME_BLACKBOARD_H__
#define __SIR_RENDER_FRAME_BLACKBOARD_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

constexpr uint32_t SIR_RENDER_BLACKBOARD_CAPACITY = 32;
constexpr uint32_t SIR_RENDER_BLACKBOARD_VALUE_BYTES = 64;

// Setup-only, caller-owned typed exchange. Values are copied in and out;
// the table never owns resources or exposes pointers to its internal storage.
// Separate blackboards permit repeated module instances and scoped composition.
class SIRRenderFrameBlackboard final
{
public:
	void clear( void ) noexcept
	{
		m_nEntries = 0;
	}

	template <typename T>
	bool put( const T& rValue ) noexcept;

	template <typename T>
	bool get( T *pValue ) const noexcept;

private:
	template <typename T>
	struct Type
	{
		static inline const uint8_t s_nTag = 0;
	};

	struct Entry
	{
		const void *m_pTag;
		uint8_t m_szValue[SIR_RENDER_BLACKBOARD_VALUE_BYTES];
	};

	Entry m_szEntries[SIR_RENDER_BLACKBOARD_CAPACITY];
	uint32_t m_nEntries = 0;
};

template <typename T>
bool SIRRenderFrameBlackboard::put( const T& rValue ) noexcept
{
	static_assert(
		std::is_trivially_copyable<T>::value && !std::is_array<T>::value && !std::is_pointer<T>::value, "Blackboard values must be copyable object records"
	);
	static_assert( sizeof( T ) <= SIR_RENDER_BLACKBOARD_VALUE_BYTES, "Blackboard value exceeds fixed capacity" );
	const void *pTag = &Type<T>::s_nTag;
	uint32_t i = 0;
	for ( ; i < m_nEntries; ++i ) {
		if ( m_szEntries[i].m_pTag == pTag ) {
			break;
		}
	}
	if ( i == SIR_RENDER_BLACKBOARD_CAPACITY ) {
		return false;
	}
	if ( i == m_nEntries ) {
		++m_nEntries;
	}
	m_szEntries[i].m_pTag = pTag;
	memcpy( m_szEntries[i].m_szValue, &rValue, sizeof( T ) );
	return true;
}

template <typename T>
bool SIRRenderFrameBlackboard::get( T *pValue ) const noexcept
{
	static_assert(
		std::is_trivially_copyable<T>::value && !std::is_array<T>::value && !std::is_pointer<T>::value, "Blackboard values must be copyable object records"
	);
	static_assert( sizeof( T ) <= SIR_RENDER_BLACKBOARD_VALUE_BYTES, "Blackboard value exceeds fixed capacity" );
	if ( !pValue ) {
		return false;
	}
	const void *pTag = &Type<T>::s_nTag;
	for ( uint32_t i = 0; i < m_nEntries; ++i ) {
		if ( m_szEntries[i].m_pTag == pTag ) {
			memcpy( pValue, m_szEntries[i].m_szValue, sizeof( T ) );
			return true;
		}
	}
	return false;
}

#endif // __SIR_RENDER_FRAME_BLACKBOARD_H__
