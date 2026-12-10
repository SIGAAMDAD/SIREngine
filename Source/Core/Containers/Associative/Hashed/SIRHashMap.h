// SPDX-License-Identifier: MPL-2.0
// Copyright (C) 2023-2027 Noah Van Til

#ifndef __SIR_HASHMAP_H__
#define __SIR_HASHMAP_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Hashing/SIRTypedHash.h>

#include <Core/Containers/Associative/Hashed/SIRFlatHashMap.h>

// The ordinary hash map explicitly selects the flat, relocation-capable backend.
template <
	typename K,
	typename V,
	typename Hash = SIRTypedHash<K>,
	typename Equal = std::equal_to<K>,
	uint32_t nInlineCapacity = 0,
	SIRHashMixPolicy eMix = SIRHashMixPolicy::WidthAdaptive,
	SIRHashProbePolicy eProbe = SIRHashProbePolicy::Adaptive>
class SIRHashMap : public SIRFlatHashMap<K, V, Hash, Equal, false, true, nInlineCapacity, eMix, eProbe>
{
public:
	using SIRFlatHashMap<K, V, Hash, Equal, false, true, nInlineCapacity, eMix, eProbe>::SIRFlatHashMap;
};

#endif // __SIR_HASHMAP_H__
