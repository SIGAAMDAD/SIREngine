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

#ifndef __SIR_CONSOLE_TYPES_H__
#define __SIR_CONSOLE_TYPES_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Strings/SIRStringView.h>
#include <Core/Platform/SIREnums.h>

enum class SIRConsoleResult : uint8_t
{
	ConsoleOk = 0,
	ConsoleNotReady,
	ConsoleInvalid,
	ConsoleNotFound,
	ConsoleNotRegistered,
	ConsoleWrongThread,
	ConsoleAccessDenied,
	ConsoleTypeMismatch,
	ConsoleOutOfRange,
	ConsoleCapacity,
	ConsoleQueueFull,
	ConsoleBusy,
	ConsoleIoError,
	ConsoleUnsupported
};

/**
 * Shared 32-bit console object representation. Properties occupy bits 0-19,
 * registry state bits 20-23, transient assignment options bits 24-27, and
 * assignment precedence bits 28-31. Only properties, state and the effective
 * value's precedence are retained in an object. Set options belong to a request.
 * SetBy values form an ordered enumeration, not independent flags.
 */
enum class SIRConsoleObjectFlags : uint32_t
{
	/** No special properties or restrictions. */
	Default = 0,

	/** Extracts persistent object properties. */
	FlagMask = 0x000FFFFFu,

	/** Extracts registry-managed object state. */
	StateMask = 0x00F00000u,

	/** Extracts temporary assignment operation options. */
	SetFlagMask = 0x0F000000u,

	/** Extracts the ordered assignment precedence field. */
	SetByMask = 0xF0000000u,

	// Persistent object properties
	/** Prevents external modification. Trusted engine assignments remain subject to lifecycle and
	 * authority checks.
	 */
	ReadOnly = 1u << 0U,

	/** Accepts assignments only before the owning subsystem completes initialization. */
	InitOnly = 1u << 1U,

	/** Restricts access to explicitly enabled developer environments. */
	DeveloperOnly = 1u << 2U,

	/** Restricts registration and access to editor configurations. */
	EditorOnly = 1u << 3U,

	/** Omits the object from listings, discovery and autocompletion; exact-name access still requires
	 * permission.
	 */
	Hidden = 1u << 4U,

	/** Prohibits reads, assignments and execution through scripting interfaces. */
	NoScript = 1u << 5U,

	/** Prohibits access through remote console and remote debugging interfaces. */
	NoRemote = 1u << 6U,

	/** Redacts values and arguments from diagnostic output and history; excludes ordinary persistence
	 * and replication.
	 */
	Sensitive = 1u << 7U,

	/** Persists the user configuration layer, including pending latched or restart values, without
	 * saving temporary overrides.
	 */
	Archive = 1u << 8U,

	/** Omits archived values equal to the registered default; meaningful only with Archive. */
	NoDefault = 1u << 9U,

	/** Preserves the value during bulk registry or group resets. */
	NoReset = 1u << 10U,

	/** Stages an assignment until the owning subsystem reaches its reinitialization boundary. */
	Latch = 1u << 11U,

	/** Permits assignments originating from a registered scalability preset. */
	Scalability = 1u << 12U,

	/** Selects a predefined collection of dependent CVar values. The registry applies them as a batch. */
	ScalabilityGroup = 1u << 13U,

	/** Includes the effective value in applicable shader specialization or shader-cache identity. */
	ShaderChange = 1u << 14U,

	/** Permits temporary overrides from editor platform, device or quality previews. */
	Preview = 1u << 15U,

	/** Exposes permitted client-owned information to the connected server. */
	UserInfo = 1u << 16U,

	/** Exposes permitted server-owned information to clients or server discovery. */
	ServerInfo = 1u << 17U,

	/** Synchronizes a server-authoritative value with clients under network authority rules. */
	Replicated = 1u << 18U,

	/** Stages a value for the next process startup; subsystem reinitialization cannot commit it. */
	RestartRequired = 1u << 19U,

	// Registry-managed state
	/** Inactive registry entry retaining compatible value and identity state. No callbacks or module
	 * bindings may remain live.
	 */
	Unregistered = 1u << 20U,

	/** Configuration placeholder created before its actual declaration is registered. */
	PreRegistered = 1u << 21U,

	/** The authoritative effective value changed since the registry last acknowledged modification. */
	Modified = 1u << 22U,

	/** A requested value is waiting for a latch or process-restart boundary. */
	Pending = 1u << 23U,

	// Transient set options
	/** Suppresses the individual change callback for this request; dirty tracking and shadow
	 * propagation remain active.
	 */
	SetNoCallback = 1u << 24U,

	/** Defers scheduling aggregate notifications for this request; the batch owner must dispatch them
	 * later.
	 */
	SetNoSink = 1u << 25U,

	/** Allows a trusted issuer to bypass precedence, but not access, authority, type or lifecycle
	 * restrictions.
	 */
	SetForce = 1u << 26U,

	/** Allows a trusted issuer to commit at a valid subsystem boundary; never bypasses RestartRequired. */
	SetBypassLatch = 1u << 27U,

	// Assignment precedence (ordered, not combinable)
	/** Registered declaration default. */
	SetByDefault = 0x0u << 28U,

	/** Engine configuration. */
	SetByEngine = 0x1u << 28U,

	/** Plugin default configuration. */
	SetByPlugin = 0x2u << 28U,

	/** Project configuration. */
	SetByProject = 0x3u << 28U,

	/** Scalability preset or group. */
	SetByScalability = 0x4u << 28U,

	/** Hardware or platform profile. */
	SetByDevice = 0x5u << 28U,

	/** Explicit plugin override. */
	SetByPluginOverride = 0x6u << 28U,

	/** Persistent user configuration. */
	SetByUser = 0x7u << 28U,

	/** Current application session. */
	SetBySession = 0x8u << 28U,

	/** Deployed configuration correction. */
	SetByHotfix = 0x9u << 28U,

	/** Temporary editor preview. */
	SetByPreview = 0xAu << 28U,

	/** Process startup arguments. */
	SetByCommandLine = 0xBu << 28U,

	/** Explicit engine-code override. */
	SetByCode = 0xCu << 28U,

	/** Interactive console assignment. */
	SetByConsole = 0xDu << 28U,

	/** Connected server authority; permitted only for applicable replicated variables. */
	SetByServer = 0xEu << 28U,

	/** Scoped highest-priority override; removal restores the next eligible assignment. */
	SetByTemp = 0xFu << 28U,
};

static_assert( sizeof( SIRConsoleObjectFlags ) == sizeof( uint32_t ), "Console flags must remain 32-bit" );
static_assert( ( 0x000FFFFFu | 0x00F00000u | 0x0F000000u | 0xF0000000u ) == UINT32_MAX, "All console flag bits must be covered" );

/** Only use this predicate for independent property, state or operation bits. */
constexpr bool SIRConsoleHasFlags( SIRConsoleObjectFlags flags, SIRConsoleObjectFlags mask ) noexcept
{
	return ( flags & mask ) == mask;
}

constexpr uint32_t SIRConsoleGetPriority( SIRConsoleObjectFlags flags ) noexcept
{
	return static_cast<uint32_t>( flags & SIRConsoleObjectFlags::SetByMask ) >> 28U;
}

enum class SIRConsoleOrigin : uint8_t
{
	Local = 0,
	Script = 1u << 0,
	Remote = 1u << 1
};

struct SIRConsoleInvocation
{
	uint32_t nIssuerId{ 1 };
	SIRConsoleObjectFlags eSetBy{ SIRConsoleObjectFlags::SetByConsole };
	SIRConsoleOrigin eOrigin{ SIRConsoleOrigin::Local };
};

#endif // __SIR_CONSOLE_TYPES_H__
