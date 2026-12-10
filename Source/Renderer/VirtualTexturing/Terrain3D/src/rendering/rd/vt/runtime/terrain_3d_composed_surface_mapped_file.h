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

#ifndef __SIR_TERRAIN_3D_COMPOSED_SURFACE_MAPPED_FILE_H__
#define __SIR_TERRAIN_3D_COMPOSED_SURFACE_MAPPED_FILE_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

// CS04 read-only, demand-paged sidecar file backing. The OS page cache owns
// physical storage; opening a large .t3sc does not allocate its full payload.

#include "rendering/rd/vt/runtime/terrain_3d_composed_surface_cache.h"

class Terrain3DComposedSurfaceMappedFile
{
public:
	Terrain3DComposedSurfaceMappedFile() = default;

	~Terrain3DComposedSurfaceMappedFile()
	{
		closeCold();
	}

	Terrain3DComposedSurfaceMappedFile( const Terrain3DComposedSurfaceMappedFile& ) = delete;
	Terrain3DComposedSurfaceMappedFile& operator=( const Terrain3DComposedSurfaceMappedFile& ) = delete;
	bool openCold( const char *pUtf8Path, uint64_t nExpectedFingerprint );
	void closeCold();

	const SIRComposedSurfaceSidecarView& view() const
	{
		return m_view;
	}

private:
	void *m_pMapping = nullptr;
	uint64_t m_nBytes = 0u;
	SIRComposedSurfaceSidecarView m_view{};
#if defined( _WIN32 )
	void *m_pFile = nullptr;
	void *m_pFileMapping = nullptr;
#endif
};

#endif // __SIR_TERRAIN_3D_COMPOSED_SURFACE_MAPPED_FILE_H__
