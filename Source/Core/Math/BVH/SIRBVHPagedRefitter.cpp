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

#include <Core/Math/BVH/SIRBVHDirtyRefit.h>
#include <Core/Math/BVH/SIRBVHTree.h>

SIRBVHPagedRefitter::SIRBVHPagedRefitter( const SIRBVHRefitCache& rBuffers ) noexcept
	: m_Cache{ rBuffers.pages, rBuffers.nodes, rBuffers.ordinalInputs, rBuffers.locations, rBuffers.inputIDs }
{
}

bool SIRBVHPagedRefitter::isValid( void ) const noexcept
{
	return m_Cache.bValid;
}

void SIRBVHPagedRefitter::invalidate( void ) noexcept
{
	m_Cache.bValid = false;
}

SIRBVHStatus SIRBVHPagedRefitter::getCacheRequirements( const SIRBVHPagedView& rView, SIRBVHRefitCacheRequirements& rOut ) noexcept
{
	return getBVHRefitCacheRequirements( rView, rOut );
}

SIRBVHStatus SIRBVHPagedRefitter::getInitializationScratch( const SIRBVHPagedView& rView, SIRBVHPackRequirements& rOut ) noexcept
{
	return getBVHPageRefitScratch( rView, rOut );
}

SIRBVHStatus SIRBVHPagedRefitter::initialize( const SIRBVHPagedStorage& rCandidate, const SIRBVHInput& rInput, SIRMathScratch scratch ) noexcept
{
	return initializeBVHRefitCache( rCandidate, rInput, scratch, m_Cache );
}

SIRBVHStatus SIRBVHPagedRefitter::initialize( SIRPagedBVH& rCandidate, const SIRBVHInput& rInput, SIRMathScratch scratch ) noexcept
{
	return rCandidate.initializeRefitCache( rInput, scratch, m_Cache );
}

SIRBVHStatus SIRBVHPagedRefitter::refit(
	const SIRBVHDirtyInput& rDirty,
	SIRBVHPagedStorage& rCandidate,
	SIRMathScratch scratch,
	SIRBVHUpdateOutput& rOut
) noexcept
{
	return refitBVHPages( rDirty, rCandidate, scratch, rOut, m_Cache );
}

SIRBVHStatus SIRBVHPagedRefitter::refit( const SIRBVHDirtyInput& rDirty, SIRPagedBVH& rCandidate, SIRMathScratch scratch, SIRBVHUpdateOutput& rOut ) noexcept
{
	return rCandidate.refit( rDirty, scratch, rOut, m_Cache );
}
