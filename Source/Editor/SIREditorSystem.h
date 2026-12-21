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

#ifndef __SIR_EDITOR_SYSTEM_H__
#define __SIR_EDITOR_SYSTEM_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifndef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Systems/SIREngineSystem.h>

#include <Core/Diagnostics/Logging/SIRLogCategory.h>

struct ImGuiContext;

class SIREditorSystem final : public SIREngineSystem
{
public:
	explicit SIREditorSystem( void ) noexcept;

	SIRSystemResult initialize( void ) noexcept override;
	void update( float fDeltaSeconds ) noexcept override;
	void fixedUpdate( float fFixedDeltaSeconds ) noexcept override;
	SIRSystemResult shutdown( void ) noexcept override;

private:
	ImGuiContext *m_pContext;
};

SIR_DECLARE_LOG_CATEGORY( LogEditor, Debug, Debug );

#endif // __SIR_EDITOR_SYSTEM_H__
