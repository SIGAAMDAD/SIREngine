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

#ifndef __SIR_D3D9_FRAGMENT_SHADER_H__
#define __SIR_D3D9_FRAGMENT_SHADER_H__

#include <Core/SIRPCH.h>

#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif

#include "SIRD3D9Shared.h"
#include "../DirectX/SIRDirectXFragmentShader.h"

class SIRD3D9FragmentShader final : public SIRDirectXFragmentShader<IDirect3DPixelShader9>
{
public:
	explicit SIRD3D9FragmentShader( const SIRSharedPtr<SIRRenderDevice>& pDevice, const SIRRenderShaderDesc& rDesc ) noexcept;
	SIRD3D9FragmentShader( const SIRD3D9FragmentShader& ) noexcept = delete;
};

#endif // __SIR_D3D9_FRAGMENT_SHADER_H__
