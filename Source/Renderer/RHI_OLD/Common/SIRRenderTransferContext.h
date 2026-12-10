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

#ifndef __SIRRENDER_TRANSFER_CONTEXT_H__
#define __SIRRENDER_TRANSFER_CONTEXT_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include "Resources/SIRRenderResource.h"
#include "Types/SIRRenderOperations.h"

// A common ordered execution endpoint. Native resource hooks issue or record on this exact context.
// Access references must be resolved under the caller's graph read/write leases. No lease is invented here.
class SIRRenderTransferContext : public SIRRenderResource
{
public:
	bool canIssueCommands( void ) const noexcept
	{
		return m_bCanIssue && isValid();
	}

	bool acceptsResource( const SIRRenderResource& rResource ) const noexcept;
	SIRRenderResult checkTransfer( const SIRRenderResource& rResource, SIRRenderCommandOp eOperation ) const noexcept;

protected:
	explicit SIRRenderTransferContext( const SIRSharedPtr<SIRRenderDevice>& pDevice, bool bCanIssue = true ) noexcept
		: SIRRenderResource( pDevice ),
		  m_bCanIssue( bCanIssue )
	{
	}

	void setCanIssueCommands( bool bCanIssue ) noexcept
	{
		m_bCanIssue = bCanIssue;
	}

	virtual bool isTransferScopeAvailable( void ) const noexcept
	{
		return true;
	}

	virtual bool supportsTransfer( SIRRenderCommandOp eOperation [[maybe_unused]] ) const noexcept
	{
		return true;
	}

private:
	bool m_bCanIssue;
};

#endif // __SIRRENDER_TRANSFER_CONTEXT_H__
