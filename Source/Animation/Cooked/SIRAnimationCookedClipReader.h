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

#ifndef __SIR_ANIMATION_COOKED_CLIP_READER_H__
#define __SIR_ANIMATION_COOKED_CLIP_READER_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include "SIRAnimationCooked.h"

// Borrowed, validated cooked clip reader. initialize() verifies the entire
// archive once; later reads require the same immutable GRDG-pinned bytes.
// The reader neither owns nor extends the source lifetime.
class SIRAnimationCookedClipReader
{
public:
	SIRAnimationCookedClipReader( void ) noexcept = default;

	SIRAnimationCookResult initialize( SIRAnimationCookSpan source, SIRAnimationCookAssetInfo *pInfo ) noexcept;
	SIRAnimationCookResult getTrackCount( uint32_t nBoneIndex, bool bPreferFine, uint32_t *pCount ) const noexcept;
	SIRAnimationCookResult readTrack( uint32_t nBoneIndex, bool bPreferFine, SIRAnimationCookTrackOutput *pOutput ) const noexcept;

protected:
private:
	SIRAnimationCookSpan m_Source{};
	uint32_t m_nTrackCount = 0;
	uint64_t m_nTrackOffset = 0;
};

#endif // __SIR_ANIMATION_COOKED_CLIP_READER_H__
