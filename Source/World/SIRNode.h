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

#ifndef __SIR_NODE_H__
#define __SIR_NODE_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Containers/Sequences/SIRInlineVector.h>
#include <Core/Containers/Associative/Hashed/SIRFlatHashMap.h>
#include <Core/Memory/Pointers/SIRSharedPtr.h>
#include <Core/Strings/Interning/SIRStringPool.h>

class SIRNode
{
	// the default amount of expected children per node.
	static constexpr const uint32_t DEFAULT_CHILDREN_COUNT = 8;

public:
	explicit SIRNode( const SIRStringAtom *pName ) noexcept;
	virtual ~SIRNode() noexcept;

	constexpr const SIRStringAtom *getName( void ) const noexcept;

	void addChild( const SIRSharedPtr<SIRNode>& pNode ) noexcept;
	void removeChild( const SIRSharedPtr<SIRNode>& pNode ) noexcept;

protected:
	SIRFlatHashMap<const SIRStringAtom *, SIRSharedPtr<SIRNode>> m_Children;
};

#endif // __SIR_NODE_H__
