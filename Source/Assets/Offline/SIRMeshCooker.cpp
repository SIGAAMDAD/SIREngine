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

#include "SIRMeshCooker.h"
#include <cmath>
#include <cstring>
#include <limits>
#include <utility>

SIRCookedMesh::SIRCookedMesh( const SIRContainerAllocator *pAllocator ) noexcept
	: m_meshlets( pAllocator ),
	  m_groups( pAllocator ),
	  m_pages( pAllocator ),
	  m_payload( pAllocator ),
	  m_attributeSets( pAllocator ),
	  m_attributePayload( pAllocator ),
	  m_jointPalette( pAllocator )
{
}

SIRMeshManifest SIRCookedMesh::getManifest( void ) const noexcept
{
	return { m_header,
		SIRSpan<const SIRMeshPageSource>( m_pages.data(), m_pages.size() ),
		SIRSpan<const SIRMeshlet>( m_meshlets.data(), m_meshlets.size() ),
		SIRSpan<const SIRMeshletGroup>( m_groups.data(), m_groups.size() ),
		SIRSpan<const SIRMeshletAttributes>( m_attributeSets.data(), m_attributeSets.size() ),
		SIRSpan<const uint8_t>( m_attributePayload.data(), m_attributePayload.size() ),
		SIRSpan<const uint16_t>( m_jointPalette.data(), m_jointPalette.size() ) };
}

SIRSpan<const uint8_t> SIRCookedMesh::getPagePayload( uint32_t iPage ) const noexcept
{
	if ( iPage >= m_pages.size() ) {
		return {};
	}
	const SIRMeshPageSource& rPage = m_pages[iPage];
	return SIRSpan<const uint8_t>( m_payload.data() + rPage.nFileOffset, rPage.nDecodedSize );
}

SIRMeshCooker::SIRMeshCooker( const SIRContainerAllocator *pAllocator ) noexcept
	: m_pAllocator( pAllocator )
{
}

SIRMeshCooker::~SIRMeshCooker( void ) noexcept = default;

void SIRMeshCooker::configure(
	bool ( *pImport )( void *, const SIRString&, SIRSpan<const SIRPreparedMeshlet>& ) noexcept,
	bool ( *pStore )( void *, const SIRString&, const SIRCookedMesh& ) noexcept,
	void *pContext
) noexcept
{
	m_pImport = pImport;
	m_pIndexedImport = nullptr;
	m_pStore = pStore;
	m_pContext = pContext;
}

void SIRMeshCooker::configureIndexed(
	bool ( *pImport )( void *, const SIRString&, SIRSpan<const SIRMeshIndexedSurface>& ) noexcept,
	bool ( *pStore )( void *, const SIRString&, const SIRCookedMesh& ) noexcept,
	void *pContext,
	const SIRMeshCookSettings& settings
) noexcept
{
	m_pImport = nullptr;
	m_pIndexedImport = pImport;
	m_pStore = pStore;
	m_pContext = pContext;
	m_settings = settings;
}

bool SIRMeshCooker::setQuantization( const float ( &gridOrigin )[3], float fGridStep ) noexcept
{
	if ( !std::isfinite( fGridStep ) || fGridStep <= 0.0f ) {
		return false;
	}
	for ( uint32_t i = 0; i < 3; ++i ) {
		if ( !std::isfinite( gridOrigin[i] ) ) {
			return false;
		}
	}
	for ( uint32_t i = 0; i < 3; ++i ) {
		m_gridOrigin[i] = gridOrigin[i];
	}
	m_fGridStep = fGridStep;
	return true;
}

bool SIRMeshCooker::succeeded( void ) const noexcept
{
	return m_bLastSuccess;
}

void SIRMeshCooker::cook( const SIRString& path ) noexcept
{
	m_bLastSuccess = false;
	if ( m_pStore == nullptr ) {
		return;
	}

	SIRCookedMesh cooked( m_pAllocator );
	if ( m_pIndexedImport != nullptr ) {
		SIRSpan<const SIRMeshIndexedSurface> surfaces;
		if ( !m_pIndexedImport( m_pContext, path, surfaces ) || !cookIndexed( surfaces, m_settings, cooked ) ) {
			return;
		}
	} else {
		SIRSpan<const SIRPreparedMeshlet> meshlets;
		if ( m_pImport == nullptr || !m_pImport( m_pContext, path, meshlets ) || !cookPrepared( meshlets, m_gridOrigin, m_fGridStep, cooked ) ) {
			return;
		}
	}
	m_bLastSuccess = m_pStore( m_pContext, path, cooked );
}

// The temporary stream storage is only used while cooking.
static bool appendBytes( SIRVector<uint8_t>& rBytes, const uint8_t *pData, uint32_t nSize ) noexcept
{
	if ( nSize == 0 ) {
		return true;
	}
	SIRVectorAppendWriter<uint8_t> writer( rBytes );
	if ( writer.tryBeginAppend( nSize ) != SIRContainerResult::Ok ) {
		return false;
	}
	writer.appendRangeReserved( pData, nSize );
	return writer.commit() == SIRContainerResult::Ok;
}

static uint8_t encodeUnorm8( float fValue ) noexcept
{
	const float fClamped = fValue < 0.0f ? 0.0f : ( fValue > 1.0f ? 1.0f : fValue );
	return static_cast<uint8_t>( std::round( fClamped * 255.0f ) );
}

static bool encodeOct8( const float ( &rNormal )[3], uint8_t ( &rOut )[2] ) noexcept
{
	const float fSum = std::fabs( rNormal[0] ) + std::fabs( rNormal[1] ) + std::fabs( rNormal[2] );
	if ( !std::isfinite( fSum ) || fSum <= 0.0f ) {
		return false;
	}
	float fX = rNormal[0] / fSum;
	float fY = rNormal[1] / fSum;
	if ( rNormal[2] < 0 ) {
		const float fOldX = fX;
		fX = ( 1.0f - std::fabs( fY ) ) * ( fOldX < 0 ? -1.0f : 1.0f );
		fY = ( 1.0f - std::fabs( fOldX ) ) * ( fY < 0 ? -1.0f : 1.0f );
	}
	rOut[0] = encodeUnorm8( fX * 0.5f + 0.5f );
	rOut[1] = encodeUnorm8( fY * 0.5f + 0.5f );
	return true;
}

static bool encodeUV12( const float ( &rUV )[2], const float *pMin, const float *pMax, uint8_t ( &rOut )[3] ) noexcept
{
	uint32_t szQ[2] = {};
	for ( uint32_t i = 0; i < 2; ++i ) {
		if ( !std::isfinite( rUV[i] ) ) {
			return false;
		}
		const float fRange = pMax[i] - pMin[i];
		const float fNormalized = fRange > 0.0f ? ( rUV[i] - pMin[i] ) / fRange : 0.0f;
		const float fClamped = fNormalized < 0.0f ? 0.0f : ( fNormalized > 1.0f ? 1.0f : fNormalized );
		szQ[i] = static_cast<uint32_t>( std::round( fClamped * 4095.0f ) );
	}
	const uint32_t nPacked = szQ[0] | ( szQ[1] << 12 );
	rOut[0] = static_cast<uint8_t>( nPacked );
	rOut[1] = static_cast<uint8_t>( nPacked >> 8 );
	rOut[2] = static_cast<uint8_t>( nPacked >> 16 );
	return true;
}

static bool measureGrid( SIRSpan<const SIRMeshSourceVertex> vertices, const SIRMeshHeader& header, SIRMeshlet& rMeshlet ) noexcept
{
	SIRStaticVector<SIRArray<int32_t, 3>, 64> szGrid;
	int64_t szMin[3] = { INT64_MAX, INT64_MAX, INT64_MAX };
	int64_t szMax[3] = { INT64_MIN, INT64_MIN, INT64_MIN };
	float szPositionMin[3] = { INFINITY, INFINITY, INFINITY };
	float szPositionMax[3] = { -INFINITY, -INFINITY, -INFINITY };
	for ( size_t i = 0; i < vertices.size(); ++i ) {
		SIRArray<int32_t, 3> grid{};
		for ( uint32_t a = 0; a < 3; ++a ) {
			const float fPosition = vertices[i].szPosition[a];
			const double fGrid = std::round( ( double( fPosition ) - header.gridOrigin[a] ) / header.gridStep[a] );
			if ( !std::isfinite( fGrid ) || fGrid < INT32_MIN || fGrid > INT32_MAX ) {
				return false;
			}
			grid[a] = static_cast<int32_t>( fGrid );
			if ( fPosition < szPositionMin[a] ) {
				szPositionMin[a] = fPosition;
			}
			if ( fPosition > szPositionMax[a] ) {
				szPositionMax[a] = fPosition;
			}
		}
		if ( szGrid.tryPushBack( grid ) != SIRContainerResult::Ok ) {
			return false;
		}
	}
	for ( uint32_t i = 0; i < szGrid.size(); ++i ) {
		for ( uint32_t a = 0; a < 3; ++a ) {
			const int64_t nValue = szGrid[i][a];
			if ( nValue < szMin[a] ) {
				szMin[a] = nValue;
			}
			if ( nValue > szMax[a] ) {
				szMax[a] = nValue;
			}
		}
	}
	int64_t nSpan = 0;
	for ( uint32_t a = 0; a < 3; ++a ) {
		const int64_t nAxisSpan = szMax[a] - szMin[a];
		nSpan = nSpan > nAxisSpan ? nSpan : nAxisSpan;
		rMeshlet.gridOrigin[a] = static_cast<int32_t>( szMin[a] );
		rMeshlet.center[a] = szPositionMin[a] * 0.5f + szPositionMax[a] * 0.5f;
		if ( !std::isfinite( rMeshlet.center[a] ) ) {
			return false;
		}
	}
	if ( nSpan > 1023 ) {
		return false;
	}
	float fRadius2 = 0.0f;
	for ( size_t i = 0; i < vertices.size(); ++i ) {
		float fDist2 = 0.0f;
		for ( uint32_t a = 0; a < 3; ++a ) {
			const float fDelta = vertices[i].szPosition[a] - rMeshlet.center[a];
			fDist2 += fDelta * fDelta;
		}
		fRadius2 = fDist2 > fRadius2 ? fDist2 : fRadius2;
	}
	if ( !std::isfinite( fRadius2 ) ) {
		return false;
	}
	rMeshlet.fRadius = std::sqrt( fRadius2 );
	rMeshlet.szEncodings[0] = nSpan <= 255 ? SIRMeshEncoding::Position8x3 : SIRMeshEncoding::Position10x3;
	return true;
}

bool SIRMeshCooker::cookPrepared( SIRSpan<const SIRPreparedMeshlet> meshlets, const SIRVec3& gridOrigin, float fGridStep, SIRCookedMesh& output ) noexcept
{
	SIRMeshCookSettings settings{};
	for ( uint32_t iAxis = 0; iAxis < 3; ++iAxis ) {
		settings.gridOrigin[iAxis] = gridOrigin[iAxis];
	}
	settings.gridStep = fGridStep;
	return packGenerated( meshlets, {}, settings, output );
}

bool SIRMeshCooker::packGenerated(
	SIRSpan<const SIRPreparedMeshlet> meshlets,
	SIRSpan<const SIRMeshletGroup> groups,
	const SIRMeshCookSettings& settings,
	SIRCookedMesh& output
) noexcept
{
	if ( meshlets.empty() || !std::isfinite( settings.gridStep ) || settings.gridStep <= 0.0f || meshlets.size() > UINT32_MAX ) {
		return false;
	}
	SIRCookedMesh staged( m_pAllocator );
	SIRVector<uint8_t> szStreams[5] = { SIRVector<uint8_t>( m_pAllocator ),
		SIRVector<uint8_t>( m_pAllocator ),
		SIRVector<uint8_t>( m_pAllocator ),
		SIRVector<uint8_t>( m_pAllocator ),
		SIRVector<uint8_t>( m_pAllocator ) };
	SIRMeshHeader& header = staged.m_header;
	for ( uint32_t a = 0; a < 3; ++a ) {
		if ( !std::isfinite( settings.gridOrigin[a] ) ) {
			return false;
		}
		header.gridOrigin[a] = settings.gridOrigin[a];
		header.gridStep[a] = settings.gridStep;
	}
	header.uvMin[0] = header.uvMin[1] = std::numeric_limits<float>::max();
	header.uvMax[0] = header.uvMax[1] = -std::numeric_limits<float>::max();
	for ( size_t iSourceIndex = 0; iSourceIndex < meshlets.size(); iSourceIndex++ ) {
		const SIRPreparedMeshlet& source = meshlets[iSourceIndex];
		if ( source.spVertices.empty() || source.spVertices.size() > 64 || source.spTriangles.empty() || source.spTriangles.size() % 3 != 0 ||
			 source.spTriangles.size() > 378 ) {
			return false;
		}
		for ( size_t iVertexIndex = 0; iVertexIndex < source.spVertices.size(); iVertexIndex++ ) {
			const SIRMeshSourceVertex& vertex = source.spVertices[iVertexIndex];
			for ( uint32_t i = 0; i < 2; ++i ) {
				if ( !std::isfinite( vertex.szUV[i] ) ) {
					return false;
				}
				if ( vertex.szUV[i] < header.uvMin[i] ) {
					header.uvMin[i] = vertex.szUV[i];
				}
				if ( vertex.szUV[i] > header.uvMax[i] ) {
					header.uvMax[i] = vertex.szUV[i];
				}
			}
		}
	}
	for ( size_t iSourceIndex = 0; iSourceIndex < meshlets.size(); iSourceIndex++ ) {
		const SIRPreparedMeshlet& source = meshlets[iSourceIndex];
		SIRMeshlet meshlet{};
		meshlet.iGroup = source.iGroup;
		meshlet.iRefinedGroup = source.iRefinedGroup;
		meshlet.iMaterial = source.iMaterial;
		meshlet.nVertexCount = static_cast<uint16_t>( source.spVertices.size() );
		meshlet.nTriangleCount = static_cast<uint16_t>( source.spTriangles.size() / 3 );
		if ( !measureGrid( source.spVertices, header, meshlet ) ) {
			return false;
		}
		meshlet.szEncodings[1] = SIRMeshEncoding::NormalOct8x2;
		meshlet.szEncodings[2] = SIRMeshEncoding::TangentOct8x2Sign;
		meshlet.szEncodings[3] = SIRMeshEncoding::UVUNorm12x2;
		meshlet.szEncodings[4] = SIRMeshEncoding::Index8;
		uint8_t szRaw[5][512] = {};
		uint32_t szCounts[5] = {};
		for ( size_t iVertexIndex = 0; iVertexIndex < source.spVertices.size(); iVertexIndex++ ) {
			const SIRMeshSourceVertex& vertex = source.spVertices[iVertexIndex];
			uint8_t szPosition[4] = {};
			if ( !SIRPackMeshPosition( szPosition, vertex.szPosition, header, meshlet ) ) {
				return false;
			}
			const uint32_t nPositionBytes = SIRMeshEncodingSize( meshlet.szEncodings[0] );
			std::memcpy( szRaw[0] + szCounts[0], szPosition, nPositionBytes );
			szCounts[0] += nPositionBytes;

			uint8_t szNormal[2] = {};
			if ( !encodeOct8( vertex.szNormal, szNormal ) ) {
				return false;
			}
			std::memcpy( szRaw[1] + szCounts[1], szNormal, 2 );
			szCounts[1] += 2;

			uint8_t szTangent[2] = {};
			const float szXYZ[3] = { vertex.szTangent[0], vertex.szTangent[1], vertex.szTangent[2] };
			if ( !encodeOct8( szXYZ, szTangent ) || !std::isfinite( vertex.szTangent[3] ) ) {
				return false;
			}
			std::memcpy( szRaw[2] + szCounts[2], szTangent, 2 );
			szCounts[2] += 2;
			szRaw[2][szCounts[2]++] = vertex.szTangent[3] < 0.0f ? 0 : 1;

			uint8_t szUV[3] = {};
			if ( !encodeUV12( vertex.szUV, header.uvMin.data(), header.uvMax.data(), szUV ) ) {
				return false;
			}
			std::memcpy( szRaw[3] + szCounts[3], szUV, 3 );
			szCounts[3] += 3;
		}

		for ( uint32_t i = 0; i < source.spTriangles.size(); ++i ) {
			if ( source.spTriangles[i] >= source.spVertices.size() ) {
				return false;
			}
			szRaw[4][szCounts[4]++] = source.spTriangles[i];
		}

		for ( uint32_t i = 0; i < SIR_MESH_STREAM_COUNT; ++i ) {
			meshlet.szOffsets[i] = szStreams[i].size();
			if ( !appendBytes( szStreams[i], szRaw[i], szCounts[i] ) ) {
				return false;
			}
		}

		if ( staged.m_meshlets.tryPushBack( meshlet ) != SIRContainerResult::Ok ) {
			return false;
		}
	}

	SIRMeshletGroup group{};
	group.nMeshletCount = staged.m_meshlets.size();
	float szMin[3] = { INFINITY, INFINITY, INFINITY };
	float szMax[3] = { -INFINITY, -INFINITY, -INFINITY };
	for ( size_t iMeshletIndex = 0; iMeshletIndex < staged.m_meshlets.size(); iMeshletIndex++ ) {
		const SIRMeshlet& meshlet = staged.m_meshlets[iMeshletIndex];
		for ( uint32_t a = 0; a < 3; ++a ) {
			const float fMin = meshlet.center[a] - meshlet.fRadius;
			const float fMax = meshlet.center[a] + meshlet.fRadius;
			szMin[a] = fMin < szMin[a] ? fMin : szMin[a];
			szMax[a] = fMax > szMax[a] ? fMax : szMax[a];
		}
	}

	float fRadius2 = 0.0f;
	for ( uint32_t a = 0; a < 3; ++a ) {
		group.center[a] = ( szMin[a] + szMax[a] ) * 0.5f;
		const float fExtent = ( szMax[a] - szMin[a] ) * 0.5f;
		fRadius2 += fExtent * fExtent;
	}
	if ( !std::isfinite( fRadius2 ) ) {
		return false;
	}

	group.fRadius = std::sqrt( fRadius2 );
	if ( groups.empty() ) {
		group.iRefinedGroup = SIR_MESH_INVALID_GROUP;
		group.iMaterial = meshlets[0].iMaterial;
		if ( staged.m_groups.tryPushBack( group ) != SIRContainerResult::Ok ) {
			return false;
		}
	} else {
		for ( uint32_t iGroup = 0; iGroup < groups.size(); ++iGroup ) {
			if ( staged.m_groups.tryPushBack( groups[iGroup] ) != SIRContainerResult::Ok ) {
				return false;
			}
		}
	}

	// Cooked bytes are entirely dense. A meshlet record may cross a disk
	// page boundary; the loader gathers its streams before cache upload.
	// Physical residency never changes the asset-relative source offsets.
	for ( uint32_t iStream = 0; iStream < SIR_MESH_STREAM_COUNT; ++iStream ) {
		const uint32_t nStreamStart = staged.m_payload.size();
		header.szStreams[iStream].nOffset = nStreamStart;
		for ( uint32_t iMeshlet = 0; iMeshlet < staged.m_meshlets.size(); ++iMeshlet ) {
			SIRMeshlet& rMeshlet = staged.m_meshlets[iMeshlet];
			const uint32_t nItems = iStream == ( uint32_t )SIRMeshStream::Index ? rMeshlet.nTriangleCount * 3u : rMeshlet.nVertexCount;
			const uint32_t nBytes = nItems * SIRMeshEncodingSize( rMeshlet.szEncodings[iStream] );
			const uint32_t nSourceOffset = rMeshlet.szOffsets[iStream];
			const uint32_t nAbsoluteOffset = staged.m_payload.size();
			if ( !appendBytes( staged.m_payload, szStreams[iStream].data() + nSourceOffset, nBytes ) ) {
				return false;
			}
			rMeshlet.szOffsets[iStream] = nAbsoluteOffset - nStreamStart;
		}
		header.szStreams[iStream].nSize = staged.m_payload.size() - nStreamStart;
	}

	const uint64_t nPageCount = ( uint64_t( staged.m_payload.size() ) + SIR_MESH_PAGE_BYTES - 1 ) / SIR_MESH_PAGE_BYTES;
	const uint32_t nPages = static_cast<uint32_t>( nPageCount );
	if ( nPages == 0 ) {
		return false;
	}

	header.nPageCount = nPages;
	header.nMeshletCount = staged.m_meshlets.size();
	header.nGroupCount = staged.m_groups.size();
	for ( uint32_t i = 0; i < nPages; ++i ) {
		const uint32_t nOffset = i * SIR_MESH_PAGE_BYTES;
		const uint32_t nRemaining = staged.m_payload.size() - nOffset;
		const uint32_t nSize = nRemaining < SIR_MESH_PAGE_BYTES ? nRemaining : SIR_MESH_PAGE_BYTES;
		SIRMeshPageSource page{};
		page.nFileOffset = nOffset;
		page.nStoredSize = nSize;
		page.nDecodedSize = nSize;
		page.eCodec = SIRMeshPageCodec::Raw;
		if ( staged.m_pages.tryPushBack( page ) != SIRContainerResult::Ok ) {
			return false;
		}
	}

	if ( !packAttributeVariants( meshlets, staged ) ) {
		return false;
	}

	output = static_cast<SIRCookedMesh&&>( staged );
	return true;
}
