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

#include <Core/Platform/Headless/SIRWindowDriverHeadless.h>

SIRWindowResult SIRWindowDriverHeadless::initialize( void ) noexcept
{
	if ( m_bInitialized ) {
		return SIRWindowResult::Busy;
	}
	m_bInitialized = true;
	return SIRWindowResult::Ok;
}

SIRWindowResult SIRWindowDriverHeadless::createWindow( const SIRNativeWindowConfiguration& ) noexcept
{
	return m_bInitialized ? SIRWindowResult::Unsupported : SIRWindowResult::Stopped;
}

SIRWindowResult SIRWindowDriverHeadless::setTitle( const char * ) noexcept
{
	return m_bInitialized ? SIRWindowResult::Unsupported : SIRWindowResult::Stopped;
}

SIRWindowResult SIRWindowDriverHeadless::setPosition( uint32_t, uint32_t ) noexcept
{
	return m_bInitialized ? SIRWindowResult::Unsupported : SIRWindowResult::Stopped;
}

SIRWindowResult SIRWindowDriverHeadless::setSize( uint32_t, uint32_t ) noexcept
{
	return m_bInitialized ? SIRWindowResult::Unsupported : SIRWindowResult::Stopped;
}

SIRWindowResult SIRWindowDriverHeadless::pumpEvents( void ) noexcept
{
	return m_bInitialized ? SIRWindowResult::Ok : SIRWindowResult::Stopped;
}

void SIRWindowDriverHeadless::shutdown( void ) noexcept
{
	m_bInitialized = false;
}
