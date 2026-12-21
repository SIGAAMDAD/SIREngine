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

#ifndef __SIR_PROVIDERCOMPLETION_H__
#define __SIR_PROVIDERCOMPLETION_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

// Numeric slots match the six external timelines in SIRCompletionDomain.
// Core does not depend on Resources; providers translate their domain to an
// index at the boundary. Zero means no requirement/no observed progress.
constexpr uint32_t SIR_PROVIDER_COMPLETION_DOMAIN_COUNT = 6;

class SIRProviderCompletionSet
{
public:
	constexpr SIRProviderCompletionSet( void ) noexcept = default;

	// A requirement or observation can only advance within this timeline.
	// Each snapshot belongs to one provider epoch; do not reuse it after reset.
	constexpr bool advance( uint32_t iDomain, uint64_t nValue ) noexcept
	{
		if ( iDomain >= SIR_PROVIDER_COMPLETION_DOMAIN_COUNT ) {
			return false;
		}
		if ( nValue < m_szValues[iDomain] ) {
			return false;
		}
		m_szValues[iDomain] = nValue;
		return true;
	}

	constexpr bool get( uint32_t iDomain, uint64_t& rnValue ) const noexcept
	{
		if ( iDomain >= SIR_PROVIDER_COMPLETION_DOMAIN_COUNT ) {
			return false;
		}
		rnValue = m_szValues[iDomain];
		return true;
	}

	constexpr bool satisfies( const SIRProviderCompletionSet& rRequired ) const noexcept
	{
		for ( uint32_t i = 0; i < SIR_PROVIDER_COMPLETION_DOMAIN_COUNT; ++i ) {
			if ( m_szValues[i] < rRequired.m_szValues[i] ) {
				return false;
			}
		}
		return true;
	}

private:
	uint64_t m_szValues[SIR_PROVIDER_COMPLETION_DOMAIN_COUNT]{};
};

#endif // __SIR_PROVIDERCOMPLETION_H__
