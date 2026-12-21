/*
===========================================================================
SIREngine MPLv2 Source Code
Copyright (C) 2023-2027 Noah Van Til

This Source Code Form is subject to the terms of the Mozilla Public
License, v2. If a copy of the MPL was not distributed with this
file, You can obtain one at https://mozilla.org/MPL/2.0/.

This software is provided "as is", without warranty of any kind,
express or implied, including but not limited to the warranties
of merchantability, fitness for a particular purpose and noninfringement.
===========================================================================
*/

#ifndef __SIR_DXGI_FACTORY_H__
#define __SIR_DXGI_FACTORY_H__

#include "Core/Platform/SIRCompiler.h"
#include <Core/SIRPCH.h>
#include <cstdint>

#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif

#include "SIRDXGIShared.h"
#include <Renderer/RHI/SIRRenderDeviceFactory.h>
#include <Renderer/RHI/SIRRenderTypes.h>

enum class SIRDXGIFactoryVersion : uint8_t
{
	Invalid = UINT8_MAX,

	Factory0 = 0,
	Factory1,
	Factory2,
	Factory3,
	Factory4,
	Factory5,
	Factory6,
	Factory7
};

enum class SIRDXGIAdapterType : uint8_t
{
	Unknown,
	Hardware,
	Software,
	WARP
};

enum class SIRDXGIAdapterVersion : uint8_t
{
	Invalid = UINT8_MAX,

	Adapter0 = 0,
	Adapter1,
	Adapter2,
	Adapter3,
	Adapter4
};

enum class SIRDXGIVendor : uint32_t
{
	Unknown = 0x0000U,
	NVIDIA = 0x10DEU,
	AMD = 0x1002U,
	Intel = 0x8086U,
	Microsoft = 0x1414U,
	Qualcomm = 0x5143U,
	VMware = 0x15ADU,
	VirtualBox = 0x80EEU,
	Matrox = 0x102BU,
	S3 = 0x5333U,
	SiS = 0x1039U,
	VIA = 0x1106U
};

struct SIRDXGIDriverVersion
{
	uint16_t nMajor;
	uint16_t nMinor;
	uint16_t nBuild;
	uint16_t nRevision;
};

struct SIRDXGIFactoryCapabilities
{
	SIRDXGIFactoryVersion eVersion;

	bool bSupportsStereo;
	bool bSupportsModernSwapChains;
	bool bSupportsTearing;
	bool bSupportsGPUPreference;
	bool bSupportsAdapterNotifications;
	bool bSupportsWarpEnumeration;
};

struct SIRDXGIAdapterInfo
{
	Microsoft::WRL::ComPtr<IDXGIAdapter> pAdapter;

	SIRDXGIAdapterVersion eVersion;
	SIRDXGIAdapterType eType;
	SIRDXGIVendor eVendor;
	SIRDXGIDriverVersion DriverVersion;

	WCHAR szDescription[128];

	LUID luid;

	uint32_t nVendorID;
	uint32_t nDeviceID;
	uint32_t nSubSystemID;
	uint32_t nRevision;

	uint64_t nDedicatedVideoMemory;
	uint64_t nDedicatedSystemMemory;
	uint64_t nSharedSystemMemory;

	uint32_t eFlags;
};

class SIRDXGIFactory final : public SIRRenderDeviceFactory
{
public:
	SIRDXGIFactory( const SIRSharedPtr<SIRResourceGraph>& pGraph ) noexcept;
	SIRDXGIFactory( const SIRDXGIFactory& ) noexcept = delete;
	SIRDXGIFactory( SIRDXGIFactory&& ) noexcept = delete;
	~SIRDXGIFactory() noexcept override;

	SIRDXGIFactory& operator=( const SIRDXGIFactory& ) noexcept = delete;
	SIRDXGIFactory& operator=( SIRDXGIFactory&& ) noexcept = delete;

	SIR_NODISCARD SIRSpan<const SIRRenderDriverInfo>& getDrivers() const noexcept override;
	SIR_NODISCARD SIRRenderResult createDevice( SIRSharedPtr<SIRRenderDevice>& pDevice ) noexcept override;

	SIR_NODISCARD constexpr IDXGIFactory *get( void ) const noexcept;

	template<typename TFactory>
	SIR_NODISCARD constexpr Microsoft::WRL::ComPtr<TFactory> As( void ) const noexcept;

	SIR_NODISCARD constexpr SIRDXGIFactoryVersion getVersion( void ) const noexcept;
	SIR_NODISCARD constexpr const SIRDXGIFactoryCapabilities& getCapabilities( void ) const noexcept;
	SIR_NODISCARD constexpr bool supportsVersion( const SIRDXGIFactoryVersion eVersion ) const noexcept;

	SIR_NODISCARD SIRSpan<const SIRDXGIAdapterInfo> getAdapters( void ) const noexcept;

	SIR_NODISCARD const SIRDXGIAdapterInfo *findAdapterByLUID( const LUID& rLUID ) const noexcept;
	SIR_NODISCARD const SIRDXGIAdapterInfo *pickBestHardwareAdapter( void ) const noexcept;
	SIR_NODISCARD const SIRDXGIAdapterInfo *getWarpAdapter( void ) const noexcept;

private:
	SIR_NODISCARD SIRRenderResult queryFactoryVersion( void ) noexcept;
	SIR_NODISCARD SIRRenderResult queryFactoryCapabilities( void ) noexcept;

	SIR_NODISCARD SIRRenderResult enumerateAdapters( void ) noexcept;
	SIR_NODISCARD SIRRenderResult enumerateWarpAdapter( void ) noexcept;

	SIR_NODISCARD SIRRenderResult registerAdapter( const Microsoft::WRL::ComPtr<IDXGIAdapter>& pAdapter ) noexcept;

	SIR_NODISCARD SIRRenderResult queryAdapterVersion( SIRDXGIAdapterInfo& rInfo ) const noexcept;
	SIR_NODISCARD SIRRenderResult queryAdapterDescription( SIRDXGIAdapterInfo& rInfo ) const noexcept;

	SIR_NODISCARD SIRRenderResult queryDriverVersion( SIRDXGIAdapterInfo& rInfo ) const noexcept;

	void classifyAdapter( SIRDXGIAdapterInfo& rInfo ) const noexcept;

	Microsoft::WRL::ComPtr<IDXGIFactory> m_pFactory;
	SIRVector<SIRDXGIAdapterInfo> m_Adapters;
	SIRDXGIFactoryCapabilities m_Capabilities;
};

SIR_FORCEINLINE constexpr IDXGIFactory *SIRDXGIFactory::get( void ) const noexcept
{
	return m_pFactory.Get();
}

SIR_FORCEINLINE constexpr SIRDXGIFactoryVersion SIRDXGIFactory::getVersion( void ) const noexcept
{
	return m_Capabilities.eVersion;
}

SIR_FORCEINLINE constexpr const SIRDXGIFactoryCapabilities& SIRDXGIFactory::getCapabilities( void ) const noexcept
{
	return m_Capabilities;
}

SIR_FORCEINLINE constexpr bool SIRDXGIFactory::supportsVersion( const SIRDXGIFactoryVersion eVersion ) const noexcept
{
	return m_Capabilities.eVersion >= eVersion;
}

template<typename TFactory>
SIR_FORCEINLINE constexpr Microsoft::WRL::ComPtr<TFactory> SIRDXGIFactory::As( void ) const noexcept
{
	Microsoft::WRL::ComPtr<TFactory> pFactory;

	if ( m_pFactory != nullptr ) {
		const HRESULT hResult = m_pFactory.As( &pFactory );

		if ( FAILED( hResult ) ) {
			return nullptr;
		}
	}

	return pFactory;
}

#endif // __SIR_DXGI_FACTORY_H__
