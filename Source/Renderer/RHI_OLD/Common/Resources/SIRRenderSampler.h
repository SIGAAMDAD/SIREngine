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

#ifndef __SIRRENDER_SAMPLER_H__
#define __SIRRENDER_SAMPLER_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include "../SIRRenderForwardDeclarations.h"
#include "SIRRenderResource.h"
#include "../Types/SIRRenderCommonExtensions.h"

class SIRRenderSampler : public SIRRenderResource
{
public:
	static SIRRenderResult validateDescription( const SIRRenderSamplerDesc& rDesc ) noexcept;
	bool matchesState( const SIRRenderSampler& rOther ) const noexcept;
	SIRRenderResult validateTexture( const SIRRenderTexture& rTexture ) const noexcept;

	const SIRRenderSamplerDesc& getDescription( void ) const noexcept
	{
		return m_Description;
	}

	SIRRenderReductionMode getReductionMode( void ) const noexcept
	{
		return m_eReduction;
	}

	bool usesUnnormalizedCoordinates( void ) const noexcept
	{
		return m_bUnnormalizedCoordinates;
	}

protected:
	SIRRenderSampler(
		const SIRSharedPtr<SIRRenderDevice>& pDevice,
		const SIRRenderSamplerDesc& rDesc,
		SIRRenderReductionMode eReduction = SIRRenderReductionMode::WeightedAverage,
		bool bUnnormalizedCoordinates = false
	) noexcept
		: SIRRenderResource( pDevice ),
		  m_Description( rDesc ),
		  m_eReduction( eReduction ),
		  m_bUnnormalizedCoordinates( bUnnormalizedCoordinates )
	{
		if ( validateDescription( rDesc ) != SIRRenderResult::Success || eReduction > SIRRenderReductionMode::Maximum ) {
			invalidateMetadata();
		}
		// Store realized options by value, never retain the borrowed extension chain.
		m_Description.extensions = {};
	}

private:
	SIRRenderSamplerDesc m_Description;
	SIRRenderReductionMode m_eReduction;
	bool m_bUnnormalizedCoordinates;
};

#endif // __SIRRENDER_SAMPLER_H__
