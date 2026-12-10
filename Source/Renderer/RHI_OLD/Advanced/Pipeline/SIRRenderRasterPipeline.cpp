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

#include "SIRRenderRasterPipeline.h"

#include <Core/Memory/SIRRawStorage.h>

// Core computes checked plane offsets; all raster metadata records are trivial values.
template <typename T>
static SIRSpan<const T> copyPlane( void *pMemory, size_t nOffset, SIRSpan<const T> source ) noexcept
{
	static_assert( std::is_trivially_destructible_v<T> && std::is_nothrow_copy_constructible_v<T> );
	static_assert( alignof( T ) <= alignof( max_align_t ) );
	if ( source.getSize() == 0 ) {
		return {};
	}
	T *pValues = reinterpret_cast<T *>( static_cast<uint8_t *>( pMemory ) + nOffset );
	for ( size_t i = 0; i < source.getSize(); ++i ) {
		::new ( pValues + i ) T( source[i] );
	}
	return SIRSpan<const T>( pValues, source.getSize() );
}

template <typename T>
static bool appendPlane( size_t nPrefix, SIRSpan<const T> source, SIRRawStorage::Layout& rLayout ) noexcept
{
	return ( source.getSize() == 0 || source.getData() != nullptr ) && SIRRawStorage::appendPlane<T>( nPrefix, source.getSize(), rLayout );
}

SIRRenderRasterPipeline::SIRRenderRasterPipeline( const SIRSharedPtr<SIRRenderDevice>& pDevice, const Configuration& rConfig ) noexcept
	: SIRRenderPipeline( pDevice, rConfig.eKind, rConfig.pLayout, rConfig.pProgram ),
	  m_Targets( rConfig.targets ),
	  m_State( rConfig.state ),
	  m_VertexLayout{}
{
	m_Targets.extensions = {};
	m_Targets.colorFormats = {};
	m_State.extensions = {};
	m_State.raster.extensions = {};
	m_State.depthStencil.extensions = {};
	m_State.blend.extensions = {};
	m_State.blend.attachments = {};
	SIRRawStorage::Layout formats{}, blend{}, bindings{}, attributes{};
	if ( !appendPlane( 0, rConfig.targets.colorFormats, formats ) || !appendPlane( formats.nBytes, rConfig.state.blend.attachments, blend ) ) {
		invalidateMetadata();
		return;
	}
	if ( !appendPlane( blend.nBytes, rConfig.vertexLayout.bindings, bindings ) ||
		 !appendPlane( bindings.nBytes, rConfig.vertexLayout.attributes, attributes ) ) {
		invalidateMetadata();
		return;
	}
	if ( SIRRawStorage::tryAllocate( getHostAllocator(), attributes.nBytes, alignof( max_align_t ), &m_pMetadata ) != SIRContainerResult::SIR_CONTAINER_OK ) {
		invalidateMetadata();
		return;
	}
	m_nMetadataBytes = attributes.nBytes;
	m_Targets.colorFormats = copyPlane( m_pMetadata, formats.nOffset, rConfig.targets.colorFormats );
	m_State.blend.attachments = copyPlane( m_pMetadata, blend.nOffset, rConfig.state.blend.attachments );
	m_VertexLayout.bindings = copyPlane( m_pMetadata, bindings.nOffset, rConfig.vertexLayout.bindings );
	m_VertexLayout.attributes = copyPlane( m_pMetadata, attributes.nOffset, rConfig.vertexLayout.attributes );
	for ( size_t i = 0; i < m_State.blend.attachments.getSize(); ++i ) {
		const_cast<SIRRenderBlendAttachmentState&>( m_State.blend.attachments[i] ).extensions = {};
	}
}

SIRRenderRasterPipeline::~SIRRenderRasterPipeline() noexcept
{
	SIRRawStorage::deallocate( getHostAllocator(), m_pMetadata, m_nMetadataBytes, alignof( max_align_t ) );
}
