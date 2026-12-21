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

#ifndef __SIR_CONSOLETYPES_H__
#define __SIR_CONSOLETYPES_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Strings/SIRString.h>

enum class SIRConsoleResult : uint8_t
{
	Ok = 0,
	NotReady,
	Invalid,
	NotFound,
	StaleHandle,
	WrongThread,
	AccessDenied,
	TypeMismatch,
	OutOfRange,
	Capacity,
	QueueFull,
	ConsoleBusy,
	ConsoleIoError,
	ConsoleUnsupported
};

enum class SIRCVarSource : uint8_t
{
	CvarEngineDefault = 0,
	CvarDeviceProfile,
	CvarProjectProfile,
	CvarUserArchive,
	CvarCommandLine,
	CvarSessionConsole,
	CvarEditorPreview,
	CvarServerAuthority
};

constexpr uint32_t SIR_CVAR_FLAG_ARCHIVE = 1U << 0;
constexpr uint32_t SIR_CVAR_FLAG_READ_ONLY = 1U << 1;
constexpr uint32_t SIR_CVAR_FLAG_INIT_ONLY = 1U << 2;
constexpr uint32_t SIR_CVAR_FLAG_LATCHED = 1U << 3;
constexpr uint32_t SIR_CVAR_FLAG_DEVELOPMENT = 1U << 4;
constexpr uint32_t SIR_CVAR_FLAG_CHEAT = 1U << 5;
constexpr uint32_t SIR_CVAR_FLAG_REPLICATED = 1U << 6;
constexpr uint32_t SIR_CVAR_FLAG_HIDDEN = 1U << 7;
constexpr uint32_t SIR_CVAR_FLAG_SENSITIVE = 1U << 8;
constexpr uint32_t SIR_CVAR_FLAG_MODULE_OWNED = 1U << 9;
constexpr uint32_t SIR_CVAR_FLAG_TRANSIENT = 1U << 10;

struct SIRCVarHandle
{
	uint32_t nSlot{};
	uint32_t nGeneration{};
};

struct SIRCommandHandle
{
	uint32_t nSlot{};
	uint32_t nGeneration{};
};

#endif // __SIR_CONSOLETYPES_H__
