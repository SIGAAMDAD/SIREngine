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

#include <Core/SIRPCH.h>
#include <Core/Math/BVH/SIRBVHCursor.h>

SIRBVHStatus SIRBVHCursorSession::getScratchRequirements( const SIRBVHPagedView& rView, SIRBVHPackRequirements& rOut ) noexcept
{
	return getBVHCursorScratch( rView, rOut );
}

SIRBVHStatus SIRBVHCursorSession::begin( const SIRBVHPagedView& rView, const SIRBVHQueryOptions& rOptions, SIRMathScratch scratch ) noexcept
{
	return beginBVHTraversal( rView, rOptions, scratch, m_Cursor );
}

SIRBVHStatus SIRBVHCursorSession::next( SIRBVHVisit& rOut ) noexcept
{
	return nextBVHNode( m_Cursor, rOut );
}

SIRBVHStatus SIRBVHCursorSession::acceptChildren( uint8_t nCandidateMask, const uint8_t ( &szRemainingPlanes )[8] ) noexcept
{
	return acceptBVHChildren( m_Cursor, nCandidateMask, szRemainingPlanes );
}
