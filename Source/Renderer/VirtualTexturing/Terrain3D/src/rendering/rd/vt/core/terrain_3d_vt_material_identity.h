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

#ifndef __SIR_TERRAIN_3D_VT_MATERIAL_IDENTITY_H__
#define __SIR_TERRAIN_3D_VT_MATERIAL_IDENTITY_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

// Copyright © 2023-2026 Cory Petkovsek, Roope Palmroos, and Contributors.

#include <godot_cpp/variant/char_string.hpp>
#include <godot_cpp/variant/string.hpp>

#include "core/utility/terrain_3d_hash_bytes.h"

#include <stdint.h>

static inline uint64_t t3d_vt_material_stable_key_from_resource_path( const godot::String& rPath )
{
	if ( rPath.is_empty() ) {
		return 0u;
	}
	const godot::CharString Path = rPath.utf8();
	if ( Path.length() <= 0 ) {
		return 0u;
	}
	const uint64_t nKey = t3dHashStableBytes( Path.get_data(), static_cast<uint64_t>( Path.length() ) );
	return nKey == 0u ? 1u : nKey;
}

static inline uint64_t t3d_vt_material_stable_key_from_owner_role( const godot::String& rOwnerIdentity, const godot::String& rRoleIdentity )
{
	if ( rOwnerIdentity.is_empty() || rRoleIdentity.is_empty() ) {
		return 0u;
	}
	const godot::String identity = godot::String( "terrain3d-vt-material:" ) + rOwnerIdentity + godot::String( ":" ) + rRoleIdentity;
	return t3d_vt_material_stable_key_from_resource_path( identity );
}

#endif // __SIR_TERRAIN_3D_VT_MATERIAL_IDENTITY_H__
