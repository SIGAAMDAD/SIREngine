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

#ifndef __SIR_RNEDER_DRIVER_FACTORY_H__
#define __SIR_RNEDER_DRIVER_FACTORY_H__

#include <Core/SIRPCH.h>

#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif

#include <Core/Containers/Views/SIRSpan.h>
#include "SIRRenderTypes.h"
#include "SIRRenderDevice.h"

enum class SIRRenderVendor : uint32_t
{
	Unknown = 0x0000U,
	NVIDIA = 0x10DEU,
	AMD = 0x1002U,
	Intel = 0x8086U,
	Microsoft = 0x1414U,
	ARM = 0x13B5U,
	Qualcomm = 0x5143U,
	Imagination = 0x1010U,
	Apple = 0x106BU,
	VMware = 0x15ADU,
	Matrox = 0x102BU,
	S3 = 0x5333U,
	SiS = 0x1039U,
	VIA = 0x1106U
};

enum class SIRRenderDeviceType : uint8_t
{
	Unknown,
	Hardware,
	Integrated,
	Discrete,
	Virtual,
	Software
};

enum class SIRRenderDriverType : uint8_t
{
	Unknown,
	Native,
	Mesa,
	WARP,
	LLVMpipe,
	Softpipe,
	SwiftShader,
	Zink,
	DXVK,
	VKD3D,
	ANGLE,
	GDIGeneric
};

struct SIRRenderDriverInfo
{
	SIRRenderVendor eVendor = SIRRenderVendor::Unknown;
	SIRRenderDeviceType eDeviceType = SIRRenderDeviceType::Unknown;
	SIRRenderDriverType eDriverType = SIRRenderDriverType::Unknown;

	SIRRenderVersion apiVersion{};
	SIRRenderVersion driverVersion{};
	SIRRenderVersion shaderVersion{};

	uint32_t nVendorID = 0U;
	uint32_t nDeviceID = 0U;
	uint32_t nSubSystemID = 0U;
	uint32_t nRevision = 0U;

	uint64_t nDedicatedVideoMemory = 0U;
	uint64_t nDedicatedSystemMemory = 0U;
	uint64_t nSharedSystemMemory = 0U;

	uint8_t deviceUUID[16]{};
	uint8_t driverUUID[16]{};
	uint8_t deviceLUID[8]{};

	char szDeviceName[256]{};
	char szVendorName[128]{};
	char szDriverName[256]{};
	char szDriverVersion[128]{};

	bool bHasDeviceUUID = false;
	bool bHasDriverUUID = false;
	bool bHasDeviceLUID = false;
	bool bHasDriverVersion = false;
	bool bHasMemoryInfo = false;
};

struct SIRRenderDeviceCapabilities
{
	bool bSupportsCompute : 1;
	bool bSupportsGeometryShaders : 1;
	bool bSupportsTessellation : 1;

	bool bSupportsInstancing : 1;
	bool bSupportsIndirectDraw : 1;
	bool bSupportsMultiDrawIndirect : 1;

	bool bSupportsUniformBuffers : 1;
	bool bSupportsStorageBuffers : 1;

	bool bSupportsPersistentMapping : 1;
	bool bSupportsCoherentMapping : 1;

	bool bSupportsSparseBuffers : 1;
	bool bSupportsSparseTextures : 1;
	bool bSupportsBindlessTextures : 1;

	bool bSupportsTextureArrays : 1;
	bool bSupportsTextureViews : 1;
	bool bSupportsTextureCompression : 1;

	bool bSupportsDepthClamp : 1;
	bool bSupportsDepthBiasClamp : 1;

	bool bSupportsOcclusionQueries : 1;
	bool bSupportsTimestampQueries : 1;
	bool bSupportsPipelineStatistics : 1;

	bool bSupportsHDR : 1;
	bool bSupportsTearing : 1;
};

struct SIRRenderDeviceLimits
{
	uint32_t nMaxTextureSize1D;
	uint32_t nMaxTextureSize2D;
	uint32_t nMaxTextureSize3D;
	uint32_t nMaxTextureSizeCube;
	uint32_t nMaxTextureArrayLayers;

	uint32_t nMaxColorAttachments;
	uint32_t nMaxVertexAttributes;
	uint32_t nMaxVertexBindings;
	uint32_t nMaxViewports;

	uint32_t nMaxTextureBindings;
	uint32_t nMaxUniformBufferBindings;
	uint32_t nMaxStorageBufferBindings;

	uint64_t nMaxUniformBufferSize;
	uint64_t nMaxStorageBufferSize;

	uint64_t nUniformBufferOffsetAlignment;
	uint64_t nStorageBufferOffsetAlignment;

	uint32_t nMaxComputeWorkGroupCount[3];
	uint32_t nMaxComputeWorkGroupSize[3];
	uint32_t nMaxComputeWorkGroupInvocations;
	uint32_t nMaxComputeSharedMemorySize;

	float fMaxAnisotropy;
};

class SIRRenderDeviceFactory
{
public:
	SIRRenderDeviceFactory( const SIRRenderDeviceFactory& ) noexcept = delete;
	SIRRenderDeviceFactory( SIRRenderDeviceFactory&& ) noexcept = delete;
	virtual ~SIRRenderDeviceFactory() noexcept = default;

	SIRRenderDeviceFactory& operator=( const SIRRenderDeviceFactory& ) noexcept = delete;
	SIRRenderDeviceFactory& operator=( SIRRenderDeviceFactory&& ) noexcept = delete;

	SIR_NODISCARD virtual SIRSpan<const SIRRenderDriverInfo>& getDrivers() const noexcept = 0;
	SIR_NODISCARD virtual SIRRenderResult createDevice( SIRSharedPtr<SIRRenderDevice>& pDevice ) noexcept = 0;

protected:
	SIRRenderDeviceFactory( void ) noexcept = default;
};

#endif // __SIR_RNEDER_DRIVER_FACTORY_H__
