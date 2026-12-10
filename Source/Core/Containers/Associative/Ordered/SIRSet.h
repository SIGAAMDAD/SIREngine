// SPDX-License-Identifier: MPL-2.0
// Copyright (C) 2023-2027 Noah Van Til
#ifndef __SIRSET_H__
#define __SIRSET_H__
#include <Core/SIRPCH.h>
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
#include <Core/Containers/Detail/SIRStableAssociative.h>

template <typename K, typename Less = std::less<K>>
using SIRSet = SIRStableAssociative<K, K, false, false, true, Less>;
#endif // __SIRSET_H__
