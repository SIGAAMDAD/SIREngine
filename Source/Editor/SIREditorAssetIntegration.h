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

#ifndef __SIR_EDITOR_ASSET_INTEGRATION_H__
#define __SIR_EDITOR_ASSET_INTEGRATION_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifndef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Assets/SIREditorAssetManager.h>

class SIREditorAssetIntegration
{
public:
	explicit SIREditorAssetIntegration( void ) noexcept;
	~SIREditorAssetIntegration() noexcept;

	bool initialize( void ) noexcept;
	void shutdown( void ) noexcept;

	SIREditorAssetManager& getAssetManager( void ) noexcept;
	const SIREditorAssetManager& getAssetManager( void ) const noexcept;

private:
	SIREditorAssetManager m_AssetManager;
	bool m_bInitialized = false;
};

#endif // __SIR_EDITOR_ASSET_INTEGRATION_H__