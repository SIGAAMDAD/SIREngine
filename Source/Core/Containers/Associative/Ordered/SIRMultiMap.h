// SPDX-License-Identifier: MPL-2.0
// Copyright (C) 2023-2027 Noah Van Til
#ifndef __SIRMULTIMAP_H__
#define __SIRMULTIMAP_H__
#include <Core/SIRPCH.h>
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
#include <Core/Containers/Detail/SIRStableAssociative.h>

template <typename K, typename V, typename Less = std::less<K>>
using SIRMultiMap = SIRStableAssociative<K, V, true, true, true, Less>;
#endif // __SIRMULTIMAP_H__
