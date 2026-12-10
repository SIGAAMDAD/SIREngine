// SPDX-License-Identifier: MPL-2.0
// Copyright (C) 2023-2027 Noah Van Til
#ifndef __SIRUNORDEREDMULTISET_H__
#define __SIRUNORDEREDMULTISET_H__
#include <Core/SIRPCH.h>
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
#include <Core/Containers/Detail/SIRStableAssociative.h>

template <typename K, typename Hash = SIRTypedHash<K>, typename Equal = std::equal_to<K>>
using SIRUnorderedMultiSet = SIRStableAssociative<K, K, false, true, false, Hash, Equal>;
#endif // __SIRUNORDEREDMULTISET_H__
