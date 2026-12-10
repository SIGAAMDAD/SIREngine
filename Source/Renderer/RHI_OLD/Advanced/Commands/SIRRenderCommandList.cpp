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

#include "SIRRenderCommandList.h"

SIRRenderResult SIRRenderCommandList::begin( void ) noexcept
{
	if ( !isValid() ) {
		return SIRRenderResult::InvalidResource;
	}
	if ( m_eState != SIRRenderCommandState::Idle ) {
		return SIRRenderResult::Busy;
	}
	const SIRRenderResult eResult = beginNative();
	if ( eResult == SIRRenderResult::Success ) {
		clearCommandState();
		m_eState = SIRRenderCommandState::Recording;
		setCanIssueCommands( true );
	} else {
		clearCommandState();
		m_eState = SIRRenderCommandState::Invalid;
		setCanIssueCommands( false );
	}
	return eResult;
}

SIRRenderResult SIRRenderCommandList::end( void ) noexcept
{
	if ( !isValid() ) {
		return SIRRenderResult::InvalidResource;
	}
	if ( m_eState != SIRRenderCommandState::Recording || getActiveRenderPass() ) {
		return SIRRenderResult::Busy;
	}
	const SIRRenderResult eResult = endNative();
	if ( eResult == SIRRenderResult::Success ) {
		m_eState = SIRRenderCommandState::Closed;
		setCanIssueCommands( false );
	} else {
		clearCommandState();
		m_eState = SIRRenderCommandState::Invalid;
		setCanIssueCommands( false );
	}
	return eResult;
}

SIRRenderResult SIRRenderCommandList::reset( void ) noexcept
{
	if ( !isValid() ) {
		return SIRRenderResult::InvalidResource;
	}
	if ( m_eState == SIRRenderCommandState::Pending || m_eState == SIRRenderCommandState::Recording ) {
		return SIRRenderResult::Busy;
	}
	const SIRRenderResult eResult = resetNative();
	if ( eResult == SIRRenderResult::Success ) {
		clearCommandState();
		m_eState = SIRRenderCommandState::Idle;
		setCanIssueCommands( false );
	} else {
		clearCommandState();
		m_eState = SIRRenderCommandState::Invalid;
		setCanIssueCommands( false );
	}
	return eResult;
}

SIRRenderResult SIRRenderCommandList::markSubmitted( void ) noexcept
{
	if ( m_eState != SIRRenderCommandState::Closed ) {
		return SIRRenderResult::Busy;
	}
	m_eState = SIRRenderCommandState::Pending;
	return SIRRenderResult::Success;
}

SIRRenderResult SIRRenderCommandList::markRetired( void ) noexcept
{
	if ( m_eState != SIRRenderCommandState::Pending ) {
		return SIRRenderResult::InvalidArgument;
	}
	m_eState = SIRRenderCommandState::Closed;
	return SIRRenderResult::Success;
}

void SIRRenderCommandList::invalidateRecording( void ) noexcept
{
	if ( m_eState == SIRRenderCommandState::Recording ) {
		clearCommandState();
		m_eState = SIRRenderCommandState::Invalid;
		setCanIssueCommands( false );
	}
}
