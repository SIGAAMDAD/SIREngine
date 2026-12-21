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

#include "SIREditorUIBackend.h"

SIREditorCPUBackendStub::SIREditorCPUBackendStub( SIREditorBackendKind eKind ) noexcept
	: m_eKind( eKind ),
	  m_Desc{ 0, false },
	  m_bInitialized( false )
{
}

SIREditorBackendStatus SIREditorCPUBackendStub::initialize( const SIREditorBackendDesc& desc ) noexcept
{
	if ( m_bInitialized || desc.nTextureSlotCapacity == 0 || desc.nTextureSlotCapacity > 16 ) {
		return SIREditorBackendStatus::InvalidArgument;
	}
	m_Desc = desc;
	m_bInitialized = true;
	return SIREditorBackendStatus::Ok;
}

SIREditorBackendCapabilities SIREditorCPUBackendStub::getCapabilities( void ) const noexcept
{
	SIREditorBackendCapabilities capabilities = { false, false, false, 0 };
	if ( !m_bInitialized ) {
		return capabilities;
	}
	capabilities.bMultiDraw = m_Desc.bMultiDrawAvailable && m_eKind != SIREditorBackendKind::D3D11;
	capabilities.nTextureSlotCapacity = m_Desc.nTextureSlotCapacity;
	return capabilities;
}

SIREditorBackendStatus SIREditorCPUBackendStub::prepare( const SIREditorPacketView& packet, SIREditorPreparedBatch& rOut ) noexcept
{
	rOut = { packet.frameId, 0, 0, 0, SIREditorBackendStatus::InvalidPacket, false, false };
	if ( !m_bInitialized ) {
		return SIREditorBackendStatus::WrongPhase;
	}
	if ( !packet.bTargetValid || packet.nTextureSlotCount > m_Desc.nTextureSlotCapacity ||
		 !sirEditorValidateIndirectArgs( packet.pArguments, packet.nArgumentCount, packet.nIndexCount, packet.nInstanceKeyCount ) ) {
		return SIREditorBackendStatus::InvalidPacket;
	}
	if ( packet.nArgumentCount == 0 && ( packet.nIndexCount != 0 || packet.nInstanceKeyCount != 0 ) ) {
		return SIREditorBackendStatus::InvalidPacket;
	}
	if ( packet.nArgumentCount != 0 && !m_Desc.bMultiDrawAvailable ) {
		return SIREditorBackendStatus::UnsupportedMultiDraw;
	}
	if ( packet.nArgumentCount != 0 && m_eKind == SIREditorBackendKind::D3D11 ) {
		rOut.eStatus = SIREditorBackendStatus::UnsupportedMultiDraw;
		return rOut.eStatus;
	}
	rOut.nCommandCount = packet.nArgumentCount;
	rOut.nIntendedCallCount = packet.nArgumentCount == 0 ? 0 : 1;
	rOut.eStatus = SIREditorBackendStatus::PreparedOnly;
	rOut.bPrepared = true;
	return rOut.eStatus;
}

SIREditorBackendStatus SIREditorCPUBackendStub::submit( SIREditorPreparedBatch& rBatch ) noexcept
{
	if ( !m_bInitialized || !rBatch.bPrepared || rBatch.bConsumed ) {
		return SIREditorBackendStatus::WrongPhase;
	}
	rBatch.bConsumed = true;
	rBatch.nActualCallCount = 0;
	rBatch.eStatus = SIREditorBackendStatus::NotImplemented;
	return rBatch.eStatus;
}

void SIREditorCPUBackendStub::shutdown( void ) noexcept
{
	m_bInitialized = false;
	m_Desc = { 0, false };
}
