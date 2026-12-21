/*
===========================================================================
SIREngine MPLv2 Source Code
Copyright (C) 2023-2027 Noah Van Til

This Source Code Form is subject to the terms of the Mozilla Public
License, v. 2.0. If a copy of the MPL was not distributed with this
file, You can obtain one at https://mozilla.org/MPL/2.0/.
===========================================================================
*/

#include "SIRMeshCooker.h"
#include <cmath>

// Cook the variants once. Runtime meshlets keep stable IDs, while attribute
// quality is selected separately by projected normal/UV/deformation error.
// Every range is independent, so physical streaming can request only its bytes.
static uint32_t encodeAttributeUnorm( float fValue, uint32_t nBits ) noexcept
{
	const float fClamped = fValue < 0.0f ? 0.0f : ( fValue > 1.0f ? 1.0f : fValue );
	const uint32_t nMaximum = ( 1u << nBits ) - 1u;
	return static_cast<uint32_t>( std::round( fClamped * nMaximum ) );
}

static bool encodeAttributeOct( const float *pVector, uint32_t nXBits, uint32_t nYBits, uint32_t& rnPacked ) noexcept
{
	const float fSum = std::fabs( pVector[0] ) + std::fabs( pVector[1] ) + std::fabs( pVector[2] );
	if ( !std::isfinite( fSum ) || fSum <= 0.0f ) {
		return false;
	}
	float fX = pVector[0] / fSum;
	float fY = pVector[1] / fSum;
	if ( pVector[2] < 0.0f ) {
		const float fPreviousX = fX;
		fX = ( 1.0f - std::fabs( fY ) ) * ( fPreviousX < 0.0f ? -1.0f : 1.0f );
		fY = ( 1.0f - std::fabs( fPreviousX ) ) * ( fY < 0.0f ? -1.0f : 1.0f );
	}
	rnPacked = encodeAttributeUnorm( fX * 0.5f + 0.5f, nXBits );
	rnPacked |= encodeAttributeUnorm( fY * 0.5f + 0.5f, nYBits ) << nXBits;
	return true;
}

static uint32_t encodeAttributeUV( const float *pUV, const float *pMin, const float *pMax, uint32_t nBits ) noexcept
{
	uint32_t nPacked = 0;
	for ( uint32_t iAxis = 0; iAxis < 2; ++iAxis ) {
		const float fRange = pMax[iAxis] - pMin[iAxis];
		const float fUV = fRange > 0.0f ? ( pUV[iAxis] - pMin[iAxis] ) / fRange : 0.0f;
		nPacked |= encodeAttributeUnorm( fUV, nBits ) << ( iAxis * nBits );
	}
	return nPacked;
}

static bool appendAttributeWord( SIRVector<uint8_t>& rBuffer, uint32_t nPacked, uint32_t nSize ) noexcept
{
	uint8_t szBytes[4] = {};
	for ( uint32_t iByte = 0; iByte < nSize; ++iByte ) {
		szBytes[iByte] = static_cast<uint8_t>( nPacked >> ( iByte * 8 ) );
	}
	return rBuffer.tryAppendRange( szBytes, nSize ) == SIRContainerResult::Ok;
}

// Sort influences once by descending weight for joint/weight tier truncation.
// Both streams use the same order, including the one-influence far tier.
static void rankJointInfluences( const SIRMeshSourceVertex& rVertex, uint32_t ( &rOrder )[4] ) noexcept
{
	for ( uint32_t iInfluence = 0; iInfluence < 4; ++iInfluence ) {
		rOrder[iInfluence] = iInfluence;
	}
	for ( uint32_t iInfluence = 0; iInfluence < 3; ++iInfluence ) {
		uint32_t iBest = iInfluence;
		for ( uint32_t iCandidate = iInfluence + 1; iCandidate < 4; ++iCandidate ) {
			if ( rVertex.szJointWeights[rOrder[iCandidate]] > rVertex.szJointWeights[rOrder[iBest]] ) {
				iBest = iCandidate;
			}
		}
		const uint32_t iPrevious = rOrder[iInfluence];
		rOrder[iInfluence] = rOrder[iBest];
		rOrder[iBest] = iPrevious;
	}
}

static bool appendAttributeVariant(
	SIRCookedMesh& rOutput,
	SIRMeshletAttributes& rSet,
	const SIRPreparedMeshlet& rMeshlet,
	SIRMeshAttributeSelection selection
) noexcept
{
	const uint32_t iQuality = static_cast<uint32_t>( selection.eQuality );
	const bool bLightmap = selection.eSemantic == SIRMeshAttributeSemantic::LightmapUV;
	const bool bJoints = selection.eSemantic == SIRMeshAttributeSemantic::JointIndices;
	const bool bWeights = selection.eSemantic == SIRMeshAttributeSemantic::JointWeights;
	if ( ( bLightmap && !rMeshlet.bLightmapped ) || ( ( bJoints || bWeights ) && !rMeshlet.bSkinned ) ) {
		return true;
	}
	if ( bLightmap && selection.eQuality != SIRMeshAttributeQuality::Near ) {
		return true;
	}

	const uint32_t iVariant = SIRMeshAttributeVariantIndex( selection.eSemantic, selection.eQuality );
	const uint32_t nStreamStart = rOutput.m_attributePayload.size();
	const SIRMeshAttributeEncoding eEncoding = SIRMeshAttributeSelectEncoding( selection.eSemantic, selection.eQuality );
	if ( eEncoding == SIRMeshAttributeEncoding::None ) {
		return true;
	}

	const uint32_t nBytes = SIRMeshAttributeEncodingBytes( eEncoding );
	for ( size_t iRVertexIndex = 0; iRVertexIndex < rMeshlet.spVertices.size(); iRVertexIndex++ ) {
		const SIRMeshSourceVertex& rVertex = rMeshlet.spVertices[iRVertexIndex];
		uint32_t nPacked = 0;
		uint32_t szRankedInfluences[4] = {};
		if ( bJoints || bWeights ) {
			rankJointInfluences( rVertex, szRankedInfluences );
		}
		if ( selection.eSemantic == SIRMeshAttributeSemantic::UV0 ) {
			const uint32_t nBits = iQuality == 0 ? 16u : ( iQuality == 1 ? 12u : 4u );
			nPacked = encodeAttributeUV( rVertex.szUV, rOutput.m_header.szUVMin, rOutput.m_header.szUVMax, nBits );
		} else if ( selection.eSemantic == SIRMeshAttributeSemantic::Normal ) {
			const uint32_t nBits = iQuality == 0 ? 16u : ( iQuality == 1 ? 12u : 4u );
			if ( !encodeAttributeOct( rVertex.szNormal, nBits, nBits, nPacked ) ) {
				return false;
			}
		} else if ( selection.eSemantic == SIRMeshAttributeSemantic::Tangent ) {
			const uint32_t nXBits = iQuality == 0 ? 15u : ( iQuality == 1 ? 11u : 3u );
			const uint32_t nYBits = iQuality == 0 ? 16u : ( iQuality == 1 ? 12u : 4u );
			if ( !encodeAttributeOct( rVertex.szTangent, nXBits, nYBits, nPacked ) ) {
				return false;
			}
			nPacked |= ( rVertex.szTangent[3] < 0.0f ? 1u : 0u ) << ( nXBits + nYBits );
		} else if ( bLightmap ) {
			const float szOrigin[2] = {};
			const float szMax[2] = { 1.0f, 1.0f };
			nPacked = encodeAttributeUV( rVertex.szLightmapUV.data(), szOrigin, szMax, 16 );
		} else if ( bJoints ) {
			// Indices are meshlet-local joint palette ordinals, not skeleton IDs.
			// The palette is emitted separately by packAttributeVariants().
			for ( uint32_t iJoint = 0; iJoint < nBytes; ++iJoint ) {
				uint32_t iLocalJoint = 0;
				const uint32_t nPaletteEnd = rSet.iJointPaletteOffset + rSet.nJointPaletteCount;
				while ( rSet.iJointPaletteOffset + iLocalJoint < nPaletteEnd &&
						rOutput.m_jointPalette[rSet.iJointPaletteOffset + iLocalJoint] != rVertex.szJointIndices[szRankedInfluences[iJoint]] ) {
					++iLocalJoint;
				}
				nPacked |= iLocalJoint << ( iJoint * 8 );
			}
		} else if ( bWeights ) {
			const float fTotal = rVertex.szJointWeights[0] + rVertex.szJointWeights[1] + rVertex.szJointWeights[2] + rVertex.szJointWeights[3];
			if ( fTotal <= 0.0f || !std::isfinite( fTotal ) ) {
				return false;
			}
			if ( iQuality == 0 ) {
				uint32_t nRemaining = 255u;
				for ( uint32_t iInfluence = 0; iInfluence < 3; ++iInfluence ) {
					const uint32_t iSource = szRankedInfluences[iInfluence];
					const uint32_t nWeight = encodeAttributeUnorm( rVertex.szJointWeights[iSource] / fTotal, 8 );
					const uint32_t nLimited = nWeight < nRemaining ? nWeight : nRemaining;
					nPacked |= nLimited << ( iInfluence * 8 );
					nRemaining -= nLimited;
				}
				nPacked |= nRemaining << 24;
			} else {
				const uint32_t iFirst = szRankedInfluences[0];
				const uint32_t iSecond = szRankedInfluences[1];
				const float fPair = rVertex.szJointWeights[iFirst] + rVertex.szJointWeights[iSecond];
				const uint32_t nFirst = fPair > 0.0f ? encodeAttributeUnorm( rVertex.szJointWeights[iFirst] / fPair, 8 ) : 255u;
				nPacked = nFirst | ( ( 255u - nFirst ) << 8 );
			}
		}
		if ( !appendAttributeWord( rOutput.m_attributePayload, nPacked, nBytes ) ) {
			return false;
		}
	}
	rSet.szVariantOffsets[iVariant] = nStreamStart;
	rSet.nAvailableMask |= 1u << iVariant;
	return true;
}

static bool appendJointPalette( SIRCookedMesh& rOutput, SIRMeshletAttributes& rSet, const SIRPreparedMeshlet& rSource ) noexcept
{
	rSet.iJointPaletteOffset = rOutput.m_jointPalette.size();
	if ( !rSource.bSkinned ) {
		return true;
	}
	for ( size_t iRVertexIndex = 0; iRVertexIndex < rSource.spVertices.size(); iRVertexIndex++ ) {
		const SIRMeshSourceVertex& rVertex = rSource.spVertices[iRVertexIndex];
		for ( uint32_t iJoint = 0; iJoint < 4; ++iJoint ) {
			const uint16_t nSkeletonJoint = rVertex.szJointIndices[iJoint];
			bool bExists = false;
			for ( uint32_t iPalette = rSet.iJointPaletteOffset; iPalette < rOutput.m_jointPalette.size(); ++iPalette ) {
				if ( rOutput.m_jointPalette[iPalette] == nSkeletonJoint ) {
					bExists = true;
					break;
				}
			}
			if ( !bExists ) {
				if ( rOutput.m_jointPalette.tryPushBack( nSkeletonJoint ) != SIRContainerResult::Ok ) {
					return false;
				}
			}
		}
	}
	rSet.nJointPaletteCount = static_cast<uint16_t>( rOutput.m_jointPalette.size() - rSet.iJointPaletteOffset );
	return true;
}

bool SIRMeshCooker::packAttributeVariants( SIRSpan<const SIRPreparedMeshlet> meshlets, SIRCookedMesh& output ) noexcept
{
	for ( size_t iRSourceIndex = 0; iRSourceIndex < meshlets.size(); iRSourceIndex++ ) {
		const SIRPreparedMeshlet& rSource = meshlets[iRSourceIndex];
		SIRMeshletAttributes set{};
		if ( !appendJointPalette( output, set, rSource ) ) {
			return false;
		}
		for ( uint32_t iSemantic = 0; iSemantic < SIR_MESH_ATTRIBUTE_SEMANTICS; ++iSemantic ) {
			for ( uint32_t iQuality = 0; iQuality < SIR_MESH_ATTRIBUTE_QUALITIES; ++iQuality ) {
				if ( !appendAttributeVariant(
						 output, set, rSource, { static_cast<SIRMeshAttributeSemantic>( iSemantic ), static_cast<SIRMeshAttributeQuality>( iQuality ) }
					 ) ) {
					return false;
				}
			}
		}
		if ( output.m_attributeSets.tryPushBack( set ) != SIRContainerResult::Ok ) {
			return false;
		}
	}
	return true;
}
