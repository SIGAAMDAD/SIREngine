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

#include "SIRRenderIndexBuffer.h"
#include <Core/Memory/SIRStorageMath.h>
#include <string.h>

uint32_t SIRRenderIndexBuffer::getIndexStride( SIRRenderIndexType eType ) noexcept
{
	switch ( eType ) {
	case SIRRenderIndexType::UInt8:
		return 1;
	case SIRRenderIndexType::UInt16:
		return 2;
	case SIRRenderIndexType::UInt32:
		return 4;
	default:
		return 0;
	}
}

// Index bytes use the little-endian representation on the supported platforms; no unaligned loads.
static uint32_t sirRenderReadIndex( const uint8_t *pData, uint32_t nWidth ) noexcept
{
	uint32_t nIndex = 0;
	for ( uint32_t i = 0; i < nWidth; ++i ) {
		nIndex |= static_cast<uint32_t>( pData[i] ) << ( i * 8U );
	}
	return nIndex;
}

// Prevalidate the entire source before writing anything. No truncation/wrap is legal.
// Restart markers must be split BEFORE conversion. Caller guarantees shader-visible identity and
// topology/flat-shading behavior are preserved; data must be authoritative and CPU-accessible.
SIRRenderResult SIRRenderIndexBuffer::convertIndices(
	SIRRenderMutableByteView dst,
	SIRRenderByteView src,
	const SIRRenderIndexBuffer::SIRRenderIndexConversion& rConversion
) noexcept
{
	const uint32_t nSourceWidth = getIndexStride( rConversion.eSource );
	const uint32_t nDestinationWidth = getIndexStride( rConversion.eDestination );
	if ( nSourceWidth == 0 || nDestinationWidth == 0 ) {
		return SIRRenderResult::InvalidArgument;
	}
	if ( !dst.isValid() || !src.isValid() || !areHostViewsDisjoint( dst, src ) ) {
		return SIRRenderResult::InvalidArgument;
	}
	if ( static_cast<uint64_t>( rConversion.nCount ) * nSourceWidth > src.nSizeBytes ||
		 static_cast<uint64_t>( rConversion.nCount ) * nDestinationWidth > dst.nSizeBytes ) {
		return SIRRenderResult::InvalidArgument;
	}
	const uint64_t nMaximum = nDestinationWidth == 4 ? UINT32_MAX : ( 1ULL << ( nDestinationWidth * 8U ) ) - 1U;
	const uint8_t *pSource = static_cast<const uint8_t *>( src.pData );
	uint8_t *pDestination = static_cast<uint8_t *>( dst.pData );
	for ( uint64_t i = 0; i < rConversion.nCount; ++i ) {
		const int64_t nIndex = static_cast<int64_t>( sirRenderReadIndex( pSource + i * nSourceWidth, nSourceWidth ) ) + rConversion.nBaseVertex;
		if ( nIndex < 0 || static_cast<uint64_t>( nIndex ) > nMaximum ) {
			return SIRRenderResult::Unsupported;
		}
	}
	for ( uint64_t i = 0; i < rConversion.nCount; ++i ) {
		const uint32_t nIndex =
			static_cast<uint32_t>( static_cast<int64_t>( sirRenderReadIndex( pSource + i * nSourceWidth, nSourceWidth ) ) + rConversion.nBaseVertex );
		for ( uint32_t j = 0; j < nDestinationWidth; ++j ) {
			pDestination[i * nDestinationWidth + j] = static_cast<uint8_t>( nIndex >> ( j * 8U ) );
		}
	}
	return SIRRenderResult::Success;
}

// Find nonempty runs between restart markers. Empty/short runs and draw splitting must be
// handled according to the actual topology and observable shader/stream-output behavior.
// Output runs must not overlap the input array. On insufficient capacity no output is modified.
SIRRenderResult SIRRenderIndexBuffer::splitRestart(
	SIRRenderByteView src,
	SIRRenderIndexType eType,
	uint32_t nRestart,
	SIRRenderMutableByteView output
) noexcept
{
	const uint32_t nWidth = getIndexStride( eType );
	if ( nWidth == 0 || !src.isValid() || !output.isValid() ) {
		return SIRRenderResult::InvalidArgument;
	}
	if ( src.nSizeBytes % nWidth != 0 || src.nSizeBytes / nWidth > UINT32_MAX || !areHostViewsDisjoint( output, src ) ) {
		return SIRRenderResult::InvalidArgument;
	}
	if ( nWidth < 4 && nRestart >= ( 1U << ( nWidth * 8U ) ) ) {
		return SIRRenderResult::InvalidArgument;
	}
	const uint32_t nCount = static_cast<uint32_t>( src.nSizeBytes / nWidth );
	const uint8_t *pSource = static_cast<const uint8_t *>( src.pData );
	uint64_t nRuns = 0;
	bool bInside = false;
	for ( uint64_t i = 0; i < nCount; ++i ) {
		const bool bValue = sirRenderReadIndex( pSource + i * nWidth, nWidth ) != nRestart;
		if ( bValue && !bInside ) {
			++nRuns;
		}
		bInside = bValue;
	}
	if ( nRuns * sizeof( SIRRenderIndexBuffer::SIRRenderIndexRun ) != output.nSizeBytes ) {
		return SIRRenderResult::CapacityExceeded; // Exact destination length prevents stale extra runs.
	}
	uint64_t nStart = 0;
	uint64_t nWritten = 0;
	for ( uint64_t i = 0; i <= nCount; ++i ) {
		const bool bBoundary = i == nCount || sirRenderReadIndex( pSource + i * nWidth, nWidth ) == nRestart;
		if ( !bBoundary ) {
			continue;
		}
		if ( i > nStart ) {
			const SIRRenderIndexBuffer::SIRRenderIndexRun run{ static_cast<uint32_t>( nStart ), static_cast<uint32_t>( i - nStart ) };
			memcpy( static_cast<uint8_t *>( output.pData ) + nWritten * sizeof( run ), &run, sizeof( run ) );
			++nWritten;
		}
		nStart = i + 1;
	}
	return SIRRenderResult::Success;
}

// Convert an indexed fan to list triangles with the original center and winding.
// This is only a geometry rewrite, not proof of equivalent shader side effects or provoking rules.
SIRRenderResult SIRRenderIndexBuffer::expandTriangleFan( SIRRenderMutableByteView dst, SIRRenderByteView src, SIRRenderIndexType eType ) noexcept
{
	const uint32_t nWidth = getIndexStride( eType );
	if ( nWidth == 0 || !dst.isValid() || !src.isValid() ) {
		return SIRRenderResult::InvalidArgument;
	}
	if ( src.nSizeBytes % nWidth != 0 || !areHostViewsDisjoint( dst, src ) ) {
		return SIRRenderResult::InvalidArgument;
	}
	const uint64_t nCount = src.nSizeBytes / nWidth;
	size_t nBytes = 0;
	if ( nCount > 2 && !SIRStorageMath::checkedMultiply( static_cast<size_t>( nCount - 2 ), 3U * nWidth, &nBytes ) ) {
		return SIRRenderResult::CapacityExceeded;
	}
	if ( dst.nSizeBytes != nBytes ) {
		return SIRRenderResult::CapacityExceeded;
	}
	const uint8_t *pSource = static_cast<const uint8_t *>( src.pData );
	uint8_t *pDestination = static_cast<uint8_t *>( dst.pData );
	for ( uint64_t i = 2; i < nCount; ++i ) {
		uint8_t *pTriangle = pDestination + ( i - 2 ) * 3U * nWidth;
		memcpy( pTriangle, pSource, nWidth );
		memcpy( pTriangle + nWidth, pSource + ( i - 1 ) * nWidth, nWidth );
		memcpy( pTriangle + 2U * nWidth, pSource + i * nWidth, nWidth );
	}
	return SIRRenderResult::Success;
}

SIRRenderResult SIRRenderIndexBuffer::getIndexRange( uint64_t nFirstIndex, uint64_t nCount, SIRRenderBufferRange& rRange ) const noexcept
{
	if ( !m_nIndexStride || nFirstIndex > getIndexCount() || nCount > getIndexCount() - nFirstIndex ) {
		return SIRRenderResult::InvalidArgument;
	}
	rRange = { nFirstIndex * m_nIndexStride, nCount * m_nIndexStride };
	return SIRRenderResult::Success;
}
