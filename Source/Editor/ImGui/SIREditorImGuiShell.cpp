/*
===========================================================================
SIREngine MPLv2 Source Code
Copyright (C) 2023-2027 Noah Van Til

This Source Code Form is subject to the terms of the Mozilla Public
License, v. 2.0. If a copy of the MPL was not distributed with this
file, You can obtain one at https://www.mozilla.org/MPL/2.0/.
===========================================================================
*/

#include "SIREditorImGuiShell.h"
#include "SIREditorImGuiDomainPanels.h"
#include <new>

#include <Editor/Widgets/Dialogs/SIREditorBulkRenameDialog.h>

#include <Editor/SIRImGuiEditorThemes.h>
#include <imgui.h>
#include <imgui_internal.h>

#include <stdio.h>
#include <string.h>

struct SIREditorImGuiScopeEntry
{
	uint32_t nKind;
	uint32_t nLayoutKind;
	bool bOpened;
};

struct SIREditorImGuiFrameContext
{
	SIREditorDemoModel *pModel;
	SIREditorShell *pShell;
	SIREditorServices *pServices;
	SIREditorContentBrowserModel *pBrowser;
	SIREditorImGuiDomainPanels *pDomains;
	bool bInToolbar;
	uint32_t nToolbarItemCount;
	uint32_t nOverflowScopeEndCount;
	SIREditorImGuiScopeEntry scopes[64];
	uint32_t nScopeDepth;
};

static void sirEditorImGuiPushId( uint64_t nKey, void *pContext ) noexcept
{
	static_cast<void>( pContext );
	char szId[17];
	snprintf( szId, sizeof( szId ), "%016llx", static_cast<unsigned long long>( nKey ) );
	ImGui::PushID( szId );
}

static void sirEditorImGuiPopId( void *pContext ) noexcept
{
	static_cast<void>( pContext );
	ImGui::PopID();
}

static void sirEditorImGuiPushDisabled( void *pContext ) noexcept
{
	static_cast<void>( pContext );
	ImGui::BeginDisabled();
}

static void sirEditorImGuiPopDisabled( void *pContext ) noexcept
{
	static_cast<void>( pContext );
	ImGui::EndDisabled();
}

static bool sirEditorImGuiBeginPanel( const char *pszTitle, uint64_t nKey, bool *pOpen, void *pContext ) noexcept
{
	static_cast<void>( pContext );
	char szWindowName[160];
	snprintf( szWindowName, sizeof( szWindowName ), "%s###%016llx", pszTitle, static_cast<unsigned long long>( nKey ) );
	return ImGui::Begin( szWindowName, pOpen );
}

static void sirEditorImGuiEndPanel( void *pContext ) noexcept
{
	static_cast<void>( pContext );
	ImGui::End();
}

static void sirEditorImGuiPushScope( SIREditorImGuiFrameContext *pContext, uint32_t nKind, uint32_t nLayout, bool bOpened ) noexcept
{
	if ( pContext == nullptr || pContext->nScopeDepth >= 64 ) {
		return;
	}
	SIREditorImGuiScopeEntry *pEntry = pContext->scopes + pContext->nScopeDepth++;
	pEntry->nKind = nKind;
	pEntry->nLayoutKind = nLayout;
	pEntry->bOpened = bOpened;
}

static bool sirEditorImGuiBeginScope( uint64_t nKey, uint32_t nKind, void *pUser ) noexcept
{
	SIREditorImGuiFrameContext *pContext = static_cast<SIREditorImGuiFrameContext *>( pUser );
	if ( pContext == nullptr ) {
		return false;
	}
	if ( pContext->nScopeDepth >= 64 ) {
		++pContext->nOverflowScopeEndCount;
		return false;
	}
	bool bOpened = true;
	if ( nKind == static_cast<uint32_t>( SIREditorWidgetScopeKind::MenuBar ) ) {
		bOpened = ImGui::BeginMainMenuBar();
	} else if ( nKind == static_cast<uint32_t>( SIREditorWidgetScopeKind::WindowMenuBar ) ) {
		bOpened = ImGui::BeginMenuBar();
	} else if ( nKind == static_cast<uint32_t>( SIREditorWidgetScopeKind::Toolbar ) ) {
		ImGui::BeginGroup();
		pContext->bInToolbar = true;
		pContext->nToolbarItemCount = 0;
	} else if ( nKind == static_cast<uint32_t>( SIREditorWidgetScopeKind::StatusBar ) ) {
		ImGui::BeginGroup();
	} else if ( nKind == static_cast<uint32_t>( SIREditorWidgetScopeKind::Dockspace ) ) {
		ImGui::DockSpaceOverViewport( static_cast<ImGuiID>( nKey ), ImGui::GetMainViewport(), ImGuiDockNodeFlags_PassthruCentralNode );
	} else if ( nKind == static_cast<uint32_t>( SIREditorWidgetScopeKind::Dialog ) ) {
		char szPopup[48];
		snprintf( szPopup, sizeof( szPopup ), "Editor dialog###%016llx", static_cast<unsigned long long>( nKey ) );
		bOpened = ImGui::BeginPopupModal( szPopup, nullptr, ImGuiWindowFlags_AlwaysAutoResize );
	}
	sirEditorImGuiPushScope( pContext, nKind, UINT32_MAX, bOpened );
	return bOpened;
}

static bool sirEditorImGuiBeginLayout( uint64_t nKey, uint32_t nLayoutKind, uint32_t nColumns, const char *pszLabel, void *pUser ) noexcept
{
	SIREditorImGuiFrameContext *pContext = static_cast<SIREditorImGuiFrameContext *>( pUser );
	if ( pContext == nullptr ) {
		return false;
	}
	if ( pContext->nScopeDepth >= 64 ) {
		++pContext->nOverflowScopeEndCount;
		return false;
	}
	bool bOpened = true;
	char szId[160];
	if ( pszLabel != nullptr && pszLabel[0] != '\0' ) {
		snprintf( szId, sizeof( szId ), "%s###%016llx", pszLabel, static_cast<unsigned long long>( nKey ) );
	} else {
		snprintf( szId, sizeof( szId ), "##layout_%016llx", static_cast<unsigned long long>( nKey ) );
	}
	switch ( static_cast<SIREditorLayoutKind>( nLayoutKind ) ) {
	case SIREditorLayoutKind::Horizontal:
	case SIREditorLayoutKind::PropertyRow:
	case SIREditorLayoutKind::Overlay:
		ImGui::BeginGroup();
		break;
	case SIREditorLayoutKind::Grid:
	case SIREditorLayoutKind::Table:
		bOpened = ImGui::BeginTable( szId, static_cast<int>( nColumns == 0 ? 1 : nColumns ), ImGuiTableFlags_BordersInnerV | ImGuiTableFlags_RowBg );
		break;
	case SIREditorLayoutKind::Splitter:
		bOpened = ImGui::BeginTable( szId, static_cast<int>( nColumns < 2 ? 2 : nColumns ), ImGuiTableFlags_Resizable | ImGuiTableFlags_BordersInnerV );
		break;
	case SIREditorLayoutKind::ScrollArea:
	case SIREditorLayoutKind::ChildWindow:
		bOpened = ImGui::BeginChild( szId, ImVec2( 0.0f, 0.0f ), ImGuiChildFlags_Borders, ImGuiWindowFlags_HorizontalScrollbar );
		break;
	case SIREditorLayoutKind::TabBar:
		bOpened = ImGui::BeginTabBar( szId );
		break;
	case SIREditorLayoutKind::TabPage:
		bOpened = ImGui::BeginTabItem( szId );
		break;
	case SIREditorLayoutKind::Menu:
		bOpened = ImGui::BeginMenu( szId );
		break;
	case SIREditorLayoutKind::PopupHost:
		bOpened = ImGui::BeginPopup( szId );
		break;
	case SIREditorLayoutKind::CollapsingSection:
	case SIREditorLayoutKind::Accordion:
	case SIREditorLayoutKind::PropertyCategory:
		bOpened = ImGui::CollapsingHeader( szId, ImGuiTreeNodeFlags_DefaultOpen );
		break;
	case SIREditorLayoutKind::GroupBox:
		if ( pszLabel != nullptr && pszLabel[0] != '\0' ) {
			ImGui::TextUnformatted( pszLabel );
		}
		bOpened = ImGui::BeginChild( szId, ImVec2( 0.0f, 0.0f ), ImGuiChildFlags_Borders, ImGuiWindowFlags_None );
		break;
	case SIREditorLayoutKind::ContextMenu:
		bOpened = ImGui::BeginPopupContextItem( szId );
		break;
	case SIREditorLayoutKind::Vertical:
	default:
		ImGui::BeginGroup();
		break;
	}
	sirEditorImGuiPushScope( pContext, static_cast<uint32_t>( SIREditorWidgetScopeKind::Layout ), nLayoutKind, bOpened );
	return bOpened;
}

static void sirEditorImGuiNextLayoutColumn( void *pUser ) noexcept
{
	static_cast<void>( pUser );
	ImGui::TableNextColumn();
}

static void sirEditorImGuiEndScope( uint32_t nKind, void *pUser ) noexcept
{
	SIREditorImGuiFrameContext *pContext = static_cast<SIREditorImGuiFrameContext *>( pUser );
	if ( pContext == nullptr ) {
		return;
	}
	if ( pContext->nOverflowScopeEndCount > 0 ) {
		--pContext->nOverflowScopeEndCount;
		return;
	}
	if ( pContext->nScopeDepth == 0 ) {
		return;
	}
	SIREditorImGuiScopeEntry entry = pContext->scopes[--pContext->nScopeDepth];
	if ( nKind == static_cast<uint32_t>( SIREditorWidgetScopeKind::Layout ) ) {
		if ( !entry.bOpened ) {
			return;
		}
		switch ( static_cast<SIREditorLayoutKind>( entry.nLayoutKind ) ) {
		case SIREditorLayoutKind::Table:
			ImGui::EndTable();
			break;
		case SIREditorLayoutKind::Grid:
			ImGui::EndTable();
			break;
		case SIREditorLayoutKind::Splitter:
			ImGui::EndTable();
			break;
		case SIREditorLayoutKind::ScrollArea:
			ImGui::EndChild();
			break;
		case SIREditorLayoutKind::ChildWindow:
			ImGui::EndChild();
			break;
		case SIREditorLayoutKind::GroupBox:
			ImGui::EndChild();
			break;
		case SIREditorLayoutKind::TabBar:
			ImGui::EndTabBar();
			break;
		case SIREditorLayoutKind::TabPage:
			ImGui::EndTabItem();
			break;
		case SIREditorLayoutKind::Menu:
			ImGui::EndMenu();
			break;
		case SIREditorLayoutKind::PopupHost:
			ImGui::EndPopup();
			break;
		case SIREditorLayoutKind::CollapsingSection:
			ImGui::TreePop();
			break;
		case SIREditorLayoutKind::Accordion:
			ImGui::TreePop();
			break;
		case SIREditorLayoutKind::PropertyCategory:
			ImGui::TreePop();
			break;
		case SIREditorLayoutKind::ContextMenu:
			ImGui::EndPopup();
			break;
		default:
			ImGui::EndGroup();
			break;
		}
	} else if ( entry.nKind == static_cast<uint32_t>( SIREditorWidgetScopeKind::MenuBar ) ) {
		if ( entry.bOpened ) {
			ImGui::EndMainMenuBar();
		}
	} else if ( entry.nKind == static_cast<uint32_t>( SIREditorWidgetScopeKind::WindowMenuBar ) ) {
		if ( entry.bOpened ) {
			ImGui::EndMenuBar();
		}
	} else if ( entry.nKind == static_cast<uint32_t>( SIREditorWidgetScopeKind::Toolbar ) ||
				entry.nKind == static_cast<uint32_t>( SIREditorWidgetScopeKind::StatusBar ) ) {
		ImGui::EndGroup();
		if ( entry.nKind == static_cast<uint32_t>( SIREditorWidgetScopeKind::Toolbar ) ) {
			pContext->bInToolbar = false;
			pContext->nToolbarItemCount = 0;
		}
	} else if ( entry.nKind == static_cast<uint32_t>( SIREditorWidgetScopeKind::Dialog ) ) {
		if ( entry.bOpened ) {
			ImGui::EndPopup();
		}
	}
}

static bool sirEditorImGuiDrawControl( uint32_t nKind, uint32_t nVariant, uint64_t nWidgetKey, const void *pDescriptor, void *pRawState, void *pUser ) noexcept
{
	static_cast<void>( nWidgetKey );
	SIREditorImGuiFrameContext *pContext = static_cast<SIREditorImGuiFrameContext *>( pUser );
	if ( static_cast<SIREditorControlKind>( nKind ) == SIREditorControlKind::BulkRenameDialog ) {
		SIREditorBulkRenameDialog *pDialog = const_cast<SIREditorBulkRenameDialog *>( static_cast<const SIREditorBulkRenameDialog *>( pDescriptor ) );
		if ( pDialog == nullptr ) {
			ImGui::TextDisabled( "Bulk rename dialog state unavailable." );
			return true;
		}
		if ( ImGui::Button( "Bulk Rename..." ) ) {
			ImGui::OpenPopup( "Bulk Rename###bulk_rename" );
		}
		if ( ImGui::BeginPopupModal( "Bulk Rename###bulk_rename", nullptr, ImGuiWindowFlags_AlwaysAutoResize ) ) {
			if ( pContext == nullptr || pContext->pBrowser == nullptr ) {
				ImGui::TextDisabled( "Project browser provider unavailable." );
			} else {
				ImGui::InputText( "Find in stem", pDialog->findText(), 64 );
				ImGui::InputText( "Replace with", pDialog->replaceText(), 64 );
				ImGui::InputText( "Prefix", pDialog->prefixText(), 64 );
				ImGui::InputText( "Suffix", pDialog->suffixText(), 64 );
				ImGui::Checkbox( "Append sequence number", &pDialog->numberNames() );
				if ( pDialog->numberNames() ) {
					ImGui::InputInt( "Start", &pDialog->numberStart() );
					ImGui::InputInt( "Width", &pDialog->numberWidth() );
				}
				if ( ImGui::Button( "Preview selected" ) ) {
					static_cast<void>( pDialog->preview( *pContext->pBrowser ) );
				}
				const SIREditorBulkRenameResult result = pDialog->getLastResult();
				const SIREditorBulkRenamePlan& plan = pDialog->plan();
				if ( result == SIREditorBulkRenameResult::Ok ) {
					ImGui::Text( "%u selected; %u rename operations", plan.nItemCount, plan.nOperationCount );
					if ( ImGui::BeginChild( "##bulk_rename_preview", ImVec2( 460.0f, 180.0f ), ImGuiChildFlags_Borders ) ) {
						for ( uint32_t i = 0; i < plan.nItemCount; ++i ) {
							const SIRStringView from = plan.Items[i].Source.Path.getRelativePath();
							const SIRStringView to = plan.Items[i].Destination.getRelativePath();
							ImGui::Text( "%.*s  ->  %.*s", static_cast<int>( from.getSize() ), from.getData(), static_cast<int>( to.getSize() ), to.getData() );
						}
					}
					ImGui::EndChild();
					ImGui::BeginDisabled();
					ImGui::Button( "Apply" );
					ImGui::EndDisabled();
					ImGui::TextDisabled( "Apply unavailable: the safe VFS mutation provider is not connected to the editor host." );
				} else if ( result != SIREditorBulkRenameResult::InvalidArgument || pDialog->hasPreviewAttempt() ) {
					const char *pszReason = result == SIREditorBulkRenameResult::Collision			? "Name collision in this directory."
											: result == SIREditorBulkRenameResult::RequiresStaging	? "This rename cycle requires safe staging."
											: result == SIREditorBulkRenameResult::UnsupportedEntry ? "Selected links or entry types cannot be renamed."
											: result == SIREditorBulkRenameResult::CapacityExceeded ? "Selection exceeds the bounded preview capacity."
											: result == SIREditorBulkRenameResult::InvalidName		? "The rename rule contains an invalid name."
											: result == SIREditorBulkRenameResult::Stale			? "The listing changed; refresh and preview again."
																									: "Select entries and create a valid preview.";
					ImGui::TextWrapped( "%s", pszReason );
				}
			}
			if ( ImGui::Button( "Close" ) ) {
				ImGui::CloseCurrentPopup();
			}
			ImGui::EndPopup();
		}
		return true;
	}
	SIREditorControlState *pState = static_cast<SIREditorControlState *>( pRawState );
	const SIREditorWidgetDescriptor *pDesc = static_cast<const SIREditorWidgetDescriptor *>( pDescriptor );
	const char *pszLabel = pDesc != nullptr && pDesc->pszLabel != nullptr ? pDesc->pszLabel : "";
	if ( pState != nullptr && pState->pszText != nullptr ) {
		pszLabel = pszLabel[0] != '\0' ? pszLabel : "##text";
	}
	const SIREditorControlKind eKind = static_cast<SIREditorControlKind>( nKind );
	if ( eKind == SIREditorControlKind::DocumentTabs ) {
		if ( pContext->pServices == nullptr || !pContext->pServices->isDocumentManagerInitialized() ) {
			ImGui::TextDisabled( "Document provider unavailable." );
			return true;
		}
		SIREditorDocumentManager& documents = pContext->pServices->getDocumentManager();
		constexpr uint32_t nVisibleCapacity = 64;
		SIREditorDocumentRecord records[nVisibleCapacity]{};
		SIREditorDocumentKey closeKeys[nVisibleCapacity]{};
		uint32_t nDocumentCount = documents.getOpenCount();
		const uint32_t nVisibleCount = nDocumentCount < nVisibleCapacity ? nDocumentCount : nVisibleCapacity;
		for ( uint32_t i = 0; i < nVisibleCount; ++i ) {
			if ( documents.getOpenAt( i, records + i ) != SIREditorPersistenceResult::Ok ) {
				records[i] = {};
			}
		}
		uint32_t nCloseCount = 0;
		char closePopupId[64];
		snprintf( closePopupId, sizeof( closePopupId ), "Unsaved document###document_close_%016llx", static_cast<unsigned long long>( nWidgetKey ) );
		if ( nVisibleCount == 0 ) {
			ImGui::TextDisabled( documents.hasOpenProvider() ? "No documents are open." : "Document open provider unavailable." );
		}
		for ( uint32_t i = 0; i < nVisibleCount; ++i ) {
			const SIREditorDocumentRecord& document = records[i];
			if ( !document.bOpen ) {
				continue;
			}
			const SIRStringView path = document.Path.getView();
			const bool bDirty = document.nRevision != document.nSavedRevision;
			char label[1200];
			snprintf(
				label,
				sizeof( label ),
				"%.*s%s###document_%llu_%llu",
				static_cast<int>( path.getSize() ),
				path.getData(),
				bDirty ? " *" : "",
				static_cast<unsigned long long>( document.Key.nProjectEpoch ),
				static_cast<unsigned long long>( document.Key.nDocumentId )
			);
			if ( !ImGui::BeginTabItem( label ) ) {
				continue;
			}
			if ( bDirty ) {
				ImGui::TextDisabled(
					"Unsaved changes: revision %llu, saved %llu",
					static_cast<unsigned long long>( document.nRevision ),
					static_cast<unsigned long long>( document.nSavedRevision )
				);
			} else {
				ImGui::TextDisabled( "Saved revision %llu", static_cast<unsigned long long>( document.nSavedRevision ) );
			}
			const bool bHasSave = documents.hasSaveProvider();
			const bool bHasClose = documents.hasCloseProvider();
			if ( bHasSave ) {
				ImGui::BeginDisabled( !bDirty );
				char saveLabel[64];
				snprintf(
					saveLabel,
					sizeof( saveLabel ),
					"Save###document_save_%llu_%llu",
					static_cast<unsigned long long>( document.Key.nProjectEpoch ),
					static_cast<unsigned long long>( document.Key.nDocumentId )
				);
				const bool bSavePressed = ImGui::SmallButton( saveLabel );
				ImGui::EndDisabled();
				if ( bSavePressed && bDirty ) {
					static_cast<void>( documents.save( document.Key, document.nRevision ) );
				}
			} else if ( bDirty ) {
				ImGui::TextDisabled( "Save provider unavailable; document remains open." );
			}
			if ( bDirty && bHasClose ) {
				ImGui::SameLine();
				char closePromptLabel[80];
				snprintf(
					closePromptLabel,
					sizeof( closePromptLabel ),
					"Close…###document_close_prompt_%llu_%llu",
					static_cast<unsigned long long>( document.Key.nProjectEpoch ),
					static_cast<unsigned long long>( document.Key.nDocumentId )
				);
				if ( ImGui::SmallButton( closePromptLabel ) && pState != nullptr ) {
					pState->nObjectId = document.Key.nDocumentId;
					pState->nPropertyId = document.Key.nProjectEpoch;
					pState->nRevision = 0;
					pState->bValue = true;
					ImGui::OpenPopup( closePopupId );
				}
			}
			if ( bHasClose && !bDirty ) {
				ImGui::SameLine();
				char closeLabel[64];
				snprintf(
					closeLabel,
					sizeof( closeLabel ),
					"Close###document_close_%llu_%llu",
					static_cast<unsigned long long>( document.Key.nProjectEpoch ),
					static_cast<unsigned long long>( document.Key.nDocumentId )
				);
				if ( ImGui::SmallButton( closeLabel ) && nCloseCount < nVisibleCapacity ) {
					closeKeys[nCloseCount++] = document.Key;
				}
			} else if ( !bHasClose ) {
				ImGui::TextDisabled( "Close provider unavailable." );
			} else if ( bDirty && bHasClose ) {
				ImGui::SameLine();
				ImGui::TextDisabled( "Close requires an explicit choice." );
			}
			ImGui::EndTabItem();
		}
		for ( uint32_t i = 0; i < nCloseCount; ++i ) {
			static_cast<void>( documents.close( closeKeys[i], false ) );
		}
		if ( pState != nullptr && pState->bValue ) {
			const SIREditorDocumentKey pendingKey{ pState->nPropertyId, pState->nObjectId };
			const SIREditorDocumentRecord *pPending = documents.find( pendingKey );
			if ( pPending == nullptr ) {
				pState->bValue = false;
			} else if ( ImGui::BeginPopupModal( closePopupId, nullptr, ImGuiWindowFlags_AlwaysAutoResize ) ) {
				ImGui::TextWrapped(
					"Save or discard changes to %.*s before closing?",
					static_cast<int>( pPending->Path.getView().getSize() ),
					pPending->Path.getView().getData()
				);
				if ( pState->nRevision != 0 ) {
					ImGui::TextDisabled( "The document action failed (status %llu).", static_cast<unsigned long long>( pState->nRevision ) );
				}
				if ( documents.hasSaveProvider() ) {
					if ( ImGui::Button( "Save & Close" ) ) {
						const SIREditorPersistenceResult saveResult = documents.save( pendingKey, pPending->nRevision );
						if ( saveResult == SIREditorPersistenceResult::Ok ) {
							const SIREditorDocumentRecord *pUpdated = documents.find( pendingKey );
							if ( pUpdated != nullptr && pUpdated->nRevision == pUpdated->nSavedRevision ) {
								const SIREditorPersistenceResult closeResult = documents.close( pendingKey, false );
								if ( closeResult == SIREditorPersistenceResult::Ok ) {
									pState->bValue = false;
									ImGui::CloseCurrentPopup();
								} else {
									pState->nRevision = static_cast<uint64_t>( closeResult );
								}
							} else {
								pState->nRevision = static_cast<uint64_t>( SIREditorPersistenceResult::Conflict );
							}
						} else {
							pState->nRevision = static_cast<uint64_t>( saveResult );
						}
					}
					ImGui::SameLine();
				}
				if ( ImGui::Button( "Discard & Close" ) ) {
					const SIREditorPersistenceResult closeResult = documents.close( pendingKey, true );
					if ( closeResult == SIREditorPersistenceResult::Ok ) {
						pState->bValue = false;
						ImGui::CloseCurrentPopup();
					} else {
						pState->nRevision = static_cast<uint64_t>( closeResult );
					}
				}
				ImGui::SameLine();
				if ( ImGui::Button( "Cancel" ) ) {
					pState->bValue = false;
					pState->nRevision = 0;
					ImGui::CloseCurrentPopup();
				}
				ImGui::EndPopup();
			}
		}
		if ( nDocumentCount > nVisibleCapacity ) {
			ImGui::TextDisabled( "Showing the first %u of %u open documents.", nVisibleCapacity, nDocumentCount );
		}
		return true;
	}
	if ( eKind == SIREditorControlKind::BrowserTabs ) {
		if ( pContext->pBrowser == nullptr ) {
			ImGui::TextDisabled( "Content browser model unavailable." );
			return true;
		}
		SIREditorBrowserTabView tabs[SIR_EDITOR_BROWSER_MAX_TABS]{};
		SIREditorBrowserTabId closeTabs[SIR_EDITOR_BROWSER_MAX_TABS]{};
		uint32_t tabCount = pContext->pBrowser->getOpenTabCount();
		if ( tabCount > SIR_EDITOR_BROWSER_MAX_TABS ) {
			tabCount = SIR_EDITOR_BROWSER_MAX_TABS;
		}
		for ( uint32_t i = 0; i < tabCount; ++i ) {
			static_cast<void>( pContext->pBrowser->getOpenTabAt( i, tabs + i ) );
		}
		uint32_t closeCount = 0;
		char tabBarId[48];
		snprintf( tabBarId, sizeof( tabBarId ), "BrowserTabs###%016llx", static_cast<unsigned long long>( nWidgetKey ) );
		if ( ImGui::BeginTabBar( tabBarId ) ) {
			for ( uint32_t i = 0; i < tabCount; ++i ) {
				const SIRStringView path = tabs[i].Directory.getView();
				char label[640];
				const int pathLength = static_cast<int>( path.getSize() );
				snprintf( label, sizeof( label ), "%.*s###browser_%u_%u", pathLength, path.getData(), tabs[i].Id.Slot, tabs[i].Id.Generation );
				bool open = true;
				if ( ImGui::BeginTabItem( label, &open, tabs[i].bActive ? ImGuiTabItemFlags_SetSelected : ImGuiTabItemFlags_None ) ) {
					if ( !tabs[i].bActive ) {
						static_cast<void>( pContext->pBrowser->activateTab( tabs[i].Id ) );
					}
					if ( tabs[i].bListingPending ) {
						ImGui::TextDisabled( "Directory listing pending." );
					} else if ( !tabs[i].bHasListing ) {
						ImGui::TextDisabled( "No directory listing is available." );
					} else {
						ImGui::TextDisabled( "%u entries", pContext->pBrowser->getEntryCount( tabs[i].Id ) );
					}
					ImGui::EndTabItem();
				}
				if ( !open ) {
					closeTabs[closeCount++] = tabs[i].Id;
				}
			}
			ImGui::EndTabBar();
		}
		for ( uint32_t i = 0; i < closeCount; ++i ) {
			static_cast<void>( pContext->pBrowser->closeTab( closeTabs[i] ) );
		}
		const bool canCreate = pContext->pBrowser->getOpenTabCount() < pContext->pBrowser->getTabCapacity();
		ImGui::BeginDisabled( !canCreate );
		if ( ImGui::SmallButton( "+" ) && canCreate ) {
			SIREditorBrowserTabId created{};
			static_cast<void>( pContext->pBrowser->createTab( &created ) );
		}
		ImGui::EndDisabled();
		return true;
	}
	if ( eKind == SIREditorControlKind::BrowserSplit ) {
		return true;
	}
	if ( eKind == SIREditorControlKind::BrowserCollections ) {
		if ( pContext == nullptr || pContext->pBrowser == nullptr || !pContext->pBrowser->getCollections().isInitialized() ) {
			ImGui::TextDisabled( "Collections provider unavailable." );
			return true;
		}
		const SIREditorBrowserCollections& collections = pContext->pBrowser->getCollections();
		if ( collections.getCollectionCount() == 0 ) {
			ImGui::TextDisabled( "No collections." );
		}
		for ( uint32_t i = 0; i < collections.getCollectionCount(); ++i ) {
			SIREditorBrowserCollectionInfo info{};
			if ( collections.getCollectionAt( i, &info ) != SIREditorBrowserCollectionResult::Ok ) {
				continue;
			}
			char szCollectionId[17];
			snprintf( szCollectionId, sizeof szCollectionId, "%016llx", static_cast<unsigned long long>( info.Id.Value ) );
			ImGui::PushID( szCollectionId );
			if ( ImGui::TreeNodeEx( info.Name, ImGuiTreeNodeFlags_SpanAvailWidth, "%s", info.Name ) ) {
				if ( info.Kind == SIREditorBrowserCollectionKind::Smart ) {
					ImGui::TextWrapped( "Query: %s", info.Query );
					ImGui::TextDisabled( "Smart results require a published asset index." );
				} else {
					for ( uint32_t j = 0; j < info.PathCount; ++j ) {
						SIRVFSPath path{};
						if ( collections.getPathAt( info.Id, j, &path ) != SIREditorBrowserCollectionResult::Ok ) {
							continue;
						}
						const SIRStringView relative = path.getRelativePath();
						ImGui::BulletText( "%.*s", static_cast<int>( relative.getSize() ), relative.getData() );
					}
					if ( info.PathCount == 0 ) {
						ImGui::TextDisabled( "Collection is empty." );
					}
				}
				ImGui::TreePop();
			}
			ImGui::PopID();
		}
		return true;
	}
	if ( eKind == SIREditorControlKind::HierarchyPanel ) {
		ImGui::TextDisabled( "Fixture provider" );
		if ( ImGui::TreeNodeEx( "fixture_scene", ImGuiTreeNodeFlags_DefaultOpen | ImGuiTreeNodeFlags_SpanAvailWidth, "SceneRoot" ) ) {
			if ( ImGui::Selectable( "Camera2D", pContext->pModel->selectedNode == 1 ) ) {
				pContext->pModel->selectedNode = 1;
			}
			if ( ImGui::Selectable( "Sprite2D", pContext->pModel->selectedNode == 2 ) ) {
				pContext->pModel->selectedNode = 2;
			}
			if ( ImGui::Selectable( "Light2D", pContext->pModel->selectedNode == 3 ) ) {
				pContext->pModel->selectedNode = 3;
			}
			ImGui::TreePop();
		}
		return true;
	}
	if ( eKind == SIREditorControlKind::FileSystemPanel ) {
		if ( pContext->pBrowser == nullptr ) {
			ImGui::TextDisabled( "Fixture mode - project VFS is not connected." );
			ImGui::BulletText( "res://Scenes (fixture)" );
			ImGui::BulletText( "res://Textures (fixture)" );
			ImGui::BulletText( "res://Materials (fixture)" );
		} else {
			const SIREditorBrowserTabId tab = pContext->pBrowser->getActiveTab();
			const SIRVFSPath *pDirectory = pContext->pBrowser->getCurrentDirectory( tab );
			if ( tab.Slot == UINT32_MAX ) {
				ImGui::TextDisabled( "Browser model is not initialized or has no open tab." );
				return true;
			}
			if ( pDirectory != nullptr ) {
				ImGui::Text( "%.*s", static_cast<int>( pDirectory->getView().size() ), pDirectory->getView().data() );
			} else {
				ImGui::TextUnformatted( "res:// (navigation pending)" );
			}
			ImGui::SameLine();
			if ( pDirectory == nullptr ) {
				ImGui::TextDisabled( "Waiting for the host VFS scan scheduler." );
			} else {
				ImGui::TextDisabled( "%u entries", pContext->pBrowser->getVisibleEntryCount( tab ) );
			}
		}
		return true;
	}
	if ( eKind == SIREditorControlKind::ViewportPanel ) {
		static const char *ppszModes[] = { "2D", "3D", "Script", "Assets" };
		int nMode = static_cast<int>( pState->nSelectedIndex );

		if ( ImGui::Combo( "Workspace", &nMode, ppszModes, 4 ) ) {
			pState->nSelectedIndex = static_cast<uint32_t>( nMode );
			if ( pContext->pShell != nullptr ) {
				pContext->pShell->applyWorkspace( static_cast<SIREditorWorkspaceKind>( nMode ) );
			}
		}
		if ( ImGui::BeginTabBar( "Viewport workspace" ) ) {
			if ( ImGui::BeginTabItem( "Camera" ) ) {
				pContext->pDomains->viewport( *pContext->pModel );
				ImGui::EndTabItem();
			}
			if ( ImGui::BeginTabItem( "Graph" ) ) {
				pContext->pDomains->graph();
				ImGui::EndTabItem();
			}
			ImGui::EndTabBar();
		}
		return true;
	}
	if ( eKind == SIREditorControlKind::InspectorPanel ) {
		ImGui::TextDisabled( "Property matrix" );
		return true;
	}
	if ( eKind == SIREditorControlKind::PropertyMatrix ) {
		if ( pContext == nullptr || pContext->pDomains == nullptr || pContext->pModel == nullptr ) {
			ImGui::TextDisabled( "Property model adapter unavailable." );
			return true;
		}
		pContext->pDomains->inspector( *pContext->pModel, pContext->pServices );
		return true;
	}
	if ( eKind == SIREditorControlKind::BottomPanel ) {
		ImGui::TextDisabled( "Bottom tabs are composed from the widget tree." );
		return true;
	}
	if ( eKind == SIREditorControlKind::SettingsDialog ) {
		ImGui::TextDisabled( "Settings are composed from dialog child widgets." );
		return true;
	}
	if ( eKind == SIREditorControlKind::Breadcrumb ) {
		if ( pContext->pBrowser == nullptr ) {
			ImGui::TextDisabled( "Fixture mode: res://" );
			return true;
		}
		const SIREditorBrowserTabId tab = pContext->pBrowser->getActiveTab();
		if ( tab.Slot == UINT32_MAX ) {
			ImGui::TextDisabled( "Browser model unavailable." );
			return true;
		}
		const SIRVFSPath *pDirectory = pContext->pBrowser->getCurrentDirectory( tab );
		if ( pDirectory == nullptr ) {
			ImGui::TextUnformatted( "res://" );
			ImGui::SameLine();
			ImGui::TextDisabled( "scan pending" );
			return true;
		}
		SIRVFSPath partial{};
		static_cast<void>( partial.tryAssign( "res://" ) );
		if ( ImGui::SmallButton( "res://" ) ) {
			static_cast<void>( pContext->pBrowser->navigate( tab, partial ) );
		}
		SIRStringView remaining = pDirectory->getRelativePath();
		while ( !remaining.isEmpty() ) {
			uint32_t nLength = 0;
			while ( nLength < remaining.size() && remaining[nLength] != '/' ) {
				++nLength;
			}
			if ( nLength == 0 ) {
				break;
			}
			const SIRStringView segment = remaining.substr( 0, nLength );
			if ( partial.tryAppend( segment ) != SIRVFSPathResult::VfsPathOk ) {
				break;
			}
			char szSegment[128];
			const uint32_t nCopy = segment.size() < sizeof( szSegment ) - 1 ? segment.size() : static_cast<uint32_t>( sizeof( szSegment ) - 1 );
			memcpy( szSegment, segment.data(), nCopy );
			szSegment[nCopy] = '\0';
			ImGui::SameLine();
			ImGui::TextUnformatted( "/" );
			ImGui::SameLine();
			if ( ImGui::SmallButton( szSegment ) ) {
				static_cast<void>( pContext->pBrowser->navigate( tab, partial ) );
			}
			remaining = nLength < remaining.size() ? remaining.substr( nLength + 1 ) : SIRStringView{};
		}
		return true;
	}
	if ( eKind == SIREditorControlKind::CommandPalette ) {
		ImGui::TextUnformatted( "Command Palette" );
		if ( pState != nullptr && pState->pszText != nullptr && pState->nTextCapacity > 0 ) {
			ImGui::SetNextItemWidth( -FLT_MIN );
			ImGui::InputText( "##command_filter", pState->pszText, pState->nTextCapacity );
		}
		if ( pContext->pServices == nullptr || !pContext->pServices->isInitialized() ) {
			ImGui::TextDisabled( "Command registry unavailable." );
			return true;
		}
		const SIREditorCommandRegistry& registry = pContext->pServices->getCommands();
		const SIREditorCommandRecord *pCommands = registry.getRecords();
		const char *pszFilter = pState != nullptr && pState->pszText != nullptr ? pState->pszText : "";
		const SIREditorActionContext *pStoredContext = pContext->pServices->getFrameContext();
		SIREditorActionContext localContext = { registry.getProjectEpoch(), 0, 0, static_cast<uint32_t>( SIREditorCommandScope::Modal ), nullptr, 0 };
		const SIREditorActionContext& actionContext = pStoredContext != nullptr ? *pStoredContext : localContext;
		for ( uint32_t i = 0; i < registry.getCapacity(); ++i ) {
			const SIREditorCommandRecord& command = pCommands[i];
			if ( !command.bOccupied ) {
				continue;
			}
			if ( pszFilter[0] != '\0' && strstr( command.szLabel, pszFilter ) == nullptr && strstr( command.szStableKey, pszFilter ) == nullptr ) {
				continue;
			}
			const bool bCapable = ( command.nRequiredCapabilities & actionContext.nCapabilities ) == command.nRequiredCapabilities;
			const bool bInScope = static_cast<uint32_t>( command.eScope ) <= actionContext.nFocusedScope;
			const bool bEnabled = command.bEnabled && bCapable && bInScope;
			ImGui::BeginDisabled( !bEnabled );
			char szLabel[176];
			snprintf( szLabel, sizeof( szLabel ), "%s###%s", command.szLabel, command.szStableKey );
			const bool bInvoke = ImGui::Selectable( szLabel, pState != nullptr && pState->nSelectedIndex == i );
			ImGui::EndDisabled();
			if ( bInvoke && bEnabled ) {
				SIREditorActionRequest request = {};
				memcpy( request.szCommandKey, command.szStableKey, strlen( command.szStableKey ) + 1 );
				request.nSequence = pContext->pServices->nextActionSequence();
				request.nProjectEpoch = actionContext.nProjectEpoch;
				request.nExpectedRevision = actionContext.nViewRevision;
				SIREditorActionReceipt receipt = {};
				pContext->pServices->getCommands().dispatch( request, actionContext, receipt );
				if ( pState != nullptr ) {
					pState->nSelectedIndex = i;
				}
			}
			if ( !bEnabled && ImGui::IsItemHovered() && command.szDisabledReason[0] != '\0' ) {
				ImGui::SetTooltip( "%s", command.szDisabledReason );
			}
		}
		if ( nVariant != static_cast<uint32_t>( SIREditorCommandPaletteKind::CommandPalette ) ) {
			ImGui::TextDisabled( "Search mode: %u", nVariant );
		}
		return true;
	}
	if ( eKind == SIREditorControlKind::SearchResultsPanel ) {
		if ( pContext->pServices == nullptr ) {
			ImGui::TextDisabled( "Search providers unavailable." );
			return true;
		}
		uint32_t nHitCount = 0;
		bool bComplete = false;
		const SIREditorSearchHit *pHits = pContext->pServices->getSearch().results( &nHitCount, &bComplete );
		if ( nHitCount == 0 ) {
			ImGui::TextDisabled( bComplete ? "No search results." : "Search has no published results." );
			return true;
		}
		for ( uint32_t i = 0; i < nHitCount; ++i ) {
			ImGui::Text( "%s  %s", pHits[i].szLabel, pHits[i].szProvider );
		}
		if ( !bComplete ) {
			ImGui::TextDisabled( "More results may be available." );
		}
		return true;
	}
	if ( eKind == SIREditorControlKind::NotificationPanel ) {
		if ( pContext->pServices == nullptr ) {
			ImGui::TextDisabled( "Notification service unavailable." );
			return true;
		}
		const SIREditorNotificationCenter& notices = pContext->pServices->getNotifications();
		const SIREditorNotification *pNotices = notices.getRecords();
		bool bAny = false;
		for ( uint32_t i = 0; i < notices.getCapacity(); ++i ) {
			const SIREditorNotification& notice = pNotices[i];
			if ( !notice.bOccupied ) {
				continue;
			}
			bAny = true;
			const char *pszSeverity = notice.nSeverity >= 3 ? "Error" : notice.nSeverity == 2 ? "Warning" : notice.nSeverity == 1 ? "Info" : "Notice";
			ImGui::Text( "[%s] %s", pszSeverity, notice.szText );
			if ( notice.bDismissed ) {
				ImGui::SameLine();
				ImGui::TextDisabled( "Dismissed" );
			} else {
				SIREditorActionContext localContext = {
					pContext->pServices->getCommands().getProjectEpoch(), 0, 0, static_cast<uint32_t>( SIREditorCommandScope::Modal ), nullptr, 0 };
				const SIREditorActionContext *pActionContext = pContext->pServices->getFrameContext();
				if ( pActionContext == nullptr ) {
					pActionContext = &localContext;
				}
				for ( uint32_t a = 0; a < notice.nActionCount; ++a ) {
					char szAction[112];
					snprintf( szAction, sizeof( szAction ), "%s###notice_%llu_%u", notice.szActionKeys[a], static_cast<unsigned long long>( notice.nId ), a );
					if ( ImGui::SmallButton( szAction ) ) {
						SIREditorActionReceipt receipt = {};
						const uint64_t nSequence = pContext->pServices->nextActionSequence();
						if ( nSequence != 0 ) {
							pContext->pServices->getNotifications().invoke( notice.nId, a, *pActionContext, nSequence, receipt );
						}
					}
					ImGui::SameLine();
				}
				char szDismiss[64];
				snprintf( szDismiss, sizeof( szDismiss ), "Dismiss###dismiss_%llu", static_cast<unsigned long long>( notice.nId ) );
				if ( ImGui::SmallButton( szDismiss ) ) {
					pContext->pServices->getNotifications().dismiss( notice.nId );
				}
			}
		}
		if ( !bAny ) {
			ImGui::TextDisabled( "No notifications." );
		}
		return true;
	}
	if ( eKind == SIREditorControlKind::TaskMonitorPanel ) {
		if ( pContext->pServices == nullptr ) {
			ImGui::TextDisabled( "Task monitor unavailable." );
			return true;
		}
		uint32_t nTaskCount = 0;
		const SIREditorTaskStatus *pTasks = pContext->pServices->getTasks().snapshot( &nTaskCount );
		if ( nTaskCount == 0 ) {
			ImGui::TextDisabled( "No background tasks." );
			return true;
		}
		for ( uint32_t i = 0; i < nTaskCount; ++i ) {
			const SIREditorTaskStatus& task = pTasks[i];
			if ( !task.bOccupied ) {
				continue;
			}
			ImGui::TextUnformatted( task.szLabel );
			if ( task.bIndeterminate || task.nTotal == 0 ) {
				ImGui::ProgressBar( -1.0f, ImVec2( -FLT_MIN, 0.0f ), "Working" );
			} else {
				const float fProgress = static_cast<float>( static_cast<double>( task.nCompleted ) / static_cast<double>( task.nTotal ) );
				ImGui::ProgressBar( fProgress, ImVec2( -FLT_MIN, 0.0f ), nullptr );
			}
			ImGui::BeginDisabled( !task.bCanCancel );
			char szCancel[64];
			snprintf( szCancel, sizeof( szCancel ), "Cancel###task_%llu_%u", static_cast<unsigned long long>( task.nId ), task.nGeneration );
			if ( ImGui::SmallButton( szCancel ) && task.bCanCancel ) {
				pContext->pServices->getTasks().requestCancellation( task.nId, task.nGeneration );
			}
			ImGui::EndDisabled();
		}
		return true;
	}
	if ( eKind == SIREditorControlKind::AssetAuditPanel ) {
		if ( pContext->pServices == nullptr || !pContext->pServices->isAssetAuditInitialized() ) {
			ImGui::TextDisabled( "Asset audit provider unavailable." );
			return true;
		}
		const SIREditorAssetAuditView& view = pContext->pServices->getAssetAudit().view();
		ImGui::Text(
			"Provider state: assets %u, references %u, disk %u, cooked %u, runtime %u",
			static_cast<unsigned>( view.AssetProvider ),
			static_cast<unsigned>( view.ReferenceProvider ),
			static_cast<unsigned>( view.DiskSizeProvider ),
			static_cast<unsigned>( view.CookedSizeProvider ),
			static_cast<unsigned>( view.RuntimeSizeProvider )
		);
		if ( view.MissingTargetReferenceCount != 0 ) {
			ImGui::Text( "Missing target edges: %u", view.MissingTargetReferenceCount );
		}
		for ( uint32_t i = 0; i < view.nRowCount; ++i ) {
			const SIREditorAssetAuditRow& row = view.pRows[i];
			ImGui::PushID( static_cast<int>( i ) );
			ImGui::Text(
				"Asset %llu | refs %u/%u | dependencies %u/%u | missing %u | disk %s%llu / %s%llu",
				static_cast<unsigned long long>( row.Asset ),
				row.ReverseReferences,
				row.ForwardReferences,
				row.ReverseDependencies,
				row.ForwardDependencies,
				row.MissingTargetEdges,
				row.bSourceDiskBytesKnown ? "" : "unknown ",
				static_cast<unsigned long long>( row.SourceDiskBytes ),
				row.bImportedDiskBytesKnown ? "" : "unknown ",
				static_cast<unsigned long long>( row.ImportedDiskBytes )
			);
			ImGui::PopID();
		}
		return true;
	}
	if ( eKind == SIREditorControlKind::UndoHistoryPanel ) {
		pContext->pDomains->undoHistory();
		return true;
	}
	if ( eKind == SIREditorControlKind::SystemInspectorPanel ) {
		pContext->pDomains->diagnostics();
		return true;
	}
	if ( eKind == SIREditorControlKind::FolderTree ) {
		if ( pContext->pBrowser == nullptr ) {
			ImGui::TextDisabled( "Fixture mode" );
			if ( ImGui::TreeNodeEx( "fixture-res://", ImGuiTreeNodeFlags_DefaultOpen, "res://" ) ) {
				ImGui::BulletText( "Scenes (fixture)" );
				ImGui::BulletText( "Textures (fixture)" );
				ImGui::BulletText( "Materials (fixture)" );
				ImGui::TreePop();
			}
			return true;
		}
		const SIREditorBrowserTabId tab = pContext->pBrowser->getActiveTab();
		const uint32_t nCount = pContext->pBrowser->getVisibleEntryCount( tab );
		for ( uint32_t i = 0; i < nCount; ++i ) {
			const SIREditorBrowserEntry *pEntry = pContext->pBrowser->getVisibleEntry( tab, i );
			if ( pEntry == nullptr || pEntry->Kind != SIREditorBrowserEntryKind::Directory ) {
				continue;
			}
			const SIRStringView path = pEntry->Path.getView();
			uint32_t nStart = 0;
			for ( uint32_t j = 0; j < path.size(); ++j ) {
				if ( path[j] == '/' ) {
					nStart = j + 1;
				}
			}
			char szName[160];
			const uint32_t nLength = path.size() - nStart;
			const uint32_t nCopy = nLength < sizeof( szName ) - 1 ? nLength : static_cast<uint32_t>( sizeof( szName ) - 1 );
			memcpy( szName, path.data() + nStart, nCopy );
			szName[nCopy] = '\0';
			if ( ImGui::Selectable( szName ) ) {
				static_cast<void>( pContext->pBrowser->navigate( tab, pEntry->Path ) );
			}
		}
		return true;
	}
	if ( eKind == SIREditorControlKind::PinnedLocations ) {
		if ( pContext->pBrowser == nullptr ) {
			ImGui::TextDisabled( "Fixture mode: res://Scenes, res://Textures" );
			return true;
		}
		const SIREditorBrowserTabId activeTab = pContext->pBrowser->getActiveTab();
		const SIRVFSPath *pCurrent = pContext->pBrowser->getCurrentDirectory( activeTab );
		ImGui::BeginDisabled( pCurrent == nullptr );
		if ( ImGui::SmallButton( "Pin current folder" ) && pCurrent != nullptr ) {
			static_cast<void>( pContext->pBrowser->pin( *pCurrent ) );
		}
		ImGui::EndDisabled();
		const uint32_t nPins = pContext->pBrowser->getPinCount();
		for ( uint32_t i = 0; i < nPins; ++i ) {
			const SIRVFSPath *pPin = pContext->pBrowser->getPin( i );
			if ( pPin == nullptr ) {
				continue;
			}
			const SIRStringView path = pPin->getView();
			char szPath[SIR_VFS_MAX_PATH_BYTES];
			const uint32_t nCopy = path.size() < sizeof( szPath ) - 1 ? path.size() : static_cast<uint32_t>( sizeof( szPath ) - 1 );
			memcpy( szPath, path.data(), nCopy );
			szPath[nCopy] = '\0';
			if ( ImGui::Selectable( szPath ) ) {
				static_cast<void>( pContext->pBrowser->navigate( activeTab, *pPin ) );
			}
			if ( ImGui::BeginPopupContextItem() ) {
				if ( ImGui::MenuItem( "Remove pin" ) ) {
					static_cast<void>( pContext->pBrowser->unpin( i ) );
					ImGui::EndPopup();
					break;
				}
				ImGui::EndPopup();
			}
		}
		return true;
	}
	if ( eKind == SIREditorControlKind::ContentItems ) {
		if ( pContext->pBrowser == nullptr ) {
			ImGui::TextDisabled( "Fixture mode - no project VFS is attached." );
			return true;
		}
		const SIREditorBrowserTabId tab = pContext->pBrowser->getActiveTab();
		const uint32_t nCount = pContext->pBrowser->getVisibleEntryCount( tab );
		static const char *ppszSortModes[] = { "Name A-Z", "Name Z-A", "Type", "Modified", "Size" };
		int nSort = pState != nullptr ? static_cast<int>( pState->nSelectedIndex ) : 0;
		if ( ImGui::Combo( "Sort", &nSort, ppszSortModes, 5 ) ) {
			if ( pState != nullptr ) {
				pState->nSelectedIndex = static_cast<uint32_t>( nSort );
			}
			static_cast<void>( pContext->pBrowser->setSort( tab, static_cast<SIREditorBrowserSort>( nSort ) ) );
		}
		ImGui::SameLine();
		if ( ImGui::SmallButton( "Grid / List" ) ) {
			if ( pState != nullptr ) {
				pState->bValue = !pState->bValue;
			}
			static_cast<void>(
				pContext->pBrowser->setView( tab, pState != nullptr && pState->bValue ? SIREditorBrowserView::List : SIREditorBrowserView::Grid )
			);
		}
		ImGui::SameLine();
		ImGui::TextDisabled( "Thumbnails unavailable" );
		if ( nCount == 0 ) {
			ImGui::TextDisabled( "No entries in the current listing. A host VFS scan may be pending." );
			return true;
		}
		if ( ImGui::BeginTable( "ContentItems", 2, ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersInnerV | ImGuiTableFlags_SizingStretchProp ) ) {
			ImGui::TableSetupColumn( "Name" );
			ImGui::TableSetupColumn( "Type", ImGuiTableColumnFlags_WidthFixed, 90.0f );
			ImGui::TableHeadersRow();
			for ( uint32_t i = 0; i < nCount; ++i ) {
				const SIREditorBrowserEntry *pEntry = pContext->pBrowser->getVisibleEntry( tab, i );
				if ( pEntry == nullptr ) {
					continue;
				}
				const SIRStringView path = pEntry->Path.getView();
				uint32_t nStart = 0;
				for ( uint32_t j = 0; j < path.size(); ++j ) {
					if ( path[j] == '/' ) {
						nStart = j + 1;
					}
				}
				char szName[192];
				const uint32_t nLength = path.size() - nStart;
				const uint32_t nCopy = nLength < sizeof( szName ) - 1 ? nLength : static_cast<uint32_t>( sizeof( szName ) - 1 );
				memcpy( szName, path.data() + nStart, nCopy );
				szName[nCopy] = '\0';
				ImGui::TableNextRow();
				ImGui::TableNextColumn();
				const bool bSelected = pContext->pBrowser->isSelected( tab, pEntry->Path );
				const char *pszRowName = pEntry->bSymlink ? "[Blocked link]" : pEntry->Kind == SIREditorBrowserEntryKind::Directory ? "[Folder]" : "";
				if ( pszRowName[0] != '\0' ) {
					char szLabel[240];
					snprintf( szLabel, sizeof( szLabel ), "%s %s", pszRowName, szName );
					memcpy( szName, szLabel, sizeof( szName ) );
					szName[sizeof( szName ) - 1] = '\0';
				}
				const bool bActivated = ImGui::Selectable( szName, bSelected, ImGuiSelectableFlags_SpanAllColumns );
				if ( bActivated ) {
					static_cast<void>( pContext->pBrowser->select( tab, pEntry->Path, true ) );
					if ( pEntry->Kind == SIREditorBrowserEntryKind::Directory && !pEntry->bSymlink && ImGui::IsMouseDoubleClicked( ImGuiMouseButton_Left ) ) {
						static_cast<void>( pContext->pBrowser->navigate( tab, pEntry->Path ) );
					}
				}
				ImGui::TableNextColumn();
				ImGui::TextUnformatted(
					pEntry->bSymlink									   ? "Blocked link"
					: pEntry->Kind == SIREditorBrowserEntryKind::Directory ? "Folder"
					: pEntry->Kind == SIREditorBrowserEntryKind::File	   ? "File"
																		   : "Unknown"
				);
			}
			ImGui::EndTable();
		}
		return true;
	}
	if ( eKind == SIREditorControlKind::SceneTree ) {
		ImGui::TextDisabled( "Fixture scene provider" );
		if ( ImGui::TreeNodeEx( "fixture_root", ImGuiTreeNodeFlags_DefaultOpen, "SceneRoot" ) ) {
			if ( ImGui::Selectable( "Camera2D", pContext->pModel->selectedNode == 1 ) ) {
				pContext->pModel->selectedNode = 1;
			}
			if ( ImGui::Selectable( "Sprite2D", pContext->pModel->selectedNode == 2 ) ) {
				pContext->pModel->selectedNode = 2;
			}
			if ( ImGui::Selectable( "Light2D", pContext->pModel->selectedNode == 3 ) ) {
				pContext->pModel->selectedNode = 3;
			}
			ImGui::TreePop();
		}
		return true;
	}
	if ( eKind == SIREditorControlKind::PickerDialog || eKind == SIREditorControlKind::MessageDialog ) {
		ImGui::TextDisabled( "Dialog provider unavailable in fixture mode." );
		return true;
	}
	if ( eKind == SIREditorControlKind::ShortcutSettings ) {
		if ( pContext == nullptr || pContext->pServices == nullptr || !pContext->pServices->isInitialized() ) {
			ImGui::TextDisabled( "Shortcut manager unavailable." );
			return true;
		}
		SIREditorShortcutManager& shortcuts = pContext->pServices->getShortcuts();
		if ( shortcuts.getCount() == 0 ) {
			ImGui::TextDisabled( "No shortcut bindings are registered." );
		}
		ImGui::TextDisabled( "Key capture and rebinding are unavailable without a native key mapping provider." );
		uint32_t i = 0;
		while ( i < shortcuts.getCount() ) {
			const SIREditorShortcutBinding binding = shortcuts.getBindings()[i];
			ImGui::PushID( static_cast<int>( i ) );
			ImGui::Text(
				"%s  | key %u, modifiers 0x%04x | scope %u%s",
				binding.szCommandKey,
				static_cast<unsigned>( binding.nKey ),
				static_cast<unsigned>( binding.nModifiers ),
				static_cast<unsigned>( binding.eScope ),
				binding.bRepeatable ? " | repeat" : ""
			);
			ImGui::SameLine();
			if ( ImGui::SmallButton( "Unbind" ) ) {
				if ( shortcuts.unbind( binding.szCommandKey, binding.eScope ) == SIREditorServiceResult::Ok ) {
					ImGui::PopID();
					continue;
				}
			}
			ImGui::PopID();
			++i;
		}
		return true;
	}
	if ( eKind == SIREditorControlKind::Help ) {
		ImGui::TextDisabled( "Documentation provider unavailable." );
		return true;
	}
	if ( pState == nullptr ) {
		return false;
	}
	if ( eKind == SIREditorControlKind::Action ) {
		if ( pContext->pBrowser != nullptr &&
			 ( nVariant == static_cast<uint32_t>( SIREditorActionKind::HistoryButton ) || strcmp( pszLabel, "Refresh" ) == 0 ) ) {
			const SIREditorBrowserTabId tab = pContext->pBrowser->getActiveTab();
			const bool bEnabled = tab.Slot != UINT32_MAX;
			ImGui::BeginDisabled( !bEnabled );
			const bool bPressed = ImGui::Button( pszLabel );
			ImGui::EndDisabled();
			if ( bPressed ) {
				if ( strcmp( pszLabel, "Back" ) == 0 ) {
					static_cast<void>( pContext->pBrowser->back( tab ) );
				} else if ( strcmp( pszLabel, "Forward" ) == 0 ) {
					static_cast<void>( pContext->pBrowser->forward( tab ) );
				} else if ( strcmp( pszLabel, "Refresh" ) == 0 ) {
					static_cast<void>( pContext->pBrowser->refresh( tab ) );
				}
			}
			return true;
		}
		if ( pContext->bInToolbar ) {
			if ( pContext->nToolbarItemCount > 0 ) {
				ImGui::SameLine();
			}
			++pContext->nToolbarItemCount;
		}
		if ( nVariant == static_cast<uint32_t>( SIREditorActionKind::MenuItem ) ) {
			const bool bActivated = ImGui::MenuItem( pszLabel, nullptr, pState->bValue, true );
			pState->bValue = bActivated;
			if ( bActivated && strcmp( pszLabel, "Editor Settings" ) == 0 ) {
				ImGui::OpenPopup( "Editor dialog###5349520090000001" );
			}
		} else if ( strcmp( pszLabel, "2D" ) == 0 || strcmp( pszLabel, "3D" ) == 0 || strcmp( pszLabel, "Script" ) == 0 || strcmp( pszLabel, "Assets" ) == 0 ) {
			if ( ImGui::Button( pszLabel ) ) {
				const SIREditorWorkspaceKind workspace = strcmp( pszLabel, "2D" ) == 0		 ? SIREditorWorkspaceKind::TwoD
														 : strcmp( pszLabel, "3D" ) == 0	 ? SIREditorWorkspaceKind::ThreeD
														 : strcmp( pszLabel, "Script" ) == 0 ? SIREditorWorkspaceKind::Script
																							 : SIREditorWorkspaceKind::Assets;
				pContext->pModel->workspace = workspace;
				if ( pContext->pShell != nullptr ) {
					pContext->pShell->applyWorkspace( workspace );
				}
			}
		} else if ( strcmp( pszLabel, "Play" ) == 0 || strcmp( pszLabel, "Pause" ) == 0 || strcmp( pszLabel, "Stop" ) == 0 ) {
			ImGui::BeginDisabled();
			ImGui::Button( pszLabel );
			ImGui::EndDisabled();
			if ( ImGui::IsItemHovered() ) {
				ImGui::SetTooltip( "Runtime provider unavailable" );
			}
		} else if ( strcmp( pszLabel, "Command Palette" ) == 0 ) {
			ImGui::BeginDisabled();
			ImGui::Button( pszLabel );
			ImGui::EndDisabled();
		} else if ( nVariant == static_cast<uint32_t>( SIREditorActionKind::ToggleButton ) ||
					nVariant == static_cast<uint32_t>( SIREditorActionKind::PinButton ) ) {
			ImGui::Checkbox( pszLabel, &pState->bValue );
		} else if ( nVariant == static_cast<uint32_t>( SIREditorActionKind::RadioButton ) ) {
			if ( ImGui::RadioButton( pszLabel, false ) ) {
				pState->bValue = true;
			}
		} else {
			if ( ImGui::Button( pszLabel[0] == '\0' ? "Action" : pszLabel ) ) {
				pState->bValue = !pState->bValue;
			}
		}
		return true;
	}
	if ( eKind == SIREditorControlKind::Value ) {
		float values[4] = { static_cast<float>( pState->fValues[0] ),
			static_cast<float>( pState->fValues[1] ),
			static_cast<float>( pState->fValues[2] ),
			static_cast<float>( pState->fValues[3] ) };
		switch ( static_cast<SIREditorValueKind>( nVariant ) ) {
		case SIREditorValueKind::Checkbox:
		case SIREditorValueKind::ToggleSwitch:
			ImGui::Checkbox( pszLabel, &pState->bValue );
			break;
		case SIREditorValueKind::Integer: {
			int64_t value = pState->nSignedValue;
			const int64_t minimum = pDesc != nullptr ? static_cast<int64_t>( pDesc->fMinimum ) : INT64_MIN;
			const int64_t maximum = pDesc != nullptr ? static_cast<int64_t>( pDesc->fMaximum ) : INT64_MAX;
			ImGui::DragScalar(
				pszLabel,
				ImGuiDataType_S64,
				&value,
				pDesc != nullptr ? static_cast<float>( pDesc->fSpeed ) : 1.0f,
				pDesc != nullptr ? &minimum : nullptr,
				pDesc != nullptr ? &maximum : nullptr,
				pDesc != nullptr ? pDesc->pszFormat : "%lld"
			);
			pState->nSignedValue = value;
			break;
		}
		case SIREditorValueKind::UnsignedInteger:
		case SIREditorValueKind::Bitmask:
		case SIREditorValueKind::LayerMask: {
			uint64_t value = pState->nUnsignedValue;
			const uint64_t minimum = pDesc != nullptr && pDesc->fMinimum > 0.0 ? static_cast<uint64_t>( pDesc->fMinimum ) : 0;
			const uint64_t maximum = pDesc != nullptr && pDesc->fMaximum > 0.0 ? static_cast<uint64_t>( pDesc->fMaximum ) : UINT64_MAX;
			ImGui::DragScalar(
				pszLabel,
				ImGuiDataType_U64,
				&value,
				pDesc != nullptr ? static_cast<float>( pDesc->fSpeed ) : 1.0f,
				pDesc != nullptr ? &minimum : nullptr,
				pDesc != nullptr ? &maximum : nullptr,
				pDesc != nullptr ? pDesc->pszFormat : "%llu"
			);
			pState->nUnsignedValue = value;
			break;
		}
		case SIREditorValueKind::ComboBox:
		case SIREditorValueKind::EnumField: {
			if ( pDesc != nullptr && pDesc->ppszOptions != nullptr && pDesc->nOptionCount > 0 ) {
				int selected = static_cast<int>( pState->nSelectedIndex );
				if ( ImGui::BeginCombo( pszLabel, selected < static_cast<int>( pDesc->nOptionCount ) ? pDesc->ppszOptions[selected] : "Choose..." ) ) {
					for ( uint32_t i = 0; i < pDesc->nOptionCount; ++i ) {
						if ( ImGui::Selectable( pDesc->ppszOptions[i], selected == static_cast<int>( i ) ) ) {
							selected = static_cast<int>( i );
						}
					}
					ImGui::EndCombo();
					pState->nSelectedIndex = static_cast<uint32_t>( selected );
				}
			} else {
				ImGui::TextDisabled( "%s: options unavailable", pszLabel );
			}
			break;
		}
		case SIREditorValueKind::Vector2:
			ImGui::DragFloat2( pszLabel, values, 0.05f );
			break;
		case SIREditorValueKind::Vector3:
		case SIREditorValueKind::Transform:
			ImGui::DragFloat3( pszLabel, values, 0.05f );
			break;
		case SIREditorValueKind::Vector4:
		case SIREditorValueKind::Quaternion:
			ImGui::DragFloat4( pszLabel, values, 0.05f );
			break;
		case SIREditorValueKind::ColorField:
		case SIREditorValueKind::ColorPicker:
			ImGui::ColorEdit4( pszLabel, values );
			break;
		case SIREditorValueKind::RangeSlider:
			ImGui::DragFloatRange2(
				pszLabel,
				values,
				values + 1,
				pDesc != nullptr ? static_cast<float>( pDesc->fSpeed ) : 0.05f,
				pDesc != nullptr ? static_cast<float>( pDesc->fMinimum ) : 0.0f,
				pDesc != nullptr ? static_cast<float>( pDesc->fMaximum ) : 1.0f
			);
			break;
		case SIREditorValueKind::Rect:
		case SIREditorValueKind::AABB:
		case SIREditorValueKind::OBB:
			ImGui::DragFloat4( pszLabel, values, 0.05f );
			break;
		case SIREditorValueKind::Matrix:
			ImGui::TextUnformatted( pszLabel );
			for ( uint32_t i = 0; i < 4; ++i ) {
				char szComponent[16];
				snprintf( szComponent, sizeof( szComponent ), "M%u", i );
				ImGui::DragFloat( szComponent, values + i, 0.01f );
			}
			break;
		case SIREditorValueKind::Slider:
		case SIREditorValueKind::VerticalSlider:
			ImGui::SliderFloat(
				pszLabel,
				values,
				pDesc != nullptr ? static_cast<float>( pDesc->fMinimum ) : 0.0f,
				pDesc != nullptr ? static_cast<float>( pDesc->fMaximum ) : 1.0f
			);
			break;
		default:
			ImGui::DragScalar(
				pszLabel,
				ImGuiDataType_Double,
				pState->fValues,
				pDesc != nullptr ? static_cast<float>( pDesc->fSpeed ) : 0.1f,
				pDesc != nullptr ? &pDesc->fMinimum : nullptr,
				pDesc != nullptr ? &pDesc->fMaximum : nullptr,
				pDesc != nullptr ? pDesc->pszFormat : "%.3f"
			);
			break;
		}
		pState->fValues[0] = values[0];
		pState->fValues[1] = values[1];
		pState->fValues[2] = values[2];
		pState->fValues[3] = values[3];
		return true;
	}
	if ( eKind == SIREditorControlKind::Text ) {
		const SIREditorTextKind eTextKind = static_cast<SIREditorTextKind>( nVariant );
		if ( eTextKind == SIREditorTextKind::SearchField && strcmp( pszLabel, "Filter assets" ) == 0 && pContext->pBrowser != nullptr &&
			 pState->pszText != nullptr && pState->nTextCapacity > 0 ) {
			ImGui::InputTextWithHint( pszLabel, "Filter res:// entries", pState->pszText, pState->nTextCapacity );
			const SIREditorBrowserTabId tab = pContext->pBrowser->getActiveTab();
			static_cast<void>( pContext->pBrowser->setFilter( tab, SIRStringView::fromCString( pState->pszText, pState->nTextCapacity ) ) );
		} else if ( eTextKind == SIREditorTextKind::Multiline ) {
			ImGui::InputTextMultiline( pszLabel, pState->pszText, pState->nTextCapacity, ImVec2( -FLT_MIN, 0.0f ) );
		} else if ( eTextKind == SIREditorTextKind::Password ) {
			ImGui::InputText( pszLabel, pState->pszText, pState->nTextCapacity, ImGuiInputTextFlags_Password );
		} else {
			ImGui::InputText( pszLabel, pState->pszText, pState->nTextCapacity );
		}
		return true;
	}
	if ( eKind == SIREditorControlKind::Display ) {
		switch ( static_cast<SIREditorDisplayKind>( nVariant ) ) {
		case SIREditorDisplayKind::Separator:
			ImGui::Separator();
			break;
		case SIREditorDisplayKind::Spacer:
			ImGui::Spacing();
			break;
		case SIREditorDisplayKind::ProgressBar:
			ImGui::ProgressBar( pState->fProgress, ImVec2( -FLT_MIN, 0.0f ), pszLabel );
			break;
		case SIREditorDisplayKind::Spinner:
			ImGui::TextUnformatted( "Working..." );
			break;
		default:
			ImGui::TextUnformatted( pszLabel );
			break;
		}
		return true;
	}
	if ( eKind == SIREditorControlKind::Resource ) {
		ImGui::Text( "%s: %s", pszLabel, pState->pszText != nullptr ? pState->pszText : "(no resource selected)" );
		if ( ImGui::SmallButton( "Choose..." ) ) {
			pState->bValue = true;
		}
		ImGui::SameLine();
		ImGui::TextDisabled( "picker provider unavailable" );
		return true;
	}
	if ( eKind == SIREditorControlKind::Preview ) {
		ImGui::TextUnformatted( pszLabel );
		ImGui::TextDisabled( "Preview provider unavailable for this resource type." );
		return true;
	}
	if ( eKind == SIREditorControlKind::Code ) {
		if ( pState->pszText != nullptr && pState->nTextCapacity > 0 ) {
			ImGui::InputTextMultiline( pszLabel, pState->pszText, pState->nTextCapacity, ImVec2( -FLT_MIN, 0.0f ), ImGuiInputTextFlags_ReadOnly );
		} else {
			ImGui::TextDisabled( "%s: editor provider unavailable; fixture text is not attached.", pszLabel );
		}
		return true;
	}
	if ( eKind == SIREditorControlKind::Log ) {
		ImGui::TextUnformatted( pszLabel );
		ImGui::TextDisabled( "No log snapshot is connected." );
		return true;
	}
	if ( eKind == SIREditorControlKind::Collection ) {
		if ( nVariant == static_cast<uint32_t>( SIREditorCollectionKind::TreeView ) ||
			 nVariant == static_cast<uint32_t>( SIREditorCollectionKind::TreeNode ) ) {
			if ( ImGui::TreeNodeEx( pszLabel[0] == '\0' ? "Tree" : pszLabel, ImGuiTreeNodeFlags_SpanAvailWidth ) ) {
				ImGui::Selectable( "Fixture Item A" );
				ImGui::Selectable( "Fixture Item B" );
				ImGui::TreePop();
			}
		} else if ( nVariant == static_cast<uint32_t>( SIREditorCollectionKind::TableView ) ||
					nVariant == static_cast<uint32_t>( SIREditorCollectionKind::AssetGrid ) ) {
			ImGui::TextDisabled( "Fixture collection" );
			if ( ImGui::BeginTable( "FixtureCollection", 2, ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersInnerV ) ) {
				ImGui::TableSetupColumn( "Name" );
				ImGui::TableSetupColumn( "Value" );
				ImGui::TableHeadersRow();
				for ( uint32_t i = 0; i < 3; ++i ) {
					ImGui::TableNextRow();
					ImGui::TableNextColumn();
					ImGui::Selectable( i == 0 ? "Item A" : i == 1 ? "Item B" : "Item C", false, ImGuiSelectableFlags_SpanAllColumns );
					ImGui::TableNextColumn();
					ImGui::Text( "Fixture %u", i + 1 );
				}
				ImGui::EndTable();
			}
		} else {
			ImGui::TextDisabled( "Fixture collection: %s", pszLabel[0] == '\0' ? "items" : pszLabel );
			ImGui::Selectable( "Item A" );
			ImGui::Selectable( "Item B" );
			ImGui::Selectable( "Item C" );
		}
		return true;
	}
	if ( eKind == SIREditorControlKind::Plot ) {
		const SIREditorPlotKind ePlot = static_cast<SIREditorPlotKind>( nVariant );
		switch ( ePlot ) {
		case SIREditorPlotKind::LinePlot:
		case SIREditorPlotKind::FrameTime:
		case SIREditorPlotKind::MemoryUsage:
		case SIREditorPlotKind::Waveform:
		case SIREditorPlotKind::Spectrum:
		case SIREditorPlotKind::AttenuationCurve:
		case SIREditorPlotKind::ToneCurve: {
			const uint32_t nSampleCount = pState->nItemCount < 4 ? pState->nItemCount : 4;
			if ( nSampleCount == 0 ) {
				ImGui::TextDisabled( "%s: no samples", pszLabel[0] == '\0' ? "Plot" : pszLabel );
				break;
			}
			float samples[4] = { static_cast<float>( pState->fValues[0] ),
				static_cast<float>( pState->fValues[1] ),
				static_cast<float>( pState->fValues[2] ),
				static_cast<float>( pState->fValues[3] ) };
			ImGui::PlotLines( pszLabel[0] == '\0' ? "Plot" : pszLabel, samples, static_cast<int>( nSampleCount ) );
			break;
		}
		default:
			ImGui::TextDisabled( "%s: this plot mode has no renderer", pszLabel[0] == '\0' ? "Plot" : pszLabel );
			break;
		}
		return true;
	}
	if ( eKind == SIREditorControlKind::Graph ) {
		pContext->pDomains->graph();
		return true;
	}
	if ( eKind == SIREditorControlKind::Gizmo ) {
		pContext->pDomains->inspector( *pContext->pModel, pContext->pServices );
		return true;
	}
	if ( eKind == SIREditorControlKind::Timeline ) {
		ImGui::TextDisabled( "Fixture timeline" );
		float fTime = static_cast<float>( pState->fValues[0] );
		if ( ImGui::SliderFloat( "Frame", &fTime, 0.0f, 120.0f, "%.0f" ) ) {
			pState->fValues[0] = fTime;
		}
		ImGui::Button( "Keyframe A" );
		ImGui::SameLine();
		ImGui::Button( "Keyframe B" );
		return true;
	}
	ImGui::TextDisabled( "%s provider unavailable", pszLabel[0] == '\0' ? "Widget" : pszLabel );
	return false;
}

SIREditorImGuiShell::SIREditorImGuiShell( void ) noexcept
	: m_pUI( nullptr ),
	  m_pModel( nullptr ),
	  m_pBrowser( nullptr ),
	  m_bDockLayoutInitialized( false ),
	  m_bInitialized( false )
{
}

SIREditorImGuiShell::~SIREditorImGuiShell( void ) noexcept
{
	shutdown();
}

SIREditorImGuiShellResult SIREditorImGuiShell::initialize(
	SIREditorUI& ui,
	SIREditorDemoModel& model,
	SIREditorContentBrowserModel *pBrowser,
	const SIREditorImGuiDomainBindings *pDomains
) noexcept
{
	if ( m_bInitialized || !ui.isInitialized() || ImGui::GetCurrentContext() == nullptr ) {
		return SIREditorImGuiShellResult::InvalidArgument;
	}
	void *domainMemory = ImGui::MemAlloc( sizeof( SIREditorImGuiDomainPanels ) );
	if ( !domainMemory ) {
		return SIREditorImGuiShellResult::TreeFailure;
	}
	m_pDomains = new ( domainMemory ) SIREditorImGuiDomainPanels{};
	const uint64_t epoch = ui.getServices().isInitialized() ? ui.getServices().getCommands().getProjectEpoch() : 1;
	if ( !m_pDomains->initialize( pDomains, epoch ) ) {
		shutdown();
		return SIREditorImGuiShellResult::TreeFailure;
	}
	m_pUI = &ui;
	m_pModel = &model;
	m_pBrowser = pBrowser;
	if ( m_pBrowser != nullptr && m_pBrowser->getActiveTab() == SIREditorBrowserTabId{} ) {
		SIREditorBrowserTabId tab{};
		static_cast<void>( m_pBrowser->createTab( &tab ) );
	}
	model = { 1, SIREditorWorkspaceKind::TwoD, { 0.0f, 0.0f, 0.0f }, true };
	ImGuiIO& io = ImGui::GetIO();
	io.IniFilename = nullptr;
	io.ConfigFlags |= ImGuiConfigFlags_DockingEnable | ImGuiConfigFlags_NavEnableKeyboard;
	io.ConfigFlags &= ~ImGuiConfigFlags_ViewportsEnable;
	EditorThemes::Apply( EditorThemes::Preset::Godot4Classic );
	m_bDockLayoutInitialized = false;
	m_bInitialized = true;
	return SIREditorImGuiShellResult::Ok;
}

void SIREditorImGuiShell::draw( float fDeltaSeconds ) noexcept
{
	if ( !m_bInitialized || m_pUI == nullptr || m_pModel == nullptr ) {
		return;
	}
	SIREditorImGuiFrameContext context{};
	context.pModel = m_pModel;
	context.pShell = &m_pUI->getShell();
	context.pServices = m_pUI->getServices().isInitialized() ? &m_pUI->getServices() : nullptr;
	context.pBrowser = m_pBrowser;
	context.pDomains = m_pDomains;
	bool bOwnsServiceFrame = false;
	if ( context.pServices != nullptr && context.pServices->getFrameContext() == nullptr ) {
		uint32_t nSelectedCount = 0;
		uint64_t nSelectionRevision = 0;
		const SIREditorObjectKey *pSelected = context.pServices->getSelection().view( &nSelectedCount, &nSelectionRevision );
		SIREditorActionContext actionContext = { context.pServices->getCommands().getProjectEpoch(),
			nSelectionRevision,
			0,
			static_cast<uint32_t>( SIREditorCommandScope::Modal ),
			pSelected,
			nSelectedCount };
		bOwnsServiceFrame = context.pServices->beginFrame( actionContext ) == SIREditorServiceResult::Ok;
	}
	if ( !m_bDockLayoutInitialized ) {
		const ImGuiID nDockspaceId = static_cast<ImGuiID>( UINT64_C( 0x5349520000000004 ) );
		ImGui::DockBuilderRemoveNode( nDockspaceId );
		ImGui::DockBuilderAddNode( nDockspaceId, ImGuiDockNodeFlags_DockSpace );
		ImGui::DockBuilderSetNodeSize( nDockspaceId, ImGui::GetMainViewport()->Size );
		ImGuiID nCenter = nDockspaceId;
		ImGuiID nLeft = 0;
		ImGuiID nRight = 0;
		ImGuiID nBottom = 0;
		ImGui::DockBuilderSplitNode( nCenter, ImGuiDir_Left, 0.22f, &nLeft, &nCenter );
		ImGui::DockBuilderSplitNode( nCenter, ImGuiDir_Right, 0.26f, &nRight, &nCenter );
		ImGui::DockBuilderSplitNode( nCenter, ImGuiDir_Down, 0.24f, &nBottom, &nCenter );
		ImGui::DockBuilderDockWindow( "Scene###5349520000000005", nLeft );
		ImGui::DockBuilderDockWindow( "FileSystem###5349520000000006", nLeft );
		ImGui::DockBuilderDockWindow( "Viewport###5349520000000007", nCenter );
		ImGui::DockBuilderDockWindow( "Inspector###5349520000000008", nRight );
		ImGui::DockBuilderDockWindow( "Output###5349520000000009", nBottom );
		ImGui::DockBuilderDockWindow( "Search Results###534952000000000c", nBottom );
		ImGui::DockBuilderDockWindow( "Undo History###534952000000000d", nBottom );
		ImGui::DockBuilderDockWindow( "Notifications###534952000000000e", nBottom );
		ImGui::DockBuilderDockWindow( "Task Monitor###534952000000000f", nBottom );
		ImGui::DockBuilderDockWindow( "Asset Audit###5349520000000010", nRight );
		ImGui::DockBuilderDockWindow( "System Inspector###5349520000000011", nRight );
		ImGui::DockBuilderFinish( nDockspaceId );
		m_bDockLayoutInitialized = true;
	}
	SIREditorUIFrame frame = { &m_pUI->getTree(),
		fDeltaSeconds,
		true,
		&context,
		sirEditorImGuiPushId,
		sirEditorImGuiPopId,
		sirEditorImGuiPushDisabled,
		sirEditorImGuiPopDisabled,
		sirEditorImGuiBeginPanel,
		sirEditorImGuiEndPanel,
		sirEditorImGuiBeginScope,
		sirEditorImGuiEndScope,
		sirEditorImGuiBeginLayout,
		sirEditorImGuiDrawControl,
		sirEditorImGuiNextLayoutColumn };
	m_pUI->draw( frame );
	if ( bOwnsServiceFrame ) {
		context.pServices->endFrame();
	}
}

SIREditorBrowserResult SIREditorImGuiShell::takeBrowserScanRequest( SIREditorBrowserScanRequest *pRequest ) noexcept
{
	return m_pBrowser != nullptr ? m_pBrowser->takeScanRequest( pRequest ) : SIREditorBrowserResult::NotInitialized;
}

SIREditorBrowserResult SIREditorImGuiShell::acceptBrowserListing( const SIREditorBrowserListing& listing ) noexcept
{
	return m_pBrowser != nullptr ? m_pBrowser->acceptListing( listing ) : SIREditorBrowserResult::NotInitialized;
}

void SIREditorImGuiShell::shutdown( void ) noexcept
{
	if ( m_pDomains ) {
		m_pDomains->~SIREditorImGuiDomainPanels();
		ImGui::MemFree( m_pDomains );
		m_pDomains = nullptr;
	}
	m_pUI = nullptr;
	m_pModel = nullptr;
	m_pBrowser = nullptr;
	m_bDockLayoutInitialized = false;
	m_bInitialized = false;
}

SIREditorDemoModel& SIREditorImGuiShell::getDemoModel( void ) noexcept
{
	return *m_pModel;
}
