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

#ifndef __SIR_DXGI_RESOURCE_H__
#define __SIR_DXGI_RESOURCE_H__

#include <Core/SIRPCH.h>

#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif

#include <Renderer/RHI/SIRRenderResource.h>

class SIRDXGIResource : public SIRRenderResource
{
public:
	SIRDXGIResource( const SIRDXGIResource& ) noexcept = delete;
	SIRDXGIResource( SIRDXGIResource&& ) noexcept = delete;
	~SIRDXGIResource() noexcept override = default;

protected:
	SIRDXGIResource( void ) noexcept = default;
};

#endif // __SIR_DXGI_RESOURCE_H__
