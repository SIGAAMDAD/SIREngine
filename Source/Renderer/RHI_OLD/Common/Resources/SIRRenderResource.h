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

#ifndef __SIR_RENDER_RESOURCE_H__
#define __SIR_RENDER_RESOURCE_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include "../SIRRenderForwardDeclarations.h"
#include "../Types/SIRRenderTypes.h"
#include <Core/Containers/Sequences/SIRVector.h>
#include <Core/Memory/Pointers/SIRSharedPtr.h>
#include <Resources/SIRResourcePtr.h>
#include <Resources/SIRResourceReadPtr.h>

class SIRRenderResource
{
public:
	SIRRenderResource( const SIRRenderResource& rOther ) = delete;
	SIRRenderResource( SIRRenderResource&& rOther ) = delete;
	virtual ~SIRRenderResource() noexcept;

	[[nodiscard]] SIRRenderResult validateUse( void ) const noexcept;
	[[nodiscard]] SIRRenderResult validatePeer( const SIRRenderResource& rOther ) const noexcept;

	SIRRenderResource& operator=( const SIRRenderResource& rOther ) = delete;
	SIRRenderResource& operator=( SIRRenderResource&& rOther ) = delete;

	const SIRSharedPtr<SIRRenderDevice>& getDevice( void ) noexcept;
	const SIRSharedPtr<SIRRenderDevice>& getDevice( void ) const noexcept;

	// Caller must know the concrete device type; no RTTI or cross-device cast.
	// The concrete device definition must be visible when this template is instantiated.
	template <typename TDevice>
	TDevice& getDevice( void ) noexcept
	{
		static_assert( std::is_base_of_v<SIRRenderDevice, TDevice> );
		return static_cast<TDevice&>( *m_pDevice.get() );
	}

	template <typename TDevice>
	const TDevice& getDevice( void ) const noexcept
	{
		static_assert( std::is_base_of_v<SIRRenderDevice, TDevice> );
		return static_cast<const TDevice&>( *m_pDevice.get() );
	}

	SIRRenderDeviceIdentity getDeviceIdentity( void ) const noexcept;

	bool hasValidMetadata( void ) const noexcept
	{
		return m_bMetadataValid;
	}

	bool isValid( void ) const noexcept;

	bool isSameDevice( const SIRRenderResource& rOther ) const noexcept
	{
		const SIRRenderDeviceIdentity other = rOther.getDeviceIdentity();
		return other.nDeviceId == m_DeviceIdentity.nDeviceId && other.nDeviceEpoch == m_DeviceIdentity.nDeviceEpoch;
	}

	[[nodiscard]] SIRRenderResult queryExtension( SIRRenderExtensionParent eParent, SIRRenderExtensionHeader& rOutput ) const noexcept;

protected:
	static bool isValidHostAccess( SIRRenderCPUAccess eAccess, SIRRenderUpdateFrequency eFrequency ) noexcept;
	static SIRRenderResult validateMapFlags(
		SIRRenderCPUAccess eAccess,
		SIRRenderUpdateFrequency eFrequency,
		SIRRenderMapFlag eAvailable,
		SIRRenderMapFlag eRequested
	) noexcept;
	explicit SIRRenderResource( const SIRSharedPtr<SIRRenderDevice>& pDevice ) noexcept;
	const sirContainerAllocator_t *getHostAllocator( void ) const noexcept;

	void invalidateMetadata( void ) noexcept
	{
		m_bMetadataValid = false;
	}

	// Validate the actual native or software-backed representation.
	virtual bool isNativeValid( void ) const noexcept = 0;

	virtual SIRRenderResult queryNativeExtension(
		SIRRenderExtensionParent eParent [[maybe_unused]],
		SIRRenderExtensionHeader& rOutput [[maybe_unused]]
	) const noexcept
	{
		return SIRRenderResult::Unsupported;
	}

private:
	SIRSharedPtr<SIRRenderDevice> m_pDevice;
	SIRRenderDeviceIdentity m_DeviceIdentity;
	bool m_bMetadataValid{ true };
};

#endif // __SIR_RENDER_RESOURCE_H__
