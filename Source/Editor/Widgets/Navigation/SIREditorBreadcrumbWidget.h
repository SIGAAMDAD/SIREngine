/*
===========================================================================
SIREngine MPLv2 Source Code
Copyright (C) 2023-2027 Noah Van Til

This Source Code Form is subject to the terms of the Mozilla Public
License, v. 2.0. If a copy of the MPL was not distributed with this
file, You can obtain one at https://www.mozilla.org/MPL/2.0/.
===========================================================================
*/

#ifndef __SIR_EDITOR_SIREDITORBREADCRUMBWIDGET_H__
#define __SIR_EDITOR_SIREDITORBREADCRUMBWIDGET_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifndef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Editor/Widgets/Core/SIREditorBoundWidget.h>

class SIREditorBreadcrumbWidget final : public SIREditorBoundWidget
{
public:
	explicit SIREditorBreadcrumbWidget( SIREditorBreadcrumbKind eKind = SIREditorBreadcrumbKind::Breadcrumb ) noexcept;
	bool setPath( const SIRVFSPath& path ) noexcept;
	const SIRVFSPath& getPath( void ) const noexcept;
	SIREditorBreadcrumbKind getKind( void ) const noexcept;

protected:
	void onDraw( SIREditorUIFrame& frame ) noexcept override;

private:
	SIRVFSPath m_Path;
	SIREditorBreadcrumbKind m_eKind;
	char m_szPath[SIR_VFS_MAX_PATH_BYTES];
};

#endif // __SIR_EDITOR_SIREDITORBREADCRUMBWIDGET_H__
