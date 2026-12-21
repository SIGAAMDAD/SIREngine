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

#ifndef __SIR_EDITOR_PROJECT_H__
#define __SIR_EDITOR_PROJECT_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifndef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Strings/SIRString.h>
#include <Core/VFS/SIRVFSPath.h>
#include <Core/Containers/Associative/Hashed/SIRHashMap.h>

struct SIREditorProjectSettings
{
	SIRString name;
	SIRString companyName;
	SIRString description;

	// TODO: add editor theme,
};

class SIREditorProject final
{
public:
	explicit SIREditorProject( void ) noexcept;
	~SIREditorProject() noexcept;

	bool load( const SIRVFSPath& path ) noexcept;
	bool save( void ) const noexcept;

	constexpr const SIREditorProjectSettings& getSettings( void ) const noexcept;

private:
	SIRVFSPath m_FilePath;

	SIREditorProjectSettings m_Settings;
};

#endif // __SIR_EDITOR_PROJECT_H__
