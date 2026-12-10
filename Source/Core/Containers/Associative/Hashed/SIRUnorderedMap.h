// SPDX-License-Identifier: MPL-2.0
// Copyright (C) 2023-2027 Noah Van Til
#ifndef __SIRUNORDEREDMAP_H__
#define __SIRUNORDEREDMAP_H__
#include <Core/SIRPCH.h>
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
#include <Core/Containers/Detail/SIRStableAssociative.h>

template <typename K, typename V, typename Hash = SIRTypedHash<K>, typename Equal = std::equal_to<K>>
using SIRUnorderedMap = SIRStableAssociative<K, V, true, false, false, Hash, Equal>;
#endif // __SIRUNORDEREDMAP_H__
