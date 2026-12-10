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

#include "SIRAnimationCooked.h"
#include "SIRAnimationCookedClipReader.h"

#include <cmath>
#include <cstring>
#include <limits>

// All offsets below are part of ANM1 v1. The header and records are encoded
// field-by-field, never by dumping C++ structures and padding to disk.
static constexpr uint32_t SIR_COOK_HEADER_SIZE = 144;
static constexpr uint32_t SIR_COOK_BONE_BYTES = 92;
static constexpr uint32_t SIR_COOK_TRACK_BYTES = 128;
static constexpr uint32_t SIR_COOK_CHECKSUM_OFFSET = 140;
static constexpr uint32_t SIR_COOK_SECTION_COUNT = 7;
static constexpr uint32_t SIR_COOK_TRACK_FLOATS = 10;

static constexpr uint32_t SIR_COOK_PRIMARY = 0;
static constexpr uint32_t SIR_COOK_LOD = 1;
static constexpr uint32_t SIR_COOK_INFLUENCE = 2;
static constexpr uint32_t SIR_COOK_EVENT = 3;
static constexpr uint32_t SIR_COOK_CURVE = 4;
static constexpr uint32_t SIR_COOK_MORPH = 5;
static constexpr uint32_t SIR_COOK_DEPENDENCY = 6;

struct SIRAnimationCookHeaderData
{
	uint64_t nTotal;
	uint64_t nRevision;
	uint64_t nOffsets[SIR_COOK_SECTION_COUNT];
	uint32_t nCount[9];
	float fBounds[6];
	uint8_t nKind;
};

struct SIRAnimationCookEncodedTrack
{
	uint32_t nBone;
	uint32_t nCount;
	uint32_t nCoarse;
	uint32_t nEncoding;
	uint64_t nOffset;
	uint64_t nBytes;
	float fLow[SIR_COOK_TRACK_FLOATS];
	float fHigh[SIR_COOK_TRACK_FLOATS];
	uint32_t nCrc;
	uint32_t nExecutionMask;
};

static bool sirCookRange( uint64_t nOffset, uint64_t nBytes, uint64_t nLength ) noexcept
{
	return nOffset <= nLength && nBytes <= nLength - nOffset;
}

static uint16_t sirCookRead16( const uint8_t *pData ) noexcept
{
	return ( uint16_t )( pData[0] | ( static_cast<uint16_t>( pData[1] ) << 8 ) );
}

static uint32_t sirCookRead32( const uint8_t *pData ) noexcept
{
	return static_cast<uint32_t>( pData[0] ) | ( static_cast<uint32_t>( pData[1] ) << 8 ) | ( static_cast<uint32_t>( pData[2] ) << 16 ) |
		   ( static_cast<uint32_t>( pData[3] ) << 24 );
}

static uint64_t sirCookRead64( const uint8_t *pData ) noexcept
{
	return static_cast<uint64_t>( sirCookRead32( pData ) ) | ( static_cast<uint64_t>( sirCookRead32( pData + 4 ) ) << 32 );
}

static float sirCookReadFloat( const uint8_t *pData ) noexcept
{
	const uint32_t nBits = sirCookRead32( pData );
	float fValue;
	memcpy( &fValue, &nBits, sizeof( fValue ) );
	return fValue;
}

static uint32_t sirCookCrc( const uint8_t *pData, uint64_t nLength, bool bSkipHeaderCrc ) noexcept
{
	uint32_t nCrc = 0xffffffffU;
	for ( uint64_t i = 0; i < nLength; ++i ) {
		const uint8_t nByte = ( bSkipHeaderCrc && i >= SIR_COOK_CHECKSUM_OFFSET && i < SIR_COOK_HEADER_SIZE ) ? 0 : pData[i];
		nCrc ^= nByte;
		for ( uint32_t n = 0; n < 8; ++n ) {
			nCrc = ( nCrc >> 1 ) ^ ( ( nCrc & 1U ) ? 0xedb88320U : 0U );
		}
	}
	return ~nCrc;
}

static bool sirCookMul( uint64_t nLeft, uint64_t nRight, uint64_t *pProduct ) noexcept
{
	if ( nRight && nLeft > UINT64_MAX / nRight ) {
		return false;
	}
	*pProduct = nLeft * nRight;
	return true;
}

static SIRAnimationCookResult sirAnimationCookHeaderData_tRead( SIRAnimationCookSpan source, SIRAnimationCookHeaderData *pHeader ) noexcept
{
	if ( !source.pBytes || !pHeader || source.nBytes < SIR_COOK_HEADER_SIZE ) {
		return SIRAnimationCookResult::AnimCookInvalid;
	}
	const uint8_t *p = source.pBytes;
	if ( sirCookRead32( p ) != SIR_ANIM_COOK_MAGIC ) {
		return SIRAnimationCookResult::AnimCookCorrupt;
	}
	if ( sirCookRead16( p + 4 ) != SIR_ANIM_COOK_VERSION ) {
		return SIRAnimationCookResult::AnimCookVersionError;
	}
	pHeader->nKind = p[6];
	if ( p[7] || ( p[6] != SIRAnimationCookKind::AnimCookSkeleton && p[6] != SIRAnimationCookKind::AnimCookClip ) ) {
		return SIRAnimationCookResult::AnimCookUnsupported;
	}
	pHeader->nTotal = sirCookRead64( p + 8 );
	pHeader->nRevision = sirCookRead64( p + 16 );
	if ( pHeader->nTotal != source.nBytes || !pHeader->nRevision || source.nBytes > std::numeric_limits<uint32_t>::max() ) {
		return SIRAnimationCookResult::AnimCookCorrupt;
	}
	for ( uint32_t i = 0; i < 9; ++i ) {
		pHeader->nCount[i] = sirCookRead32( p + 24 + i * 4 );
	}
	for ( uint32_t i = 0; i < SIR_COOK_SECTION_COUNT; ++i ) {
		pHeader->nOffsets[i] = sirCookRead64( p + 60 + i * 8 );
	}
	for ( uint32_t i = 0; i < 6; ++i ) {
		pHeader->fBounds[i] = sirCookReadFloat( p + 116 + i * 4 );
		if ( !std::isfinite( pHeader->fBounds[i] ) ) {
			return SIRAnimationCookResult::AnimCookCorrupt;
		}
	}
	for ( uint32_t i = 0; i < 3; ++i ) {
		if ( pHeader->fBounds[i] > pHeader->fBounds[i + 3] ) {
			return SIRAnimationCookResult::AnimCookCorrupt;
		}
	}
	if ( sirCookRead32( p + SIR_COOK_CHECKSUM_OFFSET ) != sirCookCrc( p, source.nBytes, true ) ) {
		return SIRAnimationCookResult::AnimCookCorrupt;
	}
	return SIRAnimationCookResult::AnimCookOk;
}

static bool sirCookSectionLengths( const SIRAnimationCookHeaderData& header, uint64_t *pLengths ) noexcept
{
	const uint64_t nCount = header.nCount[0];
	return sirCookMul( nCount, header.nKind == SIRAnimationCookKind::AnimCookSkeleton ? SIR_COOK_BONE_BYTES : SIR_COOK_TRACK_BYTES, &pLengths[0] ) &&
		   sirCookMul( header.nCount[1], 8, &pLengths[1] ) && sirCookMul( header.nCount[2], 4, &pLengths[2] ) &&
		   sirCookMul( header.nCount[3], 12, &pLengths[3] ) && sirCookMul( header.nCount[4], 8, &pLengths[4] ) &&
		   sirCookMul( header.nCount[5], 8, &pLengths[5] ) && sirCookMul( header.nCount[6], 16, &pLengths[6] );
}

static SIRAnimationCookEncodedTrack sirAnimationCookEncodedTrack_tRead( const uint8_t *pData ) noexcept
{
	SIRAnimationCookEncodedTrack result{};
	result.nBone = sirCookRead32( pData );
	result.nCount = sirCookRead32( pData + 4 );
	result.nCoarse = sirCookRead32( pData + 8 );
	result.nEncoding = sirCookRead32( pData + 12 );
	result.nOffset = sirCookRead64( pData + 16 );
	result.nBytes = sirCookRead64( pData + 24 );
	for ( uint32_t i = 0; i < SIR_COOK_TRACK_FLOATS; ++i ) {
		result.fLow[i] = sirCookReadFloat( pData + 32 + i * 4 );
		result.fHigh[i] = sirCookReadFloat( pData + 72 + i * 4 );
	}
	result.nCrc = sirCookRead32( pData + 112 );
	result.nExecutionMask = sirCookRead32( pData + 116 );
	return result;
}

static bool sirAnimationCookEncodedTrack_tValid( SIRAnimationCookSpan source, const SIRAnimationCookEncodedTrack& track, uint64_t nPayloadBegin ) noexcept
{
	if ( !track.nCount || track.nCount > SIR_ANIM_COOK_MAX_SAMPLES || track.nCoarse > 1 || track.nEncoding > SIRAnimationTrackEncoding::AnimTrackRaw32 ||
		 !track.nExecutionMask || track.nExecutionMask > 3 || track.nOffset < nPayloadBegin || !sirCookRange( track.nOffset, track.nBytes, source.nBytes ) ) {
		return false;
	}
	const uint64_t nBytesPerKey =
		track.nEncoding == SIRAnimationTrackEncoding::AnimTrackConstant ? 0 : ( track.nEncoding == SIRAnimationTrackEncoding::AnimTrackQuant16 ? 20 : 40 );
	const uint64_t nExpected = static_cast<uint64_t>( track.nCount ) * 4 +
							   ( track.nEncoding == SIRAnimationTrackEncoding::AnimTrackConstant ? 40 : static_cast<uint64_t>( track.nCount ) * nBytesPerKey );
	if ( nExpected != track.nBytes || sirCookCrc( source.pBytes + track.nOffset, track.nBytes, false ) != track.nCrc ) {
		return false;
	}
	for ( uint32_t j = 0; j < SIR_COOK_TRACK_FLOATS; ++j ) {
		if ( !std::isfinite( track.fLow[j] ) || !std::isfinite( track.fHigh[j] ) || track.fHigh[j] < track.fLow[j] ) {
			return false;
		}
	}
	const uint8_t *pTime = source.pBytes + track.nOffset;
	for ( uint32_t k = 1; k < track.nCount; ++k ) {
		if ( sirCookRead32( pTime + k * 4 ) <= sirCookRead32( pTime + ( k - 1 ) * 4 ) ) {
			return false;
		}
	}
	return true;
}

static SIRAnimationCookResult sirCookValidate( SIRAnimationCookSpan source, SIRAnimationCookHeaderData *pHeader ) noexcept
{
	SIRAnimationCookResult eResult = sirAnimationCookHeaderData_tRead( source, pHeader );
	if ( eResult != SIRAnimationCookResult::AnimCookOk ) {
		return eResult;
	}
	const SIRAnimationCookHeaderData& h = *pHeader;
	if ( h.nCount[0] == 0 || h.nCount[0] > ( h.nKind == SIRAnimationCookKind::AnimCookSkeleton ? SIR_ANIM_COOK_MAX_BONES : SIR_ANIM_COOK_MAX_TRACKS ) ||
		 h.nCount[1] > SIR_ANIM_COOK_MAX_METADATA || h.nCount[2] > SIR_ANIM_COOK_MAX_METADATA || h.nCount[3] > SIR_ANIM_COOK_MAX_METADATA ||
		 h.nCount[4] > SIR_ANIM_COOK_MAX_METADATA || h.nCount[5] > SIR_ANIM_COOK_MAX_METADATA || h.nCount[6] > SIR_ANIM_COOK_MAX_METADATA ) {
		return SIRAnimationCookResult::AnimCookLimit;
	}
	if ( h.nKind == SIRAnimationCookKind::AnimCookSkeleton && ( h.nCount[3] || h.nCount[4] || h.nCount[5] || h.nCount[7] || h.nCount[8] ) ) {
		return SIRAnimationCookResult::AnimCookCorrupt;
	}
	if ( h.nKind == SIRAnimationCookKind::AnimCookClip && ( h.nCount[1] || h.nCount[2] ) ) {
		return SIRAnimationCookResult::AnimCookCorrupt;
	}
	uint64_t nLengths[SIR_COOK_SECTION_COUNT];
	memset( nLengths, 0, sizeof( nLengths ) );
	if ( !sirCookSectionLengths( h, nLengths ) ) {
		return SIRAnimationCookResult::AnimCookCorrupt;
	}
	uint64_t nEnd = SIR_COOK_HEADER_SIZE;
	for ( uint32_t i = 0; i < SIR_COOK_SECTION_COUNT; ++i ) {
		if ( h.nOffsets[i] != nEnd || !sirCookRange( nEnd, nLengths[i], h.nTotal ) ) {
			return SIRAnimationCookResult::AnimCookCorrupt;
		}
		nEnd += nLengths[i];
	}
	const uint64_t nPayloadStart = nEnd;
	if ( h.nKind == SIRAnimationCookKind::AnimCookSkeleton ) {
		if ( nEnd != h.nTotal ) {
			return SIRAnimationCookResult::AnimCookCorrupt;
		}
		for ( uint32_t i = 0; i < h.nCount[0]; ++i ) {
			const uint8_t *pBone = source.pBytes + h.nOffsets[0] + i * SIR_COOK_BONE_BYTES;
			const int32_t iParent = static_cast<int32_t>( sirCookRead32( pBone ) );
			if ( iParent < -1 || ( iParent >= 0 && static_cast<uint32_t>( iParent ) >= i ) ) {
				return SIRAnimationCookResult::AnimCookCorrupt;
			}
			for ( uint32_t f = 0; f < 21; ++f ) {
				const float fValue = sirCookReadFloat( pBone + 4 + 4 * f );
				if ( !std::isfinite( fValue ) || ( ( f >= 7 && f <= 9 ) || ( f >= 17 && f <= 19 ) ) && fValue == 0.0f || ( f == 20 && fValue < 0.0f ) ) {
					return SIRAnimationCookResult::AnimCookCorrupt;
				}
			}
			const uint32_t nStableId = sirCookRead32( pBone + 88 );
			if ( !nStableId ) {
				return SIRAnimationCookResult::AnimCookCorrupt;
			}
			for ( uint32_t j = 0; j < i; ++j ) {
				if ( sirCookRead32( source.pBytes + h.nOffsets[0] + j * SIR_COOK_BONE_BYTES + 88 ) == nStableId ) {
					return SIRAnimationCookResult::AnimCookCorrupt;
				}
			}
		}
		for ( uint32_t i = 0; i < h.nCount[1]; ++i ) {
			const uint8_t *pMapping = source.pBytes + h.nOffsets[1] + i * 8;
			if ( sirCookRead32( pMapping ) > 255 || sirCookRead32( pMapping + 4 ) >= h.nCount[0] ||
				 ( i && sirCookRead32( pMapping ) < sirCookRead32( pMapping - 8 ) ) ) {
				return SIRAnimationCookResult::AnimCookCorrupt;
			}
		}
		for ( uint32_t section = 2; section <= 2; ++section ) {
			for ( uint32_t i = 0; i < h.nCount[section]; ++i ) {
				if ( sirCookRead32( source.pBytes + h.nOffsets[section] + i * 4 ) >= h.nCount[0] ) {
					return SIRAnimationCookResult::AnimCookCorrupt;
				}
			}
		}
	} else {
		uint64_t nExpectedPayload = nPayloadStart;
		for ( uint32_t i = 0; i < h.nCount[0]; ++i ) {
			const SIRAnimationCookEncodedTrack track = sirAnimationCookEncodedTrack_tRead( source.pBytes + h.nOffsets[0] + i * SIR_COOK_TRACK_BYTES );
			if ( track.nBone >= SIR_ANIM_COOK_MAX_BONES || track.nOffset != nExpectedPayload ||
				 !sirAnimationCookEncodedTrack_tValid( source, track, nPayloadStart ) ) {
				return SIRAnimationCookResult::AnimCookCorrupt;
			}
			nExpectedPayload += track.nBytes;
			if ( sirCookRead32( source.pBytes + track.nOffset + ( track.nCount - 1 ) * 4 ) > h.nCount[7] ) {
				return SIRAnimationCookResult::AnimCookCorrupt;
			}
			for ( uint32_t j = 0; j < i; ++j ) {
				const SIRAnimationCookEncodedTrack other = sirAnimationCookEncodedTrack_tRead( source.pBytes + h.nOffsets[0] + j * SIR_COOK_TRACK_BYTES );
				if ( other.nBone == track.nBone && other.nCoarse == track.nCoarse ) {
					return SIRAnimationCookResult::AnimCookCorrupt;
				}
			}
		}
		if ( nExpectedPayload != h.nTotal ) {
			return SIRAnimationCookResult::AnimCookCorrupt;
		}
		for ( uint32_t i = 0; i < h.nCount[4]; ++i ) {
			if ( sirCookRead32( source.pBytes + h.nOffsets[4] + i * 8 + 4 ) >= h.nCount[0] ) {
				return SIRAnimationCookResult::AnimCookCorrupt;
			}
		}
		for ( uint32_t i = 0; i < h.nCount[5]; ++i ) {
			if ( sirCookRead32( source.pBytes + h.nOffsets[5] + i * 8 + 4 ) >= h.nCount[0] ) {
				return SIRAnimationCookResult::AnimCookCorrupt;
			}
		}
		for ( uint32_t i = 0; i < h.nCount[3]; ++i ) {
			if ( sirCookRead32( source.pBytes + h.nOffsets[3] + i * 12 ) > h.nCount[7] ||
				 ( i && sirCookRead32( source.pBytes + h.nOffsets[3] + i * 12 ) < sirCookRead32( source.pBytes + h.nOffsets[3] + ( i - 1 ) * 12 ) ) ) {
				return SIRAnimationCookResult::AnimCookCorrupt;
			}
		}
	}
	for ( uint32_t i = 0; i < h.nCount[6]; ++i ) {
		const uint8_t *pDep = source.pBytes + h.nOffsets[6] + i * 16;
		if ( !sirCookRead64( pDep ) || !sirCookRead32( pDep + 8 ) ) {
			return SIRAnimationCookResult::AnimCookCorrupt;
		}
	}
	return SIRAnimationCookResult::AnimCookOk;
}

SIRAnimationCookResult SIRAnimationCooked::inspect( SIRAnimationCookSpan source, SIRAnimationCookAssetInfo *pInfo ) noexcept
{
	if ( !pInfo ) {
		return SIRAnimationCookResult::AnimCookInvalid;
	}
	SIRAnimationCookHeaderData header{};
	const SIRAnimationCookResult eResult = sirCookValidate( source, &header );
	if ( eResult != SIRAnimationCookResult::AnimCookOk ) {
		return eResult;
	}
	*pInfo = {};
	pInfo->eKind = static_cast<SIRAnimationCookKind>( header.nKind );
	pInfo->nTotalBytes = header.nTotal;
	pInfo->nRevision = header.nRevision;
	pInfo->nItemCount = header.nCount[0];
	pInfo->nLodCount = header.nCount[1];
	pInfo->nInfluenceCount = header.nCount[2];
	pInfo->nEventCount = header.nCount[3];
	pInfo->nCurveCount = header.nCount[4];
	pInfo->nMorphCount = header.nCount[5];
	pInfo->nDependencyCount = header.nCount[6];
	pInfo->nDuration = header.nCount[7];
	pInfo->nRootBoneIndex = header.nCount[8];
	for ( uint32_t i = 0; i < 3; ++i ) {
		pInfo->bounds.fMinimum[i] = header.fBounds[i];
		pInfo->bounds.fMaximum[i] = header.fBounds[i + 3];
	}
	return SIRAnimationCookResult::AnimCookOk;
}

SIRAnimationCookResult SIRAnimationCooked::readBone( SIRAnimationCookSpan source, uint32_t nIndex, SIRAnimationCookBone *pBone ) noexcept
{
	SIRAnimationCookHeaderData h{};
	const SIRAnimationCookResult eResult = sirCookValidate( source, &h );
	if ( eResult != SIRAnimationCookResult::AnimCookOk || !pBone || h.nKind != SIRAnimationCookKind::AnimCookSkeleton || nIndex >= h.nCount[0] ) {
		return eResult != SIRAnimationCookResult::AnimCookOk ? eResult : SIRAnimationCookResult::AnimCookInvalid;
	}
	const uint8_t *p = source.pBytes + h.nOffsets[0] + nIndex * SIR_COOK_BONE_BYTES;
	*pBone = {};
	pBone->iParent = static_cast<int32_t>( sirCookRead32( p ) );
	float *pLoc = pBone->localBind.fTranslation;
	float *pInv = pBone->inverseBind.fTranslation;
	for ( uint32_t i = 0; i < 10; ++i ) {
		const float fLoc = sirCookReadFloat( p + 4 + i * 4 );
		const float fInv = sirCookReadFloat( p + 44 + i * 4 );
		if ( i < 3 ) {
			pLoc[i] = fLoc;
			pInv[i] = fInv;
		} else if ( i < 7 ) {
			pBone->localBind.fRotation[i - 3] = fLoc;
			pBone->inverseBind.fRotation[i - 3] = fInv;
		} else {
			pBone->localBind.fScale[i - 7] = fLoc;
			pBone->inverseBind.fScale[i - 7] = fInv;
		}
	}
	pBone->fConservativeRadius = sirCookReadFloat( p + 84 );
	pBone->nStableId = sirCookRead32( p + 88 );
	return SIRAnimationCookResult::AnimCookOk;
}

static SIRAnimationCookResult sirCookReadIndex( SIRAnimationCookSpan source, uint32_t nIndex, uint32_t nSection, uint32_t *pOut ) noexcept
{
	SIRAnimationCookHeaderData h{};
	const SIRAnimationCookResult eResult = sirCookValidate( source, &h );
	if ( eResult != SIRAnimationCookResult::AnimCookOk || !pOut || h.nKind != SIRAnimationCookKind::AnimCookSkeleton || nIndex >= h.nCount[nSection] ) {
		return eResult != SIRAnimationCookResult::AnimCookOk ? eResult : SIRAnimationCookResult::AnimCookInvalid;
	}
	*pOut = sirCookRead32( source.pBytes + h.nOffsets[nSection] + nIndex * 4 );
	return SIRAnimationCookResult::AnimCookOk;
}

SIRAnimationCookResult SIRAnimationCooked::readLodMapping( SIRAnimationCookSpan source, uint32_t nIndex, SIRAnimationCookLodMapping *pMapping ) noexcept
{
	SIRAnimationCookHeaderData h{};
	const SIRAnimationCookResult eResult = sirCookValidate( source, &h );
	if ( eResult != SIRAnimationCookResult::AnimCookOk || !pMapping || h.nKind != SIRAnimationCookKind::AnimCookSkeleton || nIndex >= h.nCount[1] ) {
		return eResult != SIRAnimationCookResult::AnimCookOk ? eResult : SIRAnimationCookResult::AnimCookInvalid;
	}
	const uint8_t *pData = source.pBytes + h.nOffsets[1] + nIndex * 8;
	pMapping->nLodLevel = sirCookRead32( pData );
	pMapping->nSourceBoneIndex = sirCookRead32( pData + 4 );
	return SIRAnimationCookResult::AnimCookOk;
}

SIRAnimationCookResult SIRAnimationCooked::readInfluence( SIRAnimationCookSpan source, uint32_t nIndex, uint32_t *pBoneIndex ) noexcept
{
	return sirCookReadIndex( source, nIndex, SIR_COOK_INFLUENCE, pBoneIndex );
}

SIRAnimationCookResult SIRAnimationCooked::readDependency( SIRAnimationCookSpan source, uint32_t nIndex, SIRResourceKey *pKey ) noexcept
{
	SIRAnimationCookHeaderData h{};
	const SIRAnimationCookResult eResult = sirCookValidate( source, &h );
	if ( eResult != SIRAnimationCookResult::AnimCookOk || !pKey || nIndex >= h.nCount[6] ) {
		return eResult != SIRAnimationCookResult::AnimCookOk ? eResult : SIRAnimationCookResult::AnimCookInvalid;
	}
	const uint8_t *p = source.pBytes + h.nOffsets[6] + nIndex * 16;
	pKey->m_nAssetId = sirCookRead64( p );
	pKey->m_nTypeId = sirCookRead32( p + 8 );
	pKey->m_nVariantId = sirCookRead32( p + 12 );
	return SIRAnimationCookResult::AnimCookOk;
}

struct SIRAnimationCookFoundTrack
{
	SIRAnimationCookEncodedTrack track;
	bool bCoarse;
};

struct SIRAnimationCookTrackLookup
{
	uint32_t nTrackCount;
	uint64_t nTrackOffset;
	uint32_t nBoneIndex;
	bool bPreferFine;
};

static SIRAnimationCookResult sirCookFindTrackPrepared(
	SIRAnimationCookSpan source,
	const SIRAnimationCookTrackLookup& request,
	SIRAnimationCookFoundTrack *pFound
) noexcept
{
	bool bFoundCoarse = false;
	SIRAnimationCookEncodedTrack coarse{};
	for ( uint32_t i = 0; i < request.nTrackCount; ++i ) {
		const SIRAnimationCookEncodedTrack candidate = sirAnimationCookEncodedTrack_tRead( source.pBytes + request.nTrackOffset + i * SIR_COOK_TRACK_BYTES );
		if ( candidate.nBone != request.nBoneIndex ) {
			continue;
		}
		if ( !candidate.nCoarse ) {
			if ( request.bPreferFine ) {
				pFound->track = candidate;
				pFound->bCoarse = false;
				return SIRAnimationCookResult::AnimCookOk;
			}
			if ( !bFoundCoarse ) {
				coarse = candidate;
				bFoundCoarse = true;
			}
		} else {
			coarse = candidate;
			bFoundCoarse = true;
			if ( !request.bPreferFine ) {
				pFound->track = candidate;
				pFound->bCoarse = true;
				return SIRAnimationCookResult::AnimCookOk;
			}
		}
	}
	if ( bFoundCoarse ) {
		pFound->track = coarse;
		pFound->bCoarse = coarse.nCoarse != 0;
		return SIRAnimationCookResult::AnimCookOk;
	}
	return SIRAnimationCookResult::AnimCookMissing;
}

static SIRAnimationCookResult sirCookFindTrack( SIRAnimationCookSpan source, uint32_t nBoneIndex, bool bFine, SIRAnimationCookFoundTrack *pFound ) noexcept
{
	SIRAnimationCookHeaderData h{};
	const SIRAnimationCookResult eResult = sirCookValidate( source, &h );
	if ( eResult != SIRAnimationCookResult::AnimCookOk || h.nKind != SIRAnimationCookKind::AnimCookClip ) {
		return eResult != SIRAnimationCookResult::AnimCookOk ? eResult : SIRAnimationCookResult::AnimCookInvalid;
	}
	return sirCookFindTrackPrepared( source, { h.nCount[0], h.nOffsets[0], nBoneIndex, bFine }, pFound );
}

SIRAnimationCookResult SIRAnimationCooked::getTrackCount( SIRAnimationCookSpan source, uint32_t nBoneIndex, bool bPreferFine, uint32_t *pCount ) noexcept
{
	if ( !pCount ) {
		return SIRAnimationCookResult::AnimCookInvalid;
	}
	SIRAnimationCookFoundTrack found{};
	const SIRAnimationCookResult eResult = sirCookFindTrack( source, nBoneIndex, bPreferFine, &found );
	if ( eResult == SIRAnimationCookResult::AnimCookOk ) {
		*pCount = found.track.nCount;
	}
	return eResult;
}

static SIRAnimationCookResult sirCookDecodeTrack(
	SIRAnimationCookSpan source,
	const SIRAnimationCookFoundTrack& found,
	SIRAnimationCookTrackOutput *pOutput
) noexcept
{
	if ( !pOutput->pKeys || pOutput->nCapacity < found.track.nCount ) {
		return SIRAnimationCookResult::AnimCookCapacity;
	}
	const uint8_t *pData = source.pBytes + found.track.nOffset;
	const uint8_t *pValues = pData + found.track.nCount * 4;
	for ( uint32_t k = 0; k < found.track.nCount; ++k ) {
		SIRAnimationCookKey& key = pOutput->pKeys[k];
		key.nTime = sirCookRead32( pData + k * 4 );
		for ( uint32_t c = 0; c < 10; ++c ) {
			if ( found.track.nEncoding == SIRAnimationTrackEncoding::AnimTrackConstant ) {
				key.fComponents[c] = sirCookReadFloat( pValues + c * 4 );
			} else if ( found.track.nEncoding == SIRAnimationTrackEncoding::AnimTrackRaw32 ) {
				key.fComponents[c] = sirCookReadFloat( pValues + k * 40 + c * 4 );
			} else {
				const uint16_t nQ = sirCookRead16( pValues + k * 20 + c * 2 );
				key.fComponents[c] = found.track.fLow[c] + ( found.track.fHigh[c] - found.track.fLow[c] ) * static_cast<float>( nQ ) / 65535.0f;
			}
			if ( !std::isfinite( key.fComponents[c] ) ) {
				pOutput->nWritten = 0;
				return SIRAnimationCookResult::AnimCookCorrupt;
			}
		}
	}
	pOutput->nWritten = found.track.nCount;
	pOutput->bUsedCoarse = found.bCoarse;
	pOutput->nExecutionMask = static_cast<uint8_t>( found.track.nExecutionMask );
	return SIRAnimationCookResult::AnimCookOk;
}

SIRAnimationCookResult SIRAnimationCooked::readTrack(
	SIRAnimationCookSpan source,
	uint32_t nBoneIndex,
	bool bPreferFine,
	SIRAnimationCookTrackOutput *pOutput
) noexcept
{
	if ( !pOutput ) {
		return SIRAnimationCookResult::AnimCookInvalid;
	}
	pOutput->nWritten = 0;
	SIRAnimationCookFoundTrack found{};
	const SIRAnimationCookResult eResult = sirCookFindTrack( source, nBoneIndex, bPreferFine, &found );
	return eResult == SIRAnimationCookResult::AnimCookOk ? sirCookDecodeTrack( source, found, pOutput ) : eResult;
}

SIRAnimationCookResult SIRAnimationCookedClipReader::initialize( SIRAnimationCookSpan source, SIRAnimationCookAssetInfo *pInfo ) noexcept
{
	m_Source = {};
	m_nTrackCount = 0;
	m_nTrackOffset = 0;
	if ( !pInfo ) {
		return SIRAnimationCookResult::AnimCookInvalid;
	}
	const SIRAnimationCookResult eResult = SIRAnimationCooked::inspect( source, pInfo );
	if ( eResult != SIRAnimationCookResult::AnimCookOk ) {
		return eResult;
	}
	if ( pInfo->eKind != SIRAnimationCookKind::AnimCookClip ) {
		return SIRAnimationCookResult::AnimCookInvalid;
	}
	m_Source = source;
	m_nTrackCount = pInfo->nItemCount;
	m_nTrackOffset = sirCookRead64( source.pBytes + 60 );
	return SIRAnimationCookResult::AnimCookOk;
}

SIRAnimationCookResult SIRAnimationCookedClipReader::getTrackCount( uint32_t nBoneIndex, bool bPreferFine, uint32_t *pCount ) const noexcept
{
	if ( !m_Source.pBytes || !pCount ) {
		return SIRAnimationCookResult::AnimCookInvalid;
	}
	SIRAnimationCookFoundTrack found{};
	const SIRAnimationCookResult eResult = sirCookFindTrackPrepared( m_Source, { m_nTrackCount, m_nTrackOffset, nBoneIndex, bPreferFine }, &found );
	if ( eResult == SIRAnimationCookResult::AnimCookOk ) {
		*pCount = found.track.nCount;
	}
	return eResult;
}

SIRAnimationCookResult SIRAnimationCookedClipReader::readTrack( uint32_t nBoneIndex, bool bPreferFine, SIRAnimationCookTrackOutput *pOutput ) const noexcept
{
	if ( !m_Source.pBytes || !pOutput ) {
		return SIRAnimationCookResult::AnimCookInvalid;
	}
	pOutput->nWritten = 0;
	SIRAnimationCookFoundTrack found{};
	const SIRAnimationCookResult eResult = sirCookFindTrackPrepared( m_Source, { m_nTrackCount, m_nTrackOffset, nBoneIndex, bPreferFine }, &found );
	return eResult == SIRAnimationCookResult::AnimCookOk ? sirCookDecodeTrack( m_Source, found, pOutput ) : eResult;
}

static SIRAnimationCookResult sirCookReadMetadata( SIRAnimationCookSpan source, uint32_t nIndex, uint32_t nSection, uint32_t *pValues ) noexcept
{
	SIRAnimationCookHeaderData h{};
	const SIRAnimationCookResult eResult = sirCookValidate( source, &h );
	if ( eResult != SIRAnimationCookResult::AnimCookOk || !pValues || h.nKind != SIRAnimationCookKind::AnimCookClip || nIndex >= h.nCount[nSection] ) {
		return eResult != SIRAnimationCookResult::AnimCookOk ? eResult : SIRAnimationCookResult::AnimCookInvalid;
	}
	const uint8_t *pData = source.pBytes + h.nOffsets[nSection] + nIndex * ( nSection == SIR_COOK_EVENT ? 12 : 8 );
	pValues[0] = sirCookRead32( pData );
	pValues[1] = sirCookRead32( pData + 4 );
	if ( nSection == SIR_COOK_EVENT ) {
		pValues[2] = sirCookRead32( pData + 8 );
	}
	return SIRAnimationCookResult::AnimCookOk;
}

SIRAnimationCookResult SIRAnimationCooked::readEvent( SIRAnimationCookSpan source, uint32_t nIndex, SIRAnimationCookEvent *pEvent ) noexcept
{
	if ( !pEvent ) {
		return SIRAnimationCookResult::AnimCookInvalid;
	}
	uint32_t nFields[3];
	memset( nFields, 0, sizeof( nFields ) );
	const SIRAnimationCookResult eResult = sirCookReadMetadata( source, nIndex, SIR_COOK_EVENT, nFields );
	if ( eResult == SIRAnimationCookResult::AnimCookOk ) {
		*pEvent = { nFields[0], nFields[1], nFields[2] };
	}
	return eResult;
}

SIRAnimationCookResult SIRAnimationCooked::readCurve( SIRAnimationCookSpan source, uint32_t nIndex, SIRAnimationCookCurve *pCurve ) noexcept
{
	if ( !pCurve ) {
		return SIRAnimationCookResult::AnimCookInvalid;
	}
	uint32_t nFields[3];
	memset( nFields, 0, sizeof( nFields ) );
	const SIRAnimationCookResult eResult = sirCookReadMetadata( source, nIndex, SIR_COOK_CURVE, nFields );
	if ( eResult == SIRAnimationCookResult::AnimCookOk ) {
		*pCurve = { nFields[0], nFields[1] };
	}
	return eResult;
}

SIRAnimationCookResult SIRAnimationCooked::readMorph( SIRAnimationCookSpan source, uint32_t nIndex, SIRAnimationCookMorph *pMorph ) noexcept
{
	if ( !pMorph ) {
		return SIRAnimationCookResult::AnimCookInvalid;
	}
	uint32_t nFields[3];
	memset( nFields, 0, sizeof( nFields ) );
	const SIRAnimationCookResult eResult = sirCookReadMetadata( source, nIndex, SIR_COOK_MORPH, nFields );
	if ( eResult == SIRAnimationCookResult::AnimCookOk ) {
		*pMorph = { nFields[0], nFields[1] };
	}
	return eResult;
}
