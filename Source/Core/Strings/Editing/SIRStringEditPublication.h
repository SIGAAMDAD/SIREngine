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

#ifndef __SIR_STRING_EDIT_PUBLICATION_H__
#define __SIR_STRING_EDIT_PUBLICATION_H__

#include <Core/SIRPCH.h>

#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif

#include <Core/Strings/SIRString.h>

template<typename TEditor>
bool SIRPublishScopedText( const TEditor& rEditor, SIRStringPool& rPool, SIRString& rOutput ) noexcept
{
	if ( !rPool.isInitialized() || rPool.getScope() != SIRStringPoolScope::ScopedBlob || ( rOutput.getPool() && rOutput.getPool() != &rPool ) ) {
		return false;
	}
	const uint32_t nBytes = rEditor.getByteLength();
	if ( nBytes == UINT32_MAX ) {
		return false;
	}
	char szScratch[256];
	void *pScratch = szScratch;
	const size_t nCapacity = static_cast<size_t>( nBytes ) + 1;
	const SIRContainerAllocator *pAllocator = rPool.getStorageAllocator();
	if ( nCapacity > sizeof( szScratch ) && !SIRRawStorage::tryAllocate( pAllocator, nCapacity, alignof( char ), &pScratch ) ) {
		return false;
	}
	char *pText = static_cast<char *>( pScratch );
	const bool bResult = rEditor.tryCopyTo( pText, static_cast<uint32_t>( nCapacity ) ) && rOutput.tryAssignInPool( rPool, { pText, nBytes } );
	if ( pScratch != szScratch ) {
		SIRRawStorage::deallocate( pAllocator, pScratch, nCapacity, alignof( char ) );
	}
	return bResult;
}

#endif // __SIR_STRING_EDIT_PUBLICATION_H__
