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

#include <Core/Platform/Shared/Process/SIRDynamicLibrary.h>

#include <dlfcn.h>

SIRDynamicLibrary::SIRDynamicLibrary( void ) noexcept
	: m_pHandle( nullptr )
{
}

SIRDynamicLibrary::SIRDynamicLibrary( SIRDynamicLibrary&& other ) noexcept
	: m_pHandle( other.m_pHandle )
{
	other.m_pHandle = nullptr;
}

SIRDynamicLibrary::~SIRDynamicLibrary() noexcept
{
	if ( isOpen() ) {
		static_cast<void>( unload() );
	}
}

bool SIRDynamicLibrary::isOpen( void ) const noexcept
{
	return m_pHandle != nullptr;
}

SIRLibraryResult SIRDynamicLibrary::load( const char *pszPath ) noexcept
{
	if ( pszPath == nullptr || pszPath[0] == '\0' ) {
		return SIRLibraryResult::InvalidArgument;
	}
	if ( isOpen() ) {
		return SIRLibraryResult::AlreadyOpen;
	}

	dlerror();
	void *pHandle = dlopen( pszPath, RTLD_NOW | RTLD_LOCAL );
	if ( pHandle == nullptr ) {
		return SIRLibraryResult::NotFound;
	}
	m_pHandle = pHandle;

	return SIRLibraryResult::Ok;
}

SIRLibraryResult SIRDynamicLibrary::findSymbol( const char *pszSymbol, void **ppSymbol ) const noexcept
{
	if ( pszSymbol == nullptr || pszSymbol[0] == '\0' || ppSymbol == nullptr ) {
		return SIRLibraryResult::InvalidArgument;
	}
	if ( !isOpen() ) {
		return SIRLibraryResult::Closed;
	}

	dlerror();
	void *pSymbol = dlsym( m_pHandle, pszSymbol );
	if ( dlerror() != nullptr ) {
		return SIRLibraryResult::NotFound;
	}
	*ppSymbol = pSymbol;

	return SIRLibraryResult::Ok;
}

SIRLibraryResult SIRDynamicLibrary::unload( void ) noexcept
{
	if ( !isOpen() ) {
		return SIRLibraryResult::Closed;
	}
	if ( dlclose( m_pHandle ) != 0 ) {
		return SIRLibraryResult::OSError;
	}
	m_pHandle = nullptr;
	return SIRLibraryResult::Ok;
}
