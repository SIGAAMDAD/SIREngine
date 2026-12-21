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

#ifndef __SIR_D3D11_SHADER_CONSTANTS_CACHE_H__
#define __SIR_D3D11_SHADER_CONSTANTS_CACHE_H__

#include <Core/SIRPCH.h>

#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif

#include <Renderer/RHI/SIRRenderShaderConstantsCache.h>

class SIRD3D11ShaderConstantsCache final : public SIRRenderShaderConstantsCache
{
public:
	SIRD3D11ShaderConstantsCache( const SIRSharedPtr<SIRRenderDevice>& pDevice ) noexcept;

	SIRRenderResult setConstant( const SIRString& constantID, const bool bValue ) noexcept override;
	SIRRenderResult setConstant( const SIRString& constantID, const float fValue ) noexcept override;
	SIRRenderResult setConstant( const SIRString& constantID, const int32_t iValue ) noexcept override;
	SIRRenderResult setConstant( const SIRString& constantID, const uint32_t uValue ) noexcept override;
	SIRRenderResult setConstant( const SIRString& constantID, const SIRVec2& rValue ) noexcept override;
	SIRRenderResult setConstant( const SIRString& constantID, const SIRVec3& rValue ) noexcept override;
	SIRRenderResult setConstant( const SIRString& constantID, const SIRVec4& rValue ) noexcept override;
	SIRRenderResult setConstant( const SIRString& constantID, const SIRuVec2& rValue ) noexcept override;
	SIRRenderResult setConstant( const SIRString& constantID, const SIRuVec3& rValue ) noexcept override;
	SIRRenderResult setConstant( const SIRString& constantID, const SIRuVec4& rValue ) noexcept override;
	SIRRenderResult setConstant( const SIRString& constantID, const SIRiVec2& rValue ) noexcept override;
	SIRRenderResult setConstant( const SIRString& constantID, const SIRiVec3& rValue ) noexcept override;
	SIRRenderResult setConstant( const SIRString& constantID, const SIRiVec4& rValue ) noexcept override;
	SIRRenderResult setConstant( const SIRString& constantID, const SIRMatrix3x3& rValue ) noexcept override;
	SIRRenderResult setConstant( const SIRString& constantID, const SIRMatrix4x4& rValue ) noexcept override;
	SIRRenderResult flush( void ) noexcept override;

private:
	SIRResourcePtr<SIRRenderUploadBuffer> m_pBuffer;
};

#endif // __SIR_D3D11_SHADER_CONSTANTS_CACHE_H__
