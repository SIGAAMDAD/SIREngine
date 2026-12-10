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

#ifndef __SIR_DYNAMIC_LIBRARY_H__
#define __SIR_DYNAMIC_LIBRARY_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#if SIR_PLATFORM_WIN32
#elif !PlatformLinux
#error "SIRDynamicLibrary currently supports Windows and Linux only"
#endif

enum class SIRLibraryResult : uint8_t
{
	Ok,
	InvalidArgument,
	AlreadyOpen,
	Closed,
	NotFound,
	SymbolNotFound,
	OSError
};

class SIRDynamicLibrary final
{
public:
	explicit SIRDynamicLibrary( void ) noexcept;
	explicit SIRDynamicLibrary( const SIRDynamicLibrary& ) = delete;
	explicit SIRDynamicLibrary( SIRDynamicLibrary&& other ) noexcept;
	~SIRDynamicLibrary() noexcept;

	SIRDynamicLibrary& operator=( const SIRDynamicLibrary& ) = delete;
	SIRDynamicLibrary& operator=( SIRDynamicLibrary&& ) = delete;

	[[nodiscard]] bool isOpen( void ) const noexcept;
	[[nodiscard]] SIRLibraryResult load( const char *pszPath ) noexcept;
	[[nodiscard]] SIRLibraryResult unload( void ) noexcept;
	[[nodiscard]] SIRLibraryResult findSymbol( const char *pszSymbol, void **ppSymbol ) const noexcept;

private:
#if SIR_PLATFORM_WIN32
	HMODULE m_hHandle;
#elif PlatformLinux
	void *m_pHandle;
#endif
};

#endif // __SIR_DYNAMIC_LIBRARY_H__
