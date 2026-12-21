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

#ifndef __SIR_BVHTREE_H__
#define __SIR_BVHTREE_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Math/BVH/SIRBVHQuery.h>
#include <Core/Math/BVH/SIRBVHUpdate.h>

struct SIRBVHRefitCache;

// Backing buffers and metadata are borrowed and must outlive the tree and its views.
// Reacquire views after a build or refit. Mutating access requires exclusive use of the storage.
template<typename TNode>
class SIRLinearBVH final
{
public:
	explicit SIRLinearBVH( const SIRBVHStorage<TNode>& rStorage ) noexcept;
	explicit SIRLinearBVH( const SIRLinearBVH& ) = delete;
	explicit SIRLinearBVH( SIRLinearBVH&& ) = delete;
	~SIRLinearBVH() noexcept = default;

	SIRLinearBVH& operator=( const SIRLinearBVH& ) = delete;
	SIRLinearBVH& operator=( SIRLinearBVH&& ) = delete;

	[[nodiscard]] SIRBVHView<TNode> getView( void ) const noexcept;
	[[nodiscard]] static SIRBVHStatus getBuildRequirements( uint32_t nPrimitives, const SIRBVHOptions& rOptions, SIRBVHRequirements& rOut ) noexcept;
	[[nodiscard]] SIRBVHStatus getValidationRequirements( SIRBVHRequirements& rOut ) const noexcept;
	[[nodiscard]] SIRBVHStatus getRefitRequirements( SIRBVHRequirements& rOut ) const noexcept;

	[[nodiscard]] SIRBVHStatus build( SIRMathRange<const SIRAABB> bounds, const SIRBVHOptions& rOptions, SIRMathScratch scratch ) noexcept;
	[[nodiscard]] SIRBVHStatus validate( SIRMathRange<const SIRAABB> bounds, SIRMathScratch scratch ) const noexcept;
	[[nodiscard]] SIRBVHStatus refit( SIRMathRange<const SIRAABB> bounds, SIRMathScratch scratch ) noexcept;

	template<typename TQuery>
	[[nodiscard]] SIRBVHQueryResult query( const TQuery& rQuery, SIRBVHQueryBuffers buffers ) const noexcept;

private:
	SIRBVHStorage<TNode> m_Storage;
};

// Page bytes and directory entries are borrowed and must outlive the tree and its views.
// Bind either a built descriptor or empty storage with SIR_BVH_PAGE_INVALID as its root.
// Build, emission and refit require exclusive access to storage. Reacquire views afterwards.
class SIRPagedBVH final
{
public:
	explicit SIRPagedBVH( const SIRBVHPagedStorage& rStorage ) noexcept;
	explicit SIRPagedBVH( const SIRPagedBVH& ) = delete;
	explicit SIRPagedBVH( SIRPagedBVH&& ) = delete;
	~SIRPagedBVH() noexcept = default;

	SIRPagedBVH& operator=( const SIRPagedBVH& ) = delete;
	SIRPagedBVH& operator=( SIRPagedBVH&& ) = delete;

	[[nodiscard]] SIRBVHPagedView getView( void ) const noexcept;
	// Returns planning scratch requirements. The plan reports exact page and byte counts.
	[[nodiscard]] static SIRBVHStatus getBuildRequirements( uint32_t nPrimitives, const SIRBVHPackOptions& rOptions, SIRBVHPackRequirements& rOut ) noexcept;
	[[nodiscard]] SIRBVHStatus getQueryRequirements( SIRBVHPackRequirements& rOut ) const noexcept;
	[[nodiscard]] SIRBVHStatus getRefitRequirements( SIRBVHPackRequirements& rOut ) const noexcept;

	// A plan gives exact output requirements. Its inputs and scratch must stay valid until emit.
	[[nodiscard]] static SIRBVHStatus planBuild(
		const SIRBVHInput& rInput,
		const SIRBVHPackOptions& rOptions,
		SIRMathScratch scratch,
		SIRBVHBuildPlan& rOut
	) noexcept;
	[[nodiscard]] SIRBVHStatus emit( const SIRBVHBuildPlan& rPlan, const SIRBVHInput& rInput ) noexcept;
	[[nodiscard]] SIRBVHStatus build( const SIRBVHInput& rInput, const SIRBVHPackOptions& rOptions, SIRMathScratch scratch ) noexcept;
	[[nodiscard]] SIRBVHStatus validate( const SIRBVHInput& rInput, SIRMathScratch scratch ) const noexcept;

	// Refit updates candidate pages in place. Discard the candidate on failure.
	[[nodiscard]] SIRBVHStatus refit( const SIRBVHDirtyInput& rDirty, SIRMathScratch scratch, SIRBVHUpdateOutput& rOut ) noexcept;
	[[nodiscard]] SIRBVHStatus refit( const SIRBVHDirtyInput& rDirty, SIRMathScratch scratch, SIRBVHUpdateOutput& rOut, SIRBVHRefitCache& rCache ) noexcept;
	[[nodiscard]] SIRBVHStatus initializeRefitCache( const SIRBVHInput& rInput, SIRMathScratch scratch, SIRBVHRefitCache& rCache ) const noexcept;

	template<typename TQuery>
	[[nodiscard]] SIRBVHPagedQueryResult query( const TQuery& rQuery, const SIRBVHQueryOptions& rOptions, SIRBVHQueryOutput output ) const noexcept;

	template<typename TQuery>
	[[nodiscard]] SIRBVHClosestResult queryClosest(
		const TQuery& rQuery,
		const SIRBVHQueryOptions& rOptions,
		SIRBVHRefine refine,
		SIRBVHQueryScratch scratch
	) const noexcept;

	template<typename TQuery>
	[[nodiscard]] SIRBVHStatus queryBatch(
		SIRMathRange<const TQuery> queries,
		const SIRBVHQueryOptions& rOptions,
		SIRMathRange<SIRBVHQueryOutput> outputs,
		SIRMathRange<SIRBVHPagedQueryResult> results
	) const noexcept;

	template<typename TQuery, typename TCollector>
	[[nodiscard]] SIRBVHPagedQueryResult traverse(
		const TQuery& rQuery,
		const SIRBVHQueryOptions& rOptions,
		SIRBVHQueryScratch scratch,
		TCollector& rCollector
	) const noexcept;

private:
	SIRBVHPagedStorage m_Storage;
};

template<typename TNode>
SIRLinearBVH<TNode>::SIRLinearBVH( const SIRBVHStorage<TNode>& rStorage ) noexcept
	: m_Storage( rStorage )
{
}

template<typename TNode>
SIRBVHView<TNode> SIRLinearBVH<TNode>::getView( void ) const noexcept
{
	return sirGetBVHView( m_Storage );
}

template<typename TNode>
SIRBVHStatus SIRLinearBVH<TNode>::getBuildRequirements( uint32_t nPrimitives, const SIRBVHOptions& rOptions, SIRBVHRequirements& rOut ) noexcept
{
	return sirGetBVHBuildRequirements<TNode>( nPrimitives, rOptions, rOut );
}

template<typename TNode>
SIRBVHStatus SIRLinearBVH<TNode>::getValidationRequirements( SIRBVHRequirements& rOut ) const noexcept
{
	return sirGetBVHValidationRequirements( getView(), rOut );
}

template<typename TNode>
SIRBVHStatus SIRLinearBVH<TNode>::getRefitRequirements( SIRBVHRequirements& rOut ) const noexcept
{
	return sirGetBVHRefitRequirements( getView(), rOut );
}

template<typename TNode>
SIRBVHStatus SIRLinearBVH<TNode>::build( SIRMathRange<const SIRAABB> bounds, const SIRBVHOptions& rOptions, SIRMathScratch scratch ) noexcept
{
	return sirBuildBVH( bounds, rOptions, m_Storage, scratch );
}

template<typename TNode>
SIRBVHStatus SIRLinearBVH<TNode>::validate( SIRMathRange<const SIRAABB> bounds, SIRMathScratch scratch ) const noexcept
{
	return sirValidateBVH( getView(), bounds, scratch );
}

template<typename TNode>
SIRBVHStatus SIRLinearBVH<TNode>::refit( SIRMathRange<const SIRAABB> bounds, SIRMathScratch scratch ) noexcept
{
	return sirRefitBVH( bounds, m_Storage, scratch );
}

template<typename TNode>
template<typename TQuery>
SIRBVHQueryResult SIRLinearBVH<TNode>::query( const TQuery& rQuery, SIRBVHQueryBuffers buffers ) const noexcept
{
	return sirQueryBVH( getView(), rQuery, buffers );
}

template<typename TQuery>
SIRBVHPagedQueryResult SIRPagedBVH::query( const TQuery& rQuery, const SIRBVHQueryOptions& rOptions, SIRBVHQueryOutput output ) const noexcept
{
	return queryBVH( getView(), rQuery, rOptions, output );
}

template<typename TQuery>
SIRBVHClosestResult SIRPagedBVH::queryClosest(
	const TQuery& rQuery,
	const SIRBVHQueryOptions& rOptions,
	SIRBVHRefine refine,
	SIRBVHQueryScratch scratch
) const noexcept
{
	return queryClosestBVH( getView(), rQuery, rOptions, refine, scratch );
}

template<typename TQuery>
SIRBVHStatus SIRPagedBVH::queryBatch(
	SIRMathRange<const TQuery> queries,
	const SIRBVHQueryOptions& rOptions,
	SIRMathRange<SIRBVHQueryOutput> outputs,
	SIRMathRange<SIRBVHPagedQueryResult> results
) const noexcept
{
	return queryBVHBatch( getView(), queries, rOptions, outputs, results );
}

template<typename TQuery, typename TCollector>
SIRBVHPagedQueryResult SIRPagedBVH::traverse(
	const TQuery& rQuery,
	const SIRBVHQueryOptions& rOptions,
	SIRBVHQueryScratch scratch,
	TCollector& rCollector
) const noexcept
{
	return traverseBVHPages( getView(), rQuery, rOptions, scratch, rCollector );
}

#endif // __SIR_BVHTREE_H__
