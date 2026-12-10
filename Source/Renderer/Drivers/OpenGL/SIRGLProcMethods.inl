/*
===========================================================================
SIREngine MPLv2 Source Code
Copyright (C) 2023-2027 Noah Van Til

This Source Code Form is subject to the terms of the Mozilla Public
License, v2. If a copy of the MPL was not distributed with this
file, You can obtain one at https://mozilla.org/MPL/2.0/.

This software is provided "as is", without warranty of any kind,
express or implied, including but not limited to the warranties
of merchantability, fitness for a particular purpose and noninfringement.
===========================================================================
*/

// Include this file inside the public section of a device/driver type with
// `sirGLProcs_t m_Procs` accessible. Each wrapper has an explicit signature.
// The caller must ensure the procedure is supported and the context is current.
// All methods below are inline; no variadic forwarding or dynamic allocations.
// Extension queries are cached for recognized proc-gating extensions.
SIR_FORCEINLINE bool hasExtension( const char *pszExtensionName ) const noexcept
{
	return m_Procs.hasExtension( pszExtensionName );
}

SIR_FORCEINLINE bool atLeast( int nMajor, int nMinor ) const noexcept
{
	return m_Procs.atLeast( nMajor, nMinor );
}

#define SIR_GL_VERSION( Major, Minor )
#define SIR_GL_EXTENSION( Name )
#define SIR_GL_PROC( Method, Proc, PfnType, ReturnType, Parameters, Arguments ) \
	SIR_FORCEINLINE ReturnType Method Parameters const noexcept \
	{ \
		SIRGLErrorCheck errorCheck( m_Procs, #Proc ); \
		return m_Procs.Proc Arguments; \
	}
#include "SIRGLCoreProcs.inl"
#include "SIRGLCompatibilityProcs.inl"
#include "SIRGLExtensionProcs.inl"
#undef SIR_GL_PROC
#undef SIR_GL_EXTENSION
#undef SIR_GL_VERSION
