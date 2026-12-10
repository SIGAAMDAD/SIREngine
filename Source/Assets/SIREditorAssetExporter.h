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

#ifndef __SIR_ASSET_EXPORTER_H__
#define __SIR_ASSET_EXPORTER_H__

#include "Assets/SIRAssetTypes.h"
#include <Core/SIRPCH.h>

// clang-format off
#ifndef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Strings/SIRStringView.h>

class SIREditorAssetExporter
{
public:
	virtual ~SIREditorAssetExporter( void ) = default;

	virtual SIRAssetType getAssetType( void ) const noexcept = 0;
	virtual SIRSpan<const SIRStringView> getSupportedExtensions( void ) const noexcept = 0;
	virtual SIRAssetResult exportAsset( const SIREditorAssetInfo& rAsset, const SIRStringView& rDestination ) = 0;
};

#endif // __SIR_ASSET_EXPORTER_H__
