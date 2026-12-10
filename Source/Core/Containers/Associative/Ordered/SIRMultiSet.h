// SPDX-License-Identifier: MPL-2.0
// Copyright (C) 2023-2027 Noah Van Til
#ifndef __SIRMULTISET_H__
#define __SIRMULTISET_H__
#include <Core/SIRPCH.h>
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
#include <Core/Containers/Detail/SIRStableAssociative.h>

template <typename K, typename Less = std::less<K>>
using SIRMultiSet = SIRStableAssociative<K, K, false, true, true, Less>;
#endif // __SIRMULTISET_H__
