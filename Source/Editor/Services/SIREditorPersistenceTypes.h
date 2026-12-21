/*
===========================================================================
SIREngine MPLv2 Source Code
Copyright (C) 2023-2027 Noah Van Til

This Source Code Form is subject to the terms of the Mozilla Public
License, v. 2.0. If a copy of the MPL was not distributed with this
file, You can obtain one at https://www.mozilla.org/MPL/2.0/.
===========================================================================
*/

#ifndef __SIR_EDITOR_PERSISTENCETYPES_H__
#define __SIR_EDITOR_PERSISTENCETYPES_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifndef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

enum class SIREditorPersistenceResult : uint32_t
{
	Ok = 0,
	InvalidArgument,
	InvalidState,
	CapacityExceeded,
	Duplicate,
	NotFound,
	Unsupported,
	Forbidden,
	IoError,
	Conflict,
	CorruptData,
	ForeignSchema,
	ForeignProject,
	ApplyFailed,
	RollbackFailed,
	CommittedNotDurable
};

constexpr uint32_t SIR_EDITOR_STABLE_ID_BYTES = 64;

#endif // __SIR_EDITOR_PERSISTENCETYPES_H__
