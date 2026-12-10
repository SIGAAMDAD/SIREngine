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

#ifndef __SIR_PACK_CATALOG_H__
#define __SIR_PACK_CATALOG_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Streaming/Pack/SIRPackFormat.h>
#include "SIRPackTypes.h"
#include <Core/VFS/SIRVFSPath.h>

// Non-owning immutable view into one validated SIRM generation. The source
// bytes must be pinned by the future VFS/IO source owner while this view lives.
// Scratch is temporary caller-owned space, never retained after open().
class SIRPackCatalog
{
public:
	SIRPackCatalog( const SIRVFSPath& path ) noexcept;
	SIRPackCatalog( const SIRPackCatalog& ) noexcept = delete;
	SIRPackCatalog( SIRPackCatalog&& ) noexcept = delete;
	~SIRPackCatalog() noexcept;

	SIRPackCatalog& operator=( const SIRPackCatalog& ) noexcept = delete;
	SIRPackCatalog& operator=( SIRPackCatalog&& ) noexcept = delete;

	bool isOpen( void ) const noexcept;

private:
	uint32_t findIndex( const SIRResourceKey& key ) const noexcept;
	SIRPackResult validateTables( uint8_t *pScratch, uint64_t nScratchBytes ) const noexcept;
};

#endif // __SIR_PACK_CATALOG_H__
