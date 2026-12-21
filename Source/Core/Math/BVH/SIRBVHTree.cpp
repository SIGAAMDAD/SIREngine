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

#include <Core/Math/BVH/SIRBVHTree.h>

#include <Core/Math/BVH/SIRBVHDirtyRefit.h>

SIRPagedBVH::SIRPagedBVH( const SIRBVHPagedStorage& rStorage ) noexcept
	: m_Storage( rStorage )
{
}

SIRBVHPagedView SIRPagedBVH::getView( void ) const noexcept
{
	return getBVHPagedView( m_Storage );
}

SIRBVHStatus SIRPagedBVH::getBuildRequirements( uint32_t nPrimitives, const SIRBVHPackOptions& rOptions, SIRBVHPackRequirements& rOut ) noexcept
{
	return getBVHPackScratch( nPrimitives, rOptions, rOut );
}

SIRBVHStatus SIRPagedBVH::getQueryRequirements( SIRBVHPackRequirements& rOut ) const noexcept
{
	return getBVHTraversalScratch( getView(), rOut );
}

SIRBVHStatus SIRPagedBVH::getRefitRequirements( SIRBVHPackRequirements& rOut ) const noexcept
{
	return getBVHPageRefitScratch( getView(), rOut );
}

SIRBVHStatus SIRPagedBVH::planBuild( const SIRBVHInput& rInput, const SIRBVHPackOptions& rOptions, SIRMathScratch scratch, SIRBVHBuildPlan& rOut ) noexcept
{
	return planBVHPages( rInput, rOptions, scratch, rOut );
}

SIRBVHStatus SIRPagedBVH::emit( const SIRBVHBuildPlan& rPlan, const SIRBVHInput& rInput ) noexcept
{
	return emitBVHPages( rPlan, rInput, m_Storage );
}

SIRBVHStatus SIRPagedBVH::build( const SIRBVHInput& rInput, const SIRBVHPackOptions& rOptions, SIRMathScratch scratch ) noexcept
{
	SIRBVHBuildPlan plan{};
	const SIRBVHStatus eStatus = planBuild( rInput, rOptions, scratch, plan );
	if ( eStatus != SIRBVHStatus::Success ) {
		return eStatus;
	}
	return emit( plan, rInput );
}

SIRBVHStatus SIRPagedBVH::validate( const SIRBVHInput& rInput, SIRMathScratch scratch ) const noexcept
{
	return validateBVHPages( getView(), rInput, scratch );
}

SIRBVHStatus SIRPagedBVH::refit( const SIRBVHDirtyInput& rDirty, SIRMathScratch scratch, SIRBVHUpdateOutput& rOut ) noexcept
{
	return refitBVHPages( rDirty, m_Storage, scratch, rOut );
}

SIRBVHStatus SIRPagedBVH::refit( const SIRBVHDirtyInput& rDirty, SIRMathScratch scratch, SIRBVHUpdateOutput& rOut, SIRBVHRefitCache& rCache ) noexcept
{
	return refitBVHPages( rDirty, m_Storage, scratch, rOut, rCache );
}

SIRBVHStatus SIRPagedBVH::initializeRefitCache( const SIRBVHInput& rInput, SIRMathScratch scratch, SIRBVHRefitCache& rCache ) const noexcept
{
	return initializeBVHRefitCache( m_Storage, rInput, scratch, rCache );
}
