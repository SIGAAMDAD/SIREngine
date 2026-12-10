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

#ifndef __SIR_DIAGNOSTIC_FORMAT_H__
#define __SIR_DIAGNOSTIC_FORMAT_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Strings/Formatting/SIRStringFormatter.h>
#include <tuple>

#define SIR_DIAGNOSTIC_FIRST_IMPL( first, ... ) first
#define SIR_DIAGNOSTIC_FIRST( ... ) SIR_DIAGNOSTIC_FIRST_IMPL( __VA_ARGS__, 0 )

#endif // __SIR_DIAGNOSTIC_FORMAT_H__
