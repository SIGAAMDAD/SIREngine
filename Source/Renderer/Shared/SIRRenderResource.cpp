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

#include <Renderer/RHI/SIRRenderResource.h>
#include <Renderer/RHI/SIRRenderDevice.h>
#include <Renderer/Shared/SIRRenderValidationUtils.h>

SIRRenderResource::SIRRenderResource( const SIRSharedPtr<SIRRenderDevice>& pDevice ) noexcept
	: m_pDevice( pDevice ),
	  m_DeviceIdentity{}
{
	if ( !m_pDevice ) {
		abort();
	}

	m_DeviceIdentity = m_pDevice->getDeviceIdentity();
}

bool SIRRenderResource::isValid( void ) const noexcept
{
	const SIRRenderDeviceIdentity currentIdentity = m_pDevice->getDeviceIdentity();
	if ( !SIRRenderIsDeviceGenerationUsable( m_DeviceIdentity, currentIdentity, m_pDevice->isInitialized(), m_pDevice->isLost() ) ) {
		return false;
	}

	return isNativeValid();
}
