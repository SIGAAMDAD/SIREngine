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

#ifndef __SIR_SIRRENDERPIPELINESTATES_H__
#define __SIR_SIRRENDERPIPELINESTATES_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include "SIRProgrammableRenderTypes.h"
#include "../Common/Resources/SIRRenderResource.h"
#include <Core/Containers/Sequences/SIRVector.h>

class SIRRenderRasterizerState : public SIRRenderResource
{
public:
	const SIRRenderRasterState& getDescription( void ) const noexcept
	{
		return m_Description;
	}

protected:
	SIRRenderRasterizerState( const SIRSharedPtr<SIRRenderDevice>& pDevice, const SIRRenderRasterState& rDesc ) noexcept
		: SIRRenderResource( pDevice ),
		  m_Description( rDesc )
	{
		m_Description.extensions = {};
	}

private:
	SIRRenderRasterState m_Description;
};

class SIRRenderDepthStencilStateObject : public SIRRenderResource
{
public:
	const SIRRenderDepthStencilState& getDescription( void ) const noexcept
	{
		return m_Description;
	}

protected:
	SIRRenderDepthStencilStateObject( const SIRSharedPtr<SIRRenderDevice>& pDevice, const SIRRenderDepthStencilState& rDesc ) noexcept
		: SIRRenderResource( pDevice ),
		  m_Description( rDesc )
	{
		m_Description.extensions = {};
	}

private:
	SIRRenderDepthStencilState m_Description;
};

class SIRRenderBlendStateObject : public SIRRenderResource
{
public:
	SIRRenderBlendState getDescription( void ) const noexcept
	{
		return { { m_Attachments.data(), m_Attachments.size() }, {} };
	}

protected:
	SIRRenderBlendStateObject( const SIRSharedPtr<SIRRenderDevice>& pDevice, const SIRRenderBlendState& rDesc ) noexcept
		: SIRRenderResource( pDevice ),
		  m_Attachments( getHostAllocator() )
	{
		if ( rDesc.attachments.getSize() > UINT32_MAX || ( rDesc.attachments.getSize() && !rDesc.attachments.getData() ) ) {
			invalidateMetadata();
			return;
		}
		if ( rDesc.attachments.getSize() && m_Attachments.tryAssignRange( rDesc.attachments.getData(), static_cast<uint32_t>( rDesc.attachments.getSize() ) ) !=
												SIRContainerResult::SIR_CONTAINER_OK ) {
			invalidateMetadata();
			return;
		}
		for ( uint32_t i = 0; i < m_Attachments.size(); ++i ) {
			m_Attachments[i].extensions = {};
		}
	}

private:
	SIRVector<SIRRenderBlendAttachmentState> m_Attachments;
};

class SIRRenderQuery : public SIRRenderResource
{
public:
	SIRRenderQueryType getType( void ) const noexcept
	{
		return m_eType;
	}

protected:
	SIRRenderQuery( const SIRSharedPtr<SIRRenderDevice>& pDevice, SIRRenderQueryType eType ) noexcept
		: SIRRenderResource( pDevice ),
		  m_eType( eType )
	{
	}

private:
	const SIRRenderQueryType m_eType;
};

#endif // __SIR_SIRRENDERPIPELINESTATES_H__
