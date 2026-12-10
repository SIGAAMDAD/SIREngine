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

#include <Core/Strings/Interning/SIRStringID.h>
#include <Core/Strings/SIRStringOps.h>
#include <Core/Strings/SIRStringOps.h>

bool SIRStringID::tryAssign( SIRStringView view ) noexcept
{
	if ( !SIRStringOps::isValid( view ) ) {
		return false;
	}
	m_nHash = SIRHashOps::fnv64( view.getData(), view.getSize() );
	return true;
}

bool SIRStringID::tryAppend( SIRStringView view ) noexcept
{
	if ( !SIRStringOps::isValid( view ) ) {
		return false;
	}
	m_nHash = SIRHashOps::fnv64( view.getData(), view.getSize(), m_nHash );
	return true;
}

bool SIRStringID::tryHashBatch( const SIRStringView *pInputs, uint32_t nCount, uint64_t *pHashes ) noexcept
{
	if ( nCount == 0 ) {
		return true;
	}
	if ( pInputs == nullptr || pHashes == nullptr ) {
		return false;
	}
	if ( nCount > UINT32_MAX / sizeof( SIRStringView ) || nCount > UINT32_MAX / sizeof( uint64_t ) ) {
		return false;
	}
	const SIRStringView output{ reinterpret_cast<const char *>( pHashes ), static_cast<uint32_t>( nCount * sizeof( uint64_t ) ) };
	if ( SIRStringOps::overlaps( output, { reinterpret_cast<const char *>( pInputs ), static_cast<uint32_t>( nCount * sizeof( SIRStringView ) ) } ) ) {
		return false;
	}
	for ( uint32_t i = 0; i < nCount; ++i ) {
		if ( !SIRStringOps::isValid( pInputs[i] ) || SIRStringOps::overlaps( output, pInputs[i] ) ) {
			return false;
		}
	}
	uint32_t iInput = 0;
	for ( ; nCount - iInput >= 4; iInput += 4 ) {
		uint64_t nHashes[4]{ SIRHashOps::FNV64_SEED, SIRHashOps::FNV64_SEED, SIRHashOps::FNV64_SEED, SIRHashOps::FNV64_SEED };
		uint32_t nMinimum = pInputs[iInput].getSize();
		for ( uint32_t iLane = 1; iLane < 4; ++iLane ) {
			if ( pInputs[iInput + iLane].getSize() < nMinimum ) {
				nMinimum = pInputs[iInput + iLane].getSize();
			}
		}
		const char *szInputs[4] = { pInputs[iInput].getData(), pInputs[iInput + 1].getData(), pInputs[iInput + 2].getData(), pInputs[iInput + 3].getData() };
		SIRHashOps::fnv64Four( szInputs, nMinimum, nHashes );
		for ( uint32_t iLane = 0; iLane < 4; ++iLane ) {
			const SIRStringView input = pInputs[iInput + iLane];
			pHashes[iInput + iLane] =
				input.getSize() == nMinimum ? nHashes[iLane] : SIRHashOps::fnv64( input.getData() + nMinimum, input.getSize() - nMinimum, nHashes[iLane] );
		}
	}
	for ( ; iInput < nCount; ++iInput ) {
		pHashes[iInput] = SIRHashOps::fnv64( pInputs[iInput].getData(), pInputs[iInput].getSize() );
	}
	return true;
}
