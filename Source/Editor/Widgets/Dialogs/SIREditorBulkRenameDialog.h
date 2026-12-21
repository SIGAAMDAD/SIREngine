/*
===========================================================================
SIREngine MPLv2 Source Code
Copyright (C) 2023-2027 Noah Van Til

This Source Code Form is subject to the terms of the Mozilla Public
License, v. 2.0. If a copy of the MPL was not distributed with this
file, You can obtain one at https://www.mozilla.org/MPL/2.0/.
===========================================================================
*/

#ifndef __SIR_EDITOR_SIREDITORBULKRENAMEDIALOG_H__
#define __SIR_EDITOR_SIREDITORBULKRENAMEDIALOG_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifndef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Editor/ContentBrowser/SIREditorBulkRenameModel.h>
#include <Editor/Widgets/Core/SIREditorBoundWidget.h>

class SIREditorContentBrowserModel;

class SIREditorBulkRenameDialog final : public SIREditorBoundWidget
{
public:
	SIREditorBulkRenameDialog() noexcept;
	[[nodiscard]] SIREditorBulkRenameResult preview( const SIREditorContentBrowserModel& browser ) noexcept;

	[[nodiscard]] const SIREditorBulkRenamePlan& plan() const noexcept
	{
		return m_Model.plan();
	}

	char *findText() noexcept
	{
		return m_Find;
	}

	char *replaceText() noexcept
	{
		return m_Replace;
	}

	char *prefixText() noexcept
	{
		return m_Prefix;
	}

	char *suffixText() noexcept
	{
		return m_Suffix;
	}

	bool& numberNames() noexcept
	{
		return m_bNumber;
	}

	int& numberStart() noexcept
	{
		return m_nStart;
	}

	int& numberWidth() noexcept
	{
		return m_nWidth;
	}

	void setLastResult( SIREditorBulkRenameResult result ) noexcept
	{
		m_LastResult = result;
	}

	SIREditorBulkRenameResult getLastResult() const noexcept
	{
		return m_LastResult;
	}

	bool hasPreviewAttempt() const noexcept
	{
		return m_bPreviewAttempted;
	}

protected:
	void onDraw( SIREditorUIFrame& frame ) noexcept override;

private:
	SIREditorBulkRenameModel m_Model{};
	char m_Find[64]{};
	char m_Replace[64]{};
	char m_Prefix[64]{};
	char m_Suffix[64]{};
	int m_nStart{ 1 };
	int m_nWidth{ 1 };
	bool m_bNumber{};
	bool m_bPreviewAttempted{};
	SIREditorBulkRenameResult m_LastResult{ SIREditorBulkRenameResult::InvalidArgument };
};

#endif // __SIR_EDITOR_SIREDITORBULKRENAMEDIALOG_H__
