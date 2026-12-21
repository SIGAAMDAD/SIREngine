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

#ifndef __SIR_RENDER_VIRTUAL_TEXTURE_H__
#define __SIR_RENDER_VIRTUAL_TEXTURE_H__

#include "SIRRenderTypes.h"
#include <Core/SIRPCH.h>

// clang-format off
#ifndef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include "SIRRenderResource.h"

class SIRRenderVirtualTexture
{
public:
	SIRRenderVirtualTexture( const SIRRenderVirtualTexture& ) noexcept = delete;
	SIRRenderVirtualTexture( SIRRenderVirtualTexture&& ) noexcept = delete;
	virtual ~SIRRenderVirtualTexture() noexcept = default;

	SIRRenderVirtualTexture& operator=( const SIRRenderVirtualTexture& ) noexcept = delete;
	SIRRenderVirtualTexture& operator=( SIRRenderVirtualTexture&& ) noexcept = delete;

	constexpr uint32_t getPageWidth( void ) const noexcept;
	constexpr uint32_t getPageHeight( void ) const noexcept;

	virtual bool isPageResident( const SIRRenderTexturePage& rPage ) const noexcept = 0;
	virtual SIRRenderResult uploadPage( const SIRRenderTexturePage& rPage ) noexcept = 0;
	virtual SIRRenderResult evictPage() noexcept = 0;

protected:
};

#endif // __SIR_RENDER_VIRTUAL_TEXTURE_H__
