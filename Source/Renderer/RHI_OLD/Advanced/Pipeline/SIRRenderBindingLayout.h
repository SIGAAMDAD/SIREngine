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

#ifndef __SIRRENDER_BINDING_LAYOUT_H__
#define __SIRRENDER_BINDING_LAYOUT_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include "../Device/SIRRenderForwardDeclarations.h"
#include <Core/Containers/Sequences/SIRVector.h>
#include "../../Common/Resources/SIRRenderResource.h"
#include "../../Common/Types/SIRRenderPipelineTypes.h"

class SIRRenderBindingLayout : public SIRRenderResource
{
public:
	SIRRenderBindingLayoutDesc getDescription( void ) const noexcept
	{
		return m_Description;
	}

protected:
	SIRRenderBindingLayout( const SIRSharedPtr<SIRRenderDevice>& pDevice, const SIRRenderBindingLayoutDesc& rDesc ) noexcept
		: SIRRenderResource( pDevice ),
		  m_Description( rDesc ),
		  m_Slots( getHostAllocator() )
	{
		if ( !( rDesc.slots.getSize() <= UINT32_MAX &&
				 m_Slots.tryAssignRange( rDesc.slots.getData(), static_cast<uint32_t>( rDesc.slots.getSize() ) ) == SIRContainerResult::SIR_CONTAINER_OK ) ) {
			invalidateMetadata();
		}
		m_Description.slots = SIRSpan<const SIRRenderBindingSlotDesc>( m_Slots.data(), m_Slots.size() );
	}

private:
	SIRRenderBindingLayoutDesc m_Description;
	SIRVector<SIRRenderBindingSlotDesc> m_Slots;
};

#endif // __SIRRENDER_BINDING_LAYOUT_H__
