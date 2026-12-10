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

#include <Streaming/SIRStreamingRuntime.h>

SIRStreamingRuntime::SIRStreamingRuntime( void ) noexcept
	: m_pResources( nullptr ),
	  m_pCoordinator( nullptr ),
	  m_bInitialized( false )
{
}

sirStreamingResult_t SIRStreamingRuntime::initialize( const SIRStreamingRuntimeConfig& c ) noexcept
{
	if ( m_bInitialized || c.pResources == nullptr || c.pCoordinator == nullptr )
		return SIRStreamingResult::StreamingInvalidArgument;
	m_pResources = c.pResources;
	m_pCoordinator = c.pCoordinator;
	m_bInitialized = true;
	return SIRStreamingResult::StreamingOk;
}

sirStreamingResult_t SIRStreamingRuntime::tick( const SIRStreamingBudget& b ) noexcept
{
	return !m_bInitialized ? SIRStreamingResult::StreamingNotReady : m_pResources->update( b );
}

sirStreamingResult_t SIRStreamingRuntime::shutdown( void ) noexcept
{
	if ( !m_bInitialized )
		return SIRStreamingResult::StreamingOk;
	const sirStreamingResult_t result = m_pResources->shutdown();
	if ( result != SIRStreamingResult::StreamingOk )
		return result;
	m_pResources = nullptr;
	m_pCoordinator = nullptr;
	m_bInitialized = false;
	return SIRStreamingResult::StreamingOk;
}
