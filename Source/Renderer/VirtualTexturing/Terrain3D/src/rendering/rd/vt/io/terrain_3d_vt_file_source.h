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

#ifndef __SIR_TERRAIN_3D_VT_FILE_SOURCE_H__
#define __SIR_TERRAIN_3D_VT_FILE_SOURCE_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

// File-backed V1 VT payload source. One worker owns the mutable read cursor.

#include "Terrain3DTypes.h"
#include <godot_cpp/classes/file_access.hpp>
#include <godot_cpp/variant/string.hpp>
#include <stdio.h>

struct SIRVTFileSource
{
	FILE *pNativeFile = NULL;
	godot::Ref<godot::FileAccess> m_File;
	uint64_t nFileBytes = 0u;
	uint64_t nPayloadOffset = 0u;
	uint64_t nPayloadBytes = 0u;
	uint64_t nSignature = 0u;
	uint32_t nGeneration = 0u;
	uint64_t nReadCount = 0u;
};

bool t3d_vt_file_source_open_cold( const godot::String& rPath, SIRVTFileSource& rSource, godot::PackedByteArray& rMetadata, bool bStrictHash = true );
// Only a single I/O worker may use the handle concurrently. CPU-cold tail reads
// run before worker launch; publication quiesces before replacing the source.
bool t3d_vt_file_source_read_payload( SIRVTFileSource& rSource, uint64_t nOffset, uint8_t *pDestination, uint32_t nLength );
void t3d_vt_file_source_close( SIRVTFileSource& rSource );

#endif // __SIR_TERRAIN_3D_VT_FILE_SOURCE_H__
