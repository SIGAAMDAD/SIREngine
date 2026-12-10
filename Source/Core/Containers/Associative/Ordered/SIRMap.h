// SPDX-License-Identifier: MPL-2.0
// Copyright (C) 2023-2027 Noah Van Til
#ifndef __SIRMAP_H__
#define __SIRMAP_H__
#include <Core/SIRPCH.h>
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
#include <Core/Containers/Detail/SIRStableAssociative.h>

template <typename K, typename V, typename Less = std::less<K>>
using SIRMap = SIRStableAssociative<K, V, true, false, true, Less>;
#endif // __SIRMAP_H__
