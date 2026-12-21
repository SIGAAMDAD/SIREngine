/*
===========================================================================
SIREngine MPLv2 Source Code
Copyright (C) 2023-2027 Noah Van Til

This Source Code Form is subject to the terms of the Mozilla Public
License, v. 2.0. If a copy of the MPL was not distributed with this
file, You can obtain one at https://mozilla.org/MPL/2.0.

This software is provided "as is", without warranty of any kind,
express or implied, including but not limited to the warranties
of merchantability, fitness for a particular purpose and noninfringement.
===========================================================================
*/

#ifndef __SIR_BVH_LINEAR_H__
#define __SIR_BVH_LINEAR_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Math/BVH/SIRBVH.h>
#include <Core/Math/BVH/SIRBVHBuilder.h>
#include <Core/Math/BVH/SIRBVHRefit.h>
#include <Core/Math/BVH/SIRBVHTraversal.h>

// LinearView<Width> is a non-owning, immutable snapshot over a linear BVH's
// borrowed storage. It exposes safe counts, root/empty checks, bounds, and
// descriptor validation without changing the underlying layout.
template<typename TNode>
class SIRLinearView final
{
public:
	explicit SIRLinearView( void ) noexcept = default;
	explicit SIRLinearView( const SIRBVHView<TNode>& rView ) noexcept;
	explicit SIRLinearView( const SIRLinearView& ) noexcept = delete;
	explicit SIRLinearView( SIRLinearView&& ) noexcept = delete;
	~SIRLinearView() noexcept = default;

	SIRLinearView& operator=( const SIRLinearView& ) noexcept = delete;
	SIRLinearView& operator=( SIRLinearView&& ) noexcept = delete;

	[[nodiscard]] bool isEmpty( void ) const noexcept;
	[[nodiscard]] uint32_t nodeCount( void ) const noexcept;
	[[nodiscard]] uint32_t leafCount( void ) const noexcept;
	[[nodiscard]] uint32_t primitiveIndexCount( void ) const noexcept;
	[[nodiscard]] uint32_t depth( void ) const noexcept;
	[[nodiscard]] bool hasRoot( void ) const noexcept;
	[[nodiscard]] SIRAABB rootBounds( void ) const noexcept;
	[[nodiscard]] bool isValid( void ) const noexcept;
	[[nodiscard]] const SIRBVHView<TNode>& raw( void ) const noexcept;

private:
	SIRBVHView<TNode> m_View{};
};

// LinearStorage<Width> encapsulates caller-owned backing buffers and metadata
// for a linear BVH. The tree owns descriptors and state; the backing memory
// remains caller-owned and must outlive the storage.
template<typename TNode>
class SIRLinearStorage final
{
public:
	explicit SIRLinearStorage( void ) noexcept = default;
	explicit SIRLinearStorage( SIRMathRange<TNode> nodes,
	                           SIRMathRange<SIRBVHLeaf> leaves,
	                           SIRMathRange<uint32_t> primitiveIndices,
	                           SIRBVHMetadata& rMetadata ) noexcept;
	explicit SIRLinearStorage( const SIRLinearStorage& ) noexcept = delete;
	explicit SIRLinearStorage( SIRLinearStorage&& ) noexcept = delete;
	~SIRLinearStorage() noexcept = default;

	SIRLinearStorage& operator=( const SIRLinearStorage& ) noexcept = delete;
	SIRLinearStorage& operator=( SIRLinearStorage&& ) noexcept = delete;

	[[nodiscard]] SIRBVHStorage<TNode>& raw( void ) noexcept;
	[[nodiscard]] const SIRBVHStorage<TNode>& raw( void ) const noexcept;

private:
	SIRBVHStorage<TNode> m_Storage{};
};

template<typename TNode>
SIRLinearView<TNode>::SIRLinearView( const SIRBVHView<TNode>& rView ) noexcept
	: m_View( rView )
{
}

template<typename TNode>
[[nodiscard]] bool SIRLinearView<TNode>::isEmpty( void ) const noexcept
{
	return m_View.pMetadata == nullptr || m_View.pMetadata->iRoot == SIR_BVH_INVALID_REF;
}

template<typename TNode>
[[nodiscard]] uint32_t SIRLinearView<TNode>::nodeCount( void ) const noexcept
{
	return m_View.pMetadata ? m_View.pMetadata->nNodes : 0;
}

template<typename TNode>
[[nodiscard]] uint32_t SIRLinearView<TNode>::leafCount( void ) const noexcept
{
	return m_View.pMetadata ? m_View.pMetadata->nLeaves : 0;
}

template<typename TNode>
[[nodiscard]] uint32_t SIRLinearView<TNode>::primitiveIndexCount( void ) const noexcept
{
	return m_View.pMetadata ? m_View.pMetadata->nPrimitiveIndices : 0;
}

template<typename TNode>
[[nodiscard]] uint32_t SIRLinearView<TNode>::depth( void ) const noexcept
{
	return m_View.pMetadata ? m_View.pMetadata->nDepth : 0;
}

template<typename TNode>
[[nodiscard]] bool SIRLinearView<TNode>::hasRoot( void ) const noexcept
{
	return m_View.pMetadata != nullptr && m_View.pMetadata->iRoot != SIR_BVH_INVALID_REF;
}

template<typename TNode>
[[nodiscard]] SIRAABB SIRLinearView<TNode>::rootBounds( void ) const noexcept
{
	if ( m_View.pMetadata == nullptr ) {
		return SIRAABB{};
	}
	return sirBVHRootBounds( *m_View.pMetadata );
}

template<typename TNode>
[[nodiscard]] bool SIRLinearView<TNode>::isValid( void ) const noexcept
{
	if ( m_View.pMetadata == nullptr ) {
		return false;
	}
	return sirBVHViewCounts( m_View );
}

template<typename TNode>
[[nodiscard]] const SIRBVHView<TNode>& SIRLinearView<TNode>::raw( void ) const noexcept
{
	return m_View;
}

template<typename TNode>
SIRLinearStorage<TNode>::SIRLinearStorage( SIRMathRange<TNode> nodes,
                                           SIRMathRange<SIRBVHLeaf> leaves,
                                           SIRMathRange<uint32_t> primitiveIndices,
                                           SIRBVHMetadata& rMetadata ) noexcept
	: m_Storage{ nodes, leaves, primitiveIndices, &rMetadata }
{
}

template<typename TNode>
[[nodiscard]] SIRBVHStorage<TNode>& SIRLinearStorage<TNode>::raw( void ) noexcept
{
	return m_Storage;
}

template<typename TNode>
[[nodiscard]] const SIRBVHStorage<TNode>& SIRLinearStorage<TNode>::raw( void ) const noexcept
{
	return m_Storage;
}

#endif // __SIR_BVH_LINEAR_H__
