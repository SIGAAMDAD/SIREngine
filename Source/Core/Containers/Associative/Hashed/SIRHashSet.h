// SPDX-License-Identifier: MPL-2.0
// Copyright (C) 2023-2027 Noah Van Til

#ifndef __SIR_HASHSET_H__
#define __SIR_HASHSET_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Hashing/SIRTypedHash.h>

#include <Core/Containers/Associative/Hashed/SIRFlatHashSet.h>

template <
	typename K,
	typename Hash = SIRTypedHash<K>,
	typename Equal = std::equal_to<K>,
	uint32_t nInlineCapacity = 0,
	SIRHashMixPolicy eMix = SIRHashMixPolicy::WidthAdaptive,
	SIRHashProbePolicy eProbe = SIRHashProbePolicy::Adaptive>
class SIRHashSet : public SIRFlatHashSet<K, Hash, Equal, false, true, nInlineCapacity, eMix, eProbe>
{
public:
	using SIRFlatHashSet<K, Hash, Equal, false, true, nInlineCapacity, eMix, eProbe>::SIRFlatHashSet;
};

#endif // __SIR_HASHSET_H__
