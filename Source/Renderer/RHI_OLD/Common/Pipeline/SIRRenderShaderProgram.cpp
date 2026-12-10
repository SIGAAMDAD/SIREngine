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

#include "SIRRenderShaderProgram.h"
#include "SIRRenderShader.h"
#include <string.h>

template <typename T>
static bool copyProgramMetadata( SIRVector<T>& rDestination, SIRSpan<const T> source ) noexcept
{
	if ( !source.getSize() ) {
		return true;
	}
	if ( !source.getData() || source.getSize() > UINT32_MAX ) {
		return false;
	}
	return rDestination.tryAssignRange( source.getData(), static_cast<uint32_t>( source.getSize() ) ) == SIRContainerResult::SIR_CONTAINER_OK;
}

SIRRenderShaderProgram::SIRRenderShaderProgram(
	const SIRSharedPtr<SIRRenderDevice>& pDevice,
	const SIRRenderShaderProgramDesc& rDesc,
	const SIRResourcePtr<SIRRenderVertexArray>& pArray
) noexcept
	: SIRRenderResource( pDevice ),
	  m_pVertexArray( pArray ),
	  m_Shaders( getHostAllocator() ),
	  m_Constants( getHostAllocator() ),
	  m_ConstantBindings( getHostAllocator() ),
	  m_TextureBindings( getHostAllocator() ),
	  m_BufferBindings( getHostAllocator() )
{
	if ( validateDescription( rDesc ) != SIRRenderResult::Success || !copyProgramMetadata( m_Shaders, rDesc.shaders ) ||
		 !copyProgramMetadata( m_Constants, rDesc.constants ) ) {
		invalidateMetadata();
		return;
	}
	if ( !copyProgramMetadata( m_ConstantBindings, rDesc.constantBindings ) || !copyProgramMetadata( m_TextureBindings, rDesc.textureBindings ) ||
		 !copyProgramMetadata( m_BufferBindings, rDesc.bufferBindings ) ) {
		invalidateMetadata();
	}
}

template <typename T>
static bool validProgramSpan( SIRSpan<const T> span ) noexcept
{
	return span.getSize() <= UINT32_MAX && ( span.getData() || !span.getSize() );
}

static const SIRRenderConstantBlockDesc *findBlock( SIRSpan<const SIRRenderConstantBlockDesc> blocks, uint32_t nSlot ) noexcept
{
	for ( size_t i = 0; i < blocks.getSize(); ++i ) {
		if ( blocks[i].nSlot == nSlot ) {
			return &blocks[i];
		}
	}
	return nullptr;
}

SIRRenderResult SIRRenderShaderProgram::validateDescription( const SIRRenderShaderProgramDesc& rDesc ) noexcept
{
	if ( !rDesc.shaders.getSize() || !validProgramSpan( rDesc.shaders ) || !validProgramSpan( rDesc.constants ) ) {
		return SIRRenderResult::InvalidArgument;
	}
	if ( !validProgramSpan( rDesc.constantBindings ) || !validProgramSpan( rDesc.textureBindings ) || !validProgramSpan( rDesc.bufferBindings ) ) {
		return SIRRenderResult::InvalidArgument;
	}
	for ( size_t i = 0; i < rDesc.constants.getSize(); ++i ) {
		const SIRRenderConstantBlockDesc& rBlock = rDesc.constants[i];
		if ( !rBlock.nFloat4Count || findBlock( { rDesc.constants.getData(), i }, rBlock.nSlot ) ) {
			return SIRRenderResult::InvalidArgument;
		}
	}
	for ( size_t i = 0; i < rDesc.constantBindings.getSize(); ++i ) {
		const SIRRenderShaderConstantBinding& rBinding = rDesc.constantBindings[i];
		const SIRRenderConstantBlockDesc *pBlock = findBlock( rDesc.constants, rBinding.nBlockSlot );
		if ( !pBlock || !rBinding.nVectorCount || rBinding.eStage >= SIRRenderShaderStage::Count ) {
			return SIRRenderResult::InvalidArgument;
		}
		if ( !SIRRenderBufferRange{ rBinding.nFirstVector, rBinding.nVectorCount }.fits( pBlock->nFloat4Count ) ||
			 rBinding.eStorage > SIRRenderConstantStorage::UniformBuffer ) {
			return SIRRenderResult::InvalidArgument;
		}
		if ( !memchr( rBinding.szName, 0, sizeof( rBinding.szName ) ) ) {
			return SIRRenderResult::InvalidArgument;
		}
		if ( rBinding.eStorage == SIRRenderConstantStorage::FloatRegisters ) {
			if ( rBinding.nNativeOffset || rBinding.nNativeSlot > UINT32_MAX - rBinding.nVectorCount ) {
				return SIRRenderResult::InvalidArgument;
			}
		} else if ( rBinding.nNativeOffset > UINT32_MAX - rBinding.nVectorCount ) {
			return SIRRenderResult::InvalidArgument;
		}
	}
	for ( size_t i = 0; i < rDesc.textureBindings.getSize(); ++i ) {
		const SIRRenderShaderTextureBinding& rBinding = rDesc.textureBindings[i];
		if ( rBinding.eStage >= SIRRenderShaderStage::Count || rBinding.eDimension > SIRRenderTextureDimension::CubeArray ||
			 !memchr( rBinding.szName, 0, sizeof( rBinding.szName ) ) ) {
			return SIRRenderResult::InvalidArgument;
		}
		for ( size_t j = 0; j < i; ++j ) {
			if ( rDesc.textureBindings[j].nSlot == rBinding.nSlot && rDesc.textureBindings[j].eStage == rBinding.eStage ) {
				return SIRRenderResult::InvalidArgument;
			}
		}
	}
	for ( size_t i = 0; i < rDesc.bufferBindings.getSize(); ++i ) {
		const SIRRenderShaderBufferBinding& rBinding = rDesc.bufferBindings[i];
		if ( rBinding.eStage >= SIRRenderShaderStage::Count || rBinding.eKind > SIRRenderBufferViewKind::Typed ||
			 !memchr( rBinding.szName, 0, sizeof( rBinding.szName ) ) ) {
			return SIRRenderResult::InvalidArgument;
		}
		for ( size_t j = 0; j < i; ++j ) {
			if ( rDesc.bufferBindings[j].nSlot == rBinding.nSlot && rDesc.bufferBindings[j].eStage == rBinding.eStage ) {
				return SIRRenderResult::InvalidArgument;
			}
		}
	}
	return SIRRenderResult::Success;
}

const SIRRenderConstantBlockDesc *SIRRenderShaderProgram::findConstantBlock( uint32_t nSlot ) const noexcept
{
	return findBlock( getConstantBlocks(), nSlot );
}

const SIRRenderShaderTextureBinding *SIRRenderShaderProgram::findTextureBinding( uint32_t nSlot, SIRRenderShaderStage eStage ) const noexcept
{
	for ( uint32_t i = 0; i < m_TextureBindings.size(); ++i ) {
		if ( m_TextureBindings[i].nSlot == nSlot && m_TextureBindings[i].eStage == eStage ) {
			return &m_TextureBindings[i];
		}
	}
	return nullptr;
}

const SIRRenderShaderBufferBinding *SIRRenderShaderProgram::findBufferBinding( uint32_t nSlot, SIRRenderShaderStage eStage ) const noexcept
{
	for ( uint32_t i = 0; i < m_BufferBindings.size(); ++i ) {
		if ( m_BufferBindings[i].nSlot == nSlot && m_BufferBindings[i].eStage == eStage ) {
			return &m_BufferBindings[i];
		}
	}
	return nullptr;
}

SIRRenderResult SIRRenderShaderProgram::validateConstants( uint32_t nSlot, uint32_t nFirstVector, SIRSpan<const float> values ) const noexcept
{
	const SIRRenderResult eUse = validateUse();
	if ( eUse != SIRRenderResult::Success ) {
		return eUse;
	}
	const SIRRenderConstantBlockDesc *pBlock = findConstantBlock( nSlot );
	if ( !pBlock || ( values.getSize() && !values.getData() ) || values.getSize() % 4U ) {
		return SIRRenderResult::InvalidArgument;
	}
	return SIRRenderBufferRange{ nFirstVector, values.getSize() / 4U }.fits( pBlock->nFloat4Count ) ? SIRRenderResult::Success
																									: SIRRenderResult::InvalidArgument;
}

SIRRenderResult SIRRenderShaderProgram::validateStages( SIRSpan<const SIRRenderShader *const> shaders ) const noexcept
{
	if ( shaders.getSize() != m_Shaders.size() || !shaders.getData() || !shaders.getSize() ) {
		return SIRRenderResult::InvalidArgument;
	}
	uint32_t nStages = 0;
	for ( size_t i = 0; i < shaders.getSize(); ++i ) {
		const SIRRenderShader *pShader = shaders[i];
		if ( !pShader || pShader->getStage() >= SIRRenderShaderStage::Count ) {
			return SIRRenderResult::InvalidArgument;
		}
		const SIRRenderResult ePeer = validatePeer( *pShader );
		if ( ePeer != SIRRenderResult::Success ) {
			return ePeer;
		}
		const uint32_t nBit = 1U << static_cast<uint32_t>( pShader->getStage() );
		if ( pShader->getStage() <= SIRRenderShaderStage::Mesh && ( nStages & nBit ) ) {
			return SIRRenderResult::InvalidArgument;
		}
		nStages |= nBit;
	}
	const uint32_t nRasterMask = ( 1U << static_cast<uint32_t>( SIRRenderShaderStage::RayGeneration ) ) - 1U;
	if ( ( nStages & nRasterMask ) && ( nStages & ~nRasterMask ) ) {
		return SIRRenderResult::InvalidArgument;
	}
	const uint32_t nCompute = 1U << static_cast<uint32_t>( SIRRenderShaderStage::Compute );
	const uint32_t nTask = 1U << static_cast<uint32_t>( SIRRenderShaderStage::Task );
	const uint32_t nMesh = 1U << static_cast<uint32_t>( SIRRenderShaderStage::Mesh );
	const uint32_t nVertex = 1U << static_cast<uint32_t>( SIRRenderShaderStage::Vertex );
	const uint32_t nControl = 1U << static_cast<uint32_t>( SIRRenderShaderStage::TessellationControl );
	const uint32_t nEvaluation = 1U << static_cast<uint32_t>( SIRRenderShaderStage::TessellationEvaluation );
	const uint32_t nGeometry = 1U << static_cast<uint32_t>( SIRRenderShaderStage::Geometry );
	if ( ( nStages & nCompute ) && nStages != nCompute ) {
		return SIRRenderResult::InvalidArgument;
	}
	if ( ( nStages & nTask ) && !( nStages & nMesh ) ) {
		return SIRRenderResult::InvalidArgument;
	}
	if ( ( nStages & nMesh ) && ( nStages & ( nVertex | nControl | nEvaluation | nGeometry ) ) ) {
		return SIRRenderResult::InvalidArgument;
	}
	if ( ( ( nStages & nControl ) != 0 ) != ( ( nStages & nEvaluation ) != 0 ) ) {
		return SIRRenderResult::InvalidArgument;
	}
	for ( uint32_t i = 0; i < m_ConstantBindings.size(); ++i ) {
		if ( !( nStages & ( 1U << static_cast<uint32_t>( m_ConstantBindings[i].eStage ) ) ) ) {
			return SIRRenderResult::InvalidArgument;
		}
	}
	for ( uint32_t i = 0; i < m_TextureBindings.size(); ++i ) {
		if ( !( nStages & ( 1U << static_cast<uint32_t>( m_TextureBindings[i].eStage ) ) ) ) {
			return SIRRenderResult::InvalidArgument;
		}
	}
	for ( uint32_t i = 0; i < m_BufferBindings.size(); ++i ) {
		if ( !( nStages & ( 1U << static_cast<uint32_t>( m_BufferBindings[i].eStage ) ) ) ) {
			return SIRRenderResult::InvalidArgument;
		}
	}
	return SIRRenderResult::Success;
}
