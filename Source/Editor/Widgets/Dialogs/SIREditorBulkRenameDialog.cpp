#include "SIREditorBulkRenameDialog.h"

#include <Editor/ContentBrowser/SIREditorContentBrowserModel.h>
#include <cstring>

SIREditorBulkRenameDialog::SIREditorBulkRenameDialog() noexcept
	: SIREditorBoundWidget( SIREditorControlKind::BulkRenameDialog, 0, "Bulk Rename", nullptr )
{
}

SIREditorBulkRenameResult SIREditorBulkRenameDialog::preview( const SIREditorContentBrowserModel& browser ) noexcept
{
	m_bPreviewAttempted = true;
	const SIREditorBrowserTabId tab = browser.getActiveTab();
	const SIRVFSPath *pDirectory = browser.getCurrentDirectory( tab );
	uint32_t nEntryCount = 0;
	const SIREditorBrowserEntry *pEntries = browser.getEntries( tab, &nEntryCount );
	uint32_t selected[SIR_EDITOR_BULK_RENAME_MAX_ITEMS]{};
	uint32_t nSelected = 0;
	for ( uint32_t i = 0; i < nEntryCount; ++i ) {
		if ( browser.isSelected( tab, pEntries[i].Path ) ) {
			if ( nSelected == SIR_EDITOR_BULK_RENAME_MAX_ITEMS ) {
				m_LastResult = SIREditorBulkRenameResult::CapacityExceeded;
				return m_LastResult;
			}
			selected[nSelected++] = i;
		}
	}
	SIREditorBulkRenameListing listing{};
	listing.Stamp = { browser.getProjectEpoch(), tab, browser.getListingRevision( tab ) };
	listing.Directory = pDirectory != nullptr ? *pDirectory : SIRVFSPath{};
	listing.pEntries = pEntries;
	listing.nEntryCount = nEntryCount;
	SIREditorBulkRenameRule rule{};
	rule.Find = SIRStringView::fromCString( m_Find, sizeof m_Find );
	rule.Replace = SIRStringView::fromCString( m_Replace, sizeof m_Replace );
	rule.Prefix = SIRStringView::fromCString( m_Prefix, sizeof m_Prefix );
	rule.Suffix = SIRStringView::fromCString( m_Suffix, sizeof m_Suffix );
	rule.bNumber = m_bNumber;
	rule.nStart = m_nStart > 0 ? static_cast<uint32_t>( m_nStart ) : 0;
	rule.nWidth = m_nWidth > 0 ? static_cast<uint32_t>( m_nWidth ) : 0;
	m_LastResult = m_Model.preview( listing, selected, nSelected, rule );
	return m_LastResult;
}

void SIREditorBulkRenameDialog::onDraw( SIREditorUIFrame& frame ) noexcept
{
	if ( frame.pfnDrawControl != nullptr ) {
		frame.pfnDrawControl( static_cast<uint32_t>( SIREditorControlKind::BulkRenameDialog ), 0, getKey(), this, &getState(), frame.pContext );
	}
}
