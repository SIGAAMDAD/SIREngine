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

#ifndef __SIR_BVHPAGEBUILDER_H__
#define __SIR_BVHPAGEBUILDER_H__
#include <Core/SIRPCH.h>
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
#include <Core/Math/BVH/SIRBVHPage.h>
#include <Core/Math/BVH/SIRBVHBuilder.h>

// The bound plan borrows its scratch and original input until emission finishes.
class SIRBVHPageBuilder final
{
public:
	explicit SIRBVHPageBuilder( void ) noexcept = default;
	explicit SIRBVHPageBuilder( const SIRBVHBuildPlan& rPlan ) noexcept;
	explicit SIRBVHPageBuilder( const SIRBVHPageBuilder& ) = delete;
	explicit SIRBVHPageBuilder( SIRBVHPageBuilder&& ) = delete;
	~SIRBVHPageBuilder() = default;

	SIRBVHPageBuilder& operator=( const SIRBVHPageBuilder& ) = delete;
	SIRBVHPageBuilder& operator=( SIRBVHPageBuilder&& ) = delete;

	[[nodiscard]] SIRBVHStatus plan( const SIRBVHInput& in, const SIRBVHPackOptions& o, SIRMathScratch scratch, SIRBVHBuildPlan& out ) noexcept;
	[[nodiscard]] SIRBVHStatus emit( const SIRBVHInput& in, SIRBVHPagedStorage& out ) const noexcept;

private:
	friend SIRBVHStatus getBVHPackScratch( uint32_t n, const SIRBVHPackOptions& o, SIRBVHPackRequirements& out ) noexcept;

	struct SIRPlanState;

	static void buildMasks( SIRPlanState& s ) noexcept;
	[[nodiscard]] static bool tryPlace( SIRPlanState& s, uint32_t r, uint32_t iPage, bool bRoot ) noexcept;
	[[nodiscard]] static SIRBVHStatus placeSubtree( SIRPlanState& s, uint32_t r, uint32_t parent, bool root ) noexcept;
	[[nodiscard]] static SIRBVHStatus emitNode( const SIRPlanState& s, uint32_t r, uint8_t *bytes, uint32_t *pLinks ) noexcept;

	SIRBVHBuildPlan m_Plan{};
};

[[nodiscard]] bool validBVHPackOptions( const SIRBVHPackOptions& o ) noexcept;
[[nodiscard]] SIRBVHStatus getBVHPackScratch( uint32_t n, const SIRBVHPackOptions& o, SIRBVHPackRequirements& out ) noexcept;
[[nodiscard]] uint32_t bvhInputID( const SIRBVHInput& in, uint32_t i ) noexcept;
[[nodiscard]] uint8_t bvhInputMask( const SIRBVHInput& in, uint32_t i ) noexcept;
[[nodiscard]] bool validBVHInput( const SIRBVHInput& in ) noexcept;
[[nodiscard]] SIRBVHStatus planBVHPages( const SIRBVHInput& in, const SIRBVHPackOptions& o, SIRMathScratch scratch, SIRBVHBuildPlan& out ) noexcept;
[[nodiscard]] SIRBVHStatus emitBVHPages( const SIRBVHBuildPlan& plan, const SIRBVHInput& in, SIRBVHPagedStorage& out ) noexcept;
[[nodiscard]] SIRBVHPagedView getBVHPagedView( const SIRBVHPagedStorage& s ) noexcept;

#endif // __SIR_BVHPAGEBUILDER_H__
