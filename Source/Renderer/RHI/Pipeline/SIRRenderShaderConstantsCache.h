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

#ifndef __SIR_RENDER_CONSTANT_BUFFER_H__
#define __SIR_RENDER_CONSTANT_BUFFER_H__

#include <Core/SIRPCH.h>

#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif

#include <Core/Containers/Associative/Hashed/SIRHashMap.h>
#include <Core/Strings/SIRString.h>
#include "../SIRRenderResource.h"

class SIRRenderShaderConstantsCache : public SIRRenderResource
{
public:
	SIRRenderShaderConstantsCache( const SIRRenderShaderConstantsCache& ) noexcept = delete;
	SIRRenderShaderConstantsCache( SIRRenderShaderConstantsCache&& ) noexcept = delete;
	~SIRRenderShaderConstantsCache() noexcept override = default;

	SIRRenderShaderConstantsCache& operator=( const SIRRenderShaderConstantsCache& ) noexcept = delete;
	SIRRenderShaderConstantsCache& operator=( SIRRenderShaderConstantsCache&& ) noexcept = delete;

	virtual SIRRenderResult setConstant( const SIRString& constantID, const bool bValue ) noexcept = 0;
	virtual SIRRenderResult setConstant( const SIRString& constantID, const float fValue ) noexcept = 0;
	virtual SIRRenderResult setConstant( const SIRString& constantID, const int32_t iValue ) noexcept = 0;
	virtual SIRRenderResult setConstant( const SIRString& constantID, const uint32_t uValue ) noexcept = 0;
	virtual SIRRenderResult setConstant( const SIRString& constantID, const SIRVec2& rValue ) noexcept = 0;
	virtual SIRRenderResult setConstant( const SIRString& constantID, const SIRVec3& rValue ) noexcept = 0;
	virtual SIRRenderResult setConstant( const SIRString& constantID, const SIRVec4& rValue ) noexcept = 0;
	virtual SIRRenderResult setConstant( const SIRString& constantID, const SIRuVec2& rValue ) noexcept = 0;
	virtual SIRRenderResult setConstant( const SIRString& constantID, const SIRuVec3& rValue ) noexcept = 0;
	virtual SIRRenderResult setConstant( const SIRString& constantID, const SIRuVec4& rValue ) noexcept = 0;
	virtual SIRRenderResult setConstant( const SIRString& constantID, const SIRiVec2& rValue ) noexcept = 0;
	virtual SIRRenderResult setConstant( const SIRString& constantID, const SIRiVec3& rValue ) noexcept = 0;
	virtual SIRRenderResult setConstant( const SIRString& constantID, const SIRiVec4& rValue ) noexcept = 0;
	virtual SIRRenderResult setConstant( const SIRString& constantID, const SIRMatrix3x3& rValue ) noexcept = 0;
	virtual SIRRenderResult setConstant( const SIRString& constantID, const SIRMatrix4x4& rValue ) noexcept = 0;
	virtual SIRRenderResult flush( void ) noexcept = 0;

protected:
	explicit SIRRenderShaderConstantsCache( const SIRSharedPtr<SIRRenderDevice>& pDevice, const SIRRenderPipelineShaderConstantFlags eFlags ) noexcept
		: SIRRenderResource( pDevice ),
		  m_eDirtyFlags( SIRRenderPipelineShaderConstantFlags::None ),
		  m_eCurrentFlags( SIRRenderPipelineShaderConstantFlags::None )
	{
	}

	SIRHashMap<SIRString, SIRRenderPipelineShaderConstant> m_Constants;

	SIRRenderPipelineShaderConstantFlags m_eDirtyFlags;
	SIRRenderPipelineShaderConstantFlags m_eCurrentFlags;
};

#endif // __SIR_RENDER_CONSTANT_BUFFER_H__
