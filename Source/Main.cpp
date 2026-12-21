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

#include <Scripting/Core/SIRScriptServer.h>
#include <Core/Platform/Shared/Window/SIRWindowApplication.h>
#include <stdio.h>
#include <string.h>

static int sirRunNativeScriptingSmoke( void )
{
	SIRScriptServer scripting;
	if ( scripting.bindings().publish() != SIRScriptResult::ScriptOk ) {
		fputs( "Scripting binding publication failed\n", stderr );
		return 1;
	}
	puts( "Sir Scroll native scripting ready" );
	return 0;
}

int main( int nArgs, char **pszArgs )
{
	SIRWindowBackendPreference ePreference = SIRWindowBackendPreference::Auto;
	if ( nArgs == 2 && strcmp( pszArgs[1], "--version" ) == 0 ) {
		puts( "SIREngine native foundation " SIR_VERSION );
		return 0;
	}
	if ( nArgs == 2 && strcmp( pszArgs[1], "--help" ) == 0 ) {
		puts( "Usage: SIREngine [--version|--help|--scripting-smoke|--window=auto|--window=native|--window=sdl|--window=headless]" );
		return 0;
	}
	if ( nArgs == 2 && strcmp( pszArgs[1], "--scripting-smoke" ) == 0 ) {
		return sirRunNativeScriptingSmoke();
	}
	for ( int iArg = 1; iArg < nArgs; ++iArg ) {
		if ( strcmp( pszArgs[iArg], "--window=native" ) == 0 ) {
			ePreference = SIRWindowBackendPreference::Native;
		} else if ( strcmp( pszArgs[iArg], "--window=sdl" ) == 0 ) {
			ePreference = SIRWindowBackendPreference::Sdl;
		} else if ( strcmp( pszArgs[iArg], "--window=headless" ) == 0 ) {
			ePreference = SIRWindowBackendPreference::Headless;
		} else if ( strcmp( pszArgs[iArg], "--window=auto" ) != 0 ) {
			fputs( "Unknown option\n", stderr );
			return 2;
		}
	}
	bool bStarted = false;
	const SIRWindowResult eResult = SIRWindowApplication::run( ePreference, bStarted );
	return eResult == SIRWindowResult::Ok && bStarted ? 0 : 1;
}
