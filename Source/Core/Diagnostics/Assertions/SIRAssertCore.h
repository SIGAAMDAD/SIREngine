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

#ifndef __SIR_ASSERT_CORE_H__
#define __SIR_ASSERT_CORE_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Diagnostics/SIRDiagnosticFileIdentity.h>

#include <Core/Diagnostics/Assertions/SIRAssertTypes.h>
#include <Core/Diagnostics/SIRDiagnosticBuildPolicy.h>
#include <Core/Platform/SIRCompiler.h>

class SIRAssert final
{
public:
	SIRAssert() = delete;
	[[noreturn]] static void fail( const SIRAssertContext& context ) noexcept;
	static bool reportEnsure( const SIRAssertContext& context, const char *pMessage = nullptr, uint32_t nBytes = 0 ) noexcept;
	static bool claimEnsure( std::atomic<uint32_t>& nClaim ) noexcept;
	static void beginFailure() noexcept;
	[[noreturn]] static void finishFailure( const SIRAssertContext& context, const char *pMessage, uint32_t nBytes ) noexcept;
};

template <uint64_t FILE, uint32_t LINE>
class SIR_HIDDEN SIRAssertSite final
{
public:
	static bool claim() noexcept
	{
		return SIRAssert::claimEnsure( s_nClaim );
	}

private:
	inline static std::atomic<uint32_t> s_nClaim{ 0 };
};

#define SIR_ASSERT_DETAIL_CONTEXT( expressionText ) \
	SIRAssertContext \
	{ \
		expressionText, __FILE__, __func__, static_cast<uint32_t>( __LINE__ ) \
	}
#define SIR_ASSERT_DETAIL_CLAIM() SIRAssertSite<SIRDiagnosticFileIdentity::hashSite( __FILE__ ), static_cast<uint32_t>( __LINE__ )>::claim()
#define SIR_CHECK( expression ) ( static_cast<bool>( expression ) ? static_cast<void>( 0 ) : SIRAssert::fail( SIR_ASSERT_DETAIL_CONTEXT( #expression ) ) )
#if SIR_DIAGNOSTIC_ASSERT_ENABLED
#define SIR_ASSERT( expression ) SIR_CHECK( expression )
#define SIR_VERIFY( expression ) SIR_CHECK( expression )
#else
#define SIR_ASSERT( expression ) static_cast<void>( 0 )
#define SIR_VERIFY( expression ) static_cast<void>( static_cast<bool>( expression ) )
#endif
#ifndef SIR_DIAGNOSTIC_SLOW_ASSERT_ENABLED
#define SIR_DIAGNOSTIC_SLOW_ASSERT_ENABLED 0
#endif
#if SIR_DIAGNOSTIC_SLOW_ASSERT_ENABLED
#define SIR_ASSERT_SLOW( expression ) SIR_CHECK( expression )
#else
#define SIR_ASSERT_SLOW( expression ) static_cast<void>( 0 )
#endif
#define SIR_ENSURE( expression ) \
	( static_cast<bool>( expression ) || ( SIR_ASSERT_DETAIL_CLAIM() && SIRAssert::reportEnsure( SIR_ASSERT_DETAIL_CONTEXT( #expression ) ) ) )
#define SIR_ENSURE_ALWAYS( expression ) ( static_cast<bool>( expression ) || SIRAssert::reportEnsure( SIR_ASSERT_DETAIL_CONTEXT( #expression ) ) )
#ifdef SIR_UNREACHABLE
#undef SIR_UNREACHABLE
#endif
#define SIR_UNREACHABLE() SIRAssert::fail( SIR_ASSERT_DETAIL_CONTEXT( "unreachable" ) )
#define SIR_UNIMPLEMENTED() SIRAssert::fail( SIR_ASSERT_DETAIL_CONTEXT( "unimplemented" ) )
#endif // __SIR_ASSERT_CORE_H__
