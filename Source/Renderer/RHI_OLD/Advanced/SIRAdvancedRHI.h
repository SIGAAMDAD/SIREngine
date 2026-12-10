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

#ifndef __SIR_ADVANCED_RHI_H__
#define __SIR_ADVANCED_RHI_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include "../Common/SIRRenderSharedResources.h"
#include "Commands/SIRRenderCommandContext.h"
#include "Commands/SIRRenderCommandList.h"
#include "Commands/SIRRenderQueue.h"
#include "Device/SIRAdvancedRenderDevice.h"
#include "../Common/SIRRenderDevice.h"
#include "Device/SIRRenderForwardDeclarations.h"
#include "Memory/SIRRenderMemoryAllocator.h"
#include "Pipeline/SIRRenderBindingLayout.h"
#include "Pipeline/SIRRenderBindingSet.h"
#include "Pipeline/SIRRenderPipeline.h"
#include "Pipeline/SIRRenderRasterPipeline.h"
#include "../Common/Pipeline/SIRRenderShader.h"
#include "Pipeline/SIRRenderShaderBindingTable.h"
#include "Presentation/SIRRenderPresentation.h"
#include "Presentation/SIRRenderSurface.h"
#include "Presentation/SIRRenderSwapchain.h"
#include "Resources/SIRRenderAccelerationStructure.h"
#include "../Common/Resources/SIRRenderColorAttachment.h"
#include "../Common/Resources/SIRRenderDepthStencilAttachment.h"
#include "Resources/SIRRenderGlobalBuffer.h"
#include "../Common/Resources/SIRRenderFramebuffer.h"
#include "../Common/Resources/SIRRenderResource.h"
#include "../Common/Resources/SIRRenderSampler.h"
#include "../Common/Resources/SIRRenderStorageBuffer.h"
#include "../Common/Resources/SIRRenderStorageBufferView.h"
#include "../Common/Resources/SIRRenderTexture.h"
#include "../Common/Resources/SIRRenderTextureView.h"
#include "Synchronization/SIRRenderBinarySynchronization.h"
#include "Synchronization/SIRRenderQueryPool.h"
#include "Synchronization/SIRRenderSynchronization.h"
#include "Synchronization/SIRRenderTimelineSynchronization.h"
#include "Types/SIRAdvancedRenderTypes.h"
#include "../Common/Types/SIRRenderAdvancedExtensions.h"
#include "Types/SIRRenderCommandTypes.h"
#include "../Common/Types/SIRRenderCommonExtensions.h"
#include "../Common/Types/SIRRenderExtensionValidation.h"
#include "../Common/Types/SIRRenderOperations.h"
#include "Types/SIRRenderOptionalCommandTypes.h"
#include "../Common/Types/SIRRenderPipelineTypes.h"
#include "../Common/Types/SIRRenderShaderExtensions.h"
#include "../Common/Types/SIRRenderTypes.h"

#endif // __SIR_ADVANCED_RHI_H__
