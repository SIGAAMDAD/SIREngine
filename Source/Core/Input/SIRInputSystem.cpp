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

#include "SIRInputSystem.h"

SIRInputSystem::SIRInputSystem( const SIRSharedPtr<SIRNativeInputDriver>& inputDriver ) noexcept
	: m_InputDriver( inputDriver )
{
}

SIRInputSystem::~SIRInputSystem() noexcept
{
	static_cast<void>( shutdown() );
}

SIRSystemResult SIRInputSystem::initialize( void ) noexcept
{
	if ( m_bInitialized ) {
		return SIRSystemResult::SystemBusy;
	}
	if ( !m_InputDriver ) {
		return SIRSystemResult::SystemError;
	}
	m_bInitialized = true;
	return SIRSystemResult::SystemOk;
}

SIRSystemResult SIRInputSystem::shutdown( void ) noexcept
{
	if ( !m_bInitialized ) {
		return SIRSystemResult::SystemOk;
	}
	m_bInitialized = false;
	return SIRSystemResult::SystemOk;
}

void SIRInputSystem::update( float fDeltaSeconds ) noexcept
{
	static_cast<void>( fDeltaSeconds );
	if ( !m_bInitialized ) {
		return;
	}
	m_InputDriver->pumpEvents();
}
