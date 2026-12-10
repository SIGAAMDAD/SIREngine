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

#ifndef __SIR_RENDER_EXTENSION_VALIDATION_H__
#define __SIR_RENDER_EXTENSION_VALIDATION_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include "SIRRenderAdvancedExtensions.h"

struct SIRRenderExtensionRule
{
	uint32_t nSizeBytes;
	SIRRenderExtensionFlags eGroup;
	uint8_t nParentCount;
	SIRRenderExtensionParent parents[3];
};

constexpr SIRRenderExtensionRule SIR_RENDER_EXTENSION_RULES[] = {
	{}, // Retired extension ID.
	{ sizeof( SIRRenderTextureLimitsExtension ), SIRRenderExtensionFlags::Common, 1, { SIRRenderExtensionParent::Limits } },
	{ sizeof( SIRRenderShaderLimitsExtension ), SIRRenderExtensionFlags::Programmable, 1, { SIRRenderExtensionParent::Limits } },
	{ sizeof( SIRRenderShaderStagesExtension ), SIRRenderExtensionFlags::Programmable, 1, { SIRRenderExtensionParent::DeviceCapabilities } },
	{ sizeof( SIRRenderQueuesExtension ), SIRRenderExtensionFlags::Advanced, 1, { SIRRenderExtensionParent::DeviceCapabilities } },
	{}, // Retired extension ID.
	{}, // Retired extension ID.
	{}, // Retired extension ID.
	{ sizeof( SIRRenderNativeMemoryInfoExtension ),
		SIRRenderExtensionFlags::Advanced,
		2,
		{ SIRRenderExtensionParent::BufferMemoryInfo, SIRRenderExtensionParent::TextureMemoryInfo } },
	{}, // Retired extension ID.
	{ sizeof( SIRRenderStructuredBufferExtension ), SIRRenderExtensionFlags::Programmable, 1, { SIRRenderExtensionParent::BufferDesc } },
	{}, // Retired legacy-only extension ID 11.
	{ sizeof( SIRRenderBufferMappingExtension ),
		SIRRenderExtensionFlags::Advanced,
		2,
		{ SIRRenderExtensionParent::BufferDesc, SIRRenderExtensionParent::TextureDesc } },
	{ sizeof( SIRRenderMemoryPlacementExtension ),
		SIRRenderExtensionFlags::Advanced,
		2,
		{ SIRRenderExtensionParent::BufferDesc, SIRRenderExtensionParent::TextureDesc } },
	{}, // Retired extension ID.
	{}, // Retired extension ID.
	{ sizeof( SIRRenderFormatSamplesExtension ),
		SIRRenderExtensionFlags::Common,
		2,
		{ SIRRenderExtensionParent::FormatSupport, SIRRenderExtensionParent::TextureSupport } },
	{ sizeof( SIRRenderFormatVolumeExtension ), SIRRenderExtensionFlags::Common, 1, { SIRRenderExtensionParent::FormatSupport } },
	{ sizeof( SIRRenderBufferNativeSupportExtension ),
		SIRRenderExtensionFlags::Advanced,
		2,
		{ SIRRenderExtensionParent::BufferSupport, SIRRenderExtensionParent::TextureSupport } },
	{ sizeof( SIRRenderTextureShapeSupportExtension ), SIRRenderExtensionFlags::Common, 1, { SIRRenderExtensionParent::TextureSupport } },
	{}, // Retired extension ID.
	{}, // Retired extension ID.
	{}, // Retired extension ID.
	{}, // Retired extension ID.
	{}, // Retired extension ID.
	{}, // Retired extension ID.
	{}, // Retired extension ID.
	{}, // Retired ID 27; now common blend state fields.
	{}, // Retired extension ID.
	{}, // Retired extension ID.
	{}, // Retired extension ID.
	{}, // Retired extension ID.
	{}, // Retired extension ID.
	{}, // Retired extension ID.
	{}, // Retired extension ID.
	{}, // Retired extension ID.
	{}, // Retired extension ID.
	{}, // Retired extension ID.
	{}, // Retired extension ID.
	{ sizeof( SIRRenderColorResolveExtension ), SIRRenderExtensionFlags::Common, 1, { SIRRenderExtensionParent::ColorAttachmentDesc } },
	{ sizeof( SIRRenderDepthStencilResolveExtension ), SIRRenderExtensionFlags::Advanced, 1, { SIRRenderExtensionParent::DepthStencilAttachmentDesc } },
	{ sizeof( SIRRenderReadOnlyDepthStencilExtension ), SIRRenderExtensionFlags::Common, 1, { SIRRenderExtensionParent::DepthStencilAttachmentDesc } },
	{}, // Retired extension ID.
	{}, // Retired extension ID.
	{}, // Retired extension ID.
	{}, // Retired extension ID.
	{}, // Retired extension ID.
	{ sizeof( SIRRenderPresentationImageSupportExtension ), SIRRenderExtensionFlags::Common, 1, { SIRRenderExtensionParent::PresentationSupport } },
	{ sizeof( SIRRenderPresentationModeSupportExtension ), SIRRenderExtensionFlags::Common, 1, { SIRRenderExtensionParent::PresentationSupport } },
	{}, // Retired extension ID.
	{}, // Retired extension ID.
	{}, // Retired extension ID.
	{}, // Retired extension ID.
	{}, // Retired extension ID.
	{}, // Retired extension ID.
	{}, // Retired extension ID.
	{ sizeof( SIRRenderTypedColorExtension ),
		SIRRenderExtensionFlags::Programmable,
		2,
		{ SIRRenderExtensionParent::ColorAttachmentDesc, SIRRenderExtensionParent::ClearTexture } },
	{ sizeof( SIRRenderSampleShadingExtension ), SIRRenderExtensionFlags::Advanced, 1, { SIRRenderExtensionParent::MultisampleState } },
	{ sizeof( SIRRenderSamplerStateExtension ), SIRRenderExtensionFlags::Common, 1, { SIRRenderExtensionParent::SamplerDesc } },
	{ sizeof( SIRRenderRasterStateExtension ), SIRRenderExtensionFlags::Common, 1, { SIRRenderExtensionParent::RasterState } },
	{ sizeof( SIRRenderDepthStencilStateExtension ), SIRRenderExtensionFlags::Common, 1, { SIRRenderExtensionParent::DepthStencilState } },
	{ sizeof( SIRRenderBlendStateExtension ), SIRRenderExtensionFlags::Common, 1, { SIRRenderExtensionParent::BlendState } },
	{ sizeof( SIRRenderPresentationStateExtension ), SIRRenderExtensionFlags::Common, 1, { SIRRenderExtensionParent::PresentationDesc } },
	{ sizeof( SIRRenderGraphicsStateExtension ), SIRRenderExtensionFlags::Common, 1, { SIRRenderExtensionParent::GraphicsState } },
};
static_assert(
	sizeof( SIR_RENDER_EXTENSION_RULES ) / sizeof( SIR_RENDER_EXTENSION_RULES[0] ) == static_cast<uint16_t>( SIRRenderExtensionType::Count ),
	"Extension rule coverage"
);

[[nodiscard]] inline SIRRenderResult sirValidateRenderExtensionHeader( SIRRenderExtensionParent eParent, const SIRRenderExtensionHeader& rHeader ) noexcept
{
	const uint16_t nType = static_cast<uint16_t>( rHeader.eType );
	if ( nType >= static_cast<uint16_t>( SIRRenderExtensionType::Count ) ) {
		return SIRRenderResult::Unsupported;
	}
	const SIRRenderExtensionRule& rRule = SIR_RENDER_EXTENSION_RULES[nType];
	if ( rRule.nSizeBytes == 0 ) {
		return SIRRenderResult::Unsupported;
	}
	if ( rHeader.nSizeBytes != rRule.nSizeBytes ) {
		return SIRRenderResult::InvalidArgument;
	}
	// A grouped node must select at least one known subsection.
	uint8_t nSections = 0;
	uint8_t nAllowed = 0;
	switch ( rHeader.eType ) {
	case SIRRenderExtensionType::SamplerState:
		nSections = static_cast<uint8_t>( reinterpret_cast<const SIRRenderSamplerStateExtension&>( rHeader ).eSections );
		nAllowed = 4;
		break;
	case SIRRenderExtensionType::RasterState:
		nSections = static_cast<uint8_t>( reinterpret_cast<const SIRRenderRasterStateExtension&>( rHeader ).eSections );
		nAllowed = 3;
		break;
	case SIRRenderExtensionType::DepthStencilState:
		nSections = static_cast<uint8_t>( reinterpret_cast<const SIRRenderDepthStencilStateExtension&>( rHeader ).eSections );
		nAllowed = 2;
		break;
	case SIRRenderExtensionType::BlendState:
		nSections = static_cast<uint8_t>( reinterpret_cast<const SIRRenderBlendStateExtension&>( rHeader ).eSections );
		nAllowed = 3;
		break;
	case SIRRenderExtensionType::PresentationState:
		nSections = static_cast<uint8_t>( reinterpret_cast<const SIRRenderPresentationStateExtension&>( rHeader ).eSections );
		nAllowed = 3;
		break;
	case SIRRenderExtensionType::GraphicsState:
		nSections = static_cast<uint8_t>( reinterpret_cast<const SIRRenderGraphicsStateExtension&>( rHeader ).eSections );
		nAllowed = 31;
		break;
	default:
		break;
	}
	if ( nAllowed && ( !nSections || ( nSections & ~nAllowed ) ) ) {
		return SIRRenderResult::InvalidArgument;
	}
	for ( uint8_t i = 0; i < rRule.nParentCount; ++i ) {
		if ( rRule.parents[i] == eParent ) {
			return SIRRenderResult::Success;
		}
	}
	return SIRRenderResult::InvalidArgument;
}

// The caller supplies valid readable extension objects; this is not an untrusted-byte parser.
// Group flags must match actual nodes. Type IDs are independent of flags and can grow beyond 64.
// Reject duplicate types (including cycles), unknown types, wrong parent/size and group mismatch.
// Structural validation is separate from exact device capability and payload semantic validation.
[[nodiscard]] inline SIRRenderResult sirValidateRenderExtensions( SIRRenderExtensionParent eParent, const SIRRenderExtensions& rExtensions ) noexcept
{
	if ( eParent >= SIRRenderExtensionParent::Count ) {
		return SIRRenderResult::InvalidArgument;
	}
	bool seen[static_cast<uint16_t>( SIRRenderExtensionType::Count )]{};
	SIRRenderExtensionFlags eSeen = SIRRenderExtensionFlags::None;
	const SIRRenderExtensionHeader *pNode = rExtensions.pNext;
	while ( pNode != nullptr ) {
		const SIRRenderResult eResult = sirValidateRenderExtensionHeader( eParent, *pNode );
		if ( eResult != SIRRenderResult::Success ) {
			return eResult;
		}
		const uint16_t nType = static_cast<uint16_t>( pNode->eType );
		if ( seen[nType] ) {
			return SIRRenderResult::InvalidArgument;
		}
		seen[nType] = true;
		eSeen |= SIR_RENDER_EXTENSION_RULES[nType].eGroup;
		pNode = pNode->pNext;
	}
	return eSeen == rExtensions.eFlags ? SIRRenderResult::Success : SIRRenderResult::InvalidArgument;
}

// Call only after successful structural validation. Borrowed header, not a retained node.
[[nodiscard]] inline const SIRRenderExtensionHeader *sirFindRenderExtension( const SIRRenderExtensions& rExtensions, SIRRenderExtensionType eType ) noexcept
{
	const SIRRenderExtensionHeader *pNode = rExtensions.pNext;
	for ( uint32_t i = 0; pNode != nullptr && i < static_cast<uint16_t>( SIRRenderExtensionType::Count ); ++i ) {
		if ( pNode->eType == eType ) {
			return pNode;
		}
		pNode = pNode->pNext;
	}
	return nullptr;
}

#endif // __SIR_RENDER_EXTENSION_VALIDATION_H__
