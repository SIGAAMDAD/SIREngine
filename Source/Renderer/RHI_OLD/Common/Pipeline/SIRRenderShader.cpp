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

#include "SIRRenderShader.h"
#include <string.h>

SIRRenderShader::SIRRenderShader( const SIRSharedPtr<SIRRenderDevice>& pDevice, const SIRRenderShaderCode& rCode ) noexcept
	: SIRRenderResource( pDevice ),
	  m_Code( rCode ),
	  m_Bytes( getHostAllocator() ),
	  m_BindingMetadata( getHostAllocator() )
{
	m_Code.bytes = {};
	m_Code.bindingMetadata = {};
	if ( validateCode( rCode ) != SIRRenderResult::Success ) {
		invalidateMetadata();
		return;
	}
	if ( m_Bytes.tryAssignRange( static_cast<const uint8_t *>( rCode.bytes.pData ), static_cast<uint32_t>( rCode.bytes.nSizeBytes ) ) !=
		 SIRContainerResult::SIR_CONTAINER_OK ) {
		invalidateMetadata();
		return;
	}
	if ( rCode.bindingMetadata.nSizeBytes &&
		 m_BindingMetadata.tryAssignRange(
			 static_cast<const uint8_t *>( rCode.bindingMetadata.pData ), static_cast<uint32_t>( rCode.bindingMetadata.nSizeBytes )
		 ) != SIRContainerResult::SIR_CONTAINER_OK ) {
		invalidateMetadata();
		return;
	}
	m_Code.bytes = { m_Bytes.data(), m_Bytes.size() };
	m_Code.bindingMetadata = { m_BindingMetadata.data(), m_BindingMetadata.size() };
}

SIRRenderResult SIRRenderShader::validateCode( const SIRRenderShaderCode& rCode ) noexcept
{
	if ( !rCode.bytes.isValid() || !rCode.bytes.nSizeBytes || rCode.bytes.nSizeBytes > UINT32_MAX ) {
		return SIRRenderResult::InvalidArgument;
	}
	if ( !rCode.bindingMetadata.isValid() || rCode.bindingMetadata.nSizeBytes > UINT32_MAX ) {
		return SIRRenderResult::InvalidArgument;
	}
	if ( rCode.eStage >= SIRRenderShaderStage::Count || rCode.eFormat > SIRRenderShaderFormat::ARBAssembly ||
		 !memchr( rCode.szEntryPoint, 0, sizeof( rCode.szEntryPoint ) ) ) {
		return SIRRenderResult::InvalidArgument;
	}
	if ( ( rCode.eFormat == SIRRenderShaderFormat::Spirv || rCode.eFormat == SIRRenderShaderFormat::D3DShaderTokens ) && rCode.bytes.nSizeBytes % 4U ) {
		return SIRRenderResult::InvalidArgument;
	}
	return SIRRenderResult::Success;
}

static bool sameBytes( SIRRenderByteView left, SIRRenderByteView right ) noexcept
{
	if ( left.nSizeBytes != right.nSizeBytes ) {
		return false;
	}
	return !left.nSizeBytes || memcmp( left.pData, right.pData, static_cast<size_t>( left.nSizeBytes ) ) == 0;
}

bool SIRRenderShader::matchesArtifact( const SIRRenderShaderCode& rCode ) const noexcept
{
	if ( !hasValidMetadata() || validateCode( rCode ) != SIRRenderResult::Success ) {
		return false;
	}
	if ( m_Code.eStage != rCode.eStage || m_Code.eFormat != rCode.eFormat || strcmp( m_Code.szEntryPoint, rCode.szEntryPoint ) != 0 ) {
		return false;
	}
	const SIRRenderVersion target = m_Code.targetVersion;
	if ( target.nMajor != rCode.targetVersion.nMajor || target.nMinor != rCode.targetVersion.nMinor || target.nPatch != rCode.targetVersion.nPatch ) {
		return false;
	}
	return sameBytes( m_Code.bytes, rCode.bytes ) && sameBytes( m_Code.bindingMetadata, rCode.bindingMetadata );
}
