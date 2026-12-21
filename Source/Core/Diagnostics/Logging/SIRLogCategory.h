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

#ifndef __SIR_LOGCATEGORY_H__
#define __SIR_LOGCATEGORY_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Diagnostics/Logging/SIRLogTypes.h>

// Categories have static storage duration and are registered before logger startup.
class SIRLogCategoryBase
{
public:
	SIRLogCategoryBase( const SIRLogCategoryBase& ) = delete;
	SIRLogCategoryBase& operator=( const SIRLogCategoryBase& ) = delete;

	SIRStringView getName( void ) const noexcept
	{
		return m_Name;
	}

	SIRLogSeverity getSeverity( void ) const noexcept
	{
		return std::max( m_Minimum, getState()->m_Severity.load( std::memory_order_relaxed ) );
	}

	SIRLogSeverity getDefaultSeverity( void ) const noexcept
	{
		return std::max( m_Minimum, getState()->m_BootDefault.load( std::memory_order_relaxed ) );
	}

	SIRLogSeverity getCompileTimeSeverity( void ) const noexcept
	{
		return m_Minimum;
	}

	uint32_t getId( void ) const noexcept
	{
		return m_nId.load( std::memory_order_relaxed );
	}

	bool isSuppressed( SIRLogSeverity eSeverity ) const noexcept
	{
		return eSeverity != SIRLogSeverity::LogFatal && ( eSeverity >= SIRLogSeverity::LogOff || eSeverity < getSeverity() );
	}

	bool setSeverity( SIRLogSeverity eSeverity ) noexcept;
	void reset( void ) noexcept;
	bool setBootSeverity( SIRLogSeverity eSeverity ) noexcept;
	void toggle( void ) noexcept;
	void enable( void ) noexcept;

	bool getBreakOnLog( void ) const noexcept
	{
		return getState()->m_bBreakOnLog.load( std::memory_order_relaxed );
	}

	void setBreakOnLog( bool bEnabled ) noexcept
	{
		getState()->m_bBreakOnLog.store( bEnabled, std::memory_order_relaxed );
	}

	void postTrigger( void ) const noexcept;
	static SIRLogCategoryBase *first( void ) noexcept;

	SIRLogCategoryBase *next( void ) const noexcept
	{
		return m_pNext;
	}

protected:
	SIRLogCategoryBase( SIRStringView name, SIRLogSeverity eDefault, SIRLogSeverity eMinimum ) noexcept;

private:
	friend class SIRLogCategoryRegistry;
	const SIRStringView m_Name;
	const SIRLogSeverity m_Default;
	const SIRLogSeverity m_Minimum;
	std::atomic<SIRLogSeverity> m_Severity;
	std::atomic<SIRLogSeverity> m_BootDefault;
	std::atomic<SIRLogSeverity> m_LastEnabled;
	std::atomic<bool> m_bBreakOnLog{ false };
	std::atomic<SIRLogCategoryBase *> m_pState{ this };

	SIRLogCategoryBase *getState( void ) const noexcept
	{
		return m_pState.load( std::memory_order_relaxed );
	}

	std::atomic<uint32_t> m_nId{ 0 };
	SIRLogCategoryBase *m_pNext{};
};

template <SIRLogSeverity DEFAULT, SIRLogSeverity MINIMUM>
class SIRLogCategory : public SIRLogCategoryBase
{
public:
	static_assert( DEFAULT >= MINIMUM && DEFAULT <= SIRLogSeverity::LogOff, "Invalid default severity" );
	static_assert( MINIMUM <= SIRLogSeverity::LogOff, "Invalid compiled severity" );
	static constexpr SIRLogSeverity COMPILED_MINIMUM = MINIMUM < SIR_LOG_COMPILED_MINIMUM ? SIR_LOG_COMPILED_MINIMUM : MINIMUM;

	static constexpr SIRLogSeverity getCompileTimeSeverity( void ) noexcept
	{
		return COMPILED_MINIMUM;
	}

protected:
	explicit SIRLogCategory( SIRStringView name ) noexcept
		: SIRLogCategoryBase( name, DEFAULT, MINIMUM )
	{
	}
};

// Generate a distinct concrete type for every category, including class-static categories.
#define SIR_PRIVATE_DEFINE_LOG_CATEGORY( name, def, minimum ) \
	struct SIRLogCategory##name final : public ::SIRLogCategory<::SIRLogSeverity::Log##def, ::SIRLogSeverity::Log##minimum> \
	{ \
		SIRLogCategory##name( void ) noexcept \
			: SIRLogCategory( #name ) \
		{ \
		} \
	} name

#define SIR_DECLARE_LOG_CATEGORY( name, def, minimum ) extern SIR_PRIVATE_DEFINE_LOG_CATEGORY( name, def, minimum )
#define SIR_DEFINE_LOG_CATEGORY( name ) SIRLogCategory##name name
#define SIR_DEFINE_STATIC_LOG_CATEGORY( name, def, minimum ) static SIR_PRIVATE_DEFINE_LOG_CATEGORY( name, def, minimum )
#define SIR_DECLARE_LOG_CATEGORY_CLASS( name, def, minimum ) static SIR_PRIVATE_DEFINE_LOG_CATEGORY( name, def, minimum )
#define SIR_DEFINE_LOG_CATEGORY_CLASS( owner, name ) owner::SIRLogCategory##name owner::name

SIR_DECLARE_LOG_CATEGORY( LogCore, Info, Trace );
SIR_DECLARE_LOG_CATEGORY( LogMemory, Info, Trace );
SIR_DECLARE_LOG_CATEGORY( LogAllocator, Info, Trace );
SIR_DECLARE_LOG_CATEGORY( LogVFS, Info, Trace );
SIR_DECLARE_LOG_CATEGORY( LogIO, Info, Trace );
SIR_DECLARE_LOG_CATEGORY( LogPack, Info, Trace );
SIR_DECLARE_LOG_CATEGORY( LogPlatform, Info, Trace );
SIR_DECLARE_LOG_CATEGORY( LogHardware, Info, Trace );
SIR_DECLARE_LOG_CATEGORY( LogWindow, Info, Trace );
SIR_DECLARE_LOG_CATEGORY( LogInput, Info, Trace );
SIR_DECLARE_LOG_CATEGORY( LogJobs, Info, Trace );
SIR_DECLARE_LOG_CATEGORY( LogEvents, Info, Trace );
SIR_DECLARE_LOG_CATEGORY( LogThread, Info, Trace );
SIR_DECLARE_LOG_CATEGORY( LogConfig, Info, Trace );
SIR_DECLARE_LOG_CATEGORY( LogSerialization, Info, Trace );
SIR_DECLARE_LOG_CATEGORY( LogObjects, Info, Trace );
SIR_DECLARE_LOG_CATEGORY( LogSystems, Info, Trace );
SIR_DECLARE_LOG_CATEGORY( LogDiagnostics, Info, Trace );
SIR_DECLARE_LOG_CATEGORY( LogCrash, Info, Trace );
SIR_DECLARE_LOG_CATEGORY( LogProfiling, Info, Trace );

#endif // __SIR_LOGCATEGORY_H__
