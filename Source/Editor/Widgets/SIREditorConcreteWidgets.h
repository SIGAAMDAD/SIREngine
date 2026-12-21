/*
===========================================================================
SIREngine MPLv2 Source Code
Copyright (C) 2023-2027 Noah Van Til

This Source Code Form is subject to the terms of the Mozilla Public
License, v. 2.0. If a copy of the MPL was not distributed with this
file, You can obtain one at https://www.mozilla.org/MPL/2.0/.
===========================================================================
*/

#ifndef __SIR_EDITOR_CONCRETE_WIDGETS_H__
#define __SIR_EDITOR_CONCRETE_WIDGETS_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifndef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Editor/Widgets/Core/SIREditorWidgetTypes.h>
#include <Editor/Widgets/Core/SIREditorBoundWidget.h>
#include <Editor/Widgets/Controls/SIREditorActionWidget.h>
#include <Editor/Widgets/Controls/SIREditorValueWidget.h>
#include <Editor/Widgets/Controls/SIREditorDisplayWidget.h>
#include <Editor/Widgets/Controls/SIREditorResourceWidget.h>
#include <Editor/Widgets/Controls/SIREditorCollectionWidget.h>
#include <Editor/Widgets/Controls/SIREditorPropertyMatrixWidget.h>
#include <Editor/Widgets/Controls/SIREditorGizmoWidget.h>
#include <Editor/Widgets/Controls/SIREditorGraphWidget.h>
#include <Editor/Widgets/Controls/SIREditorTimelineWidget.h>
#include <Editor/Widgets/Controls/SIREditorPlotWidget.h>
#include <Editor/Widgets/Controls/SIREditorPreviewWidget.h>
#include <Editor/Widgets/Controls/SIREditorCodeWidget.h>
#include <Editor/Widgets/Controls/SIREditorLogWidget.h>
#include <Editor/Widgets/Navigation/SIREditorBreadcrumbWidget.h>
#include <Editor/Widgets/Navigation/SIREditorCommandPalette.h>
#include <Editor/Widgets/Navigation/SIREditorShortcutSettingsWidget.h>
#include <Editor/Widgets/Navigation/SIREditorHelpWidget.h>
#include <Editor/Widgets/ContentBrowser/SIREditorFolderTreeWidget.h>
#include <Editor/Widgets/ContentBrowser/SIREditorPinnedLocationsWidget.h>
#include <Editor/Widgets/ContentBrowser/SIREditorContentItemsWidget.h>
#include <Editor/Widgets/Core/SIREditorCompositeWidget.h>
#include <Editor/Widgets/Navigation/SIREditorDocumentTabsWidget.h>
#include <Editor/Widgets/ContentBrowser/SIREditorBrowserTabsWidget.h>
#include <Editor/Widgets/ContentBrowser/SIREditorBrowserSplitWidget.h>
#include <Editor/Widgets/ContentBrowser/SIREditorBrowserCollectionsWidget.h>
#include <Editor/Widgets/Panels/SIREditorSceneTreeWidget.h>
#include <Editor/Widgets/Controls/SIREditorTextWidget.h>
#include <Editor/Widgets/Panels/SIREditorHierarchyPanel.h>
#include <Editor/Widgets/Panels/SIREditorFileSystemPanel.h>
#include <Editor/Widgets/ContentBrowser/SIREditorContentBrowserPanel.h>
#include <Editor/Widgets/Panels/SIREditorSceneTreePanel.h>
#include <Editor/Widgets/Panels/SIREditorViewportPanel.h>
#include <Editor/Widgets/Panels/SIREditorInspectorPanel.h>
#include <Editor/Widgets/Panels/SIREditorBottomPanel.h>
#include <Editor/Widgets/Panels/SIREditorSearchResultsPanel.h>
#include <Editor/Widgets/Panels/SIREditorUndoHistoryPanel.h>
#include <Editor/Widgets/Panels/SIREditorNotificationPanel.h>
#include <Editor/Widgets/Panels/SIREditorTaskMonitorPanel.h>
#include <Editor/Widgets/Panels/SIREditorAssetAuditPanel.h>
#include <Editor/Widgets/Panels/SIREditorSystemInspectorPanel.h>
#include <Editor/Widgets/Dialogs/SIREditorSettingsDialog.h>
#include <Editor/Widgets/Dialogs/SIREditorPickerDialog.h>
#include <Editor/Widgets/Dialogs/SIREditorMessageDialog.h>
#include <Editor/Widgets/Dialogs/SIREditorBulkRenameDialog.h>
#include <Editor/Widgets/Shell/SIREditorShell.h>

#endif // __SIR_EDITOR_CONCRETE_WIDGETS_H__
