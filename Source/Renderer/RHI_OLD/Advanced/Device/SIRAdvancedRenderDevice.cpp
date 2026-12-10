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

#include "SIRAdvancedRenderDevice.h"
#include "../Memory/SIRRenderMemoryAllocator.h"

SIRRenderResult SIRAdvancedRenderDevice::registerCommandProfile( const SIRRenderCommandProfile& rProfile, uint32_t& rIndex ) noexcept
{
	if ( !isInitializing() ) {
		return SIRRenderResult::Busy;
	}
	const uint32_t nIndex = m_CommandProfiles.size();
	const SIRContainerResult eResult = m_CommandProfiles.tryPushBack( rProfile );
	if ( eResult != SIRContainerResult::SIR_CONTAINER_OK ) {
		return eResult == SIRContainerResult::SIR_CONTAINER_OUT_OF_MEMORY ? SIRRenderResult::OutOfMemory : SIRRenderResult::CapacityExceeded;
	}
	rIndex = nIndex;
	return SIRRenderResult::Success;
}

SIRRenderCommandSupport SIRAdvancedRenderDevice::getCommandSupport( uint32_t nProfile, SIRRenderCommandOp eOperation ) const noexcept
{
	const uint32_t nOperation = static_cast<uint32_t>( eOperation );
	if ( !isInitialized() || isLost() || nProfile >= m_CommandProfiles.size() ) {
		return {};
	}
	if ( nOperation >= static_cast<uint32_t>( SIRRenderCommandOp::Count ) ) {
		return {};
	}
	return m_CommandProfiles[nProfile][nOperation];
}

SIRRenderResult SIRAdvancedRenderDevice::createGlobalBuffer( const SIRRenderGlobalBufferDesc& rDesc, SIRResourcePtr<SIRRenderGlobalBuffer>& pOut ) noexcept
{
	const SIRRenderResult eReady = checkReady();
	if ( eReady != SIRRenderResult::Success ) {
		return eReady;
	}
	if ( rDesc.nMinimumRangeAlignment == 0 ) {
		return SIRRenderResult::InvalidArgument;
	}
	const SIRRenderResult eResult = validateBuffer( rDesc.buffer );
	if ( eResult != SIRRenderResult::Success ) {
		return eResult;
	}
	return createNativeGlobalBuffer( rDesc, pOut );
}

SIRRenderResult SIRAdvancedRenderDevice::createNativeBuffer( const SIRRenderBufferDesc& rDesc, SIRResourcePtr<SIRRenderStorageBuffer>& pOut ) noexcept
{
	return getMemoryAllocator().allocateBuffer( rDesc, pOut );
}

SIRRenderResult SIRAdvancedRenderDevice::createNativeVertexBuffer( const SIRRenderBufferDesc& rDesc, SIRResourcePtr<SIRRenderVertexBuffer>& pOut ) noexcept
{
	return getMemoryAllocator().allocateVertexBuffer( rDesc, pOut );
}

SIRRenderResult SIRAdvancedRenderDevice::createNativeIndexBuffer(
	const SIRRenderBufferDesc& rDesc,
	SIRRenderIndexType eType,
	SIRResourcePtr<SIRRenderIndexBuffer>& pOut
) noexcept
{
	return getMemoryAllocator().allocateIndexBuffer( rDesc, eType, pOut );
}

SIRRenderResult SIRAdvancedRenderDevice::createNativeTexture( const SIRRenderTextureDesc& rDesc, SIRResourcePtr<SIRRenderTexture>& pOut ) noexcept
{
	return getMemoryAllocator().allocateTexture( rDesc, pOut );
}
