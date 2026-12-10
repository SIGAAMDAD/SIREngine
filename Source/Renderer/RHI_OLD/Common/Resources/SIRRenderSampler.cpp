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

#include "SIRRenderSampler.h"
#include "SIRRenderTexture.h"
#include "../SIRRenderDevice.h"
#include "../Types/SIRRenderExtensionValidation.h"
#include <cmath>

SIRRenderResult SIRRenderSampler::validateDescription( const SIRRenderSamplerDesc& rDesc ) noexcept
{
	if ( rDesc.filter.eMinFilter > SIRRenderFilter::Cubic || rDesc.filter.eMagFilter > SIRRenderFilter::Cubic ||
		 rDesc.filter.eMipFilter > SIRRenderMipFilter::Linear ) {
		return SIRRenderResult::InvalidArgument;
	}
	if ( rDesc.eAddressU > SIRRenderAddressMode::LegacyClamp || rDesc.eAddressV > SIRRenderAddressMode::LegacyClamp ||
		 rDesc.eAddressW > SIRRenderAddressMode::LegacyClamp ) {
		return SIRRenderResult::InvalidArgument;
	}
	if ( rDesc.eBorderColor > SIRRenderBorderColor::CustomUInt || rDesc.eCompare > SIRRenderCompareOp::Always ) {
		return SIRRenderResult::InvalidArgument;
	}
	if ( !std::isfinite( rDesc.fMinLod ) || !std::isfinite( rDesc.fMaxLod ) || !std::isfinite( rDesc.fLodBias ) ) {
		return SIRRenderResult::InvalidArgument;
	}
	if ( rDesc.fMinLod > rDesc.fMaxLod || !std::isfinite( rDesc.fMaxAnisotropy ) || rDesc.fMaxAnisotropy < 1.0f ) {
		return SIRRenderResult::InvalidArgument;
	}
	if ( rDesc.eBorderColor == SIRRenderBorderColor::CustomFloat ) {
		for ( uint32_t i = 0; i < 4; ++i ) {
			if ( !std::isfinite( rDesc.borderColor.components.szFloat[i] ) ) {
				return SIRRenderResult::InvalidArgument;
			}
		}
	}
	return sirValidateRenderExtensions( SIRRenderExtensionParent::SamplerDesc, rDesc.extensions );
}

static bool sameBorder( const SIRRenderSamplerDesc& rLeft, const SIRRenderSamplerDesc& rRight ) noexcept
{
	if ( rLeft.eBorderColor != rRight.eBorderColor ) {
		return false;
	}
	for ( uint32_t i = 0; i < 4; ++i ) {
		switch ( rLeft.eBorderColor ) {
		case SIRRenderBorderColor::CustomFloat:
			if ( rLeft.borderColor.components.szFloat[i] != rRight.borderColor.components.szFloat[i] ) {
				return false;
			}
			break;
		case SIRRenderBorderColor::CustomInt:
			if ( rLeft.borderColor.components.szInt[i] != rRight.borderColor.components.szInt[i] ) {
				return false;
			}
			break;
		case SIRRenderBorderColor::CustomUInt:
			if ( rLeft.borderColor.components.szUInt[i] != rRight.borderColor.components.szUInt[i] ) {
				return false;
			}
			break;
		default:
			return true;
		}
	}
	return true;
}

bool SIRRenderSampler::matchesState( const SIRRenderSampler& rOther ) const noexcept
{
	if ( !hasValidMetadata() || !rOther.hasValidMetadata() || !isSameDevice( rOther ) ) {
		return false;
	}
	const SIRRenderSamplerDesc& rLeft = m_Description;
	const SIRRenderSamplerDesc& rRight = rOther.m_Description;
	if ( rLeft.filter.eMinFilter != rRight.filter.eMinFilter || rLeft.filter.eMagFilter != rRight.filter.eMagFilter ||
		 rLeft.filter.eMipFilter != rRight.filter.eMipFilter ) {
		return false;
	}
	if ( rLeft.eAddressU != rRight.eAddressU || rLeft.eAddressV != rRight.eAddressV || rLeft.eAddressW != rRight.eAddressW ) {
		return false;
	}
	if ( rLeft.fMinLod != rRight.fMinLod || rLeft.fMaxLod != rRight.fMaxLod || rLeft.fLodBias != rRight.fLodBias ) {
		return false;
	}
	if ( rLeft.fMaxAnisotropy != rRight.fMaxAnisotropy || rLeft.eCompare != rRight.eCompare || rLeft.bComparison != rRight.bComparison ) {
		return false;
	}
	return m_eReduction == rOther.m_eReduction && m_bUnnormalizedCoordinates == rOther.m_bUnnormalizedCoordinates && sameBorder( rLeft, rRight );
}

SIRRenderResult SIRRenderSampler::validateTexture( const SIRRenderTexture& rTexture ) const noexcept
{
	const SIRRenderResult ePeer = validatePeer( rTexture );
	if ( ePeer != SIRRenderResult::Success ) {
		return ePeer;
	}
	if ( !rTexture.hasUsage( SIRRenderTextureUsage::Sampled ) || !rTexture.getSamples().isSingleSample() ) {
		return SIRRenderResult::InvalidArgument;
	}
	SIRRenderFormatSupport support{};
	const SIRRenderResult eFormat = getDevice()->queryFormatSupport( rTexture.getFormat(), support );
	if ( eFormat != SIRRenderResult::Success ) {
		return eFormat;
	}
	if ( ( support.eFeatures & SIRRenderFormatFeature::Sampled ) == SIRRenderFormatFeature::None ) {
		return SIRRenderResult::Unsupported;
	}
	const bool bLinear = m_Description.filter.eMinFilter != SIRRenderFilter::Nearest || m_Description.filter.eMagFilter != SIRRenderFilter::Nearest ||
						 m_Description.filter.eMipFilter == SIRRenderMipFilter::Linear;
	if ( bLinear && ( support.eFeatures & SIRRenderFormatFeature::LinearFilter ) == SIRRenderFormatFeature::None ) {
		return SIRRenderResult::Unsupported;
	}
	// Native depth-comparison, anisotropy, address and same-texture sampler aliasing remain backend-specific.
	return SIRRenderResult::Success;
}
