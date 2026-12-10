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

#include "SIRRenderResource.h"
#include "../SIRRenderDevice.h"
#include "../Types/SIRRenderExtensionValidation.h"
#include <stdlib.h>

SIRRenderResource::SIRRenderResource( const SIRSharedPtr<SIRRenderDevice>& pDevice ) noexcept
	: m_pDevice( pDevice ),
	  m_DeviceIdentity{}
{
	if ( !m_pDevice ) {
		abort();
	}

	m_DeviceIdentity = m_pDevice->getDeviceIdentity();
}

SIRRenderResource::~SIRRenderResource() noexcept = default;

const SIRSharedPtr<SIRRenderDevice>& SIRRenderResource::getDevice( void ) noexcept
{
	return m_pDevice;
}

const SIRSharedPtr<SIRRenderDevice>& SIRRenderResource::getDevice( void ) const noexcept
{
	return m_pDevice;
}

SIRRenderDeviceIdentity SIRRenderResource::getDeviceIdentity( void ) const noexcept
{
	return m_DeviceIdentity;
}

SIRRenderResult SIRRenderResource::queryExtension( SIRRenderExtensionParent eParent, SIRRenderExtensionHeader& rOutput ) const noexcept
{
	if ( !isValid() ) {
		return SIRRenderResult::InvalidResource;
	}
	if ( rOutput.pNext != nullptr ) {
		return SIRRenderResult::InvalidArgument;
	}
	const SIRRenderResult eResult = sirValidateRenderExtensionHeader( eParent, rOutput );
	if ( eResult != SIRRenderResult::Success ) {
		return eResult;
	}
	return queryNativeExtension( eParent, rOutput );
}

const sirContainerAllocator_t *SIRRenderResource::getHostAllocator( void ) const noexcept
{
	return m_pDevice->getHostAllocator();
}

SIRRenderResult SIRRenderResource::validateUse( void ) const noexcept
{
	if ( m_pDevice->isLost() ) {
		return SIRRenderResult::DeviceLost;
	}
	if ( !m_bMetadataValid || !m_pDevice->isInitialized() ) {
		return SIRRenderResult::InvalidResource;
	}
	const SIRRenderDeviceIdentity identity = m_pDevice->getDeviceIdentity();
	if ( identity.nDeviceId != m_DeviceIdentity.nDeviceId || identity.nDeviceEpoch != m_DeviceIdentity.nDeviceEpoch ) {
		return SIRRenderResult::InvalidResource;
	}
	return isNativeValid() ? SIRRenderResult::Success : SIRRenderResult::InvalidResource;
}

bool SIRRenderResource::isValid( void ) const noexcept
{
	return validateUse() == SIRRenderResult::Success;
}

SIRRenderResult SIRRenderResource::validatePeer( const SIRRenderResource& rOther ) const noexcept
{
	const SIRRenderResult eSelf = validateUse();
	if ( eSelf != SIRRenderResult::Success ) {
		return eSelf;
	}
	if ( !isSameDevice( rOther ) ) {
		return SIRRenderResult::InvalidResource;
	}
	return rOther.validateUse();
}

bool SIRRenderResource::isValidHostAccess( SIRRenderCPUAccess eAccess, SIRRenderUpdateFrequency eFrequency ) noexcept
{
	const uint32_t nAccess = static_cast<uint32_t>( eAccess );
	const uint32_t nAllowed = static_cast<uint32_t>( SIRRenderCPUAccess::Read | SIRRenderCPUAccess::Write );
	if ( ( nAccess & ~nAllowed ) != 0 || eFrequency > SIRRenderUpdateFrequency::Streaming ) {
		return false;
	}
	return eFrequency != SIRRenderUpdateFrequency::Immutable || ( eAccess & SIRRenderCPUAccess::Write ) == SIRRenderCPUAccess::None;
}

SIRRenderResult SIRRenderResource::validateMapFlags(
	SIRRenderCPUAccess eAccess,
	SIRRenderUpdateFrequency eFrequency,
	SIRRenderMapFlag eAvailable,
	SIRRenderMapFlag eRequested
) noexcept
{
	const SIRRenderMapFlag eRW = eRequested & ( SIRRenderMapFlag::Read | SIRRenderMapFlag::Write );
	if ( eRW == SIRRenderMapFlag::None ) {
		return SIRRenderResult::InvalidArgument;
	}
	const bool bWrite = ( eRW & SIRRenderMapFlag::Write ) != SIRRenderMapFlag::None;
	const bool bRead = ( eRW & SIRRenderMapFlag::Read ) != SIRRenderMapFlag::None;
	const SIRRenderMapFlag eDiscard = eRequested & ( SIRRenderMapFlag::DiscardRange | SIRRenderMapFlag::DiscardBuffer );
	const bool bNoOverwrite = ( eRequested & SIRRenderMapFlag::NoOverwrite ) != SIRRenderMapFlag::None;
	const bool bFlush = ( eRequested & SIRRenderMapFlag::FlushExplicit ) != SIRRenderMapFlag::None;
	if ( ( bWrite && ( eAccess & SIRRenderCPUAccess::Write ) == SIRRenderCPUAccess::None ) ||
		 ( bRead && ( eAccess & SIRRenderCPUAccess::Read ) == SIRRenderCPUAccess::None ) ) {
		return SIRRenderResult::InvalidArgument;
	}
	if ( bWrite && eFrequency == SIRRenderUpdateFrequency::Immutable ) {
		return SIRRenderResult::InvalidArgument;
	}
	if ( ( eDiscard != SIRRenderMapFlag::None || bNoOverwrite ) && ( !bWrite || bRead ) ) {
		return SIRRenderResult::InvalidArgument;
	}
	if ( eDiscard == ( SIRRenderMapFlag::DiscardRange | SIRRenderMapFlag::DiscardBuffer ) || ( eDiscard != SIRRenderMapFlag::None && bNoOverwrite ) ||
		 ( bFlush && !bWrite ) ) {
		return SIRRenderResult::InvalidArgument;
	}
	const SIRRenderMapFlag eKnown = SIRRenderMapFlag::Read | SIRRenderMapFlag::Write | SIRRenderMapFlag::DiscardRange | SIRRenderMapFlag::DiscardBuffer |
									SIRRenderMapFlag::NoOverwrite | SIRRenderMapFlag::DoNotWait | SIRRenderMapFlag::FlushExplicit;
	if ( ( eRequested & ~eKnown ) != SIRRenderMapFlag::None ) {
		return SIRRenderResult::InvalidArgument;
	}
	return ( eRequested & eAvailable ) == eRequested ? SIRRenderResult::Success : SIRRenderResult::Unsupported;
}
