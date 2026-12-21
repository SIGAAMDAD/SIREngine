#ifndef __SIR_EDITOR_CONTENT_BROWSER_SCANNER_H__
#define __SIR_EDITOR_CONTENT_BROWSER_SCANNER_H__

#include <Editor/ContentBrowser/SIREditorContentBrowserTypes.h>

// The host submits this bounded synchronous operation to its job scheduler.
// It must not be called from an interactive/UI frame.
class SIREditorDirectoryScanner final
{
public:
	[[nodiscard]] static SIREditorBrowserResult scan(
		SIRVirtualFileSystem& vfs,
		const SIREditorBrowserScanRequest& request,
		SIREditorBrowserListing& output
	) noexcept;
};

class SIREditorContentBrowserMutationService final
{
public:
	[[nodiscard]] static SIREditorBrowserResult execute(
		SIRVirtualFileSystem& vfs,
		const SIREditorBrowserMutationRequest& request,
		SIREditorBrowserMutationReceipt *pReceipt
	) noexcept;
};

#endif
