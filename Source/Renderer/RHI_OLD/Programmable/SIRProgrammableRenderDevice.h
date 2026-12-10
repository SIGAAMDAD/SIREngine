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

#ifndef __SIR_PROGRAMMABLE_RENDER_DEVICE_H__
#define __SIR_PROGRAMMABLE_RENDER_DEVICE_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include "../Common/SIRRenderDevice.h"
#include "SIRRenderImmediateContext.h"

class SIRProgrammableRenderDevice : public SIRRenderDevice
{
public:
	const SIRRenderProgrammableLimits& getLimits( void ) const noexcept
	{
		return m_Limits;
	}

	const SIRRenderProgrammableDrawableInfo& getDrawableInfo( void ) const noexcept
	{
		return m_Drawable;
	}

	virtual bool supports( SIRRenderProgrammableFeature eFeature ) const noexcept = 0;
	virtual SIRRenderResult getShaderLimits( SIRRenderShaderStage eStage, SIRRenderShaderLimits& rLimits ) const noexcept = 0;
	virtual SIRRenderImmediateContext& getImmediateContext( void ) noexcept = 0;
	virtual SIRRenderResult createRasterizerState( const SIRRenderRasterState& rDesc, SIRResourcePtr<SIRRenderRasterizerState>& pOut ) noexcept = 0;
	virtual SIRRenderResult createDepthStencilState(
		const SIRRenderDepthStencilState& rDesc,
		SIRResourcePtr<SIRRenderDepthStencilStateObject>& pOut
	) noexcept = 0;
	virtual SIRRenderResult createBlendState( const SIRRenderBlendState& rDesc, SIRResourcePtr<SIRRenderBlendStateObject>& pOut ) noexcept = 0;
	virtual SIRRenderResult createQuery( SIRRenderQueryType eType, SIRResourcePtr<SIRRenderQuery>& pOut ) noexcept = 0;

protected:
	SIRProgrammableRenderDevice( SIRResourceGraph& rGraph, SIRRenderBackend eBackend, const sirContainerAllocator_t& rHostAllocator ) noexcept
		: SIRRenderDevice( rGraph, eBackend, SIRPipelineEra::Programmable, rHostAllocator )
	{
	}

	void resetTierState( void ) noexcept override
	{
		m_Limits = {};
		m_Drawable = {};
	}

	void setLimits( const SIRRenderProgrammableLimits& rLimits ) noexcept
	{
		m_Limits = rLimits;
	}

	void setDrawableInfo( const SIRRenderProgrammableDrawableInfo& rDrawable ) noexcept
	{
		m_Drawable = rDrawable;
	}

private:
	SIRRenderProgrammableLimits m_Limits{};
	SIRRenderProgrammableDrawableInfo m_Drawable{};
};

#endif // __SIR_PROGRAMMABLE_RENDER_DEVICE_H__
