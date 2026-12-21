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

#ifndef __SIR_COOKEDMEMORYVIEW_H__
#define __SIR_COOKEDMEMORYVIEW_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Base/SIRSpan.h>

struct SIRCookedMemoryRange
{
	uint32_t nOffset;
	uint32_t nBytes;
	uint32_t nAlignment;
};

// Immutable byte view; the resource owner controls mapping and lifetime.
// Does not construct C++ objects in serialized storage or own a mapping.
class SIRCookedMemoryView
{
public:
	bool tryBind( const void *pBase, uint32_t nBytes, const SIRCookedMemoryRange *pRanges, uint32_t nCount ) noexcept;
	SIRSpan<const uint8_t> resolve( const SIRCookedMemoryRange& rRange ) const noexcept;
	void reset( void ) noexcept;

private:
	const uint8_t *m_pBase = nullptr;
	uint32_t m_nBytes = 0;
};

inline bool SIRCookedMemoryView::tryBind( const void *pBase, uint32_t nBytes, const SIRCookedMemoryRange *pRanges, uint32_t nCount ) noexcept
{
	if ( pBase == nullptr || nBytes == 0 || ( nCount != 0 && pRanges == nullptr ) ) {
		return false;
	}
	SIRCookedMemoryView candidate;
	candidate.m_pBase = static_cast<const uint8_t *>( pBase );
	candidate.m_nBytes = nBytes;
	for ( uint32_t i = 0; i < nCount; ++i ) {
		if ( candidate.resolve( pRanges[i] ).size() == 0 ) {
			return false;
		}
	}
	*this = candidate;
	return true;
}

inline SIRSpan<const uint8_t> SIRCookedMemoryView::resolve( const SIRCookedMemoryRange& rRange ) const noexcept
{
	if ( m_pBase == nullptr || rRange.nBytes == 0 || rRange.nOffset > m_nBytes ) {
		return {};
	}
	if ( rRange.nBytes > m_nBytes - rRange.nOffset || rRange.nAlignment == 0 || ( rRange.nAlignment & ( rRange.nAlignment - 1 ) ) != 0 ) {
		return {};
	}
	const uintptr_t nBase = reinterpret_cast<uintptr_t>( m_pBase );
	if ( rRange.nOffset > UINTPTR_MAX - nBase ) {
		return {};
	}
	const uintptr_t nAddress = nBase + rRange.nOffset;
	if ( ( nAddress & ( rRange.nAlignment - 1 ) ) != 0 || rRange.nBytes > UINTPTR_MAX - nAddress ) {
		return {};
	}
	return SIRSpan<const uint8_t>( m_pBase + rRange.nOffset, rRange.nBytes );
}

inline void SIRCookedMemoryView::reset( void ) noexcept
{
	m_pBase = nullptr;
	m_nBytes = 0;
}

#endif // __SIR_COOKEDMEMORYVIEW_H__
