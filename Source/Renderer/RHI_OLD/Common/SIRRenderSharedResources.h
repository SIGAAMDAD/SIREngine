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

#ifndef __SIR_RENDER_SHARED_RESOURCES_H__
#define __SIR_RENDER_SHARED_RESOURCES_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include "SIRRenderTransferContext.h"
#include "Resources/SIRRenderStorageBuffer.h"
#include "Resources/SIRRenderVertexBuffer.h"
#include "Resources/SIRRenderIndexBuffer.h"
#include "Resources/SIRRenderStorageBufferView.h"
#include "Resources/SIRRenderVertexArray.h"
#include "Resources/SIRRenderTexture.h"
#include "Resources/SIRRenderTextureView.h"
#include "Resources/SIRRenderFramebuffer.h"
#include "Resources/SIRRenderSampler.h"
#include "Pipeline/SIRRenderShader.h"
#include "Pipeline/SIRRenderShaderProgram.h"

#endif // __SIR_RENDER_SHARED_RESOURCES_H__
