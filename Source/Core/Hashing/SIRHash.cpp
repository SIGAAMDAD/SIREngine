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

#include <Core/Hashing/SIRHash.h>

#include <Core/Diagnostics/Assertions/SIRAssertCore.h>

uint64_t SIRHash::getDefaultSeed() const noexcept
{
	return 0;
}

uint64_t SIRHash::hashBytes( const void *pBytes, size_t nBytes ) const noexcept
{
	return hashBytes( pBytes, nBytes, getDefaultSeed() );
}

uint64_t SIRHash::hashBytes( const void *pBytes, size_t nBytes, uint64_t nSeed ) const noexcept
{
	SIR_ASSERT( pBytes != nullptr || nBytes == 0 );
	return hashBytesImpl( pBytes, nBytes, nSeed );
}
