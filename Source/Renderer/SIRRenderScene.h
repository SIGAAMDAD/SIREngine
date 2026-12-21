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

#ifndef __SIR_RENDER_SCENE_H__
#define __SIR_RENDER_SCENE_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include "RHI/SIRRenderSharedBuffer.h"
//#include "RHI/SIRRenderUploadBuffer.h"
#include <World/SIRScene.h>
#include <Core/Systems/SIREngineSystem.h>

/**
 * @brief
 */
class SIRRenderScene final
{
public:
	explicit SIRRenderScene( const SIRSharedPtr<SIRScene>& pScene ) noexcept;
	SIRRenderScene( const SIRRenderScene& ) noexcept = delete;
	SIRRenderScene( SIRRenderScene&& ) noexcept = delete;
	~SIRRenderScene() noexcept;

	SIRSystemResult update( float fDeltaSeconds ) noexcept;

private:
	SIRSharedPtr<SIRScene> m_pScene;

	SIRResourcePtr<SIRRenderSharedBuffer> m_pGeometryCache;
	SIRResourcePtr<SIRRenderSharedBuffer> m_pLightingCache;
	SIRResourcePtr<SIRRenderSharedBuffer> m_pTexturingCache;
	SIRResourcePtr<SIRRenderSharedBuffer> m_pShadowCache;
	//	SIRResourcePtr<SIRRenderUploadBuffer> m_pDrawCommandsBuffer;
};

#endif // __SIR_RENDER_SCENE_H__
