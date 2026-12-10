/*
===========================================================================
SIREngine MPLv2 Source Code
Copyright (C) 2023-2027 Noah Van Til

This Source Code Form is subject to the terms of the Mozilla Public
License, v2. If a copy of the MPL was not distributed with this
file, You can obtain one at https://mozilla.org/MPL/2.0/.

This software is provided "as is", without warranty of any kind,
express or implied, including but not limited to the warranties
of merchantability, fitness for a particular purpose and noninfringement.
===========================================================================
*/

#ifndef __SIRENGINE_SIRAUDIOMOCKBACKEND_H__
#define __SIRENGINE_SIRAUDIOMOCKBACKEND_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Audio/SIRAudioBackend.h>
#include <Audio/SIRAudioQueue.h>

// Test-only provider; no vendor SDK, I/O, audio device or event synthesis.
class SIRAudioMockBackend
{
private:
	SIRAudioQueue<SIRAudioCompletion> m_Completions;
	const SIRContainerAllocator *m_pAllocator = nullptr;
	bool m_bInitialized = false;
	bool m_bFailNextPlay = false;
	bool m_bFailNextStop = false;
	uint64_t m_nSubmitted = 0;
	uint32_t m_nSpatialUpdates = 0;
	SIRAudioAttributes m_LastAttributes = {};
	sirAudioCommandType_t m_eLastSpatialType = AudioCommandPlay;
	bool m_bFailNextRelease = false;

	static sirAudioResult_t initializeCallback( void *pContext, const SIRAudioBackendConfig *pConfig ) noexcept;
	static void shutdownCallback( void *pContext ) noexcept;
	static sirAudioResult_t submitCallback( void *pContext, const SIRAudioCommand *pCommands, uint32_t nCount ) noexcept;
	static uint32_t drainCallback( void *pContext, SIRAudioCompletion *pOutput, uint32_t nCapacity ) noexcept;
	static void updateCallback( void *pContext ) noexcept;
	static uint64_t capabilitiesCallback( const void *pContext ) noexcept;
	static sirAudioResult_t submitSpatialCallback( void *pContext, const SIRAudioCommand *pCommand,
	                                               const SIRAudioAttributes *pAttributes ) noexcept;

public:
	explicit SIRAudioMockBackend( const SIRContainerAllocator *pAllocator ) noexcept;
	static SIRAudioBackendOps getOps( void ) noexcept;
	void failNextPlay( void ) noexcept;
	void failNextStop( void ) noexcept;
	bool injectCompletion( const SIRAudioCompletion& completion ) noexcept;
	uint64_t getSubmittedCount( void ) const noexcept;
	uint32_t getSpatialUpdateCount( void ) const noexcept;
	sirAudioCommandType_t getLastSpatialType( void ) const noexcept;
	SIRAudioAttributes getLastAttributes( void ) const noexcept;
	void failNextRelease( void ) noexcept;
};

#endif // __SIRENGINE_SIRAUDIOMOCKBACKEND_H__
