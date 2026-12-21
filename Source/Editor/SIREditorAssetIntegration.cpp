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

#include "Editor/SIREditorAssetIntegration.h"
#include "SIREditorSystem.h"
#include <Core/Diagnostics/Logging/SIRLogMacros.h>
#include <Core/Diagnostics/Logging/SIRLogger.h>

SIREditorAssetIntegration::SIREditorAssetIntegration( void ) noexcept
{
}

SIREditorAssetIntegration::~SIREditorAssetIntegration() noexcept
{
	shutdown();
}

bool SIREditorAssetIntegration::initialize( void ) noexcept
{
	if ( m_bInitialized ) {
		return true;
	}

	SIRAssetResult result = m_AssetManager.initialize();
	if ( result != SIRAssetResult::Success ) {
		SIR_LOG_ERROR( LogEditor, "Failed to initialize asset manager: {}", static_cast<uint8_t>( result ) );
		return false;
	}

	m_bInitialized = true;
	SIR_LOG_INFO( LogEditor, "Asset system initialized successfully" );
	return true;
}

void SIREditorAssetIntegration::shutdown( void ) noexcept
{
	if ( !m_bInitialized ) {
		return;
	}

	m_AssetManager.shutdown();
	m_bInitialized = false;
	SIR_LOG_INFO( LogEditor, "Asset system shut down" );
}

SIREditorAssetManager& SIREditorAssetIntegration::getAssetManager( void ) noexcept
{
	return m_AssetManager;
}

const SIREditorAssetManager& SIREditorAssetIntegration::getAssetManager( void ) const noexcept
{
	return m_AssetManager;
}