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

#ifndef __SIR_RENDER_PORTABLE_OPERATIONS_H__
#define __SIR_RENDER_PORTABLE_OPERATIONS_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include "../../Common/Types/SIRRenderExtensionValidation.h"
#include <string.h>

// Reference CPU lowerings. All byte views must be readable/writable for their declared size.
// The native backend must synchronize, capture data and publish updates at the proper execution
// point. These helpers never claim to synchronize or operate on device-only memory.
[[nodiscard]] constexpr bool sirRenderRangeFits( uint64_t nCapacity, const SIRRenderBufferRange& rRange ) noexcept
{
	return rRange.nOffsetBytes <= nCapacity && rRange.nSizeBytes <= nCapacity - rRange.nOffsetBytes;
}

[[nodiscard]] constexpr bool sirRenderCheckedMultiply( uint64_t a, uint64_t b, uint64_t& rResult ) noexcept
{
	if ( b != 0 && a > UINT64_MAX / b ) {
		return false;
	}
	rResult = a * b;
	return true;
}

// Logical suballocations require checked arithmetic for every alignment, including non-powers of two.
[[nodiscard]] constexpr bool sirRenderAlignRange( uint64_t nOffset, uint64_t nAlignment, uint64_t& rAligned ) noexcept
{
	if ( nAlignment == 0 ) {
		return false;
	}
	const uint64_t nRemainder = nOffset % nAlignment;
	const uint64_t nPadding = nRemainder == 0 ? 0 : nAlignment - nRemainder;
	if ( nOffset > UINT64_MAX - nPadding ) {
		return false;
	}
	rAligned = nOffset + nPadding;
	return true;
}

[[nodiscard]] inline bool sirRenderValidBytes( SIRRenderByteView bytes ) noexcept
{
	return bytes.nSizeBytes <= SIZE_MAX && ( bytes.pData != nullptr || bytes.nSizeBytes == 0 );
}

[[nodiscard]] inline bool sirRenderValidBytes( SIRRenderMutableByteView bytes ) noexcept
{
	return bytes.nSizeBytes <= SIZE_MAX && ( bytes.pData != nullptr || bytes.nSizeBytes == 0 );
}

// Preserve overlapping logical buffer copies with memmove. Only CPU-visible snapshots.
[[nodiscard]] inline SIRRenderResult sirRenderCopyBytes(
	SIRRenderMutableByteView dst,
	SIRRenderByteView src,
	uint64_t nDestinationOffset,
	const SIRRenderBufferRange& rSource
) noexcept
{
	const SIRRenderBufferRange destination{ nDestinationOffset, rSource.nSizeBytes };
	if ( !sirRenderValidBytes( dst ) || !sirRenderValidBytes( src ) || !sirRenderRangeFits( src.nSizeBytes, rSource ) ) {
		return SIRRenderResult::InvalidArgument;
	}
	if ( !sirRenderRangeFits( dst.nSizeBytes, destination ) ) {
		return SIRRenderResult::InvalidArgument;
	}
	if ( rSource.nSizeBytes != 0 ) {
		memmove(
			static_cast<uint8_t *>( dst.pData ) + nDestinationOffset,
			static_cast<const uint8_t *>( src.pData ) + rSource.nOffsetBytes,
			static_cast<size_t>( rSource.nSizeBytes )
		);
	}
	return SIRRenderResult::Success;
}

// Exact 32-bit repeated pattern encoded little endian, including a trailing partial pattern.
// The GPU-native fill path may impose stronger offset/size restrictions; use staged upload otherwise.
[[nodiscard]] inline SIRRenderResult sirRenderFillBytes( SIRRenderMutableByteView dst, const SIRRenderBufferRange& rRange, uint32_t nPattern ) noexcept
{
	if ( !sirRenderValidBytes( dst ) || !sirRenderRangeFits( dst.nSizeBytes, rRange ) ) {
		return SIRRenderResult::InvalidArgument;
	}
	if ( rRange.nSizeBytes == 0 ) {
		return SIRRenderResult::Success;
	}
	uint8_t *pData = static_cast<uint8_t *>( dst.pData ) + rRange.nOffsetBytes;
	for ( uint64_t i = 0; i < rRange.nSizeBytes; ++i ) {
		pData[i] = static_cast<uint8_t>( nPattern >> ( ( i & 3U ) * 8U ) );
	}
	return SIRRenderResult::Success;
}

// An exact padded row/vertex-record transfer; source and destination must be disjoint.
// Padding is never read or overwritten. Use a separate scratch allocation for overlapping data.
struct SIRRenderStridedCopy
{
	uint64_t nSourceOffset;
	uint64_t nDestinationOffset;
	uint64_t nSourceStride;
	uint64_t nDestinationStride;
	uint64_t nElementBytes;
	uint64_t nElementCount;
};

[[nodiscard]] inline bool sirRenderStridedRangeFits( uint64_t nCapacity, uint64_t nOffset, uint64_t nStride, const SIRRenderStridedCopy& rCopy ) noexcept
{
	if ( rCopy.nElementCount == 0 ) {
		return nOffset <= nCapacity;
	}
	if ( rCopy.nElementBytes == 0 || nStride < rCopy.nElementBytes || nOffset > nCapacity ) {
		return false;
	}
	uint64_t nLast = 0;
	if ( !sirRenderCheckedMultiply( rCopy.nElementCount - 1, nStride, nLast ) ) {
		return false;
	}
	return nLast <= nCapacity - nOffset && rCopy.nElementBytes <= nCapacity - nOffset - nLast;
}

[[nodiscard]] inline bool sirRenderByteViewsDisjoint( SIRRenderMutableByteView dst, SIRRenderByteView src ) noexcept
{
	if ( dst.nSizeBytes == 0 || src.nSizeBytes == 0 ) {
		return true;
	}
	const uintptr_t nDst = reinterpret_cast<uintptr_t>( dst.pData );
	const uintptr_t nSrc = reinterpret_cast<uintptr_t>( src.pData );
	return nDst >= nSrc ? nDst - nSrc >= src.nSizeBytes : nSrc - nDst >= dst.nSizeBytes;
}

[[nodiscard]] inline SIRRenderResult sirRenderCopyStrided( SIRRenderMutableByteView dst, SIRRenderByteView src, const SIRRenderStridedCopy& rCopy ) noexcept
{
	if ( !sirRenderValidBytes( dst ) || !sirRenderValidBytes( src ) || !sirRenderByteViewsDisjoint( dst, src ) ) {
		return SIRRenderResult::InvalidArgument;
	}
	if ( !sirRenderStridedRangeFits( src.nSizeBytes, rCopy.nSourceOffset, rCopy.nSourceStride, rCopy ) ||
		 !sirRenderStridedRangeFits( dst.nSizeBytes, rCopy.nDestinationOffset, rCopy.nDestinationStride, rCopy ) ) {
		return SIRRenderResult::InvalidArgument;
	}
	for ( uint64_t i = 0; i < rCopy.nElementCount; ++i ) {
		memcpy(
			static_cast<uint8_t *>( dst.pData ) + rCopy.nDestinationOffset + i * rCopy.nDestinationStride,
			static_cast<const uint8_t *>( src.pData ) + rCopy.nSourceOffset + i * rCopy.nSourceStride,
			static_cast<size_t>( rCopy.nElementBytes )
		);
	}
	return SIRRenderResult::Success;
}

[[nodiscard]] constexpr uint32_t sirRenderIndexBytes( SIRRenderIndexType eType ) noexcept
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
[[nodiscard]] inline uint32_t sirRenderReadIndex( const uint8_t *pData, uint32_t nWidth ) noexcept
{
	uint32_t nIndex = 0;
	for ( uint32_t i = 0; i < nWidth; ++i ) {
		nIndex |= static_cast<uint32_t>( pData[i] ) << ( i * 8U );
	}
	return nIndex;
}

struct SIRRenderIndexConversion
{
	SIRRenderIndexType eSource;
	SIRRenderIndexType eDestination;
	uint32_t nCount;
	int32_t nBaseVertex;
};

// Prevalidate the entire source before writing anything. No truncation/wrap is legal.
// Restart markers must be split BEFORE conversion. Caller guarantees shader-visible identity and
// topology/flat-shading behavior are preserved; data must be authoritative and CPU-accessible.
[[nodiscard]] inline SIRRenderResult sirRenderConvertIndices(
	SIRRenderMutableByteView dst,
	SIRRenderByteView src,
	const SIRRenderIndexConversion& rConversion
) noexcept
{
	const uint32_t nSourceWidth = sirRenderIndexBytes( rConversion.eSource );
	const uint32_t nDestinationWidth = sirRenderIndexBytes( rConversion.eDestination );
	if ( nSourceWidth == 0 || nDestinationWidth == 0 ) {
		return SIRRenderResult::InvalidArgument;
	}
	if ( !sirRenderValidBytes( dst ) || !sirRenderValidBytes( src ) || !sirRenderByteViewsDisjoint( dst, src ) ) {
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

struct SIRRenderIndexRun
{
	uint32_t nFirstIndex;
	uint32_t nIndexCount;
};

// Find nonempty runs between restart markers. Empty/short runs and draw splitting must be
// handled according to the actual topology and observable shader/stream-output behavior.
// Output runs must not overlap the input array. On insufficient capacity no output is modified.
[[nodiscard]] inline SIRRenderResult sirRenderSplitRestart(
	SIRRenderByteView src,
	SIRRenderIndexType eType,
	uint32_t nRestart,
	SIRRenderMutableByteView output
) noexcept
{
	const uint32_t nWidth = sirRenderIndexBytes( eType );
	if ( nWidth == 0 || !sirRenderValidBytes( src ) || !sirRenderValidBytes( output ) ) {
		return SIRRenderResult::InvalidArgument;
	}
	if ( src.nSizeBytes % nWidth != 0 || src.nSizeBytes / nWidth > UINT32_MAX || !sirRenderByteViewsDisjoint( output, src ) ) {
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
	if ( nRuns * sizeof( SIRRenderIndexRun ) != output.nSizeBytes ) {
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
			const SIRRenderIndexRun run{ static_cast<uint32_t>( nStart ), static_cast<uint32_t>( i - nStart ) };
			memcpy( static_cast<uint8_t *>( output.pData ) + nWritten * sizeof( run ), &run, sizeof( run ) );
			++nWritten;
		}
		nStart = i + 1;
	}
	return SIRRenderResult::Success;
}

// Convert an indexed fan to list triangles with the original center and winding.
// This is only a geometry rewrite, not proof of equivalent shader side effects or provoking rules.
[[nodiscard]] inline SIRRenderResult sirRenderExpandTriangleFan( SIRRenderMutableByteView dst, SIRRenderByteView src, SIRRenderIndexType eType ) noexcept
{
	const uint32_t nWidth = sirRenderIndexBytes( eType );
	if ( nWidth == 0 || !sirRenderValidBytes( dst ) || !sirRenderValidBytes( src ) ) {
		return SIRRenderResult::InvalidArgument;
	}
	if ( src.nSizeBytes % nWidth != 0 || !sirRenderByteViewsDisjoint( dst, src ) ) {
		return SIRRenderResult::InvalidArgument;
	}
	const uint64_t nCount = src.nSizeBytes / nWidth;
	uint64_t nBytes = 0;
	if ( nCount > 2 && !sirRenderCheckedMultiply( nCount - 2, 3U * nWidth, nBytes ) ) {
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

// Common usage masks are not a capability certificate. Query actual format/backing/profile support.
// The three optional usage nodes are independently validated before the backend consumes them.
[[nodiscard]] inline SIRRenderResult sirRenderResolveBufferUsage( const SIRRenderBufferDesc& rDesc, SIRRenderBufferUsage& rUsage ) noexcept
{
	const SIRRenderResult eResult = sirValidateRenderExtensions( SIRRenderExtensionParent::BufferDesc, rDesc.extensions );
	if ( eResult != SIRRenderResult::Success ) {
		return eResult;
	}
	if ( ( rDesc.eUsage & ~SIR_RENDER_COMMON_BUFFER_USAGE ) != SIRRenderBufferUsage::None ) {
		return SIRRenderResult::InvalidArgument;
	}
	SIRRenderBufferUsage eUsage = rDesc.eUsage;
	const SIRRenderExtensionHeader *pNode = rDesc.extensions.pNext;
	while ( pNode != nullptr ) {
		SIRRenderBufferUsage eExtra = SIRRenderBufferUsage::None;
		SIRRenderBufferUsage eAllowed = SIRRenderBufferUsage::None;
		switch ( pNode->eType ) {
		case SIRRenderExtensionType::BufferUsage:
			eExtra = reinterpret_cast<const SIRRenderBufferUsageExtension *>( pNode )->eAdditionalUsage;
			eAllowed = SIRRenderBufferUsage::QueryResults | SIRRenderBufferUsage::PixelTransfer;
			break;
		case SIRRenderExtensionType::ProgrammableBufferUsage:
			eExtra = reinterpret_cast<const SIRRenderProgrammableBufferUsageExtension *>( pNode )->eAdditionalUsage;
			eAllowed = SIRRenderBufferUsage::Uniform | SIRRenderBufferUsage::Storage | SIRRenderBufferUsage::Texel | SIRRenderBufferUsage::Indirect |
					   SIRRenderBufferUsage::StreamOutput | SIRRenderBufferUsage::Predication | SIRRenderBufferUsage::Counter;
			break;
		case SIRRenderExtensionType::AdvancedBufferUsage:
			eExtra = reinterpret_cast<const SIRRenderAdvancedBufferUsageExtension *>( pNode )->eAdditionalUsage;
			eAllowed = SIRRenderBufferUsage::AccelerationStructure | SIRRenderBufferUsage::AccelerationScratch | SIRRenderBufferUsage::ShaderTable |
					   SIRRenderBufferUsage::DeviceAddress;
			break;
		default:
			break;
		}
		if ( ( eExtra & ~eAllowed ) != SIRRenderBufferUsage::None || ( eExtra & eUsage ) != SIRRenderBufferUsage::None ) {
			return SIRRenderResult::InvalidArgument;
		}
		eUsage |= eExtra;
		pNode = pNode->pNext;
	}
	rUsage = eUsage;
	return SIRRenderResult::Success;
}

[[nodiscard]] inline SIRRenderResult sirRenderResolveTextureUsage( const SIRRenderTextureDesc& rDesc, SIRRenderTextureUsage& rUsage ) noexcept
{
	const SIRRenderResult eResult = sirValidateRenderExtensions( SIRRenderExtensionParent::TextureDesc, rDesc.extensions );
	if ( eResult != SIRRenderResult::Success ) {
		return eResult;
	}
	if ( ( rDesc.eUsage & ~SIR_RENDER_COMMON_TEXTURE_USAGE ) != SIRRenderTextureUsage::None ) {
		return SIRRenderResult::InvalidArgument;
	}
	SIRRenderTextureUsage eUsage = rDesc.eUsage;
	for ( const SIRRenderExtensionHeader *pNode = rDesc.extensions.pNext; pNode != nullptr; pNode = pNode->pNext ) {
		SIRRenderTextureUsage eExtra = SIRRenderTextureUsage::None;
		SIRRenderTextureUsage eAllowed = SIRRenderTextureUsage::None;
		switch ( pNode->eType ) {
		case SIRRenderExtensionType::TextureUsage:
			eExtra = reinterpret_cast<const SIRRenderTextureUsageExtension *>( pNode )->eAdditionalUsage;
			eAllowed = SIRRenderTextureUsage::ColorAttachment | SIRRenderTextureUsage::DepthStencilAttachment | SIRRenderTextureUsage::ResolveSource |
					   SIRRenderTextureUsage::ResolveDestination | SIRRenderTextureUsage::GenerateMipmaps;
			break;
		case SIRRenderExtensionType::ProgrammableTextureUsage:
			eExtra = reinterpret_cast<const SIRRenderProgrammableTextureUsageExtension *>( pNode )->eAdditionalUsage;
			eAllowed = SIRRenderTextureUsage::Storage;
			break;
		case SIRRenderExtensionType::AdvancedTextureUsage:
			eExtra = reinterpret_cast<const SIRRenderAdvancedTextureUsageExtension *>( pNode )->eAdditionalUsage;
			eAllowed = SIRRenderTextureUsage::InputAttachment | SIRRenderTextureUsage::ShadingRateAttachment;
			break;
		default:
			break;
		}
		if ( ( eExtra & ~eAllowed ) != SIRRenderTextureUsage::None || ( eExtra & eUsage ) != SIRRenderTextureUsage::None ) {
			return SIRRenderResult::InvalidArgument;
		}
		eUsage |= eExtra;
	}
	rUsage = eUsage;
	return SIRRenderResult::Success;
}

#endif // __SIR_RENDER_PORTABLE_OPERATIONS_H__
