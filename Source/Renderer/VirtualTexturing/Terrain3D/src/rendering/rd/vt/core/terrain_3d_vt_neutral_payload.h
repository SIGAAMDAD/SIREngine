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

#ifndef __SIR_TERRAIN_3D_VT_NEUTRAL_PAYLOAD_H__
#define __SIR_TERRAIN_3D_VT_NEUTRAL_PAYLOAD_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <stddef.h>
#include <stdint.h>
#include <string.h>

// The caller supplies a nonempty neutral tile and a nonempty destination.
// Keep this CPU operation independent of RenderingDevice so it can be measured.
inline void t3d_vt_repeat_neutral_payload_cold( uint8_t *const pDestination, const size_t nBytes, const uint8_t *const pPattern, const size_t nPatternBytes )
{
	size_t nFilled = nBytes < nPatternBytes ? nBytes : nPatternBytes;
	memcpy( pDestination, pPattern, nFilled );
	while ( nFilled < nBytes ) {
		const size_t nRemaining = nBytes - nFilled;
		const size_t nCopyBytes = nFilled < nRemaining ? nFilled : nRemaining;
		memcpy( pDestination + nFilled, pDestination, nCopyBytes );
		nFilled += nCopyBytes;
	}
}

#endif // __SIR_TERRAIN_3D_VT_NEUTRAL_PAYLOAD_H__
