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

#include "SIREditorDrawPacket.h"

#include <cmath>

bool sirEditorQuantizePosition( float fFramebufferPosition, uint16_t& rOut ) noexcept
{
	if ( !std::isfinite( fFramebufferPosition ) || fFramebufferPosition < 0.0f || fFramebufferPosition > 8191.875f ) {
		return false;
	}
	const double fScaled = static_cast<double>( fFramebufferPosition ) * 8.0;
	const double fRounded = std::floor( fScaled + 0.5 );
	if ( fRounded < 0.0 || fRounded > 65535.0 ) {
		return false;
	}
	rOut = static_cast<uint16_t>( fRounded );
	return true;
}

bool sirEditorQuantizeUV( float fUV, uint16_t& rOut ) noexcept
{
	if ( !std::isfinite( fUV ) || fUV < 0.0f || fUV > 1.0f ) {
		return false;
	}
	const double fScaled = static_cast<double>( fUV ) * 65535.0;
	const double fRounded = std::floor( fScaled + 0.5 );
	if ( fRounded < 0.0 || fRounded > 65535.0 ) {
		return false;
	}
	rOut = static_cast<uint16_t>( fRounded );
	return true;
}

bool sirEditorValidateIndirectArgs(
	const SIREditorIndirectArgs *pArguments,
	uint32_t nArgumentCount,
	uint32_t nIndexCount,
	uint32_t nInstanceKeyCount
) noexcept
{
	if ( nArgumentCount == 0 ) {
		return true;
	}
	if ( pArguments == nullptr ) {
		return false;
	}
	for ( uint32_t iArgument = 0; iArgument < nArgumentCount; ++iArgument ) {
		const SIREditorIndirectArgs& rArgument = pArguments[iArgument];
		if ( rArgument.indexCount == 0 || rArgument.instanceCount == 0 ) {
			return false;
		}
		const uint64_t nIndexEnd = static_cast<uint64_t>( rArgument.firstIndex ) + rArgument.indexCount;
		const uint64_t nInstanceEnd = static_cast<uint64_t>( rArgument.firstInstance ) + rArgument.instanceCount;
		if ( nIndexEnd > nIndexCount || nInstanceEnd > nInstanceKeyCount ) {
			return false;
		}
	}
	return true;
}
