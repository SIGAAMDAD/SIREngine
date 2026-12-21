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

#ifndef __SIR_EDITOR_UI_BACKEND_H__
#define __SIR_EDITOR_UI_BACKEND_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifndef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include "SIREditorDrawPacket.h"

enum class SIREditorBackendStatus : uint32_t
{
	Ok = 0,
	InvalidArgument,
	InvalidPacket,
	PreparedOnly,
	UnsupportedMultiDraw,
	NotImplemented,
	WrongPhase
};

enum class SIREditorBackendKind : uint32_t
{
	OpenGL = 0,
	Vulkan,
	D3D11,
	D3D12
};

struct SIREditorPacketView
{
	uint64_t frameId;
	const SIREditorIndirectArgs *pArguments;
	uint32_t nArgumentCount;
	uint32_t nIndexCount;
	uint32_t nInstanceKeyCount;
	uint32_t nTextureSlotCount;
	bool bTargetValid;
};

struct SIREditorBackendCapabilities
{
	bool bMultiDraw;
	bool bTemporaryReady;
	bool bSIRDriverReady;
	uint32_t nTextureSlotCapacity;
};

struct SIREditorPreparedBatch
{
	uint64_t frameId;
	uint32_t nCommandCount;
	uint32_t nIntendedCallCount;
	uint32_t nActualCallCount;
	SIREditorBackendStatus eStatus;
	bool bPrepared;
	bool bConsumed;
};

struct SIREditorBackendDesc
{
	uint32_t nTextureSlotCapacity;
	bool bMultiDrawAvailable;
};

class SIREditorUIBackend
{
public:
	virtual ~SIREditorUIBackend( void ) noexcept = default;
	virtual SIREditorBackendStatus initialize( const SIREditorBackendDesc& desc ) noexcept = 0;
	virtual SIREditorBackendCapabilities getCapabilities( void ) const noexcept = 0;
	virtual SIREditorBackendStatus prepare( const SIREditorPacketView& packet, SIREditorPreparedBatch& rOut ) noexcept = 0;
	virtual SIREditorBackendStatus submit( SIREditorPreparedBatch& rBatch ) noexcept = 0;
	virtual void shutdown( void ) noexcept = 0;
};

class SIREditorCPUBackendStub : public SIREditorUIBackend
{
public:
	explicit SIREditorCPUBackendStub( SIREditorBackendKind eKind ) noexcept;
	SIREditorBackendStatus initialize( const SIREditorBackendDesc& desc ) noexcept override;
	SIREditorBackendCapabilities getCapabilities( void ) const noexcept override;
	SIREditorBackendStatus prepare( const SIREditorPacketView& packet, SIREditorPreparedBatch& rOut ) noexcept override;
	SIREditorBackendStatus submit( SIREditorPreparedBatch& rBatch ) noexcept override;
	void shutdown( void ) noexcept override;

private:
	SIREditorBackendKind m_eKind;
	SIREditorBackendDesc m_Desc;
	bool m_bInitialized;
};

// Explicit adapter names keep the native backend selection surface clear while
// making their current CPU-only status part of the type contract.
class SIREditorOpenGLBackend final : public SIREditorCPUBackendStub
{
public:
	SIREditorOpenGLBackend( void ) noexcept
		: SIREditorCPUBackendStub( SIREditorBackendKind::OpenGL )
	{
	}
};

class SIREditorVulkanBackend final : public SIREditorCPUBackendStub
{
public:
	SIREditorVulkanBackend( void ) noexcept
		: SIREditorCPUBackendStub( SIREditorBackendKind::Vulkan )
	{
	}
};

class SIREditorD3D11Backend final : public SIREditorCPUBackendStub
{
public:
	SIREditorD3D11Backend( void ) noexcept
		: SIREditorCPUBackendStub( SIREditorBackendKind::D3D11 )
	{
	}
};

class SIREditorD3D12Backend final : public SIREditorCPUBackendStub
{
public:
	SIREditorD3D12Backend( void ) noexcept
		: SIREditorCPUBackendStub( SIREditorBackendKind::D3D12 )
	{
	}
};

#endif // __SIR_EDITOR_UI_BACKEND_H__
