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

#include "Core/Hashing/NonCryptographic/SIRXXHash.h"
#include "slang.h"
#include <Renderer/Shaders/SIRRenderShaderLibrary.h>
#include <Core/Containers/Sequences/SIRArray.h>

SIRRenderShaderLibrary::SIRRenderShaderLibrary( void ) noexcept
	: m_pSession( nullptr )
{
	slang::createGlobalSession( g_pGlobalSession.writeRef() );

	slang::TargetDesc szTargets[3];
	memset( szTargets, 0, sizeof( szTargets ) );

	szTargets[0].format = SLANG_SPIRV;
	szTargets[0].profile = g_pGlobalSession->findProfile( "spirv_4_6" );

	szTargets[1].format = SLANG_DXIL;
	szTargets[1].profile = g_pGlobalSession->findProfile( "sm_6_0" );

	szTargets[2].format = SLANG_DXBC;
	szTargets[2].profile = g_pGlobalSession->findProfile( "sm_5_0" );

	const char *szSearchPaths[] = { "Shaders/", "Shaders/Common/" };

	slang::SessionDesc descriptor{};
	descriptor.targets = szTargets;
	descriptor.targetCount = 3;
	descriptor.searchPaths = szSearchPaths;
	descriptor.searchPathCount = 2;

	g_pGlobalSession->createSession( descriptor, m_pSession.writeRef() );
}

bool SIRRenderShaderLibrary::isShaderCached( const SIRString& shaderKey ) const noexcept
{
	return true;
}

bool SIRRenderShaderLibrary::loadShader( const SIRString& shaderName ) noexcept
{
	Slang::ComPtr<slang::IBlob> pDiagnostics = nullptr;
	slang::IModule *pModule = m_pSession->loadModuleFromIRBlob( shaderName.c_str(), pDiagnostics.writeRef() );

	return true;
}

#if SIR_EDITOR
bool SIRRenderShaderLibrary::compileShaders( void ) noexcept
{
	for ( const auto& it : m_Shaders ) {
		Slang::ComPtr<slang::IBlob> irBlob = nullptr;
	}
}
#endif // SIR_EDITOR

uint64_t SIRRenderShaderLibrary::buildShaderVariantHash( const SIRRenderShaderMaterialConfiguration& rConfiguration ) const noexcept
{
	SIRXXHash64 xxHash;
}
