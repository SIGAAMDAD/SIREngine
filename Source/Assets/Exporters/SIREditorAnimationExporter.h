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

#ifndef __SIR_EDITOR_ANIMATION_EXPORTER_H__
#define __SIR_EDITOR_ANIMATION_EXPORTER_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifndef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include "Assets/SIREditorAssetExporter.h"
#include <Core/Strings/SIRStringView.h>
#include <Core/Containers/Views/SIRSpan.h>
#include <Core/VFS/SIRVFSPath.h>
#include <Core/VFS/SIRVFSFile.h>
#include <Core/Containers/Sequences/SIRVector.h>

class SIREditorAnimationExporter final : public SIREditorAssetExporter
{
public:
	explicit SIREditorAnimationExporter( void ) noexcept;
	~SIREditorAnimationExporter() noexcept = default;

	SIRAssetType getAssetType( void ) const noexcept override;
	SIRSpan<const SIRStringView> getSupportedExtensions( void ) const noexcept override;
	SIRAssetResult exportAsset( const SIREditorAssetInfo& rAsset, const SIRStringView& rDestination ) override;

private:
	static const SIRStringView s_SupportedExtensions[1];
};

#endif // __SIR_EDITOR_ANIMATION_EXPORTER_H__