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

#include "SIRRenderVertexBuffer.h"

SIRRenderResult SIRRenderVertexBuffer::getVertexRange(
	uint64_t nFirstVertex,
	uint64_t nVertexCount,
	uint32_t nStride,
	SIRRenderBufferRange& rRange
) const noexcept
{
	if ( !nStride ) {
		return SIRRenderResult::InvalidArgument;
	}
	const uint64_t nCapacity = getSize() / nStride;
	if ( nFirstVertex > nCapacity || nVertexCount > nCapacity - nFirstVertex ) {
		return SIRRenderResult::InvalidArgument;
	}
	rRange = { nFirstVertex * nStride, nVertexCount * nStride };
	return SIRRenderResult::Success;
}
