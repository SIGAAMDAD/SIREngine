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

#ifndef __SIRRENDER_TIMELINE_SYNCHRONIZATION_H__
#define __SIRRENDER_TIMELINE_SYNCHRONIZATION_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include "../Device/SIRRenderForwardDeclarations.h"
#include "../../Common/Resources/SIRRenderResource.h"
#include "../Types/SIRAdvancedRenderTypes.h"

class SIRRenderTimelineSynchronization : public SIRRenderResource
{
public:
	uint64_t getInitialValue( void ) const noexcept
	{
		return m_nInitialValue;
	}

	virtual SIRRenderResult wait( uint64_t nValue, uint64_t nTimeoutNanoseconds ) noexcept = 0;
	virtual SIRRenderResult getCompletedValue( uint64_t& nValue ) const noexcept = 0;

protected:
	SIRRenderTimelineSynchronization( const SIRSharedPtr<SIRRenderDevice>& pDevice, uint64_t nInitialValue ) noexcept
		: SIRRenderResource( pDevice ),
		  m_nInitialValue( nInitialValue )
	{
	}

private:
	const uint64_t m_nInitialValue;
};

#endif // __SIRRENDER_TIMELINE_SYNCHRONIZATION_H__
