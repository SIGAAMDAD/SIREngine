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

#ifndef __SIR_ASSET_CATALOG_H__
#define __SIR_ASSET_CATALOG_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifndef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include "SIRAssetTypes.h"

class SIRAssetCatalog
{
public:
	SIRAssetResult load( void );
	void unload( void );

	SIRAssetOrdinal findAsset( SIRAssetGUID guid ) const noexcept;
	const SIRCookedAssetInfo *getAsset( SIRAssetOrdinal ordinal ) const noexcept;
	SIRAssetGUID getGUID( SIRAssetOrdinal ordinal ) const noexcept;
	uint32_t getAssetCount( void ) const noexcept;

private:
	SIRSpan<const SIRCookedAssetInfo> m_Assets;
};

#endif // __SIR_ASSET_CATALOG_H__
