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

#include "SIRRenderVertexArray.h"
#include "SIRRenderStorageBuffer.h"
#include <string.h>

SIRRenderVertexArray::SIRRenderVertexArray( const SIRSharedPtr<SIRRenderDevice>& pDevice, const SIRRenderVertexLayout& rLayout ) noexcept
	: SIRRenderResource( pDevice ),
	  m_Bindings( getHostAllocator() ),
	  m_Attributes( getHostAllocator() )
{
	if ( validateLayout( rLayout ) != SIRRenderResult::Success ) {
		invalidateMetadata();
		return;
	}
	if ( rLayout.bindings.getSize() &&
		 ( !rLayout.bindings.getData() || m_Bindings.tryAssignRange( rLayout.bindings.getData(), static_cast<uint32_t>( rLayout.bindings.getSize() ) ) !=
											  SIRContainerResult::SIR_CONTAINER_OK ) ) {
		invalidateMetadata();
		return;
	}
	if ( rLayout.attributes.getSize() &&
		 ( !rLayout.attributes.getData() ||
			 m_Attributes.tryAssignRange( rLayout.attributes.getData(), static_cast<uint32_t>( rLayout.attributes.getSize() ) ) !=
				 SIRContainerResult::SIR_CONTAINER_OK ) ) {
		invalidateMetadata();
	}
}

SIRRenderResult SIRRenderVertexArray::validateLayout( const SIRRenderVertexLayout& rLayout ) noexcept
{
	if ( rLayout.bindings.getSize() > UINT32_MAX || rLayout.attributes.getSize() > UINT32_MAX ) {
		return SIRRenderResult::InvalidArgument;
	}
	if ( ( rLayout.bindings.getSize() && !rLayout.bindings.getData() ) || ( rLayout.attributes.getSize() && !rLayout.attributes.getData() ) ) {
		return SIRRenderResult::InvalidArgument;
	}
	for ( size_t i = 0; i < rLayout.bindings.getSize(); ++i ) {
		if ( !rLayout.bindings[i].nStrideBytes || rLayout.bindings[i].eRate > SIRRenderVertexRate::PerInstance ) {
			return SIRRenderResult::InvalidArgument;
		}
		for ( size_t j = 0; j < i; ++j ) {
			if ( rLayout.bindings[j].nBinding == rLayout.bindings[i].nBinding ) {
				return SIRRenderResult::InvalidArgument;
			}
		}
	}
	for ( size_t i = 0; i < rLayout.attributes.getSize(); ++i ) {
		const SIRRenderVertexAttribute& rAttribute = rLayout.attributes[i];
		if ( rAttribute.eFormat == SIRRenderFormat::Unknown || rAttribute.eFormat > SIRRenderFormat::D24Unorm ||
			 !memchr( rAttribute.szName, 0, sizeof( rAttribute.szName ) ) ) {
			return SIRRenderResult::InvalidArgument;
		}
		if ( rAttribute.eSemantic > SIRRenderVertexSemantic::Custom || rAttribute.eInterpretation > SIRRenderVertexInterpretation::Integer ) {
			return SIRRenderResult::InvalidArgument;
		}
		bool bFound = false;
		for ( size_t j = 0; j < rLayout.bindings.getSize(); ++j ) {
			if ( rLayout.bindings[j].nBinding == rAttribute.nBinding ) {
				bFound = rAttribute.nOffsetBytes < rLayout.bindings[j].nStrideBytes;
				break;
			}
		}
		if ( !bFound ) {
			return SIRRenderResult::InvalidArgument;
		}
		for ( size_t j = 0; j < i; ++j ) {
			if ( rLayout.attributes[j].nLocation == rAttribute.nLocation ) {
				return SIRRenderResult::InvalidArgument;
			}
		}
	}
	return SIRRenderResult::Success;
}

const SIRRenderVertexBinding *SIRRenderVertexArray::findBinding( uint32_t nBinding ) const noexcept
{
	for ( uint32_t i = 0; i < m_Bindings.size(); ++i ) {
		if ( m_Bindings[i].nBinding == nBinding ) {
			return &m_Bindings[i];
		}
	}
	return nullptr;
}

const SIRRenderVertexAttribute *SIRRenderVertexArray::findAttribute( uint32_t nLocation ) const noexcept
{
	for ( uint32_t i = 0; i < m_Attributes.size(); ++i ) {
		if ( m_Attributes[i].nLocation == nLocation ) {
			return &m_Attributes[i];
		}
	}
	return nullptr;
}

static bool equalBinding( const SIRRenderVertexBinding& rLeft, const SIRRenderVertexBinding& rRight ) noexcept
{
	return rLeft.nStrideBytes == rRight.nStrideBytes && rLeft.nInstanceDivisor == rRight.nInstanceDivisor && rLeft.eRate == rRight.eRate;
}

static bool equalAttribute( const SIRRenderVertexAttribute& rLeft, const SIRRenderVertexAttribute& rRight ) noexcept
{
	if ( rLeft.nBinding != rRight.nBinding || rLeft.nOffsetBytes != rRight.nOffsetBytes || rLeft.eFormat != rRight.eFormat ) {
		return false;
	}
	if ( rLeft.eSemantic != rRight.eSemantic || rLeft.nSemanticIndex != rRight.nSemanticIndex || rLeft.eInterpretation != rRight.eInterpretation ) {
		return false;
	}
	return strncmp( rLeft.szName, rRight.szName, sizeof( rLeft.szName ) ) == 0;
}

bool SIRRenderVertexArray::matchesLayout( const SIRRenderVertexLayout& rLayout ) const noexcept
{
	if ( !hasValidMetadata() || rLayout.bindings.getSize() != m_Bindings.size() || rLayout.attributes.getSize() != m_Attributes.size() ) {
		return false;
	}
	if ( validateLayout( rLayout ) != SIRRenderResult::Success ) {
		return false;
	}
	for ( uint32_t i = 0; i < m_Bindings.size(); ++i ) {
		const SIRRenderVertexBinding *pBinding = findBinding( rLayout.bindings[i].nBinding );
		if ( !pBinding || !equalBinding( *pBinding, rLayout.bindings[i] ) ) {
			return false;
		}
	}
	for ( uint32_t i = 0; i < m_Attributes.size(); ++i ) {
		const SIRRenderVertexAttribute *pAttribute = findAttribute( rLayout.attributes[i].nLocation );
		if ( !pAttribute || !equalAttribute( *pAttribute, rLayout.attributes[i] ) ) {
			return false;
		}
	}
	return true;
}

SIRRenderResult SIRRenderVertexArray::getStreamRange(
	uint32_t nBinding,
	uint64_t nFirstElement,
	uint64_t nElementCount,
	SIRRenderBufferRange& rRange
) const noexcept
{
	const SIRRenderVertexBinding *pBinding = findBinding( nBinding );
	if ( !pBinding || !hasValidMetadata() || !pBinding->nStrideBytes ) {
		return SIRRenderResult::InvalidArgument;
	}
	const uint64_t nCapacity = UINT64_MAX / pBinding->nStrideBytes;
	if ( nFirstElement > nCapacity || nElementCount > nCapacity - nFirstElement ) {
		return SIRRenderResult::CapacityExceeded;
	}
	rRange = { nFirstElement * pBinding->nStrideBytes, nElementCount * pBinding->nStrideBytes };
	return SIRRenderResult::Success;
}

SIRRenderResult SIRRenderVertexArray::validateStream(
	uint32_t nBinding,
	const SIRRenderStorageBuffer& rBuffer,
	uint64_t nOffsetBytes,
	const SIRRenderBufferRange& rStreamRange
) const noexcept
{
	const SIRRenderResult ePeer = validatePeer( rBuffer );
	if ( ePeer != SIRRenderResult::Success ) {
		return ePeer;
	}
	const SIRRenderVertexBinding *pBinding = findBinding( nBinding );
	if ( !pBinding || !rBuffer.hasUsage( SIRRenderBufferUsage::Vertex ) || nOffsetBytes > rBuffer.getSize() ) {
		return SIRRenderResult::InvalidArgument;
	}
	if ( !rStreamRange.fits( rBuffer.getSize() - nOffsetBytes ) ) {
		return SIRRenderResult::InvalidArgument;
	}
	if ( rBuffer.isMapped() && !rBuffer.isPersistentlyMapped() ) {
		return SIRRenderResult::Busy;
	}
	return SIRRenderResult::Success;
}
