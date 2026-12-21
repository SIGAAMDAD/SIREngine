#include <Editor/ContentBrowser/SIREditorContentBrowserServices.h>

namespace
{
struct SIREditorBrowserScanContext
{
	const SIREditorBrowserScanRequest *pRequest{};
	SIREditorBrowserListing *pOutput{};
	bool bCapacityExceeded{};
};

bool sirBrowserScanVisit( SIRStringView name, const SIRVFSFileInfo *pInfo, void *pContext ) noexcept
{
	auto *pScan = static_cast<SIREditorBrowserScanContext *>( pContext );
	if ( pScan == nullptr || pScan->pRequest == nullptr || pScan->pOutput == nullptr || pInfo == nullptr )
		return false;
	if ( pScan->pOutput->Entries.size() >= pScan->pOutput->EntryCapacity ) {
		pScan->bCapacityExceeded = true;
		return false;
	}
	SIREditorBrowserEntry entry{};
	if ( pScan->pRequest->Directory.tryJoin( name, entry.Path ) != SIRVFSPathResult::VfsPathOk || entry.Path.getNamespace().equals( "res" ) == false ||
		 isProjectPrivatePath( entry.Path ) )
		return true;
	entry.Kind = pInfo->bSymlink	   ? SIREditorBrowserEntryKind::Symlink
				 : pInfo->bDirectory   ? SIREditorBrowserEntryKind::Directory
				 : pInfo->bRegularFile ? SIREditorBrowserEntryKind::File
									   : SIREditorBrowserEntryKind::Unknown;
	entry.bSymlink = pInfo->bSymlink;
	entry.SizeBytes = pInfo->nSizeBytes;
	entry.ModifiedNanoseconds = pInfo->nModifiedNanoseconds;
	if ( !pScan->pOutput->Entries.emplace_back( entry ) ) {
		pScan->bCapacityExceeded = true;
		return false;
	}
	return true;
}

bool sirBrowserMutationPath( const SIRVFSPath& path ) noexcept
{
	return path.isValid() && path.getNamespace().equals( "res" ) && !isProjectPrivatePath( path );
}
}

SIREditorBrowserResult SIREditorDirectoryScanner::scan(
	SIRVirtualFileSystem& vfs,
	const SIREditorBrowserScanRequest& request,
	SIREditorBrowserListing& output
) noexcept
{
	if ( request.Epoch == 0 || request.Request == 0 || request.Tab.Slot >= SIR_EDITOR_BROWSER_MAX_TABS || !request.Directory.isValid() ||
		 !request.Directory.getNamespace().equals( "res" ) || isProjectPrivatePath( request.Directory ) ||
		 output.EntryCapacity > SIR_EDITOR_BROWSER_MAX_ENTRIES )
		return SIREditorBrowserResult::InvalidArgument;
	output.Entries.clear();
	output.Epoch = request.Epoch;
	output.Request = request.Request;
	output.Tab = request.Tab;
	output.Directory = request.Directory;
	output.SymlinkMetadata = SIREditorBrowserCapability::Available;
	output.SymlinkTraversal = SIREditorBrowserCapability::Unknown;
	SIREditorBrowserScanContext context{ &request, &output, false };
	SIRFileResult result = SIRFileResult::FileInvalidArgument;
	SIRVFSFileInfo directoryInfo{};
	const SIRFileResult eQuery = vfs.query( request.Directory, &directoryInfo );
	if ( eQuery == SIRFileResult::FileOk && directoryInfo.bSymlink ) {
		SIRVFSLinkResolution resolution{};
		const SIRVFSResult eResolve = vfs.resolveLink( request.Directory, &resolution );
		if ( eResolve != SIRVFSResult::VfsOk || !resolution.bValid || !resolution.bDirectory || !resolution.LogicalPath.getNamespace().equals( "res" ) ||
			 !resolution.ResolvedPath.getNamespace().equals( "res" ) || isProjectPrivatePath( resolution.ResolvedPath ) ) {
			if ( eResolve == SIRVFSResult::VfsUnsupported )
				output.SymlinkTraversal = SIREditorBrowserCapability::Unavailable;
			output.Result = SIREditorBrowserResult::ListingFailed;
			return output.Result;
		}
		result = vfs.enumerateResolved( resolution, sirBrowserScanVisit, &context );
		if ( result == SIRFileResult::FileOk )
			output.SymlinkTraversal = SIREditorBrowserCapability::Available;
		else if ( result == SIRFileResult::FileUnsupported )
			output.SymlinkTraversal = SIREditorBrowserCapability::Unavailable;
	} else {
		result = vfs.enumerate( request.Directory, sirBrowserScanVisit, &context );
	}
	if ( context.bCapacityExceeded ) {
		output.Entries.clear();
		output.Result = SIREditorBrowserResult::EntryCapacityExceeded;
		return output.Result;
	}
	if ( result != SIRFileResult::FileOk ) {
		output.Entries.clear();
		output.Result = SIREditorBrowserResult::ListingFailed;
		return output.Result;
	}
	output.Result = SIREditorBrowserResult::Ok;
	return output.Result;
}

SIREditorBrowserResult SIREditorContentBrowserMutationService::execute(
	SIRVirtualFileSystem& vfs,
	const SIREditorBrowserMutationRequest& request,
	SIREditorBrowserMutationReceipt *pReceipt
) noexcept
{
	if ( pReceipt == nullptr || request.Epoch == 0 || request.Request == 0 || !sirBrowserMutationPath( request.Source ) )
		return SIREditorBrowserResult::InvalidArgument;
	pReceipt->Epoch = request.Epoch;
	pReceipt->Request = request.Request;
	SIRVFSResult result = SIRVFSResult::VfsInvalidArgument;
	switch ( request.Kind ) {
	case SIREditorBrowserMutationKind::CreateDirectory:
		result = vfs.createDirectory( request.Source, false );
		break;
	case SIREditorBrowserMutationKind::Delete:
		result = vfs.remove( request.Source );
		break;
	case SIREditorBrowserMutationKind::Rename:
		if ( !sirBrowserMutationPath( request.Destination ) || request.Source == request.Destination ) {
			pReceipt->Result = SIREditorBrowserResult::InvalidArgument;
			return pReceipt->Result;
		}
		result = vfs.rename( request.Source, request.Destination );
		break;
	}
	pReceipt->Result = result == SIRVFSResult::VfsOk ? SIREditorBrowserResult::Ok : SIREditorBrowserResult::UnsupportedMutation;
	return pReceipt->Result;
}
