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

#include <Renderer/RHI/SIRRenderDevice.h>

static uint64_t allocateDeviceId( void ) noexcept
{
	static std::atomic<uint64_t> s_nNextId{ 1 };
	const uint64_t nId = s_nNextId.fetch_add( 1, std::memory_order_relaxed );
	if ( nId == 0 ) {
		abort();
	}
	return nId;
}

SIRRenderDevice::SIRRenderDevice( SIRResourceGraph& rGraph, SIRRenderBackend eBackend, SIRPipelineEra eEra ) noexcept
	: m_ResourceGraph( rGraph ),
	  m_eBackend( eBackend ),
	  m_eEra( eEra ),
	  m_nId( allocateDeviceId() ),
	  m_nGeneration( 0 ),
	  m_bInitialized( false ),
	  m_bLost( false )
{
}

SIRRenderResult SIRRenderDevice::initialize( void ) noexcept
{
	if ( m_bInitialized ) {
		return SIRRenderResult::Busy;
	}
	if ( m_nGeneration == UINT64_MAX ) {
		return SIRRenderResult::CapacityExceeded;
	}
	++m_nGeneration;
	m_Version = {};
	m_Capabilities = {};
	m_bLost.store( false, std::memory_order_release );

	const SIRRenderResult eResult = initializeNative();
	if ( eResult != SIRRenderResult::Success ) {
		m_Version = {};
		m_Capabilities = {};
		if ( eResult == SIRRenderResult::DeviceLost ) {
			markDeviceLost();
		}
		return eResult;
	}
	// The native hook must not return Success if initialization lost the device.
	m_bInitialized = true;
	if ( isLost() ) {
		const SIRRenderResult eShutdown = shutdown();
		if ( eShutdown != SIRRenderResult::Success && eShutdown != SIRRenderResult::DeviceLost ) {
			return eShutdown;
		}
		return SIRRenderResult::DeviceLost;
	}
	return SIRRenderResult::Success;
}

SIRRenderResult SIRRenderDevice::waitIdle( void ) noexcept
{
	if ( isLost() ) {
		return SIRRenderResult::DeviceLost;
	}
	if ( !m_bInitialized ) {
		return SIRRenderResult::InvalidResource;
	}
	const SIRRenderResult eResult = waitNativeIdle();
	if ( eResult == SIRRenderResult::DeviceLost ) {
		markDeviceLost();
	}
	return eResult;
}

SIRRenderResult SIRRenderDevice::shutdown( void ) noexcept
{
	if ( !m_bInitialized ) {
		return SIRRenderResult::Success;
	}
	const SIRRenderResult eResult = shutdownNative();
	if ( eResult == SIRRenderResult::DeviceLost ) {
		markDeviceLost();
	}
	if ( eResult == SIRRenderResult::Success || eResult == SIRRenderResult::DeviceLost ) {
		m_bInitialized = false;
		m_Version = {};
		m_Capabilities = {};
	}
	return eResult;
}
