// SPDX-License-Identifier: MPL-2.0
// Guardless native procedure inventory. Include through SIRD3D12DeviceProcMethods.inl.
// Native D3D12 signatures derived from the Microsoft MIT-licensed d3d12.h
// bundled with SDL 3.4.22. DXGI swap-chain inventory retained from the D3D11 source.
// Each receiver is borrowed. Native lifetime, synchronization and error semantics apply.
// Optional interface guards check SDK declarations, not runtime capabilities.

// ID3D12Object
#if defined(__ID3D12Object_INTERFACE_DEFINED__)
SIR_D3D_PROC( getPrivateData, GetPrivateData, pNative, HRESULT,
    ( ID3D12Object *pNative, REFGUID guid, UINT *pDataSize, void *pData ),
    ( guid, pDataSize, pData ) )
SIR_D3D_PROC( getPrivateData, GetPrivateData, SIR_D3D12_NATIVE_DEVICE, HRESULT,
    ( REFGUID guid, UINT *pDataSize, void *pData ),
    ( guid, pDataSize, pData ) )
SIR_D3D_PROC( setPrivateData, SetPrivateData, pNative, HRESULT,
    ( ID3D12Object *pNative, REFGUID guid, UINT dataSize, const void *pData ),
    ( guid, dataSize, pData ) )
SIR_D3D_PROC( setPrivateData, SetPrivateData, SIR_D3D12_NATIVE_DEVICE, HRESULT,
    ( REFGUID guid, UINT dataSize, const void *pData ),
    ( guid, dataSize, pData ) )
SIR_D3D_PROC( setPrivateDataInterface, SetPrivateDataInterface, pNative, HRESULT,
    ( ID3D12Object *pNative, REFGUID guid, const IUnknown *pData ),
    ( guid, pData ) )
SIR_D3D_PROC( setPrivateDataInterface, SetPrivateDataInterface, SIR_D3D12_NATIVE_DEVICE, HRESULT,
    ( REFGUID guid, const IUnknown *pData ),
    ( guid, pData ) )
SIR_D3D_PROC( setName, SetName, pNative, HRESULT,
    ( ID3D12Object *pNative, LPCWSTR name ),
    ( name ) )
SIR_D3D_PROC( setName, SetName, SIR_D3D12_NATIVE_DEVICE, HRESULT,
    ( LPCWSTR name ),
    ( name ) )
#endif

// ID3D12DeviceChild
#if defined(__ID3D12DeviceChild_INTERFACE_DEFINED__)
SIR_D3D_PROC( getDevice, GetDevice, pNative, HRESULT,
    ( ID3D12DeviceChild *pNative, REFIID riid, void **ppvDevice ),
    ( riid, ppvDevice ) )
#endif

// ID3D12RootSignatureDeserializer
#if defined(__ID3D12RootSignatureDeserializer_INTERFACE_DEFINED__)
SIR_D3D_PROC( getRootSignatureDesc, GetRootSignatureDesc, pNative, const D3D12_ROOT_SIGNATURE_DESC *,
    ( ID3D12RootSignatureDeserializer *pNative ),
    () )
#endif

// ID3D12VersionedRootSignatureDeserializer
#if defined(__ID3D12VersionedRootSignatureDeserializer_INTERFACE_DEFINED__)
SIR_D3D_PROC( getRootSignatureDescAtVersion, GetRootSignatureDescAtVersion, pNative, HRESULT,
    ( ID3D12VersionedRootSignatureDeserializer *pNative, D3D_ROOT_SIGNATURE_VERSION convertToVersion, const D3D12_VERSIONED_ROOT_SIGNATURE_DESC **ppDesc ),
    ( convertToVersion, ppDesc ) )
SIR_D3D_PROC( getUnconvertedRootSignatureDesc, GetUnconvertedRootSignatureDesc, pNative, const D3D12_VERSIONED_ROOT_SIGNATURE_DESC *,
    ( ID3D12VersionedRootSignatureDeserializer *pNative ),
    () )
#endif

// ID3D12Heap
#if defined(__ID3D12Heap_INTERFACE_DEFINED__)
#if defined(_MSC_VER) || !defined(_WIN32)
SIR_D3D_PROC( getDesc, GetDesc, pNative, D3D12_HEAP_DESC,
    ( ID3D12Heap *pNative ),
    () )
#else
SIR_D3D_PROC( getDesc, GetDesc, pNative, D3D12_HEAP_DESC *,
    ( ID3D12Heap *pNative, D3D12_HEAP_DESC * retVal ),
    ( retVal ) )
#endif
#endif

// ID3D12Resource
#if defined(__ID3D12Resource_INTERFACE_DEFINED__)
SIR_D3D_PROC( map, Map, pNative, HRESULT,
    ( ID3D12Resource *pNative, UINT subresource, const D3D12_RANGE *pReadRange, void **ppData ),
    ( subresource, pReadRange, ppData ) )
SIR_D3D_PROC( unmap, Unmap, pNative, void,
    ( ID3D12Resource *pNative, UINT subresource, const D3D12_RANGE *pWrittenRange ),
    ( subresource, pWrittenRange ) )
#if defined(_MSC_VER) || !defined(_WIN32)
SIR_D3D_PROC( getDesc, GetDesc, pNative, D3D12_RESOURCE_DESC,
    ( ID3D12Resource *pNative ),
    () )
#else
SIR_D3D_PROC( getDesc, GetDesc, pNative, D3D12_RESOURCE_DESC *,
    ( ID3D12Resource *pNative, D3D12_RESOURCE_DESC * retVal ),
    ( retVal ) )
#endif
SIR_D3D_PROC( getGPUVirtualAddress, GetGPUVirtualAddress, pNative, D3D12_GPU_VIRTUAL_ADDRESS,
    ( ID3D12Resource *pNative ),
    () )
SIR_D3D_PROC( writeToSubresource, WriteToSubresource, pNative, HRESULT,
    ( ID3D12Resource *pNative, UINT dstSubresource, const D3D12_BOX *pDstBox, const void *pSrcData, UINT srcRowPitch, UINT srcDepthPitch ),
    ( dstSubresource, pDstBox, pSrcData, srcRowPitch, srcDepthPitch ) )
SIR_D3D_PROC( readFromSubresource, ReadFromSubresource, pNative, HRESULT,
    ( ID3D12Resource *pNative, void *pDstData, UINT dstRowPitch, UINT dstDepthPitch, UINT srcSubresource, const D3D12_BOX *pSrcBox ),
    ( pDstData, dstRowPitch, dstDepthPitch, srcSubresource, pSrcBox ) )
SIR_D3D_PROC( getHeapProperties, GetHeapProperties, pNative, HRESULT,
    ( ID3D12Resource *pNative, D3D12_HEAP_PROPERTIES *pHeapProperties, D3D12_HEAP_FLAGS *pHeapFlags ),
    ( pHeapProperties, pHeapFlags ) )
#endif

// ID3D12CommandAllocator
#if defined(__ID3D12CommandAllocator_INTERFACE_DEFINED__)
SIR_D3D_PROC( reset, Reset, pNative, HRESULT,
    ( ID3D12CommandAllocator *pNative ),
    () )
#endif

// ID3D12Fence
#if defined(__ID3D12Fence_INTERFACE_DEFINED__)
SIR_D3D_PROC( getCompletedValue, GetCompletedValue, pNative, UINT64,
    ( ID3D12Fence *pNative ),
    () )
SIR_D3D_PROC( setEventOnCompletion, SetEventOnCompletion, pNative, HRESULT,
    ( ID3D12Fence *pNative, UINT64 value, HANDLE hEvent ),
    ( value, hEvent ) )
SIR_D3D_PROC( signal, Signal, pNative, HRESULT,
    ( ID3D12Fence *pNative, UINT64 value ),
    ( value ) )
#endif

// ID3D12Fence1
#if defined(__ID3D12Fence1_INTERFACE_DEFINED__)
SIR_D3D_PROC( getCreationFlags, GetCreationFlags, pNative, D3D12_FENCE_FLAGS,
    ( ID3D12Fence1 *pNative ),
    () )
#endif

// ID3D12PipelineState
#if defined(__ID3D12PipelineState_INTERFACE_DEFINED__)
SIR_D3D_PROC( getCachedBlob, GetCachedBlob, pNative, HRESULT,
    ( ID3D12PipelineState *pNative, ID3DBlob **ppBlob ),
    ( ppBlob ) )
#endif

// ID3D12DescriptorHeap
#if defined(__ID3D12DescriptorHeap_INTERFACE_DEFINED__)
#if defined(_MSC_VER) || !defined(_WIN32)
SIR_D3D_PROC( getDesc, GetDesc, pNative, D3D12_DESCRIPTOR_HEAP_DESC,
    ( ID3D12DescriptorHeap *pNative ),
    () )
#else
SIR_D3D_PROC( getDesc, GetDesc, pNative, D3D12_DESCRIPTOR_HEAP_DESC *,
    ( ID3D12DescriptorHeap *pNative, D3D12_DESCRIPTOR_HEAP_DESC * retVal ),
    ( retVal ) )
#endif
#if defined(_MSC_VER) || !defined(_WIN32)
SIR_D3D_PROC( getCPUDescriptorHandleForHeapStart, GetCPUDescriptorHandleForHeapStart, pNative, D3D12_CPU_DESCRIPTOR_HANDLE,
    ( ID3D12DescriptorHeap *pNative ),
    () )
#else
SIR_D3D_PROC( getCPUDescriptorHandleForHeapStart, GetCPUDescriptorHandleForHeapStart, pNative, D3D12_CPU_DESCRIPTOR_HANDLE *,
    ( ID3D12DescriptorHeap *pNative, D3D12_CPU_DESCRIPTOR_HANDLE * retVal ),
    ( retVal ) )
#endif
#if defined(_MSC_VER) || !defined(_WIN32)
SIR_D3D_PROC( getGPUDescriptorHandleForHeapStart, GetGPUDescriptorHandleForHeapStart, pNative, D3D12_GPU_DESCRIPTOR_HANDLE,
    ( ID3D12DescriptorHeap *pNative ),
    () )
#else
SIR_D3D_PROC( getGPUDescriptorHandleForHeapStart, GetGPUDescriptorHandleForHeapStart, pNative, D3D12_GPU_DESCRIPTOR_HANDLE *,
    ( ID3D12DescriptorHeap *pNative, D3D12_GPU_DESCRIPTOR_HANDLE * retVal ),
    ( retVal ) )
#endif
#endif

// ID3D12CommandList
#if defined(__ID3D12CommandList_INTERFACE_DEFINED__)
SIR_D3D_PROC( getType, GetType, pNative, D3D12_COMMAND_LIST_TYPE,
    ( ID3D12CommandList *pNative ),
    () )
#if defined(SIR_D3D12_NATIVE_COMMAND_LIST)
SIR_D3D_PROC( getType, GetType, SIR_D3D12_NATIVE_COMMAND_LIST, D3D12_COMMAND_LIST_TYPE,
    ( void ),
    () )
#endif
#endif

// ID3D12GraphicsCommandList
#if defined(__ID3D12GraphicsCommandList_INTERFACE_DEFINED__)
SIR_D3D_PROC( close, Close, pNative, HRESULT,
    ( ID3D12GraphicsCommandList *pNative ),
    () )
#if defined(SIR_D3D12_NATIVE_COMMAND_LIST)
SIR_D3D_PROC( close, Close, SIR_D3D12_NATIVE_COMMAND_LIST, HRESULT,
    ( void ),
    () )
#endif
SIR_D3D_PROC( reset, Reset, pNative, HRESULT,
    ( ID3D12GraphicsCommandList *pNative, ID3D12CommandAllocator *pAllocator, ID3D12PipelineState *pInitialState ),
    ( pAllocator, pInitialState ) )
#if defined(SIR_D3D12_NATIVE_COMMAND_LIST)
SIR_D3D_PROC( reset, Reset, SIR_D3D12_NATIVE_COMMAND_LIST, HRESULT,
    ( ID3D12CommandAllocator *pAllocator, ID3D12PipelineState *pInitialState ),
    ( pAllocator, pInitialState ) )
#endif
SIR_D3D_PROC( clearState, ClearState, pNative, void,
    ( ID3D12GraphicsCommandList *pNative, ID3D12PipelineState *pPipelineState ),
    ( pPipelineState ) )
#if defined(SIR_D3D12_NATIVE_COMMAND_LIST)
SIR_D3D_PROC( clearState, ClearState, SIR_D3D12_NATIVE_COMMAND_LIST, void,
    ( ID3D12PipelineState *pPipelineState ),
    ( pPipelineState ) )
#endif
SIR_D3D_PROC( drawInstanced, DrawInstanced, pNative, void,
    ( ID3D12GraphicsCommandList *pNative, UINT vertexCountPerInstance, UINT instanceCount, UINT startVertexLocation, UINT startInstanceLocation ),
    ( vertexCountPerInstance, instanceCount, startVertexLocation, startInstanceLocation ) )
#if defined(SIR_D3D12_NATIVE_COMMAND_LIST)
SIR_D3D_PROC( drawInstanced, DrawInstanced, SIR_D3D12_NATIVE_COMMAND_LIST, void,
    ( UINT vertexCountPerInstance, UINT instanceCount, UINT startVertexLocation, UINT startInstanceLocation ),
    ( vertexCountPerInstance, instanceCount, startVertexLocation, startInstanceLocation ) )
#endif
SIR_D3D_PROC( drawIndexedInstanced, DrawIndexedInstanced, pNative, void,
    ( ID3D12GraphicsCommandList *pNative, UINT indexCountPerInstance, UINT instanceCount, UINT startIndexLocation, INT baseVertexLocation, UINT startInstanceLocation ),
    ( indexCountPerInstance, instanceCount, startIndexLocation, baseVertexLocation, startInstanceLocation ) )
#if defined(SIR_D3D12_NATIVE_COMMAND_LIST)
SIR_D3D_PROC( drawIndexedInstanced, DrawIndexedInstanced, SIR_D3D12_NATIVE_COMMAND_LIST, void,
    ( UINT indexCountPerInstance, UINT instanceCount, UINT startIndexLocation, INT baseVertexLocation, UINT startInstanceLocation ),
    ( indexCountPerInstance, instanceCount, startIndexLocation, baseVertexLocation, startInstanceLocation ) )
#endif
SIR_D3D_PROC( dispatch, Dispatch, pNative, void,
    ( ID3D12GraphicsCommandList *pNative, UINT threadGroupCountX, UINT threadGroupCountY, UINT threadGroupCountZ ),
    ( threadGroupCountX, threadGroupCountY, threadGroupCountZ ) )
#if defined(SIR_D3D12_NATIVE_COMMAND_LIST)
SIR_D3D_PROC( dispatch, Dispatch, SIR_D3D12_NATIVE_COMMAND_LIST, void,
    ( UINT threadGroupCountX, UINT threadGroupCountY, UINT threadGroupCountZ ),
    ( threadGroupCountX, threadGroupCountY, threadGroupCountZ ) )
#endif
SIR_D3D_PROC( copyBufferRegion, CopyBufferRegion, pNative, void,
    ( ID3D12GraphicsCommandList *pNative, ID3D12Resource *pDstBuffer, UINT64 dstOffset, ID3D12Resource *pSrcBuffer, UINT64 srcOffset, UINT64 numBytes ),
    ( pDstBuffer, dstOffset, pSrcBuffer, srcOffset, numBytes ) )
#if defined(SIR_D3D12_NATIVE_COMMAND_LIST)
SIR_D3D_PROC( copyBufferRegion, CopyBufferRegion, SIR_D3D12_NATIVE_COMMAND_LIST, void,
    ( ID3D12Resource *pDstBuffer, UINT64 dstOffset, ID3D12Resource *pSrcBuffer, UINT64 srcOffset, UINT64 numBytes ),
    ( pDstBuffer, dstOffset, pSrcBuffer, srcOffset, numBytes ) )
#endif
SIR_D3D_PROC( copyTextureRegion, CopyTextureRegion, pNative, void,
    ( ID3D12GraphicsCommandList *pNative, const D3D12_TEXTURE_COPY_LOCATION *pDst, UINT dstX, UINT dstY, UINT dstZ, const D3D12_TEXTURE_COPY_LOCATION *pSrc, const D3D12_BOX *pSrcBox ),
    ( pDst, dstX, dstY, dstZ, pSrc, pSrcBox ) )
#if defined(SIR_D3D12_NATIVE_COMMAND_LIST)
SIR_D3D_PROC( copyTextureRegion, CopyTextureRegion, SIR_D3D12_NATIVE_COMMAND_LIST, void,
    ( const D3D12_TEXTURE_COPY_LOCATION *pDst, UINT dstX, UINT dstY, UINT dstZ, const D3D12_TEXTURE_COPY_LOCATION *pSrc, const D3D12_BOX *pSrcBox ),
    ( pDst, dstX, dstY, dstZ, pSrc, pSrcBox ) )
#endif
SIR_D3D_PROC( copyResource, CopyResource, pNative, void,
    ( ID3D12GraphicsCommandList *pNative, ID3D12Resource *pDstResource, ID3D12Resource *pSrcResource ),
    ( pDstResource, pSrcResource ) )
#if defined(SIR_D3D12_NATIVE_COMMAND_LIST)
SIR_D3D_PROC( copyResource, CopyResource, SIR_D3D12_NATIVE_COMMAND_LIST, void,
    ( ID3D12Resource *pDstResource, ID3D12Resource *pSrcResource ),
    ( pDstResource, pSrcResource ) )
#endif
SIR_D3D_PROC( copyTiles, CopyTiles, pNative, void,
    ( ID3D12GraphicsCommandList *pNative, ID3D12Resource *pTiledResource, const D3D12_TILED_RESOURCE_COORDINATE *pTileRegionStartCoordinate, const D3D12_TILE_REGION_SIZE *pTileRegionSize, ID3D12Resource *pBuffer, UINT64 bufferStartOffsetInBytes, D3D12_TILE_COPY_FLAGS flags ),
    ( pTiledResource, pTileRegionStartCoordinate, pTileRegionSize, pBuffer, bufferStartOffsetInBytes, flags ) )
#if defined(SIR_D3D12_NATIVE_COMMAND_LIST)
SIR_D3D_PROC( copyTiles, CopyTiles, SIR_D3D12_NATIVE_COMMAND_LIST, void,
    ( ID3D12Resource *pTiledResource, const D3D12_TILED_RESOURCE_COORDINATE *pTileRegionStartCoordinate, const D3D12_TILE_REGION_SIZE *pTileRegionSize, ID3D12Resource *pBuffer, UINT64 bufferStartOffsetInBytes, D3D12_TILE_COPY_FLAGS flags ),
    ( pTiledResource, pTileRegionStartCoordinate, pTileRegionSize, pBuffer, bufferStartOffsetInBytes, flags ) )
#endif
SIR_D3D_PROC( resolveSubresource, ResolveSubresource, pNative, void,
    ( ID3D12GraphicsCommandList *pNative, ID3D12Resource *pDstResource, UINT dstSubresource, ID3D12Resource *pSrcResource, UINT srcSubresource, DXGI_FORMAT format ),
    ( pDstResource, dstSubresource, pSrcResource, srcSubresource, format ) )
#if defined(SIR_D3D12_NATIVE_COMMAND_LIST)
SIR_D3D_PROC( resolveSubresource, ResolveSubresource, SIR_D3D12_NATIVE_COMMAND_LIST, void,
    ( ID3D12Resource *pDstResource, UINT dstSubresource, ID3D12Resource *pSrcResource, UINT srcSubresource, DXGI_FORMAT format ),
    ( pDstResource, dstSubresource, pSrcResource, srcSubresource, format ) )
#endif
SIR_D3D_PROC( iaSetPrimitiveTopology, IASetPrimitiveTopology, pNative, void,
    ( ID3D12GraphicsCommandList *pNative, D3D12_PRIMITIVE_TOPOLOGY primitiveTopology ),
    ( primitiveTopology ) )
#if defined(SIR_D3D12_NATIVE_COMMAND_LIST)
SIR_D3D_PROC( iaSetPrimitiveTopology, IASetPrimitiveTopology, SIR_D3D12_NATIVE_COMMAND_LIST, void,
    ( D3D12_PRIMITIVE_TOPOLOGY primitiveTopology ),
    ( primitiveTopology ) )
#endif
SIR_D3D_PROC( rsSetViewports, RSSetViewports, pNative, void,
    ( ID3D12GraphicsCommandList *pNative, UINT numViewports, const D3D12_VIEWPORT *pViewports ),
    ( numViewports, pViewports ) )
#if defined(SIR_D3D12_NATIVE_COMMAND_LIST)
SIR_D3D_PROC( rsSetViewports, RSSetViewports, SIR_D3D12_NATIVE_COMMAND_LIST, void,
    ( UINT numViewports, const D3D12_VIEWPORT *pViewports ),
    ( numViewports, pViewports ) )
#endif
SIR_D3D_PROC( rsSetScissorRects, RSSetScissorRects, pNative, void,
    ( ID3D12GraphicsCommandList *pNative, UINT numRects, const D3D12_RECT *pRects ),
    ( numRects, pRects ) )
#if defined(SIR_D3D12_NATIVE_COMMAND_LIST)
SIR_D3D_PROC( rsSetScissorRects, RSSetScissorRects, SIR_D3D12_NATIVE_COMMAND_LIST, void,
    ( UINT numRects, const D3D12_RECT *pRects ),
    ( numRects, pRects ) )
#endif
SIR_D3D_PROC( omSetBlendFactor, OMSetBlendFactor, pNative, void,
    ( ID3D12GraphicsCommandList *pNative, const FLOAT blendFactor[4] ),
    ( blendFactor ) )
#if defined(SIR_D3D12_NATIVE_COMMAND_LIST)
SIR_D3D_PROC( omSetBlendFactor, OMSetBlendFactor, SIR_D3D12_NATIVE_COMMAND_LIST, void,
    ( const FLOAT blendFactor[4] ),
    ( blendFactor ) )
#endif
SIR_D3D_PROC( omSetStencilRef, OMSetStencilRef, pNative, void,
    ( ID3D12GraphicsCommandList *pNative, UINT stencilRef ),
    ( stencilRef ) )
#if defined(SIR_D3D12_NATIVE_COMMAND_LIST)
SIR_D3D_PROC( omSetStencilRef, OMSetStencilRef, SIR_D3D12_NATIVE_COMMAND_LIST, void,
    ( UINT stencilRef ),
    ( stencilRef ) )
#endif
SIR_D3D_PROC( setPipelineState, SetPipelineState, pNative, void,
    ( ID3D12GraphicsCommandList *pNative, ID3D12PipelineState *pPipelineState ),
    ( pPipelineState ) )
#if defined(SIR_D3D12_NATIVE_COMMAND_LIST)
SIR_D3D_PROC( setPipelineState, SetPipelineState, SIR_D3D12_NATIVE_COMMAND_LIST, void,
    ( ID3D12PipelineState *pPipelineState ),
    ( pPipelineState ) )
#endif
SIR_D3D_PROC( resourceBarrier, ResourceBarrier, pNative, void,
    ( ID3D12GraphicsCommandList *pNative, UINT numBarriers, const D3D12_RESOURCE_BARRIER *pBarriers ),
    ( numBarriers, pBarriers ) )
#if defined(SIR_D3D12_NATIVE_COMMAND_LIST)
SIR_D3D_PROC( resourceBarrier, ResourceBarrier, SIR_D3D12_NATIVE_COMMAND_LIST, void,
    ( UINT numBarriers, const D3D12_RESOURCE_BARRIER *pBarriers ),
    ( numBarriers, pBarriers ) )
#endif
SIR_D3D_PROC( executeBundle, ExecuteBundle, pNative, void,
    ( ID3D12GraphicsCommandList *pNative, ID3D12GraphicsCommandList *pCommandList ),
    ( pCommandList ) )
#if defined(SIR_D3D12_NATIVE_COMMAND_LIST)
SIR_D3D_PROC( executeBundle, ExecuteBundle, SIR_D3D12_NATIVE_COMMAND_LIST, void,
    ( ID3D12GraphicsCommandList *pCommandList ),
    ( pCommandList ) )
#endif
SIR_D3D_PROC( setDescriptorHeaps, SetDescriptorHeaps, pNative, void,
    ( ID3D12GraphicsCommandList *pNative, UINT numDescriptorHeaps, ID3D12DescriptorHeap *const *ppDescriptorHeaps ),
    ( numDescriptorHeaps, ppDescriptorHeaps ) )
#if defined(SIR_D3D12_NATIVE_COMMAND_LIST)
SIR_D3D_PROC( setDescriptorHeaps, SetDescriptorHeaps, SIR_D3D12_NATIVE_COMMAND_LIST, void,
    ( UINT numDescriptorHeaps, ID3D12DescriptorHeap *const *ppDescriptorHeaps ),
    ( numDescriptorHeaps, ppDescriptorHeaps ) )
#endif
SIR_D3D_PROC( setComputeRootSignature, SetComputeRootSignature, pNative, void,
    ( ID3D12GraphicsCommandList *pNative, ID3D12RootSignature *pRootSignature ),
    ( pRootSignature ) )
#if defined(SIR_D3D12_NATIVE_COMMAND_LIST)
SIR_D3D_PROC( setComputeRootSignature, SetComputeRootSignature, SIR_D3D12_NATIVE_COMMAND_LIST, void,
    ( ID3D12RootSignature *pRootSignature ),
    ( pRootSignature ) )
#endif
SIR_D3D_PROC( setGraphicsRootSignature, SetGraphicsRootSignature, pNative, void,
    ( ID3D12GraphicsCommandList *pNative, ID3D12RootSignature *pRootSignature ),
    ( pRootSignature ) )
#if defined(SIR_D3D12_NATIVE_COMMAND_LIST)
SIR_D3D_PROC( setGraphicsRootSignature, SetGraphicsRootSignature, SIR_D3D12_NATIVE_COMMAND_LIST, void,
    ( ID3D12RootSignature *pRootSignature ),
    ( pRootSignature ) )
#endif
SIR_D3D_PROC( setComputeRootDescriptorTable, SetComputeRootDescriptorTable, pNative, void,
    ( ID3D12GraphicsCommandList *pNative, UINT rootParameterIndex, D3D12_GPU_DESCRIPTOR_HANDLE baseDescriptor ),
    ( rootParameterIndex, baseDescriptor ) )
#if defined(SIR_D3D12_NATIVE_COMMAND_LIST)
SIR_D3D_PROC( setComputeRootDescriptorTable, SetComputeRootDescriptorTable, SIR_D3D12_NATIVE_COMMAND_LIST, void,
    ( UINT rootParameterIndex, D3D12_GPU_DESCRIPTOR_HANDLE baseDescriptor ),
    ( rootParameterIndex, baseDescriptor ) )
#endif
SIR_D3D_PROC( setGraphicsRootDescriptorTable, SetGraphicsRootDescriptorTable, pNative, void,
    ( ID3D12GraphicsCommandList *pNative, UINT rootParameterIndex, D3D12_GPU_DESCRIPTOR_HANDLE baseDescriptor ),
    ( rootParameterIndex, baseDescriptor ) )
#if defined(SIR_D3D12_NATIVE_COMMAND_LIST)
SIR_D3D_PROC( setGraphicsRootDescriptorTable, SetGraphicsRootDescriptorTable, SIR_D3D12_NATIVE_COMMAND_LIST, void,
    ( UINT rootParameterIndex, D3D12_GPU_DESCRIPTOR_HANDLE baseDescriptor ),
    ( rootParameterIndex, baseDescriptor ) )
#endif
SIR_D3D_PROC( setComputeRoot32BitConstant, SetComputeRoot32BitConstant, pNative, void,
    ( ID3D12GraphicsCommandList *pNative, UINT rootParameterIndex, UINT srcData, UINT destOffsetIn32BitValues ),
    ( rootParameterIndex, srcData, destOffsetIn32BitValues ) )
#if defined(SIR_D3D12_NATIVE_COMMAND_LIST)
SIR_D3D_PROC( setComputeRoot32BitConstant, SetComputeRoot32BitConstant, SIR_D3D12_NATIVE_COMMAND_LIST, void,
    ( UINT rootParameterIndex, UINT srcData, UINT destOffsetIn32BitValues ),
    ( rootParameterIndex, srcData, destOffsetIn32BitValues ) )
#endif
SIR_D3D_PROC( setGraphicsRoot32BitConstant, SetGraphicsRoot32BitConstant, pNative, void,
    ( ID3D12GraphicsCommandList *pNative, UINT rootParameterIndex, UINT srcData, UINT destOffsetIn32BitValues ),
    ( rootParameterIndex, srcData, destOffsetIn32BitValues ) )
#if defined(SIR_D3D12_NATIVE_COMMAND_LIST)
SIR_D3D_PROC( setGraphicsRoot32BitConstant, SetGraphicsRoot32BitConstant, SIR_D3D12_NATIVE_COMMAND_LIST, void,
    ( UINT rootParameterIndex, UINT srcData, UINT destOffsetIn32BitValues ),
    ( rootParameterIndex, srcData, destOffsetIn32BitValues ) )
#endif
SIR_D3D_PROC( setComputeRoot32BitConstants, SetComputeRoot32BitConstants, pNative, void,
    ( ID3D12GraphicsCommandList *pNative, UINT rootParameterIndex, UINT num32BitValuesToSet, const void *pSrcData, UINT destOffsetIn32BitValues ),
    ( rootParameterIndex, num32BitValuesToSet, pSrcData, destOffsetIn32BitValues ) )
#if defined(SIR_D3D12_NATIVE_COMMAND_LIST)
SIR_D3D_PROC( setComputeRoot32BitConstants, SetComputeRoot32BitConstants, SIR_D3D12_NATIVE_COMMAND_LIST, void,
    ( UINT rootParameterIndex, UINT num32BitValuesToSet, const void *pSrcData, UINT destOffsetIn32BitValues ),
    ( rootParameterIndex, num32BitValuesToSet, pSrcData, destOffsetIn32BitValues ) )
#endif
SIR_D3D_PROC( setGraphicsRoot32BitConstants, SetGraphicsRoot32BitConstants, pNative, void,
    ( ID3D12GraphicsCommandList *pNative, UINT rootParameterIndex, UINT num32BitValuesToSet, const void *pSrcData, UINT destOffsetIn32BitValues ),
    ( rootParameterIndex, num32BitValuesToSet, pSrcData, destOffsetIn32BitValues ) )
#if defined(SIR_D3D12_NATIVE_COMMAND_LIST)
SIR_D3D_PROC( setGraphicsRoot32BitConstants, SetGraphicsRoot32BitConstants, SIR_D3D12_NATIVE_COMMAND_LIST, void,
    ( UINT rootParameterIndex, UINT num32BitValuesToSet, const void *pSrcData, UINT destOffsetIn32BitValues ),
    ( rootParameterIndex, num32BitValuesToSet, pSrcData, destOffsetIn32BitValues ) )
#endif
SIR_D3D_PROC( setComputeRootConstantBufferView, SetComputeRootConstantBufferView, pNative, void,
    ( ID3D12GraphicsCommandList *pNative, UINT rootParameterIndex, D3D12_GPU_VIRTUAL_ADDRESS bufferLocation ),
    ( rootParameterIndex, bufferLocation ) )
#if defined(SIR_D3D12_NATIVE_COMMAND_LIST)
SIR_D3D_PROC( setComputeRootConstantBufferView, SetComputeRootConstantBufferView, SIR_D3D12_NATIVE_COMMAND_LIST, void,
    ( UINT rootParameterIndex, D3D12_GPU_VIRTUAL_ADDRESS bufferLocation ),
    ( rootParameterIndex, bufferLocation ) )
#endif
SIR_D3D_PROC( setGraphicsRootConstantBufferView, SetGraphicsRootConstantBufferView, pNative, void,
    ( ID3D12GraphicsCommandList *pNative, UINT rootParameterIndex, D3D12_GPU_VIRTUAL_ADDRESS bufferLocation ),
    ( rootParameterIndex, bufferLocation ) )
#if defined(SIR_D3D12_NATIVE_COMMAND_LIST)
SIR_D3D_PROC( setGraphicsRootConstantBufferView, SetGraphicsRootConstantBufferView, SIR_D3D12_NATIVE_COMMAND_LIST, void,
    ( UINT rootParameterIndex, D3D12_GPU_VIRTUAL_ADDRESS bufferLocation ),
    ( rootParameterIndex, bufferLocation ) )
#endif
SIR_D3D_PROC( setComputeRootShaderResourceView, SetComputeRootShaderResourceView, pNative, void,
    ( ID3D12GraphicsCommandList *pNative, UINT rootParameterIndex, D3D12_GPU_VIRTUAL_ADDRESS bufferLocation ),
    ( rootParameterIndex, bufferLocation ) )
#if defined(SIR_D3D12_NATIVE_COMMAND_LIST)
SIR_D3D_PROC( setComputeRootShaderResourceView, SetComputeRootShaderResourceView, SIR_D3D12_NATIVE_COMMAND_LIST, void,
    ( UINT rootParameterIndex, D3D12_GPU_VIRTUAL_ADDRESS bufferLocation ),
    ( rootParameterIndex, bufferLocation ) )
#endif
SIR_D3D_PROC( setGraphicsRootShaderResourceView, SetGraphicsRootShaderResourceView, pNative, void,
    ( ID3D12GraphicsCommandList *pNative, UINT rootParameterIndex, D3D12_GPU_VIRTUAL_ADDRESS bufferLocation ),
    ( rootParameterIndex, bufferLocation ) )
#if defined(SIR_D3D12_NATIVE_COMMAND_LIST)
SIR_D3D_PROC( setGraphicsRootShaderResourceView, SetGraphicsRootShaderResourceView, SIR_D3D12_NATIVE_COMMAND_LIST, void,
    ( UINT rootParameterIndex, D3D12_GPU_VIRTUAL_ADDRESS bufferLocation ),
    ( rootParameterIndex, bufferLocation ) )
#endif
SIR_D3D_PROC( setComputeRootUnorderedAccessView, SetComputeRootUnorderedAccessView, pNative, void,
    ( ID3D12GraphicsCommandList *pNative, UINT rootParameterIndex, D3D12_GPU_VIRTUAL_ADDRESS bufferLocation ),
    ( rootParameterIndex, bufferLocation ) )
#if defined(SIR_D3D12_NATIVE_COMMAND_LIST)
SIR_D3D_PROC( setComputeRootUnorderedAccessView, SetComputeRootUnorderedAccessView, SIR_D3D12_NATIVE_COMMAND_LIST, void,
    ( UINT rootParameterIndex, D3D12_GPU_VIRTUAL_ADDRESS bufferLocation ),
    ( rootParameterIndex, bufferLocation ) )
#endif
SIR_D3D_PROC( setGraphicsRootUnorderedAccessView, SetGraphicsRootUnorderedAccessView, pNative, void,
    ( ID3D12GraphicsCommandList *pNative, UINT rootParameterIndex, D3D12_GPU_VIRTUAL_ADDRESS bufferLocation ),
    ( rootParameterIndex, bufferLocation ) )
#if defined(SIR_D3D12_NATIVE_COMMAND_LIST)
SIR_D3D_PROC( setGraphicsRootUnorderedAccessView, SetGraphicsRootUnorderedAccessView, SIR_D3D12_NATIVE_COMMAND_LIST, void,
    ( UINT rootParameterIndex, D3D12_GPU_VIRTUAL_ADDRESS bufferLocation ),
    ( rootParameterIndex, bufferLocation ) )
#endif
SIR_D3D_PROC( iaSetIndexBuffer, IASetIndexBuffer, pNative, void,
    ( ID3D12GraphicsCommandList *pNative, const D3D12_INDEX_BUFFER_VIEW *pView ),
    ( pView ) )
#if defined(SIR_D3D12_NATIVE_COMMAND_LIST)
SIR_D3D_PROC( iaSetIndexBuffer, IASetIndexBuffer, SIR_D3D12_NATIVE_COMMAND_LIST, void,
    ( const D3D12_INDEX_BUFFER_VIEW *pView ),
    ( pView ) )
#endif
SIR_D3D_PROC( iaSetVertexBuffers, IASetVertexBuffers, pNative, void,
    ( ID3D12GraphicsCommandList *pNative, UINT startSlot, UINT numViews, const D3D12_VERTEX_BUFFER_VIEW *pViews ),
    ( startSlot, numViews, pViews ) )
#if defined(SIR_D3D12_NATIVE_COMMAND_LIST)
SIR_D3D_PROC( iaSetVertexBuffers, IASetVertexBuffers, SIR_D3D12_NATIVE_COMMAND_LIST, void,
    ( UINT startSlot, UINT numViews, const D3D12_VERTEX_BUFFER_VIEW *pViews ),
    ( startSlot, numViews, pViews ) )
#endif
SIR_D3D_PROC( soSetTargets, SOSetTargets, pNative, void,
    ( ID3D12GraphicsCommandList *pNative, UINT startSlot, UINT numViews, const D3D12_STREAM_OUTPUT_BUFFER_VIEW *pViews ),
    ( startSlot, numViews, pViews ) )
#if defined(SIR_D3D12_NATIVE_COMMAND_LIST)
SIR_D3D_PROC( soSetTargets, SOSetTargets, SIR_D3D12_NATIVE_COMMAND_LIST, void,
    ( UINT startSlot, UINT numViews, const D3D12_STREAM_OUTPUT_BUFFER_VIEW *pViews ),
    ( startSlot, numViews, pViews ) )
#endif
SIR_D3D_PROC( omSetRenderTargets, OMSetRenderTargets, pNative, void,
    ( ID3D12GraphicsCommandList *pNative, UINT numRenderTargetDescriptors, const D3D12_CPU_DESCRIPTOR_HANDLE *pRenderTargetDescriptors, BOOL rTsSingleHandleToDescriptorRange, const D3D12_CPU_DESCRIPTOR_HANDLE *pDepthStencilDescriptor ),
    ( numRenderTargetDescriptors, pRenderTargetDescriptors, rTsSingleHandleToDescriptorRange, pDepthStencilDescriptor ) )
#if defined(SIR_D3D12_NATIVE_COMMAND_LIST)
SIR_D3D_PROC( omSetRenderTargets, OMSetRenderTargets, SIR_D3D12_NATIVE_COMMAND_LIST, void,
    ( UINT numRenderTargetDescriptors, const D3D12_CPU_DESCRIPTOR_HANDLE *pRenderTargetDescriptors, BOOL rTsSingleHandleToDescriptorRange, const D3D12_CPU_DESCRIPTOR_HANDLE *pDepthStencilDescriptor ),
    ( numRenderTargetDescriptors, pRenderTargetDescriptors, rTsSingleHandleToDescriptorRange, pDepthStencilDescriptor ) )
#endif
SIR_D3D_PROC( clearDepthStencilView, ClearDepthStencilView, pNative, void,
    ( ID3D12GraphicsCommandList *pNative, D3D12_CPU_DESCRIPTOR_HANDLE depthStencilView, D3D12_CLEAR_FLAGS clearFlags, FLOAT depth, UINT8 stencil, UINT numRects, const D3D12_RECT *pRects ),
    ( depthStencilView, clearFlags, depth, stencil, numRects, pRects ) )
#if defined(SIR_D3D12_NATIVE_COMMAND_LIST)
SIR_D3D_PROC( clearDepthStencilView, ClearDepthStencilView, SIR_D3D12_NATIVE_COMMAND_LIST, void,
    ( D3D12_CPU_DESCRIPTOR_HANDLE depthStencilView, D3D12_CLEAR_FLAGS clearFlags, FLOAT depth, UINT8 stencil, UINT numRects, const D3D12_RECT *pRects ),
    ( depthStencilView, clearFlags, depth, stencil, numRects, pRects ) )
#endif
SIR_D3D_PROC( clearRenderTargetView, ClearRenderTargetView, pNative, void,
    ( ID3D12GraphicsCommandList *pNative, D3D12_CPU_DESCRIPTOR_HANDLE renderTargetView, const FLOAT colorRGBA[4], UINT numRects, const D3D12_RECT *pRects ),
    ( renderTargetView, colorRGBA, numRects, pRects ) )
#if defined(SIR_D3D12_NATIVE_COMMAND_LIST)
SIR_D3D_PROC( clearRenderTargetView, ClearRenderTargetView, SIR_D3D12_NATIVE_COMMAND_LIST, void,
    ( D3D12_CPU_DESCRIPTOR_HANDLE renderTargetView, const FLOAT colorRGBA[4], UINT numRects, const D3D12_RECT *pRects ),
    ( renderTargetView, colorRGBA, numRects, pRects ) )
#endif
SIR_D3D_PROC( clearUnorderedAccessViewUint, ClearUnorderedAccessViewUint, pNative, void,
    ( ID3D12GraphicsCommandList *pNative, D3D12_GPU_DESCRIPTOR_HANDLE viewGPUHandleInCurrentHeap, D3D12_CPU_DESCRIPTOR_HANDLE viewCPUHandle, ID3D12Resource *pResource, const UINT values[4], UINT numRects, const D3D12_RECT *pRects ),
    ( viewGPUHandleInCurrentHeap, viewCPUHandle, pResource, values, numRects, pRects ) )
#if defined(SIR_D3D12_NATIVE_COMMAND_LIST)
SIR_D3D_PROC( clearUnorderedAccessViewUint, ClearUnorderedAccessViewUint, SIR_D3D12_NATIVE_COMMAND_LIST, void,
    ( D3D12_GPU_DESCRIPTOR_HANDLE viewGPUHandleInCurrentHeap, D3D12_CPU_DESCRIPTOR_HANDLE viewCPUHandle, ID3D12Resource *pResource, const UINT values[4], UINT numRects, const D3D12_RECT *pRects ),
    ( viewGPUHandleInCurrentHeap, viewCPUHandle, pResource, values, numRects, pRects ) )
#endif
SIR_D3D_PROC( clearUnorderedAccessViewFloat, ClearUnorderedAccessViewFloat, pNative, void,
    ( ID3D12GraphicsCommandList *pNative, D3D12_GPU_DESCRIPTOR_HANDLE viewGPUHandleInCurrentHeap, D3D12_CPU_DESCRIPTOR_HANDLE viewCPUHandle, ID3D12Resource *pResource, const FLOAT values[4], UINT numRects, const D3D12_RECT *pRects ),
    ( viewGPUHandleInCurrentHeap, viewCPUHandle, pResource, values, numRects, pRects ) )
#if defined(SIR_D3D12_NATIVE_COMMAND_LIST)
SIR_D3D_PROC( clearUnorderedAccessViewFloat, ClearUnorderedAccessViewFloat, SIR_D3D12_NATIVE_COMMAND_LIST, void,
    ( D3D12_GPU_DESCRIPTOR_HANDLE viewGPUHandleInCurrentHeap, D3D12_CPU_DESCRIPTOR_HANDLE viewCPUHandle, ID3D12Resource *pResource, const FLOAT values[4], UINT numRects, const D3D12_RECT *pRects ),
    ( viewGPUHandleInCurrentHeap, viewCPUHandle, pResource, values, numRects, pRects ) )
#endif
SIR_D3D_PROC( discardResource, DiscardResource, pNative, void,
    ( ID3D12GraphicsCommandList *pNative, ID3D12Resource *pResource, const D3D12_DISCARD_REGION *pRegion ),
    ( pResource, pRegion ) )
#if defined(SIR_D3D12_NATIVE_COMMAND_LIST)
SIR_D3D_PROC( discardResource, DiscardResource, SIR_D3D12_NATIVE_COMMAND_LIST, void,
    ( ID3D12Resource *pResource, const D3D12_DISCARD_REGION *pRegion ),
    ( pResource, pRegion ) )
#endif
SIR_D3D_PROC( beginQuery, BeginQuery, pNative, void,
    ( ID3D12GraphicsCommandList *pNative, ID3D12QueryHeap *pQueryHeap, D3D12_QUERY_TYPE type, UINT index ),
    ( pQueryHeap, type, index ) )
#if defined(SIR_D3D12_NATIVE_COMMAND_LIST)
SIR_D3D_PROC( beginQuery, BeginQuery, SIR_D3D12_NATIVE_COMMAND_LIST, void,
    ( ID3D12QueryHeap *pQueryHeap, D3D12_QUERY_TYPE type, UINT index ),
    ( pQueryHeap, type, index ) )
#endif
SIR_D3D_PROC( endQuery, EndQuery, pNative, void,
    ( ID3D12GraphicsCommandList *pNative, ID3D12QueryHeap *pQueryHeap, D3D12_QUERY_TYPE type, UINT index ),
    ( pQueryHeap, type, index ) )
#if defined(SIR_D3D12_NATIVE_COMMAND_LIST)
SIR_D3D_PROC( endQuery, EndQuery, SIR_D3D12_NATIVE_COMMAND_LIST, void,
    ( ID3D12QueryHeap *pQueryHeap, D3D12_QUERY_TYPE type, UINT index ),
    ( pQueryHeap, type, index ) )
#endif
SIR_D3D_PROC( resolveQueryData, ResolveQueryData, pNative, void,
    ( ID3D12GraphicsCommandList *pNative, ID3D12QueryHeap *pQueryHeap, D3D12_QUERY_TYPE type, UINT startIndex, UINT numQueries, ID3D12Resource *pDestinationBuffer, UINT64 alignedDestinationBufferOffset ),
    ( pQueryHeap, type, startIndex, numQueries, pDestinationBuffer, alignedDestinationBufferOffset ) )
#if defined(SIR_D3D12_NATIVE_COMMAND_LIST)
SIR_D3D_PROC( resolveQueryData, ResolveQueryData, SIR_D3D12_NATIVE_COMMAND_LIST, void,
    ( ID3D12QueryHeap *pQueryHeap, D3D12_QUERY_TYPE type, UINT startIndex, UINT numQueries, ID3D12Resource *pDestinationBuffer, UINT64 alignedDestinationBufferOffset ),
    ( pQueryHeap, type, startIndex, numQueries, pDestinationBuffer, alignedDestinationBufferOffset ) )
#endif
SIR_D3D_PROC( setPredication, SetPredication, pNative, void,
    ( ID3D12GraphicsCommandList *pNative, ID3D12Resource *pBuffer, UINT64 alignedBufferOffset, D3D12_PREDICATION_OP operation ),
    ( pBuffer, alignedBufferOffset, operation ) )
#if defined(SIR_D3D12_NATIVE_COMMAND_LIST)
SIR_D3D_PROC( setPredication, SetPredication, SIR_D3D12_NATIVE_COMMAND_LIST, void,
    ( ID3D12Resource *pBuffer, UINT64 alignedBufferOffset, D3D12_PREDICATION_OP operation ),
    ( pBuffer, alignedBufferOffset, operation ) )
#endif
SIR_D3D_PROC( setMarker, SetMarker, pNative, void,
    ( ID3D12GraphicsCommandList *pNative, UINT metadata, const void *pData, UINT size ),
    ( metadata, pData, size ) )
#if defined(SIR_D3D12_NATIVE_COMMAND_LIST)
SIR_D3D_PROC( setMarker, SetMarker, SIR_D3D12_NATIVE_COMMAND_LIST, void,
    ( UINT metadata, const void *pData, UINT size ),
    ( metadata, pData, size ) )
#endif
SIR_D3D_PROC( beginEvent, BeginEvent, pNative, void,
    ( ID3D12GraphicsCommandList *pNative, UINT metadata, const void *pData, UINT size ),
    ( metadata, pData, size ) )
#if defined(SIR_D3D12_NATIVE_COMMAND_LIST)
SIR_D3D_PROC( beginEvent, BeginEvent, SIR_D3D12_NATIVE_COMMAND_LIST, void,
    ( UINT metadata, const void *pData, UINT size ),
    ( metadata, pData, size ) )
#endif
SIR_D3D_PROC( endEvent, EndEvent, pNative, void,
    ( ID3D12GraphicsCommandList *pNative ),
    () )
#if defined(SIR_D3D12_NATIVE_COMMAND_LIST)
SIR_D3D_PROC( endEvent, EndEvent, SIR_D3D12_NATIVE_COMMAND_LIST, void,
    ( void ),
    () )
#endif
SIR_D3D_PROC( executeIndirect, ExecuteIndirect, pNative, void,
    ( ID3D12GraphicsCommandList *pNative, ID3D12CommandSignature *pCommandSignature, UINT maxCommandCount, ID3D12Resource *pArgumentBuffer, UINT64 argumentBufferOffset, ID3D12Resource *pCountBuffer, UINT64 countBufferOffset ),
    ( pCommandSignature, maxCommandCount, pArgumentBuffer, argumentBufferOffset, pCountBuffer, countBufferOffset ) )
#if defined(SIR_D3D12_NATIVE_COMMAND_LIST)
SIR_D3D_PROC( executeIndirect, ExecuteIndirect, SIR_D3D12_NATIVE_COMMAND_LIST, void,
    ( ID3D12CommandSignature *pCommandSignature, UINT maxCommandCount, ID3D12Resource *pArgumentBuffer, UINT64 argumentBufferOffset, ID3D12Resource *pCountBuffer, UINT64 countBufferOffset ),
    ( pCommandSignature, maxCommandCount, pArgumentBuffer, argumentBufferOffset, pCountBuffer, countBufferOffset ) )
#endif
#endif

// ID3D12GraphicsCommandList1
#if defined(__ID3D12GraphicsCommandList1_INTERFACE_DEFINED__)
SIR_D3D_PROC( atomicCopyBufferUINT, AtomicCopyBufferUINT, pNative, void,
    ( ID3D12GraphicsCommandList1 *pNative, ID3D12Resource *pDstBuffer, UINT64 dstOffset, ID3D12Resource *pSrcBuffer, UINT64 srcOffset, UINT dependencies, ID3D12Resource *const *ppDependentResources, const D3D12_SUBRESOURCE_RANGE_UINT64 *pDependentSubresourceRanges ),
    ( pDstBuffer, dstOffset, pSrcBuffer, srcOffset, dependencies, ppDependentResources, pDependentSubresourceRanges ) )
SIR_D3D_PROC( atomicCopyBufferUINT64, AtomicCopyBufferUINT64, pNative, void,
    ( ID3D12GraphicsCommandList1 *pNative, ID3D12Resource *pDstBuffer, UINT64 dstOffset, ID3D12Resource *pSrcBuffer, UINT64 srcOffset, UINT dependencies, ID3D12Resource *const *ppDependentResources, const D3D12_SUBRESOURCE_RANGE_UINT64 *pDependentSubresourceRanges ),
    ( pDstBuffer, dstOffset, pSrcBuffer, srcOffset, dependencies, ppDependentResources, pDependentSubresourceRanges ) )
SIR_D3D_PROC( omSetDepthBounds, OMSetDepthBounds, pNative, void,
    ( ID3D12GraphicsCommandList1 *pNative, FLOAT min, FLOAT max ),
    ( min, max ) )
SIR_D3D_PROC( setSamplePositions, SetSamplePositions, pNative, void,
    ( ID3D12GraphicsCommandList1 *pNative, UINT numSamplesPerPixel, UINT numPixels, D3D12_SAMPLE_POSITION *pSamplePositions ),
    ( numSamplesPerPixel, numPixels, pSamplePositions ) )
SIR_D3D_PROC( resolveSubresourceRegion, ResolveSubresourceRegion, pNative, void,
    ( ID3D12GraphicsCommandList1 *pNative, ID3D12Resource *pDstResource, UINT dstSubresource, UINT dstX, UINT dstY, ID3D12Resource *pSrcResource, UINT srcSubresource, D3D12_RECT *pSrcRect, DXGI_FORMAT format, D3D12_RESOLVE_MODE resolveMode ),
    ( pDstResource, dstSubresource, dstX, dstY, pSrcResource, srcSubresource, pSrcRect, format, resolveMode ) )
SIR_D3D_PROC( setViewInstanceMask, SetViewInstanceMask, pNative, void,
    ( ID3D12GraphicsCommandList1 *pNative, UINT mask ),
    ( mask ) )
#endif

// ID3D12GraphicsCommandList2
#if defined(__ID3D12GraphicsCommandList2_INTERFACE_DEFINED__)
SIR_D3D_PROC( writeBufferImmediate, WriteBufferImmediate, pNative, void,
    ( ID3D12GraphicsCommandList2 *pNative, UINT count, const D3D12_WRITEBUFFERIMMEDIATE_PARAMETER *pParams, const D3D12_WRITEBUFFERIMMEDIATE_MODE *pModes ),
    ( count, pParams, pModes ) )
#endif

// ID3D12CommandQueue
#if defined(__ID3D12CommandQueue_INTERFACE_DEFINED__)
SIR_D3D_PROC( updateTileMappings, UpdateTileMappings, pNative, void,
    ( ID3D12CommandQueue *pNative, ID3D12Resource *pResource, UINT numResourceRegions, const D3D12_TILED_RESOURCE_COORDINATE *pResourceRegionStartCoordinates, const D3D12_TILE_REGION_SIZE *pResourceRegionSizes, ID3D12Heap *pHeap, UINT numRanges, const D3D12_TILE_RANGE_FLAGS *pRangeFlags, const UINT *pHeapRangeStartOffsets, const UINT *pRangeTileCounts, D3D12_TILE_MAPPING_FLAGS flags ),
    ( pResource, numResourceRegions, pResourceRegionStartCoordinates, pResourceRegionSizes, pHeap, numRanges, pRangeFlags, pHeapRangeStartOffsets, pRangeTileCounts, flags ) )
SIR_D3D_PROC( copyTileMappings, CopyTileMappings, pNative, void,
    ( ID3D12CommandQueue *pNative, ID3D12Resource *pDstResource, const D3D12_TILED_RESOURCE_COORDINATE *pDstRegionStartCoordinate, ID3D12Resource *pSrcResource, const D3D12_TILED_RESOURCE_COORDINATE *pSrcRegionStartCoordinate, const D3D12_TILE_REGION_SIZE *pRegionSize, D3D12_TILE_MAPPING_FLAGS flags ),
    ( pDstResource, pDstRegionStartCoordinate, pSrcResource, pSrcRegionStartCoordinate, pRegionSize, flags ) )
SIR_D3D_PROC( executeCommandLists, ExecuteCommandLists, pNative, void,
    ( ID3D12CommandQueue *pNative, UINT numCommandLists, ID3D12CommandList *const *ppCommandLists ),
    ( numCommandLists, ppCommandLists ) )
SIR_D3D_PROC( setMarker, SetMarker, pNative, void,
    ( ID3D12CommandQueue *pNative, UINT metadata, const void *pData, UINT size ),
    ( metadata, pData, size ) )
SIR_D3D_PROC( beginEvent, BeginEvent, pNative, void,
    ( ID3D12CommandQueue *pNative, UINT metadata, const void *pData, UINT size ),
    ( metadata, pData, size ) )
SIR_D3D_PROC( endEvent, EndEvent, pNative, void,
    ( ID3D12CommandQueue *pNative ),
    () )
SIR_D3D_PROC( signal, Signal, pNative, HRESULT,
    ( ID3D12CommandQueue *pNative, ID3D12Fence *pFence, UINT64 value ),
    ( pFence, value ) )
SIR_D3D_PROC( wait, Wait, pNative, HRESULT,
    ( ID3D12CommandQueue *pNative, ID3D12Fence *pFence, UINT64 value ),
    ( pFence, value ) )
SIR_D3D_PROC( getTimestampFrequency, GetTimestampFrequency, pNative, HRESULT,
    ( ID3D12CommandQueue *pNative, UINT64 *pFrequency ),
    ( pFrequency ) )
SIR_D3D_PROC( getClockCalibration, GetClockCalibration, pNative, HRESULT,
    ( ID3D12CommandQueue *pNative, UINT64 *pGpuTimestamp, UINT64 *pCpuTimestamp ),
    ( pGpuTimestamp, pCpuTimestamp ) )
#if defined(_MSC_VER) || !defined(_WIN32)
SIR_D3D_PROC( getDesc, GetDesc, pNative, D3D12_COMMAND_QUEUE_DESC,
    ( ID3D12CommandQueue *pNative ),
    () )
#else
SIR_D3D_PROC( getDesc, GetDesc, pNative, D3D12_COMMAND_QUEUE_DESC *,
    ( ID3D12CommandQueue *pNative, D3D12_COMMAND_QUEUE_DESC * retVal ),
    ( retVal ) )
#endif
#endif

// ID3D12Device
#if defined(__ID3D12Device_INTERFACE_DEFINED__)
SIR_D3D_PROC( getNodeCount, GetNodeCount, pNative, UINT,
    ( ID3D12Device *pNative ),
    () )
SIR_D3D_PROC( getNodeCount, GetNodeCount, SIR_D3D12_NATIVE_DEVICE, UINT,
    ( void ),
    () )
SIR_D3D_PROC( createCommandQueue, CreateCommandQueue, pNative, HRESULT,
    ( ID3D12Device *pNative, const D3D12_COMMAND_QUEUE_DESC *pDesc, REFIID riid, void **ppCommandQueue ),
    ( pDesc, riid, ppCommandQueue ) )
SIR_D3D_PROC( createCommandQueue, CreateCommandQueue, SIR_D3D12_NATIVE_DEVICE, HRESULT,
    ( const D3D12_COMMAND_QUEUE_DESC *pDesc, REFIID riid, void **ppCommandQueue ),
    ( pDesc, riid, ppCommandQueue ) )
SIR_D3D_PROC( createCommandAllocator, CreateCommandAllocator, pNative, HRESULT,
    ( ID3D12Device *pNative, D3D12_COMMAND_LIST_TYPE type, REFIID riid, void **ppCommandAllocator ),
    ( type, riid, ppCommandAllocator ) )
SIR_D3D_PROC( createCommandAllocator, CreateCommandAllocator, SIR_D3D12_NATIVE_DEVICE, HRESULT,
    ( D3D12_COMMAND_LIST_TYPE type, REFIID riid, void **ppCommandAllocator ),
    ( type, riid, ppCommandAllocator ) )
SIR_D3D_PROC( createGraphicsPipelineState, CreateGraphicsPipelineState, pNative, HRESULT,
    ( ID3D12Device *pNative, const D3D12_GRAPHICS_PIPELINE_STATE_DESC *pDesc, REFIID riid, void **ppPipelineState ),
    ( pDesc, riid, ppPipelineState ) )
SIR_D3D_PROC( createGraphicsPipelineState, CreateGraphicsPipelineState, SIR_D3D12_NATIVE_DEVICE, HRESULT,
    ( const D3D12_GRAPHICS_PIPELINE_STATE_DESC *pDesc, REFIID riid, void **ppPipelineState ),
    ( pDesc, riid, ppPipelineState ) )
SIR_D3D_PROC( createComputePipelineState, CreateComputePipelineState, pNative, HRESULT,
    ( ID3D12Device *pNative, const D3D12_COMPUTE_PIPELINE_STATE_DESC *pDesc, REFIID riid, void **ppPipelineState ),
    ( pDesc, riid, ppPipelineState ) )
SIR_D3D_PROC( createComputePipelineState, CreateComputePipelineState, SIR_D3D12_NATIVE_DEVICE, HRESULT,
    ( const D3D12_COMPUTE_PIPELINE_STATE_DESC *pDesc, REFIID riid, void **ppPipelineState ),
    ( pDesc, riid, ppPipelineState ) )
SIR_D3D_PROC( createCommandList, CreateCommandList, pNative, HRESULT,
    ( ID3D12Device *pNative, UINT nodeMask, D3D12_COMMAND_LIST_TYPE type, ID3D12CommandAllocator *pCommandAllocator, ID3D12PipelineState *pInitialState, REFIID riid, void **ppCommandList ),
    ( nodeMask, type, pCommandAllocator, pInitialState, riid, ppCommandList ) )
SIR_D3D_PROC( createCommandList, CreateCommandList, SIR_D3D12_NATIVE_DEVICE, HRESULT,
    ( UINT nodeMask, D3D12_COMMAND_LIST_TYPE type, ID3D12CommandAllocator *pCommandAllocator, ID3D12PipelineState *pInitialState, REFIID riid, void **ppCommandList ),
    ( nodeMask, type, pCommandAllocator, pInitialState, riid, ppCommandList ) )
SIR_D3D_PROC( checkFeatureSupport, CheckFeatureSupport, pNative, HRESULT,
    ( ID3D12Device *pNative, D3D12_FEATURE feature, void *pFeatureSupportData, UINT featureSupportDataSize ),
    ( feature, pFeatureSupportData, featureSupportDataSize ) )
SIR_D3D_PROC( checkFeatureSupport, CheckFeatureSupport, SIR_D3D12_NATIVE_DEVICE, HRESULT,
    ( D3D12_FEATURE feature, void *pFeatureSupportData, UINT featureSupportDataSize ),
    ( feature, pFeatureSupportData, featureSupportDataSize ) )
SIR_D3D_PROC( createDescriptorHeap, CreateDescriptorHeap, pNative, HRESULT,
    ( ID3D12Device *pNative, const D3D12_DESCRIPTOR_HEAP_DESC *pDescriptorHeapDesc, REFIID riid, void **ppvHeap ),
    ( pDescriptorHeapDesc, riid, ppvHeap ) )
SIR_D3D_PROC( createDescriptorHeap, CreateDescriptorHeap, SIR_D3D12_NATIVE_DEVICE, HRESULT,
    ( const D3D12_DESCRIPTOR_HEAP_DESC *pDescriptorHeapDesc, REFIID riid, void **ppvHeap ),
    ( pDescriptorHeapDesc, riid, ppvHeap ) )
SIR_D3D_PROC( getDescriptorHandleIncrementSize, GetDescriptorHandleIncrementSize, pNative, UINT,
    ( ID3D12Device *pNative, D3D12_DESCRIPTOR_HEAP_TYPE descriptorHeapType ),
    ( descriptorHeapType ) )
SIR_D3D_PROC( getDescriptorHandleIncrementSize, GetDescriptorHandleIncrementSize, SIR_D3D12_NATIVE_DEVICE, UINT,
    ( D3D12_DESCRIPTOR_HEAP_TYPE descriptorHeapType ),
    ( descriptorHeapType ) )
SIR_D3D_PROC( createRootSignature, CreateRootSignature, pNative, HRESULT,
    ( ID3D12Device *pNative, UINT nodeMask, const void *pBlobWithRootSignature, SIZE_T blobLengthInBytes, REFIID riid, void **ppvRootSignature ),
    ( nodeMask, pBlobWithRootSignature, blobLengthInBytes, riid, ppvRootSignature ) )
SIR_D3D_PROC( createRootSignature, CreateRootSignature, SIR_D3D12_NATIVE_DEVICE, HRESULT,
    ( UINT nodeMask, const void *pBlobWithRootSignature, SIZE_T blobLengthInBytes, REFIID riid, void **ppvRootSignature ),
    ( nodeMask, pBlobWithRootSignature, blobLengthInBytes, riid, ppvRootSignature ) )
SIR_D3D_PROC( createConstantBufferView, CreateConstantBufferView, pNative, void,
    ( ID3D12Device *pNative, const D3D12_CONSTANT_BUFFER_VIEW_DESC *pDesc, D3D12_CPU_DESCRIPTOR_HANDLE destDescriptor ),
    ( pDesc, destDescriptor ) )
SIR_D3D_PROC( createConstantBufferView, CreateConstantBufferView, SIR_D3D12_NATIVE_DEVICE, void,
    ( const D3D12_CONSTANT_BUFFER_VIEW_DESC *pDesc, D3D12_CPU_DESCRIPTOR_HANDLE destDescriptor ),
    ( pDesc, destDescriptor ) )
SIR_D3D_PROC( createShaderResourceView, CreateShaderResourceView, pNative, void,
    ( ID3D12Device *pNative, ID3D12Resource *pResource, const D3D12_SHADER_RESOURCE_VIEW_DESC *pDesc, D3D12_CPU_DESCRIPTOR_HANDLE destDescriptor ),
    ( pResource, pDesc, destDescriptor ) )
SIR_D3D_PROC( createShaderResourceView, CreateShaderResourceView, SIR_D3D12_NATIVE_DEVICE, void,
    ( ID3D12Resource *pResource, const D3D12_SHADER_RESOURCE_VIEW_DESC *pDesc, D3D12_CPU_DESCRIPTOR_HANDLE destDescriptor ),
    ( pResource, pDesc, destDescriptor ) )
SIR_D3D_PROC( createUnorderedAccessView, CreateUnorderedAccessView, pNative, void,
    ( ID3D12Device *pNative, ID3D12Resource *pResource, ID3D12Resource *pCounterResource, const D3D12_UNORDERED_ACCESS_VIEW_DESC *pDesc, D3D12_CPU_DESCRIPTOR_HANDLE destDescriptor ),
    ( pResource, pCounterResource, pDesc, destDescriptor ) )
SIR_D3D_PROC( createUnorderedAccessView, CreateUnorderedAccessView, SIR_D3D12_NATIVE_DEVICE, void,
    ( ID3D12Resource *pResource, ID3D12Resource *pCounterResource, const D3D12_UNORDERED_ACCESS_VIEW_DESC *pDesc, D3D12_CPU_DESCRIPTOR_HANDLE destDescriptor ),
    ( pResource, pCounterResource, pDesc, destDescriptor ) )
SIR_D3D_PROC( createRenderTargetView, CreateRenderTargetView, pNative, void,
    ( ID3D12Device *pNative, ID3D12Resource *pResource, const D3D12_RENDER_TARGET_VIEW_DESC *pDesc, D3D12_CPU_DESCRIPTOR_HANDLE destDescriptor ),
    ( pResource, pDesc, destDescriptor ) )
SIR_D3D_PROC( createRenderTargetView, CreateRenderTargetView, SIR_D3D12_NATIVE_DEVICE, void,
    ( ID3D12Resource *pResource, const D3D12_RENDER_TARGET_VIEW_DESC *pDesc, D3D12_CPU_DESCRIPTOR_HANDLE destDescriptor ),
    ( pResource, pDesc, destDescriptor ) )
SIR_D3D_PROC( createDepthStencilView, CreateDepthStencilView, pNative, void,
    ( ID3D12Device *pNative, ID3D12Resource *pResource, const D3D12_DEPTH_STENCIL_VIEW_DESC *pDesc, D3D12_CPU_DESCRIPTOR_HANDLE destDescriptor ),
    ( pResource, pDesc, destDescriptor ) )
SIR_D3D_PROC( createDepthStencilView, CreateDepthStencilView, SIR_D3D12_NATIVE_DEVICE, void,
    ( ID3D12Resource *pResource, const D3D12_DEPTH_STENCIL_VIEW_DESC *pDesc, D3D12_CPU_DESCRIPTOR_HANDLE destDescriptor ),
    ( pResource, pDesc, destDescriptor ) )
SIR_D3D_PROC( createSampler, CreateSampler, pNative, void,
    ( ID3D12Device *pNative, const D3D12_SAMPLER_DESC *pDesc, D3D12_CPU_DESCRIPTOR_HANDLE destDescriptor ),
    ( pDesc, destDescriptor ) )
SIR_D3D_PROC( createSampler, CreateSampler, SIR_D3D12_NATIVE_DEVICE, void,
    ( const D3D12_SAMPLER_DESC *pDesc, D3D12_CPU_DESCRIPTOR_HANDLE destDescriptor ),
    ( pDesc, destDescriptor ) )
SIR_D3D_PROC( copyDescriptors, CopyDescriptors, pNative, void,
    ( ID3D12Device *pNative, UINT numDestDescriptorRanges, const D3D12_CPU_DESCRIPTOR_HANDLE *pDestDescriptorRangeStarts, const UINT *pDestDescriptorRangeSizes, UINT numSrcDescriptorRanges, const D3D12_CPU_DESCRIPTOR_HANDLE *pSrcDescriptorRangeStarts, const UINT *pSrcDescriptorRangeSizes, D3D12_DESCRIPTOR_HEAP_TYPE descriptorHeapsType ),
    ( numDestDescriptorRanges, pDestDescriptorRangeStarts, pDestDescriptorRangeSizes, numSrcDescriptorRanges, pSrcDescriptorRangeStarts, pSrcDescriptorRangeSizes, descriptorHeapsType ) )
SIR_D3D_PROC( copyDescriptors, CopyDescriptors, SIR_D3D12_NATIVE_DEVICE, void,
    ( UINT numDestDescriptorRanges, const D3D12_CPU_DESCRIPTOR_HANDLE *pDestDescriptorRangeStarts, const UINT *pDestDescriptorRangeSizes, UINT numSrcDescriptorRanges, const D3D12_CPU_DESCRIPTOR_HANDLE *pSrcDescriptorRangeStarts, const UINT *pSrcDescriptorRangeSizes, D3D12_DESCRIPTOR_HEAP_TYPE descriptorHeapsType ),
    ( numDestDescriptorRanges, pDestDescriptorRangeStarts, pDestDescriptorRangeSizes, numSrcDescriptorRanges, pSrcDescriptorRangeStarts, pSrcDescriptorRangeSizes, descriptorHeapsType ) )
SIR_D3D_PROC( copyDescriptorsSimple, CopyDescriptorsSimple, pNative, void,
    ( ID3D12Device *pNative, UINT numDescriptors, D3D12_CPU_DESCRIPTOR_HANDLE destDescriptorRangeStart, D3D12_CPU_DESCRIPTOR_HANDLE srcDescriptorRangeStart, D3D12_DESCRIPTOR_HEAP_TYPE descriptorHeapsType ),
    ( numDescriptors, destDescriptorRangeStart, srcDescriptorRangeStart, descriptorHeapsType ) )
SIR_D3D_PROC( copyDescriptorsSimple, CopyDescriptorsSimple, SIR_D3D12_NATIVE_DEVICE, void,
    ( UINT numDescriptors, D3D12_CPU_DESCRIPTOR_HANDLE destDescriptorRangeStart, D3D12_CPU_DESCRIPTOR_HANDLE srcDescriptorRangeStart, D3D12_DESCRIPTOR_HEAP_TYPE descriptorHeapsType ),
    ( numDescriptors, destDescriptorRangeStart, srcDescriptorRangeStart, descriptorHeapsType ) )
#if defined(_MSC_VER) || !defined(_WIN32)
SIR_D3D_PROC( getResourceAllocationInfo, GetResourceAllocationInfo, pNative, D3D12_RESOURCE_ALLOCATION_INFO,
    ( ID3D12Device *pNative, UINT visibleMask, UINT numResourceDescs, const D3D12_RESOURCE_DESC *pResourceDescs ),
    ( visibleMask, numResourceDescs, pResourceDescs ) )
SIR_D3D_PROC( getResourceAllocationInfo, GetResourceAllocationInfo, SIR_D3D12_NATIVE_DEVICE, D3D12_RESOURCE_ALLOCATION_INFO,
    ( UINT visibleMask, UINT numResourceDescs, const D3D12_RESOURCE_DESC *pResourceDescs ),
    ( visibleMask, numResourceDescs, pResourceDescs ) )
#else
SIR_D3D_PROC( getResourceAllocationInfo, GetResourceAllocationInfo, pNative, D3D12_RESOURCE_ALLOCATION_INFO *,
    ( ID3D12Device *pNative, D3D12_RESOURCE_ALLOCATION_INFO * retVal, UINT visibleMask, UINT numResourceDescs, const D3D12_RESOURCE_DESC *pResourceDescs ),
    ( retVal, visibleMask, numResourceDescs, pResourceDescs ) )
SIR_D3D_PROC( getResourceAllocationInfo, GetResourceAllocationInfo, SIR_D3D12_NATIVE_DEVICE, D3D12_RESOURCE_ALLOCATION_INFO *,
    ( D3D12_RESOURCE_ALLOCATION_INFO * retVal, UINT visibleMask, UINT numResourceDescs, const D3D12_RESOURCE_DESC *pResourceDescs ),
    ( retVal, visibleMask, numResourceDescs, pResourceDescs ) )
#endif
#if defined(_MSC_VER) || !defined(_WIN32)
SIR_D3D_PROC( getCustomHeapProperties, GetCustomHeapProperties, pNative, D3D12_HEAP_PROPERTIES,
    ( ID3D12Device *pNative, UINT nodeMask, D3D12_HEAP_TYPE heapType ),
    ( nodeMask, heapType ) )
SIR_D3D_PROC( getCustomHeapProperties, GetCustomHeapProperties, SIR_D3D12_NATIVE_DEVICE, D3D12_HEAP_PROPERTIES,
    ( UINT nodeMask, D3D12_HEAP_TYPE heapType ),
    ( nodeMask, heapType ) )
#else
SIR_D3D_PROC( getCustomHeapProperties, GetCustomHeapProperties, pNative, D3D12_HEAP_PROPERTIES *,
    ( ID3D12Device *pNative, D3D12_HEAP_PROPERTIES * retVal, UINT nodeMask, D3D12_HEAP_TYPE heapType ),
    ( retVal, nodeMask, heapType ) )
SIR_D3D_PROC( getCustomHeapProperties, GetCustomHeapProperties, SIR_D3D12_NATIVE_DEVICE, D3D12_HEAP_PROPERTIES *,
    ( D3D12_HEAP_PROPERTIES * retVal, UINT nodeMask, D3D12_HEAP_TYPE heapType ),
    ( retVal, nodeMask, heapType ) )
#endif
SIR_D3D_PROC( createCommittedResource, CreateCommittedResource, pNative, HRESULT,
    ( ID3D12Device *pNative, const D3D12_HEAP_PROPERTIES *pHeapProperties, D3D12_HEAP_FLAGS heapFlags, const D3D12_RESOURCE_DESC *pDesc, D3D12_RESOURCE_STATES initialResourceState, const D3D12_CLEAR_VALUE *pOptimizedClearValue, REFIID riidResource, void **ppvResource ),
    ( pHeapProperties, heapFlags, pDesc, initialResourceState, pOptimizedClearValue, riidResource, ppvResource ) )
SIR_D3D_PROC( createCommittedResource, CreateCommittedResource, SIR_D3D12_NATIVE_DEVICE, HRESULT,
    ( const D3D12_HEAP_PROPERTIES *pHeapProperties, D3D12_HEAP_FLAGS heapFlags, const D3D12_RESOURCE_DESC *pDesc, D3D12_RESOURCE_STATES initialResourceState, const D3D12_CLEAR_VALUE *pOptimizedClearValue, REFIID riidResource, void **ppvResource ),
    ( pHeapProperties, heapFlags, pDesc, initialResourceState, pOptimizedClearValue, riidResource, ppvResource ) )
SIR_D3D_PROC( createHeap, CreateHeap, pNative, HRESULT,
    ( ID3D12Device *pNative, const D3D12_HEAP_DESC *pDesc, REFIID riid, void **ppvHeap ),
    ( pDesc, riid, ppvHeap ) )
SIR_D3D_PROC( createHeap, CreateHeap, SIR_D3D12_NATIVE_DEVICE, HRESULT,
    ( const D3D12_HEAP_DESC *pDesc, REFIID riid, void **ppvHeap ),
    ( pDesc, riid, ppvHeap ) )
SIR_D3D_PROC( createPlacedResource, CreatePlacedResource, pNative, HRESULT,
    ( ID3D12Device *pNative, ID3D12Heap *pHeap, UINT64 heapOffset, const D3D12_RESOURCE_DESC *pDesc, D3D12_RESOURCE_STATES initialState, const D3D12_CLEAR_VALUE *pOptimizedClearValue, REFIID riid, void **ppvResource ),
    ( pHeap, heapOffset, pDesc, initialState, pOptimizedClearValue, riid, ppvResource ) )
SIR_D3D_PROC( createPlacedResource, CreatePlacedResource, SIR_D3D12_NATIVE_DEVICE, HRESULT,
    ( ID3D12Heap *pHeap, UINT64 heapOffset, const D3D12_RESOURCE_DESC *pDesc, D3D12_RESOURCE_STATES initialState, const D3D12_CLEAR_VALUE *pOptimizedClearValue, REFIID riid, void **ppvResource ),
    ( pHeap, heapOffset, pDesc, initialState, pOptimizedClearValue, riid, ppvResource ) )
SIR_D3D_PROC( createReservedResource, CreateReservedResource, pNative, HRESULT,
    ( ID3D12Device *pNative, const D3D12_RESOURCE_DESC *pDesc, D3D12_RESOURCE_STATES initialState, const D3D12_CLEAR_VALUE *pOptimizedClearValue, REFIID riid, void **ppvResource ),
    ( pDesc, initialState, pOptimizedClearValue, riid, ppvResource ) )
SIR_D3D_PROC( createReservedResource, CreateReservedResource, SIR_D3D12_NATIVE_DEVICE, HRESULT,
    ( const D3D12_RESOURCE_DESC *pDesc, D3D12_RESOURCE_STATES initialState, const D3D12_CLEAR_VALUE *pOptimizedClearValue, REFIID riid, void **ppvResource ),
    ( pDesc, initialState, pOptimizedClearValue, riid, ppvResource ) )
SIR_D3D_PROC( createSharedHandle, CreateSharedHandle, pNative, HRESULT,
    ( ID3D12Device *pNative, ID3D12DeviceChild *pObject, const SECURITY_ATTRIBUTES *pAttributes, DWORD access, LPCWSTR name, HANDLE *pHandle ),
    ( pObject, pAttributes, access, name, pHandle ) )
SIR_D3D_PROC( createSharedHandle, CreateSharedHandle, SIR_D3D12_NATIVE_DEVICE, HRESULT,
    ( ID3D12DeviceChild *pObject, const SECURITY_ATTRIBUTES *pAttributes, DWORD access, LPCWSTR name, HANDLE *pHandle ),
    ( pObject, pAttributes, access, name, pHandle ) )
SIR_D3D_PROC( openSharedHandle, OpenSharedHandle, pNative, HRESULT,
    ( ID3D12Device *pNative, HANDLE nTHandle, REFIID riid, void **ppvObj ),
    ( nTHandle, riid, ppvObj ) )
SIR_D3D_PROC( openSharedHandle, OpenSharedHandle, SIR_D3D12_NATIVE_DEVICE, HRESULT,
    ( HANDLE nTHandle, REFIID riid, void **ppvObj ),
    ( nTHandle, riid, ppvObj ) )
SIR_D3D_PROC( openSharedHandleByName, OpenSharedHandleByName, pNative, HRESULT,
    ( ID3D12Device *pNative, LPCWSTR name, DWORD access, HANDLE *pNTHandle ),
    ( name, access, pNTHandle ) )
SIR_D3D_PROC( openSharedHandleByName, OpenSharedHandleByName, SIR_D3D12_NATIVE_DEVICE, HRESULT,
    ( LPCWSTR name, DWORD access, HANDLE *pNTHandle ),
    ( name, access, pNTHandle ) )
SIR_D3D_PROC( makeResident, MakeResident, pNative, HRESULT,
    ( ID3D12Device *pNative, UINT numObjects, ID3D12Pageable *const *ppObjects ),
    ( numObjects, ppObjects ) )
SIR_D3D_PROC( makeResident, MakeResident, SIR_D3D12_NATIVE_DEVICE, HRESULT,
    ( UINT numObjects, ID3D12Pageable *const *ppObjects ),
    ( numObjects, ppObjects ) )
SIR_D3D_PROC( evict, Evict, pNative, HRESULT,
    ( ID3D12Device *pNative, UINT numObjects, ID3D12Pageable *const *ppObjects ),
    ( numObjects, ppObjects ) )
SIR_D3D_PROC( evict, Evict, SIR_D3D12_NATIVE_DEVICE, HRESULT,
    ( UINT numObjects, ID3D12Pageable *const *ppObjects ),
    ( numObjects, ppObjects ) )
SIR_D3D_PROC( createFence, CreateFence, pNative, HRESULT,
    ( ID3D12Device *pNative, UINT64 initialValue, D3D12_FENCE_FLAGS flags, REFIID riid, void **ppFence ),
    ( initialValue, flags, riid, ppFence ) )
SIR_D3D_PROC( createFence, CreateFence, SIR_D3D12_NATIVE_DEVICE, HRESULT,
    ( UINT64 initialValue, D3D12_FENCE_FLAGS flags, REFIID riid, void **ppFence ),
    ( initialValue, flags, riid, ppFence ) )
SIR_D3D_PROC( getDeviceRemovedReason, GetDeviceRemovedReason, pNative, HRESULT,
    ( ID3D12Device *pNative ),
    () )
SIR_D3D_PROC( getDeviceRemovedReason, GetDeviceRemovedReason, SIR_D3D12_NATIVE_DEVICE, HRESULT,
    ( void ),
    () )
SIR_D3D_PROC( getCopyableFootprints, GetCopyableFootprints, pNative, void,
    ( ID3D12Device *pNative, const D3D12_RESOURCE_DESC *pResourceDesc, UINT firstSubresource, UINT numSubresources, UINT64 baseOffset, D3D12_PLACED_SUBRESOURCE_FOOTPRINT *pLayouts, UINT *pNumRows, UINT64 *pRowSizeInBytes, UINT64 *pTotalBytes ),
    ( pResourceDesc, firstSubresource, numSubresources, baseOffset, pLayouts, pNumRows, pRowSizeInBytes, pTotalBytes ) )
SIR_D3D_PROC( getCopyableFootprints, GetCopyableFootprints, SIR_D3D12_NATIVE_DEVICE, void,
    ( const D3D12_RESOURCE_DESC *pResourceDesc, UINT firstSubresource, UINT numSubresources, UINT64 baseOffset, D3D12_PLACED_SUBRESOURCE_FOOTPRINT *pLayouts, UINT *pNumRows, UINT64 *pRowSizeInBytes, UINT64 *pTotalBytes ),
    ( pResourceDesc, firstSubresource, numSubresources, baseOffset, pLayouts, pNumRows, pRowSizeInBytes, pTotalBytes ) )
SIR_D3D_PROC( createQueryHeap, CreateQueryHeap, pNative, HRESULT,
    ( ID3D12Device *pNative, const D3D12_QUERY_HEAP_DESC *pDesc, REFIID riid, void **ppvHeap ),
    ( pDesc, riid, ppvHeap ) )
SIR_D3D_PROC( createQueryHeap, CreateQueryHeap, SIR_D3D12_NATIVE_DEVICE, HRESULT,
    ( const D3D12_QUERY_HEAP_DESC *pDesc, REFIID riid, void **ppvHeap ),
    ( pDesc, riid, ppvHeap ) )
SIR_D3D_PROC( setStablePowerState, SetStablePowerState, pNative, HRESULT,
    ( ID3D12Device *pNative, BOOL enable ),
    ( enable ) )
SIR_D3D_PROC( setStablePowerState, SetStablePowerState, SIR_D3D12_NATIVE_DEVICE, HRESULT,
    ( BOOL enable ),
    ( enable ) )
SIR_D3D_PROC( createCommandSignature, CreateCommandSignature, pNative, HRESULT,
    ( ID3D12Device *pNative, const D3D12_COMMAND_SIGNATURE_DESC *pDesc, ID3D12RootSignature *pRootSignature, REFIID riid, void **ppvCommandSignature ),
    ( pDesc, pRootSignature, riid, ppvCommandSignature ) )
SIR_D3D_PROC( createCommandSignature, CreateCommandSignature, SIR_D3D12_NATIVE_DEVICE, HRESULT,
    ( const D3D12_COMMAND_SIGNATURE_DESC *pDesc, ID3D12RootSignature *pRootSignature, REFIID riid, void **ppvCommandSignature ),
    ( pDesc, pRootSignature, riid, ppvCommandSignature ) )
SIR_D3D_PROC( getResourceTiling, GetResourceTiling, pNative, void,
    ( ID3D12Device *pNative, ID3D12Resource *pTiledResource, UINT *pNumTilesForEntireResource, D3D12_PACKED_MIP_INFO *pPackedMipDesc, D3D12_TILE_SHAPE *pStandardTileShapeForNonPackedMips, UINT *pNumSubresourceTilings, UINT firstSubresourceTilingToGet, D3D12_SUBRESOURCE_TILING *pSubresourceTilingsForNonPackedMips ),
    ( pTiledResource, pNumTilesForEntireResource, pPackedMipDesc, pStandardTileShapeForNonPackedMips, pNumSubresourceTilings, firstSubresourceTilingToGet, pSubresourceTilingsForNonPackedMips ) )
SIR_D3D_PROC( getResourceTiling, GetResourceTiling, SIR_D3D12_NATIVE_DEVICE, void,
    ( ID3D12Resource *pTiledResource, UINT *pNumTilesForEntireResource, D3D12_PACKED_MIP_INFO *pPackedMipDesc, D3D12_TILE_SHAPE *pStandardTileShapeForNonPackedMips, UINT *pNumSubresourceTilings, UINT firstSubresourceTilingToGet, D3D12_SUBRESOURCE_TILING *pSubresourceTilingsForNonPackedMips ),
    ( pTiledResource, pNumTilesForEntireResource, pPackedMipDesc, pStandardTileShapeForNonPackedMips, pNumSubresourceTilings, firstSubresourceTilingToGet, pSubresourceTilingsForNonPackedMips ) )
#if defined(_MSC_VER) || !defined(_WIN32)
SIR_D3D_PROC( getAdapterLuid, GetAdapterLuid, pNative, LUID,
    ( ID3D12Device *pNative ),
    () )
SIR_D3D_PROC( getAdapterLuid, GetAdapterLuid, SIR_D3D12_NATIVE_DEVICE, LUID,
    ( void ),
    () )
#else
SIR_D3D_PROC( getAdapterLuid, GetAdapterLuid, pNative, LUID *,
    ( ID3D12Device *pNative, LUID * retVal ),
    ( retVal ) )
SIR_D3D_PROC( getAdapterLuid, GetAdapterLuid, SIR_D3D12_NATIVE_DEVICE, LUID *,
    ( LUID * retVal ),
    ( retVal ) )
#endif
#endif

// ID3D12PipelineLibrary
#if defined(__ID3D12PipelineLibrary_INTERFACE_DEFINED__)
SIR_D3D_PROC( storePipeline, StorePipeline, pNative, HRESULT,
    ( ID3D12PipelineLibrary *pNative, LPCWSTR pName, ID3D12PipelineState *pPipeline ),
    ( pName, pPipeline ) )
SIR_D3D_PROC( loadGraphicsPipeline, LoadGraphicsPipeline, pNative, HRESULT,
    ( ID3D12PipelineLibrary *pNative, LPCWSTR pName, const D3D12_GRAPHICS_PIPELINE_STATE_DESC *pDesc, REFIID riid, void **ppPipelineState ),
    ( pName, pDesc, riid, ppPipelineState ) )
SIR_D3D_PROC( loadComputePipeline, LoadComputePipeline, pNative, HRESULT,
    ( ID3D12PipelineLibrary *pNative, LPCWSTR pName, const D3D12_COMPUTE_PIPELINE_STATE_DESC *pDesc, REFIID riid, void **ppPipelineState ),
    ( pName, pDesc, riid, ppPipelineState ) )
SIR_D3D_PROC( getSerializedSize, GetSerializedSize, pNative, SIZE_T,
    ( ID3D12PipelineLibrary *pNative ),
    () )
SIR_D3D_PROC( serialize, Serialize, pNative, HRESULT,
    ( ID3D12PipelineLibrary *pNative, void *pData, SIZE_T dataSizeInBytes ),
    ( pData, dataSizeInBytes ) )
#endif

// ID3D12PipelineLibrary1
#if defined(__ID3D12PipelineLibrary1_INTERFACE_DEFINED__)
SIR_D3D_PROC( loadPipeline, LoadPipeline, pNative, HRESULT,
    ( ID3D12PipelineLibrary1 *pNative, LPCWSTR pName, const D3D12_PIPELINE_STATE_STREAM_DESC *pDesc, REFIID riid, void **ppPipelineState ),
    ( pName, pDesc, riid, ppPipelineState ) )
#endif

// ID3D12Device1
#if defined(__ID3D12Device1_INTERFACE_DEFINED__)
SIR_D3D_PROC( createPipelineLibrary, CreatePipelineLibrary, pNative, HRESULT,
    ( ID3D12Device1 *pNative, const void *pLibraryBlob, SIZE_T blobLength, REFIID riid, void **ppPipelineLibrary ),
    ( pLibraryBlob, blobLength, riid, ppPipelineLibrary ) )
SIR_D3D_PROC( setEventOnMultipleFenceCompletion, SetEventOnMultipleFenceCompletion, pNative, HRESULT,
    ( ID3D12Device1 *pNative, ID3D12Fence *const *ppFences, const UINT64 *pFenceValues, UINT numFences, D3D12_MULTIPLE_FENCE_WAIT_FLAGS flags, HANDLE hEvent ),
    ( ppFences, pFenceValues, numFences, flags, hEvent ) )
SIR_D3D_PROC( setResidencyPriority, SetResidencyPriority, pNative, HRESULT,
    ( ID3D12Device1 *pNative, UINT numObjects, ID3D12Pageable *const *ppObjects, const D3D12_RESIDENCY_PRIORITY *pPriorities ),
    ( numObjects, ppObjects, pPriorities ) )
#endif

// ID3D12Device2
#if defined(__ID3D12Device2_INTERFACE_DEFINED__)
SIR_D3D_PROC( createPipelineState, CreatePipelineState, pNative, HRESULT,
    ( ID3D12Device2 *pNative, const D3D12_PIPELINE_STATE_STREAM_DESC *pDesc, REFIID riid, void **ppPipelineState ),
    ( pDesc, riid, ppPipelineState ) )
#endif

// ID3D12Device3
#if defined(__ID3D12Device3_INTERFACE_DEFINED__)
SIR_D3D_PROC( openExistingHeapFromAddress, OpenExistingHeapFromAddress, pNative, HRESULT,
    ( ID3D12Device3 *pNative, const void *pAddress, REFIID riid, void **ppvHeap ),
    ( pAddress, riid, ppvHeap ) )
SIR_D3D_PROC( openExistingHeapFromFileMapping, OpenExistingHeapFromFileMapping, pNative, HRESULT,
    ( ID3D12Device3 *pNative, HANDLE hFileMapping, REFIID riid, void **ppvHeap ),
    ( hFileMapping, riid, ppvHeap ) )
SIR_D3D_PROC( enqueueMakeResident, EnqueueMakeResident, pNative, HRESULT,
    ( ID3D12Device3 *pNative, D3D12_RESIDENCY_FLAGS flags, UINT numObjects, ID3D12Pageable *const *ppObjects, ID3D12Fence *pFenceToSignal, UINT64 fenceValueToSignal ),
    ( flags, numObjects, ppObjects, pFenceToSignal, fenceValueToSignal ) )
#endif

// ID3D12ProtectedSession
#if defined(__ID3D12ProtectedSession_INTERFACE_DEFINED__)
SIR_D3D_PROC( getStatusFence, GetStatusFence, pNative, HRESULT,
    ( ID3D12ProtectedSession *pNative, REFIID riid, void **ppFence ),
    ( riid, ppFence ) )
SIR_D3D_PROC( getSessionStatus, GetSessionStatus, pNative, D3D12_PROTECTED_SESSION_STATUS,
    ( ID3D12ProtectedSession *pNative ),
    () )
#endif

// ID3D12ProtectedResourceSession
#if defined(__ID3D12ProtectedResourceSession_INTERFACE_DEFINED__)
#if defined(_MSC_VER) || !defined(_WIN32)
SIR_D3D_PROC( getDesc, GetDesc, pNative, D3D12_PROTECTED_RESOURCE_SESSION_DESC,
    ( ID3D12ProtectedResourceSession *pNative ),
    () )
#else
SIR_D3D_PROC( getDesc, GetDesc, pNative, D3D12_PROTECTED_RESOURCE_SESSION_DESC *,
    ( ID3D12ProtectedResourceSession *pNative, D3D12_PROTECTED_RESOURCE_SESSION_DESC * retVal ),
    ( retVal ) )
#endif
#endif

// ID3D12Device4
#if defined(__ID3D12Device4_INTERFACE_DEFINED__)
SIR_D3D_PROC( createCommandList1, CreateCommandList1, pNative, HRESULT,
    ( ID3D12Device4 *pNative, UINT nodeMask, D3D12_COMMAND_LIST_TYPE type, D3D12_COMMAND_LIST_FLAGS flags, REFIID riid, void **ppCommandList ),
    ( nodeMask, type, flags, riid, ppCommandList ) )
SIR_D3D_PROC( createProtectedResourceSession, CreateProtectedResourceSession, pNative, HRESULT,
    ( ID3D12Device4 *pNative, const D3D12_PROTECTED_RESOURCE_SESSION_DESC *pDesc, REFIID riid, void **ppSession ),
    ( pDesc, riid, ppSession ) )
SIR_D3D_PROC( createCommittedResource1, CreateCommittedResource1, pNative, HRESULT,
    ( ID3D12Device4 *pNative, const D3D12_HEAP_PROPERTIES *pHeapProperties, D3D12_HEAP_FLAGS heapFlags, const D3D12_RESOURCE_DESC *pDesc, D3D12_RESOURCE_STATES initialResourceState, const D3D12_CLEAR_VALUE *pOptimizedClearValue, ID3D12ProtectedResourceSession *pProtectedSession, REFIID riidResource, void **ppvResource ),
    ( pHeapProperties, heapFlags, pDesc, initialResourceState, pOptimizedClearValue, pProtectedSession, riidResource, ppvResource ) )
SIR_D3D_PROC( createHeap1, CreateHeap1, pNative, HRESULT,
    ( ID3D12Device4 *pNative, const D3D12_HEAP_DESC *pDesc, ID3D12ProtectedResourceSession *pProtectedSession, REFIID riid, void **ppvHeap ),
    ( pDesc, pProtectedSession, riid, ppvHeap ) )
SIR_D3D_PROC( createReservedResource1, CreateReservedResource1, pNative, HRESULT,
    ( ID3D12Device4 *pNative, const D3D12_RESOURCE_DESC *pDesc, D3D12_RESOURCE_STATES initialState, const D3D12_CLEAR_VALUE *pOptimizedClearValue, ID3D12ProtectedResourceSession *pProtectedSession, REFIID riid, void **ppvResource ),
    ( pDesc, initialState, pOptimizedClearValue, pProtectedSession, riid, ppvResource ) )
#if defined(_MSC_VER) || !defined(_WIN32)
SIR_D3D_PROC( getResourceAllocationInfo1, GetResourceAllocationInfo1, pNative, D3D12_RESOURCE_ALLOCATION_INFO,
    ( ID3D12Device4 *pNative, UINT visibleMask, UINT numResourceDescs, const D3D12_RESOURCE_DESC *pResourceDescs, D3D12_RESOURCE_ALLOCATION_INFO1 *pResourceAllocationInfo1 ),
    ( visibleMask, numResourceDescs, pResourceDescs, pResourceAllocationInfo1 ) )
#else
SIR_D3D_PROC( getResourceAllocationInfo1, GetResourceAllocationInfo1, pNative, D3D12_RESOURCE_ALLOCATION_INFO *,
    ( ID3D12Device4 *pNative, D3D12_RESOURCE_ALLOCATION_INFO * retVal, UINT visibleMask, UINT numResourceDescs, const D3D12_RESOURCE_DESC *pResourceDescs, D3D12_RESOURCE_ALLOCATION_INFO1 *pResourceAllocationInfo1 ),
    ( retVal, visibleMask, numResourceDescs, pResourceDescs, pResourceAllocationInfo1 ) )
#endif
#endif

// ID3D12LifetimeOwner
#if defined(__ID3D12LifetimeOwner_INTERFACE_DEFINED__)
SIR_D3D_PROC( lifetimeStateUpdated, LifetimeStateUpdated, pNative, void,
    ( ID3D12LifetimeOwner *pNative, D3D12_LIFETIME_STATE newState ),
    ( newState ) )
#endif

// ID3D12SwapChainAssistant
#if defined(__ID3D12SwapChainAssistant_INTERFACE_DEFINED__)
#if defined(_MSC_VER) || !defined(_WIN32)
SIR_D3D_PROC( getLUID, GetLUID, pNative, LUID,
    ( ID3D12SwapChainAssistant *pNative ),
    () )
#else
SIR_D3D_PROC( getLUID, GetLUID, pNative, LUID *,
    ( ID3D12SwapChainAssistant *pNative, LUID * retVal ),
    ( retVal ) )
#endif
SIR_D3D_PROC( getSwapChainObject, GetSwapChainObject, pNative, HRESULT,
    ( ID3D12SwapChainAssistant *pNative, REFIID riid, void **ppv ),
    ( riid, ppv ) )
SIR_D3D_PROC( getCurrentResourceAndCommandQueue, GetCurrentResourceAndCommandQueue, pNative, HRESULT,
    ( ID3D12SwapChainAssistant *pNative, REFIID riidResource, void **ppvResource, REFIID riidQueue, void **ppvQueue ),
    ( riidResource, ppvResource, riidQueue, ppvQueue ) )
SIR_D3D_PROC( insertImplicitSync, InsertImplicitSync, pNative, HRESULT,
    ( ID3D12SwapChainAssistant *pNative ),
    () )
#endif

// ID3D12LifetimeTracker
#if defined(__ID3D12LifetimeTracker_INTERFACE_DEFINED__)
SIR_D3D_PROC( destroyOwnedObject, DestroyOwnedObject, pNative, HRESULT,
    ( ID3D12LifetimeTracker *pNative, ID3D12DeviceChild *pObject ),
    ( pObject ) )
#endif

// ID3D12StateObjectProperties
#if defined(__ID3D12StateObjectProperties_INTERFACE_DEFINED__)
SIR_D3D_PROC( getShaderIdentifier, GetShaderIdentifier, pNative, void *,
    ( ID3D12StateObjectProperties *pNative, LPCWSTR pExportName ),
    ( pExportName ) )
SIR_D3D_PROC( getShaderStackSize, GetShaderStackSize, pNative, UINT64,
    ( ID3D12StateObjectProperties *pNative, LPCWSTR pExportName ),
    ( pExportName ) )
SIR_D3D_PROC( getPipelineStackSize, GetPipelineStackSize, pNative, UINT64,
    ( ID3D12StateObjectProperties *pNative ),
    () )
SIR_D3D_PROC( setPipelineStackSize, SetPipelineStackSize, pNative, void,
    ( ID3D12StateObjectProperties *pNative, UINT64 pipelineStackSizeInBytes ),
    ( pipelineStackSizeInBytes ) )
#endif

// ID3D12StateObjectProperties1
#if defined(__ID3D12StateObjectProperties1_INTERFACE_DEFINED__)
#if defined(_MSC_VER) || !defined(_WIN32)
SIR_D3D_PROC( getProgramIdentifier, GetProgramIdentifier, pNative, D3D12_PROGRAM_IDENTIFIER,
    ( ID3D12StateObjectProperties1 *pNative, LPCWSTR pProgramName ),
    ( pProgramName ) )
#else
SIR_D3D_PROC( getProgramIdentifier, GetProgramIdentifier, pNative, D3D12_PROGRAM_IDENTIFIER *,
    ( ID3D12StateObjectProperties1 *pNative, D3D12_PROGRAM_IDENTIFIER * retVal, LPCWSTR pProgramName ),
    ( retVal, pProgramName ) )
#endif
#endif

// ID3D12WorkGraphProperties
#if defined(__ID3D12WorkGraphProperties_INTERFACE_DEFINED__)
SIR_D3D_PROC( getNumWorkGraphs, GetNumWorkGraphs, pNative, UINT,
    ( ID3D12WorkGraphProperties *pNative ),
    () )
SIR_D3D_PROC( getProgramName, GetProgramName, pNative, LPCWSTR,
    ( ID3D12WorkGraphProperties *pNative, UINT workGraphIndex ),
    ( workGraphIndex ) )
SIR_D3D_PROC( getWorkGraphIndex, GetWorkGraphIndex, pNative, UINT,
    ( ID3D12WorkGraphProperties *pNative, LPCWSTR pProgramName ),
    ( pProgramName ) )
SIR_D3D_PROC( getNumNodes, GetNumNodes, pNative, UINT,
    ( ID3D12WorkGraphProperties *pNative, UINT workGraphIndex ),
    ( workGraphIndex ) )
#if defined(_MSC_VER) || !defined(_WIN32)
SIR_D3D_PROC( getNodeID, GetNodeID, pNative, D3D12_NODE_ID,
    ( ID3D12WorkGraphProperties *pNative, UINT workGraphIndex, UINT nodeIndex ),
    ( workGraphIndex, nodeIndex ) )
#else
SIR_D3D_PROC( getNodeID, GetNodeID, pNative, D3D12_NODE_ID *,
    ( ID3D12WorkGraphProperties *pNative, D3D12_NODE_ID * retVal, UINT workGraphIndex, UINT nodeIndex ),
    ( retVal, workGraphIndex, nodeIndex ) )
#endif
SIR_D3D_PROC( getNodeIndex, GetNodeIndex, pNative, UINT,
    ( ID3D12WorkGraphProperties *pNative, UINT workGraphIndex, D3D12_NODE_ID nodeID ),
    ( workGraphIndex, nodeID ) )
SIR_D3D_PROC( getNodeLocalRootArgumentsTableIndex, GetNodeLocalRootArgumentsTableIndex, pNative, UINT,
    ( ID3D12WorkGraphProperties *pNative, UINT workGraphIndex, UINT nodeIndex ),
    ( workGraphIndex, nodeIndex ) )
SIR_D3D_PROC( getNumEntrypoints, GetNumEntrypoints, pNative, UINT,
    ( ID3D12WorkGraphProperties *pNative, UINT workGraphIndex ),
    ( workGraphIndex ) )
#if defined(_MSC_VER) || !defined(_WIN32)
SIR_D3D_PROC( getEntrypointID, GetEntrypointID, pNative, D3D12_NODE_ID,
    ( ID3D12WorkGraphProperties *pNative, UINT workGraphIndex, UINT entrypointIndex ),
    ( workGraphIndex, entrypointIndex ) )
#else
SIR_D3D_PROC( getEntrypointID, GetEntrypointID, pNative, D3D12_NODE_ID *,
    ( ID3D12WorkGraphProperties *pNative, D3D12_NODE_ID * retVal, UINT workGraphIndex, UINT entrypointIndex ),
    ( retVal, workGraphIndex, entrypointIndex ) )
#endif
SIR_D3D_PROC( getEntrypointIndex, GetEntrypointIndex, pNative, UINT,
    ( ID3D12WorkGraphProperties *pNative, UINT workGraphIndex, D3D12_NODE_ID nodeID ),
    ( workGraphIndex, nodeID ) )
SIR_D3D_PROC( getEntrypointRecordSizeInBytes, GetEntrypointRecordSizeInBytes, pNative, UINT,
    ( ID3D12WorkGraphProperties *pNative, UINT workGraphIndex, UINT entrypointIndex ),
    ( workGraphIndex, entrypointIndex ) )
SIR_D3D_PROC( getWorkGraphMemoryRequirements, GetWorkGraphMemoryRequirements, pNative, void,
    ( ID3D12WorkGraphProperties *pNative, UINT workGraphIndex, D3D12_WORK_GRAPH_MEMORY_REQUIREMENTS *pWorkGraphMemoryRequirements ),
    ( workGraphIndex, pWorkGraphMemoryRequirements ) )
SIR_D3D_PROC( getEntrypointRecordAlignmentInBytes, GetEntrypointRecordAlignmentInBytes, pNative, UINT,
    ( ID3D12WorkGraphProperties *pNative, UINT workGraphIndex, UINT entrypointIndex ),
    ( workGraphIndex, entrypointIndex ) )
#endif

// ID3D12Device5
#if defined(__ID3D12Device5_INTERFACE_DEFINED__)
SIR_D3D_PROC( createLifetimeTracker, CreateLifetimeTracker, pNative, HRESULT,
    ( ID3D12Device5 *pNative, ID3D12LifetimeOwner *pOwner, REFIID riid, void **ppvTracker ),
    ( pOwner, riid, ppvTracker ) )
SIR_D3D_PROC( removeDevice, RemoveDevice, pNative, void,
    ( ID3D12Device5 *pNative ),
    () )
SIR_D3D_PROC( enumerateMetaCommands, EnumerateMetaCommands, pNative, HRESULT,
    ( ID3D12Device5 *pNative, UINT *pNumMetaCommands, D3D12_META_COMMAND_DESC *pDescs ),
    ( pNumMetaCommands, pDescs ) )
SIR_D3D_PROC( enumerateMetaCommandParameters, EnumerateMetaCommandParameters, pNative, HRESULT,
    ( ID3D12Device5 *pNative, REFGUID commandId, D3D12_META_COMMAND_PARAMETER_STAGE stage, UINT *pTotalStructureSizeInBytes, UINT *pParameterCount, D3D12_META_COMMAND_PARAMETER_DESC *pParameterDescs ),
    ( commandId, stage, pTotalStructureSizeInBytes, pParameterCount, pParameterDescs ) )
SIR_D3D_PROC( createMetaCommand, CreateMetaCommand, pNative, HRESULT,
    ( ID3D12Device5 *pNative, REFGUID commandId, UINT nodeMask, const void *pCreationParametersData, SIZE_T creationParametersDataSizeInBytes, REFIID riid, void **ppMetaCommand ),
    ( commandId, nodeMask, pCreationParametersData, creationParametersDataSizeInBytes, riid, ppMetaCommand ) )
SIR_D3D_PROC( createStateObject, CreateStateObject, pNative, HRESULT,
    ( ID3D12Device5 *pNative, const D3D12_STATE_OBJECT_DESC *pDesc, REFIID riid, void **ppStateObject ),
    ( pDesc, riid, ppStateObject ) )
SIR_D3D_PROC( getRaytracingAccelerationStructurePrebuildInfo, GetRaytracingAccelerationStructurePrebuildInfo, pNative, void,
    ( ID3D12Device5 *pNative, const D3D12_BUILD_RAYTRACING_ACCELERATION_STRUCTURE_INPUTS *pDesc, D3D12_RAYTRACING_ACCELERATION_STRUCTURE_PREBUILD_INFO *pInfo ),
    ( pDesc, pInfo ) )
SIR_D3D_PROC( checkDriverMatchingIdentifier, CheckDriverMatchingIdentifier, pNative, D3D12_DRIVER_MATCHING_IDENTIFIER_STATUS,
    ( ID3D12Device5 *pNative, D3D12_SERIALIZED_DATA_TYPE serializedDataType, const D3D12_SERIALIZED_DATA_DRIVER_MATCHING_IDENTIFIER *pIdentifierToCheck ),
    ( serializedDataType, pIdentifierToCheck ) )
#endif

// ID3D12DeviceRemovedExtendedDataSettings
#if defined(__ID3D12DeviceRemovedExtendedDataSettings_INTERFACE_DEFINED__)
SIR_D3D_PROC( setAutoBreadcrumbsEnablement, SetAutoBreadcrumbsEnablement, pNative, void,
    ( ID3D12DeviceRemovedExtendedDataSettings *pNative, D3D12_DRED_ENABLEMENT enablement ),
    ( enablement ) )
SIR_D3D_PROC( setPageFaultEnablement, SetPageFaultEnablement, pNative, void,
    ( ID3D12DeviceRemovedExtendedDataSettings *pNative, D3D12_DRED_ENABLEMENT enablement ),
    ( enablement ) )
SIR_D3D_PROC( setWatsonDumpEnablement, SetWatsonDumpEnablement, pNative, void,
    ( ID3D12DeviceRemovedExtendedDataSettings *pNative, D3D12_DRED_ENABLEMENT enablement ),
    ( enablement ) )
#endif

// ID3D12DeviceRemovedExtendedDataSettings1
#if defined(__ID3D12DeviceRemovedExtendedDataSettings1_INTERFACE_DEFINED__)
SIR_D3D_PROC( setBreadcrumbContextEnablement, SetBreadcrumbContextEnablement, pNative, void,
    ( ID3D12DeviceRemovedExtendedDataSettings1 *pNative, D3D12_DRED_ENABLEMENT enablement ),
    ( enablement ) )
#endif

// ID3D12DeviceRemovedExtendedDataSettings2
#if defined(__ID3D12DeviceRemovedExtendedDataSettings2_INTERFACE_DEFINED__)
SIR_D3D_PROC( useMarkersOnlyAutoBreadcrumbs, UseMarkersOnlyAutoBreadcrumbs, pNative, void,
    ( ID3D12DeviceRemovedExtendedDataSettings2 *pNative, BOOL markersOnly ),
    ( markersOnly ) )
#endif

// ID3D12DeviceRemovedExtendedData
#if defined(__ID3D12DeviceRemovedExtendedData_INTERFACE_DEFINED__)
SIR_D3D_PROC( getAutoBreadcrumbsOutput, GetAutoBreadcrumbsOutput, pNative, HRESULT,
    ( ID3D12DeviceRemovedExtendedData *pNative, D3D12_DRED_AUTO_BREADCRUMBS_OUTPUT *pOutput ),
    ( pOutput ) )
SIR_D3D_PROC( getPageFaultAllocationOutput, GetPageFaultAllocationOutput, pNative, HRESULT,
    ( ID3D12DeviceRemovedExtendedData *pNative, D3D12_DRED_PAGE_FAULT_OUTPUT *pOutput ),
    ( pOutput ) )
#endif

// ID3D12DeviceRemovedExtendedData1
#if defined(__ID3D12DeviceRemovedExtendedData1_INTERFACE_DEFINED__)
SIR_D3D_PROC( getAutoBreadcrumbsOutput1, GetAutoBreadcrumbsOutput1, pNative, HRESULT,
    ( ID3D12DeviceRemovedExtendedData1 *pNative, D3D12_DRED_AUTO_BREADCRUMBS_OUTPUT1 *pOutput ),
    ( pOutput ) )
SIR_D3D_PROC( getPageFaultAllocationOutput1, GetPageFaultAllocationOutput1, pNative, HRESULT,
    ( ID3D12DeviceRemovedExtendedData1 *pNative, D3D12_DRED_PAGE_FAULT_OUTPUT1 *pOutput ),
    ( pOutput ) )
#endif

// ID3D12DeviceRemovedExtendedData2
#if defined(__ID3D12DeviceRemovedExtendedData2_INTERFACE_DEFINED__)
SIR_D3D_PROC( getPageFaultAllocationOutput2, GetPageFaultAllocationOutput2, pNative, HRESULT,
    ( ID3D12DeviceRemovedExtendedData2 *pNative, D3D12_DRED_PAGE_FAULT_OUTPUT2 *pOutput ),
    ( pOutput ) )
SIR_D3D_PROC( getDeviceState, GetDeviceState, pNative, D3D12_DRED_DEVICE_STATE,
    ( ID3D12DeviceRemovedExtendedData2 *pNative ),
    () )
#endif

// ID3D12Device6
#if defined(__ID3D12Device6_INTERFACE_DEFINED__)
SIR_D3D_PROC( setBackgroundProcessingMode, SetBackgroundProcessingMode, pNative, HRESULT,
    ( ID3D12Device6 *pNative, D3D12_BACKGROUND_PROCESSING_MODE mode, D3D12_MEASUREMENTS_ACTION measurementsAction, HANDLE hEventToSignalUponCompletion, BOOL *pbFurtherMeasurementsDesired ),
    ( mode, measurementsAction, hEventToSignalUponCompletion, pbFurtherMeasurementsDesired ) )
#endif

// ID3D12ProtectedResourceSession1
#if defined(__ID3D12ProtectedResourceSession1_INTERFACE_DEFINED__)
#if defined(_MSC_VER) || !defined(_WIN32)
SIR_D3D_PROC( getDesc1, GetDesc1, pNative, D3D12_PROTECTED_RESOURCE_SESSION_DESC1,
    ( ID3D12ProtectedResourceSession1 *pNative ),
    () )
#else
SIR_D3D_PROC( getDesc1, GetDesc1, pNative, D3D12_PROTECTED_RESOURCE_SESSION_DESC1 *,
    ( ID3D12ProtectedResourceSession1 *pNative, D3D12_PROTECTED_RESOURCE_SESSION_DESC1 * retVal ),
    ( retVal ) )
#endif
#endif

// ID3D12Device7
#if defined(__ID3D12Device7_INTERFACE_DEFINED__)
SIR_D3D_PROC( addToStateObject, AddToStateObject, pNative, HRESULT,
    ( ID3D12Device7 *pNative, const D3D12_STATE_OBJECT_DESC *pAddition, ID3D12StateObject *pStateObjectToGrowFrom, REFIID riid, void **ppNewStateObject ),
    ( pAddition, pStateObjectToGrowFrom, riid, ppNewStateObject ) )
SIR_D3D_PROC( createProtectedResourceSession1, CreateProtectedResourceSession1, pNative, HRESULT,
    ( ID3D12Device7 *pNative, const D3D12_PROTECTED_RESOURCE_SESSION_DESC1 *pDesc, REFIID riid, void **ppSession ),
    ( pDesc, riid, ppSession ) )
#endif

// ID3D12Device8
#if defined(__ID3D12Device8_INTERFACE_DEFINED__)
#if defined(_MSC_VER) || !defined(_WIN32)
SIR_D3D_PROC( getResourceAllocationInfo2, GetResourceAllocationInfo2, pNative, D3D12_RESOURCE_ALLOCATION_INFO,
    ( ID3D12Device8 *pNative, UINT visibleMask, UINT numResourceDescs, const D3D12_RESOURCE_DESC1 *pResourceDescs, D3D12_RESOURCE_ALLOCATION_INFO1 *pResourceAllocationInfo1 ),
    ( visibleMask, numResourceDescs, pResourceDescs, pResourceAllocationInfo1 ) )
#else
SIR_D3D_PROC( getResourceAllocationInfo2, GetResourceAllocationInfo2, pNative, D3D12_RESOURCE_ALLOCATION_INFO *,
    ( ID3D12Device8 *pNative, D3D12_RESOURCE_ALLOCATION_INFO * retVal, UINT visibleMask, UINT numResourceDescs, const D3D12_RESOURCE_DESC1 *pResourceDescs, D3D12_RESOURCE_ALLOCATION_INFO1 *pResourceAllocationInfo1 ),
    ( retVal, visibleMask, numResourceDescs, pResourceDescs, pResourceAllocationInfo1 ) )
#endif
SIR_D3D_PROC( createCommittedResource2, CreateCommittedResource2, pNative, HRESULT,
    ( ID3D12Device8 *pNative, const D3D12_HEAP_PROPERTIES *pHeapProperties, D3D12_HEAP_FLAGS heapFlags, const D3D12_RESOURCE_DESC1 *pDesc, D3D12_RESOURCE_STATES initialResourceState, const D3D12_CLEAR_VALUE *pOptimizedClearValue, ID3D12ProtectedResourceSession *pProtectedSession, REFIID riidResource, void **ppvResource ),
    ( pHeapProperties, heapFlags, pDesc, initialResourceState, pOptimizedClearValue, pProtectedSession, riidResource, ppvResource ) )
SIR_D3D_PROC( createPlacedResource1, CreatePlacedResource1, pNative, HRESULT,
    ( ID3D12Device8 *pNative, ID3D12Heap *pHeap, UINT64 heapOffset, const D3D12_RESOURCE_DESC1 *pDesc, D3D12_RESOURCE_STATES initialState, const D3D12_CLEAR_VALUE *pOptimizedClearValue, REFIID riid, void **ppvResource ),
    ( pHeap, heapOffset, pDesc, initialState, pOptimizedClearValue, riid, ppvResource ) )
SIR_D3D_PROC( createSamplerFeedbackUnorderedAccessView, CreateSamplerFeedbackUnorderedAccessView, pNative, void,
    ( ID3D12Device8 *pNative, ID3D12Resource *pTargetedResource, ID3D12Resource *pFeedbackResource, D3D12_CPU_DESCRIPTOR_HANDLE destDescriptor ),
    ( pTargetedResource, pFeedbackResource, destDescriptor ) )
SIR_D3D_PROC( getCopyableFootprints1, GetCopyableFootprints1, pNative, void,
    ( ID3D12Device8 *pNative, const D3D12_RESOURCE_DESC1 *pResourceDesc, UINT firstSubresource, UINT numSubresources, UINT64 baseOffset, D3D12_PLACED_SUBRESOURCE_FOOTPRINT *pLayouts, UINT *pNumRows, UINT64 *pRowSizeInBytes, UINT64 *pTotalBytes ),
    ( pResourceDesc, firstSubresource, numSubresources, baseOffset, pLayouts, pNumRows, pRowSizeInBytes, pTotalBytes ) )
#endif

// ID3D12Resource1
#if defined(__ID3D12Resource1_INTERFACE_DEFINED__)
SIR_D3D_PROC( getProtectedResourceSession, GetProtectedResourceSession, pNative, HRESULT,
    ( ID3D12Resource1 *pNative, REFIID riid, void **ppProtectedSession ),
    ( riid, ppProtectedSession ) )
#endif

// ID3D12Resource2
#if defined(__ID3D12Resource2_INTERFACE_DEFINED__)
#if defined(_MSC_VER) || !defined(_WIN32)
SIR_D3D_PROC( getDesc1, GetDesc1, pNative, D3D12_RESOURCE_DESC1,
    ( ID3D12Resource2 *pNative ),
    () )
#else
SIR_D3D_PROC( getDesc1, GetDesc1, pNative, D3D12_RESOURCE_DESC1 *,
    ( ID3D12Resource2 *pNative, D3D12_RESOURCE_DESC1 * retVal ),
    ( retVal ) )
#endif
#endif

// ID3D12Heap1
#if defined(__ID3D12Heap1_INTERFACE_DEFINED__)
SIR_D3D_PROC( getProtectedResourceSession, GetProtectedResourceSession, pNative, HRESULT,
    ( ID3D12Heap1 *pNative, REFIID riid, void **ppProtectedSession ),
    ( riid, ppProtectedSession ) )
#endif

// ID3D12GraphicsCommandList3
#if defined(__ID3D12GraphicsCommandList3_INTERFACE_DEFINED__)
SIR_D3D_PROC( setProtectedResourceSession, SetProtectedResourceSession, pNative, void,
    ( ID3D12GraphicsCommandList3 *pNative, ID3D12ProtectedResourceSession *pProtectedResourceSession ),
    ( pProtectedResourceSession ) )
#endif

// ID3D12MetaCommand
#if defined(__ID3D12MetaCommand_INTERFACE_DEFINED__)
SIR_D3D_PROC( getRequiredParameterResourceSize, GetRequiredParameterResourceSize, pNative, UINT64,
    ( ID3D12MetaCommand *pNative, D3D12_META_COMMAND_PARAMETER_STAGE stage, UINT parameterIndex ),
    ( stage, parameterIndex ) )
#endif

// ID3D12GraphicsCommandList4
#if defined(__ID3D12GraphicsCommandList4_INTERFACE_DEFINED__)
SIR_D3D_PROC( beginRenderPass, BeginRenderPass, pNative, void,
    ( ID3D12GraphicsCommandList4 *pNative, UINT numRenderTargets, const D3D12_RENDER_PASS_RENDER_TARGET_DESC *pRenderTargets, const D3D12_RENDER_PASS_DEPTH_STENCIL_DESC *pDepthStencil, D3D12_RENDER_PASS_FLAGS flags ),
    ( numRenderTargets, pRenderTargets, pDepthStencil, flags ) )
SIR_D3D_PROC( endRenderPass, EndRenderPass, pNative, void,
    ( ID3D12GraphicsCommandList4 *pNative ),
    () )
SIR_D3D_PROC( initializeMetaCommand, InitializeMetaCommand, pNative, void,
    ( ID3D12GraphicsCommandList4 *pNative, ID3D12MetaCommand *pMetaCommand, const void *pInitializationParametersData, SIZE_T initializationParametersDataSizeInBytes ),
    ( pMetaCommand, pInitializationParametersData, initializationParametersDataSizeInBytes ) )
SIR_D3D_PROC( executeMetaCommand, ExecuteMetaCommand, pNative, void,
    ( ID3D12GraphicsCommandList4 *pNative, ID3D12MetaCommand *pMetaCommand, const void *pExecutionParametersData, SIZE_T executionParametersDataSizeInBytes ),
    ( pMetaCommand, pExecutionParametersData, executionParametersDataSizeInBytes ) )
SIR_D3D_PROC( buildRaytracingAccelerationStructure, BuildRaytracingAccelerationStructure, pNative, void,
    ( ID3D12GraphicsCommandList4 *pNative, const D3D12_BUILD_RAYTRACING_ACCELERATION_STRUCTURE_DESC *pDesc, UINT numPostbuildInfoDescs, const D3D12_RAYTRACING_ACCELERATION_STRUCTURE_POSTBUILD_INFO_DESC *pPostbuildInfoDescs ),
    ( pDesc, numPostbuildInfoDescs, pPostbuildInfoDescs ) )
SIR_D3D_PROC( emitRaytracingAccelerationStructurePostbuildInfo, EmitRaytracingAccelerationStructurePostbuildInfo, pNative, void,
    ( ID3D12GraphicsCommandList4 *pNative, const D3D12_RAYTRACING_ACCELERATION_STRUCTURE_POSTBUILD_INFO_DESC *pDesc, UINT numSourceAccelerationStructures, const D3D12_GPU_VIRTUAL_ADDRESS *pSourceAccelerationStructureData ),
    ( pDesc, numSourceAccelerationStructures, pSourceAccelerationStructureData ) )
SIR_D3D_PROC( copyRaytracingAccelerationStructure, CopyRaytracingAccelerationStructure, pNative, void,
    ( ID3D12GraphicsCommandList4 *pNative, D3D12_GPU_VIRTUAL_ADDRESS destAccelerationStructureData, D3D12_GPU_VIRTUAL_ADDRESS sourceAccelerationStructureData, D3D12_RAYTRACING_ACCELERATION_STRUCTURE_COPY_MODE mode ),
    ( destAccelerationStructureData, sourceAccelerationStructureData, mode ) )
SIR_D3D_PROC( setPipelineState1, SetPipelineState1, pNative, void,
    ( ID3D12GraphicsCommandList4 *pNative, ID3D12StateObject *pStateObject ),
    ( pStateObject ) )
SIR_D3D_PROC( dispatchRays, DispatchRays, pNative, void,
    ( ID3D12GraphicsCommandList4 *pNative, const D3D12_DISPATCH_RAYS_DESC *pDesc ),
    ( pDesc ) )
#endif

// ID3D12ShaderCacheSession
#if defined(__ID3D12ShaderCacheSession_INTERFACE_DEFINED__)
SIR_D3D_PROC( findValue, FindValue, pNative, HRESULT,
    ( ID3D12ShaderCacheSession *pNative, const void *pKey, UINT keySize, void *pValue, UINT *pValueSize ),
    ( pKey, keySize, pValue, pValueSize ) )
SIR_D3D_PROC( storeValue, StoreValue, pNative, HRESULT,
    ( ID3D12ShaderCacheSession *pNative, const void *pKey, UINT keySize, const void *pValue, UINT valueSize ),
    ( pKey, keySize, pValue, valueSize ) )
SIR_D3D_PROC( setDeleteOnDestroy, SetDeleteOnDestroy, pNative, void,
    ( ID3D12ShaderCacheSession *pNative ),
    () )
#if defined(_MSC_VER) || !defined(_WIN32)
SIR_D3D_PROC( getDesc, GetDesc, pNative, D3D12_SHADER_CACHE_SESSION_DESC,
    ( ID3D12ShaderCacheSession *pNative ),
    () )
#else
SIR_D3D_PROC( getDesc, GetDesc, pNative, D3D12_SHADER_CACHE_SESSION_DESC *,
    ( ID3D12ShaderCacheSession *pNative, D3D12_SHADER_CACHE_SESSION_DESC * retVal ),
    ( retVal ) )
#endif
#endif

// ID3D12Device9
#if defined(__ID3D12Device9_INTERFACE_DEFINED__)
SIR_D3D_PROC( createShaderCacheSession, CreateShaderCacheSession, pNative, HRESULT,
    ( ID3D12Device9 *pNative, const D3D12_SHADER_CACHE_SESSION_DESC *pDesc, REFIID riid, void **ppvSession ),
    ( pDesc, riid, ppvSession ) )
SIR_D3D_PROC( shaderCacheControl, ShaderCacheControl, pNative, HRESULT,
    ( ID3D12Device9 *pNative, D3D12_SHADER_CACHE_KIND_FLAGS kinds, D3D12_SHADER_CACHE_CONTROL_FLAGS control ),
    ( kinds, control ) )
SIR_D3D_PROC( createCommandQueue1, CreateCommandQueue1, pNative, HRESULT,
    ( ID3D12Device9 *pNative, const D3D12_COMMAND_QUEUE_DESC *pDesc, REFIID creatorID, REFIID riid, void **ppCommandQueue ),
    ( pDesc, creatorID, riid, ppCommandQueue ) )
#endif

// ID3D12Device10
#if defined(__ID3D12Device10_INTERFACE_DEFINED__)
SIR_D3D_PROC( createCommittedResource3, CreateCommittedResource3, pNative, HRESULT,
    ( ID3D12Device10 *pNative, const D3D12_HEAP_PROPERTIES *pHeapProperties, D3D12_HEAP_FLAGS heapFlags, const D3D12_RESOURCE_DESC1 *pDesc, D3D12_BARRIER_LAYOUT initialLayout, const D3D12_CLEAR_VALUE *pOptimizedClearValue, ID3D12ProtectedResourceSession *pProtectedSession, UINT32 numCastableFormats, const DXGI_FORMAT *pCastableFormats, REFIID riidResource, void **ppvResource ),
    ( pHeapProperties, heapFlags, pDesc, initialLayout, pOptimizedClearValue, pProtectedSession, numCastableFormats, pCastableFormats, riidResource, ppvResource ) )
SIR_D3D_PROC( createPlacedResource2, CreatePlacedResource2, pNative, HRESULT,
    ( ID3D12Device10 *pNative, ID3D12Heap *pHeap, UINT64 heapOffset, const D3D12_RESOURCE_DESC1 *pDesc, D3D12_BARRIER_LAYOUT initialLayout, const D3D12_CLEAR_VALUE *pOptimizedClearValue, UINT32 numCastableFormats, const DXGI_FORMAT *pCastableFormats, REFIID riid, void **ppvResource ),
    ( pHeap, heapOffset, pDesc, initialLayout, pOptimizedClearValue, numCastableFormats, pCastableFormats, riid, ppvResource ) )
SIR_D3D_PROC( createReservedResource2, CreateReservedResource2, pNative, HRESULT,
    ( ID3D12Device10 *pNative, const D3D12_RESOURCE_DESC *pDesc, D3D12_BARRIER_LAYOUT initialLayout, const D3D12_CLEAR_VALUE *pOptimizedClearValue, ID3D12ProtectedResourceSession *pProtectedSession, UINT32 numCastableFormats, const DXGI_FORMAT *pCastableFormats, REFIID riid, void **ppvResource ),
    ( pDesc, initialLayout, pOptimizedClearValue, pProtectedSession, numCastableFormats, pCastableFormats, riid, ppvResource ) )
#endif

// ID3D12Device11
#if defined(__ID3D12Device11_INTERFACE_DEFINED__)
SIR_D3D_PROC( createSampler2, CreateSampler2, pNative, void,
    ( ID3D12Device11 *pNative, const D3D12_SAMPLER_DESC2 *pDesc, D3D12_CPU_DESCRIPTOR_HANDLE destDescriptor ),
    ( pDesc, destDescriptor ) )
#endif

// ID3D12Device12
#if defined(__ID3D12Device12_INTERFACE_DEFINED__)
#if defined(_MSC_VER) || !defined(_WIN32)
SIR_D3D_PROC( getResourceAllocationInfo3, GetResourceAllocationInfo3, pNative, D3D12_RESOURCE_ALLOCATION_INFO,
    ( ID3D12Device12 *pNative, UINT visibleMask, UINT numResourceDescs, const D3D12_RESOURCE_DESC1 *pResourceDescs, const UINT32 *pNumCastableFormats, const DXGI_FORMAT *const *ppCastableFormats, D3D12_RESOURCE_ALLOCATION_INFO1 *pResourceAllocationInfo1 ),
    ( visibleMask, numResourceDescs, pResourceDescs, pNumCastableFormats, ppCastableFormats, pResourceAllocationInfo1 ) )
#else
SIR_D3D_PROC( getResourceAllocationInfo3, GetResourceAllocationInfo3, pNative, D3D12_RESOURCE_ALLOCATION_INFO *,
    ( ID3D12Device12 *pNative, D3D12_RESOURCE_ALLOCATION_INFO * retVal, UINT visibleMask, UINT numResourceDescs, const D3D12_RESOURCE_DESC1 *pResourceDescs, const UINT32 *pNumCastableFormats, const DXGI_FORMAT *const *ppCastableFormats, D3D12_RESOURCE_ALLOCATION_INFO1 *pResourceAllocationInfo1 ),
    ( retVal, visibleMask, numResourceDescs, pResourceDescs, pNumCastableFormats, ppCastableFormats, pResourceAllocationInfo1 ) )
#endif
#endif

// ID3D12Device13
#if defined(__ID3D12Device13_INTERFACE_DEFINED__)
SIR_D3D_PROC( openExistingHeapFromAddress1, OpenExistingHeapFromAddress1, pNative, HRESULT,
    ( ID3D12Device13 *pNative, const void *pAddress, SIZE_T size, REFIID riid, void **ppvHeap ),
    ( pAddress, size, riid, ppvHeap ) )
#endif

// ID3D12Device14
#if defined(__ID3D12Device14_INTERFACE_DEFINED__)
SIR_D3D_PROC( createRootSignatureFromSubobjectInLibrary, CreateRootSignatureFromSubobjectInLibrary, pNative, HRESULT,
    ( ID3D12Device14 *pNative, UINT nodeMask, const void *pLibraryBlob, SIZE_T blobLengthInBytes, LPCWSTR subobjectName, REFIID riid, void **ppvRootSignature ),
    ( nodeMask, pLibraryBlob, blobLengthInBytes, subobjectName, riid, ppvRootSignature ) )
#endif

// ID3D12VirtualizationGuestDevice
#if defined(__ID3D12VirtualizationGuestDevice_INTERFACE_DEFINED__)
SIR_D3D_PROC( shareWithHost, ShareWithHost, pNative, HRESULT,
    ( ID3D12VirtualizationGuestDevice *pNative, ID3D12DeviceChild *pObject, HANDLE *pHandle ),
    ( pObject, pHandle ) )
SIR_D3D_PROC( createFenceFd, CreateFenceFd, pNative, HRESULT,
    ( ID3D12VirtualizationGuestDevice *pNative, ID3D12Fence *pFence, UINT64 fenceValue, int *pFenceFd ),
    ( pFence, fenceValue, pFenceFd ) )
#endif

// ID3D12Tools
#if defined(__ID3D12Tools_INTERFACE_DEFINED__)
SIR_D3D_PROC( enableShaderInstrumentation, EnableShaderInstrumentation, pNative, void,
    ( ID3D12Tools *pNative, BOOL bEnable ),
    ( bEnable ) )
SIR_D3D_PROC( shaderInstrumentationEnabled, ShaderInstrumentationEnabled, pNative, BOOL,
    ( ID3D12Tools *pNative ),
    () )
#endif

// ID3D12SDKConfiguration
#if defined(__ID3D12SDKConfiguration_INTERFACE_DEFINED__)
SIR_D3D_PROC( setSDKVersion, SetSDKVersion, pNative, HRESULT,
    ( ID3D12SDKConfiguration *pNative, UINT sDKVersion, LPCSTR sDKPath ),
    ( sDKVersion, sDKPath ) )
#endif

// ID3D12SDKConfiguration1
#if defined(__ID3D12SDKConfiguration1_INTERFACE_DEFINED__)
SIR_D3D_PROC( createDeviceFactory, CreateDeviceFactory, pNative, HRESULT,
    ( ID3D12SDKConfiguration1 *pNative, UINT sDKVersion, LPCSTR sDKPath, REFIID riid, void **ppvFactory ),
    ( sDKVersion, sDKPath, riid, ppvFactory ) )
SIR_D3D_PROC( freeUnusedSDKs, FreeUnusedSDKs, pNative, void,
    ( ID3D12SDKConfiguration1 *pNative ),
    () )
#endif

// ID3D12DeviceFactory
#if defined(__ID3D12DeviceFactory_INTERFACE_DEFINED__)
SIR_D3D_PROC( initializeFromGlobalState, InitializeFromGlobalState, pNative, HRESULT,
    ( ID3D12DeviceFactory *pNative ),
    () )
SIR_D3D_PROC( applyToGlobalState, ApplyToGlobalState, pNative, HRESULT,
    ( ID3D12DeviceFactory *pNative ),
    () )
SIR_D3D_PROC( setFlags, SetFlags, pNative, HRESULT,
    ( ID3D12DeviceFactory *pNative, D3D12_DEVICE_FACTORY_FLAGS flags ),
    ( flags ) )
SIR_D3D_PROC( getFlags, GetFlags, pNative, D3D12_DEVICE_FACTORY_FLAGS,
    ( ID3D12DeviceFactory *pNative ),
    () )
SIR_D3D_PROC( getConfigurationInterface, GetConfigurationInterface, pNative, HRESULT,
    ( ID3D12DeviceFactory *pNative, REFCLSID clsid, REFIID iid, void **ppv ),
    ( clsid, iid, ppv ) )
SIR_D3D_PROC( enableExperimentalFeatures, EnableExperimentalFeatures, pNative, HRESULT,
    ( ID3D12DeviceFactory *pNative, UINT numFeatures, const IID *pIIDs, void *pConfigurationStructs, UINT *pConfigurationStructSizes ),
    ( numFeatures, pIIDs, pConfigurationStructs, pConfigurationStructSizes ) )
SIR_D3D_PROC( createDevice, CreateDevice, pNative, HRESULT,
    ( ID3D12DeviceFactory *pNative, IUnknown *adapter, D3D_FEATURE_LEVEL featureLevel, REFIID riid, void **ppvDevice ),
    ( adapter, featureLevel, riid, ppvDevice ) )
#endif

// ID3D12DeviceConfiguration
#if defined(__ID3D12DeviceConfiguration_INTERFACE_DEFINED__)
#if defined(_MSC_VER) || !defined(_WIN32)
SIR_D3D_PROC( getDesc, GetDesc, pNative, D3D12_DEVICE_CONFIGURATION_DESC,
    ( ID3D12DeviceConfiguration *pNative ),
    () )
#else
SIR_D3D_PROC( getDesc, GetDesc, pNative, D3D12_DEVICE_CONFIGURATION_DESC *,
    ( ID3D12DeviceConfiguration *pNative, D3D12_DEVICE_CONFIGURATION_DESC * retVal ),
    ( retVal ) )
#endif
SIR_D3D_PROC( getEnabledExperimentalFeatures, GetEnabledExperimentalFeatures, pNative, HRESULT,
    ( ID3D12DeviceConfiguration *pNative, GUID *pGuids, UINT numGuids ),
    ( pGuids, numGuids ) )
SIR_D3D_PROC( serializeVersionedRootSignature, SerializeVersionedRootSignature, pNative, HRESULT,
    ( ID3D12DeviceConfiguration *pNative, const D3D12_VERSIONED_ROOT_SIGNATURE_DESC *pDesc, ID3DBlob **ppResult, ID3DBlob **ppError ),
    ( pDesc, ppResult, ppError ) )
SIR_D3D_PROC( createVersionedRootSignatureDeserializer, CreateVersionedRootSignatureDeserializer, pNative, HRESULT,
    ( ID3D12DeviceConfiguration *pNative, const void *pBlob, SIZE_T size, REFIID riid, void **ppvDeserializer ),
    ( pBlob, size, riid, ppvDeserializer ) )
#endif

// ID3D12DeviceConfiguration1
#if defined(__ID3D12DeviceConfiguration1_INTERFACE_DEFINED__)
SIR_D3D_PROC( createVersionedRootSignatureDeserializerFromSubobjectInLibrary, CreateVersionedRootSignatureDeserializerFromSubobjectInLibrary, pNative, HRESULT,
    ( ID3D12DeviceConfiguration1 *pNative, const void *pLibraryBlob, SIZE_T size, LPCWSTR rootSignatureSubobjectName, REFIID riid, void **ppvDeserializer ),
    ( pLibraryBlob, size, rootSignatureSubobjectName, riid, ppvDeserializer ) )
#endif

// ID3D12GraphicsCommandList5
#if defined(__ID3D12GraphicsCommandList5_INTERFACE_DEFINED__)
SIR_D3D_PROC( rsSetShadingRate, RSSetShadingRate, pNative, void,
    ( ID3D12GraphicsCommandList5 *pNative, D3D12_SHADING_RATE baseShadingRate, const D3D12_SHADING_RATE_COMBINER *combiners ),
    ( baseShadingRate, combiners ) )
SIR_D3D_PROC( rsSetShadingRateImage, RSSetShadingRateImage, pNative, void,
    ( ID3D12GraphicsCommandList5 *pNative, ID3D12Resource *shadingRateImage ),
    ( shadingRateImage ) )
#endif

// ID3D12GraphicsCommandList6
#if defined(__ID3D12GraphicsCommandList6_INTERFACE_DEFINED__)
SIR_D3D_PROC( dispatchMesh, DispatchMesh, pNative, void,
    ( ID3D12GraphicsCommandList6 *pNative, UINT threadGroupCountX, UINT threadGroupCountY, UINT threadGroupCountZ ),
    ( threadGroupCountX, threadGroupCountY, threadGroupCountZ ) )
#endif

// ID3D12GraphicsCommandList7
#if defined(__ID3D12GraphicsCommandList7_INTERFACE_DEFINED__)
SIR_D3D_PROC( barrier, Barrier, pNative, void,
    ( ID3D12GraphicsCommandList7 *pNative, UINT32 numBarrierGroups, const D3D12_BARRIER_GROUP *pBarrierGroups ),
    ( numBarrierGroups, pBarrierGroups ) )
#endif

// ID3D12GraphicsCommandList8
#if defined(__ID3D12GraphicsCommandList8_INTERFACE_DEFINED__)
SIR_D3D_PROC( omSetFrontAndBackStencilRef, OMSetFrontAndBackStencilRef, pNative, void,
    ( ID3D12GraphicsCommandList8 *pNative, UINT frontStencilRef, UINT backStencilRef ),
    ( frontStencilRef, backStencilRef ) )
#endif

// ID3D12GraphicsCommandList9
#if defined(__ID3D12GraphicsCommandList9_INTERFACE_DEFINED__)
SIR_D3D_PROC( rsSetDepthBias, RSSetDepthBias, pNative, void,
    ( ID3D12GraphicsCommandList9 *pNative, FLOAT depthBias, FLOAT depthBiasClamp, FLOAT slopeScaledDepthBias ),
    ( depthBias, depthBiasClamp, slopeScaledDepthBias ) )
SIR_D3D_PROC( iaSetIndexBufferStripCutValue, IASetIndexBufferStripCutValue, pNative, void,
    ( ID3D12GraphicsCommandList9 *pNative, D3D12_INDEX_BUFFER_STRIP_CUT_VALUE iBStripCutValue ),
    ( iBStripCutValue ) )
#endif

// ID3D12GraphicsCommandList10
#if defined(__ID3D12GraphicsCommandList10_INTERFACE_DEFINED__)
SIR_D3D_PROC( setProgram, SetProgram, pNative, void,
    ( ID3D12GraphicsCommandList10 *pNative, const D3D12_SET_PROGRAM_DESC *pDesc ),
    ( pDesc ) )
SIR_D3D_PROC( dispatchGraph, DispatchGraph, pNative, void,
    ( ID3D12GraphicsCommandList10 *pNative, const D3D12_DISPATCH_GRAPH_DESC *pDesc ),
    ( pDesc ) )
#endif

// ID3D12GBVDiagnostics
#if defined(__ID3D12GBVDiagnostics_INTERFACE_DEFINED__)
SIR_D3D_PROC( getGBVEntireSubresourceStatesData, GetGBVEntireSubresourceStatesData, pNative, HRESULT,
    ( ID3D12GBVDiagnostics *pNative, ID3D12Resource *pResource, int *pData, UINT dataSize ),
    ( pResource, pData, dataSize ) )
SIR_D3D_PROC( getGBVSubresourceState, GetGBVSubresourceState, pNative, HRESULT,
    ( ID3D12GBVDiagnostics *pNative, ID3D12Resource *pResource, UINT subresource, int *pData ),
    ( pResource, subresource, pData ) )
SIR_D3D_PROC( getGBVResourceUniformState, GetGBVResourceUniformState, pNative, HRESULT,
    ( ID3D12GBVDiagnostics *pNative, ID3D12Resource *pResource, int *pData ),
    ( pResource, pData ) )
SIR_D3D_PROC( getGBVResourceInfo, GetGBVResourceInfo, pNative, HRESULT,
    ( ID3D12GBVDiagnostics *pNative, ID3D12Resource *pResource, D3D12_RESOURCE_DESC *pResourceDesc, UINT32 *pResourceHash, UINT32 *pSubresourceStatesByteOffset ),
    ( pResource, pResourceDesc, pResourceHash, pSubresourceStatesByteOffset ) )
SIR_D3D_PROC( gbvReserved0, GBVReserved0, pNative, void,
    ( ID3D12GBVDiagnostics *pNative ),
    () )
SIR_D3D_PROC( gbvReserved1, GBVReserved1, pNative, void,
    ( ID3D12GBVDiagnostics *pNative ),
    () )
#endif

// IDXGISwapChain
SIR_D3D_PROC( present, Present, pSwapChain, HRESULT,
    ( IDXGISwapChain *pSwapChain, UINT syncInterval, UINT flags ),
    ( syncInterval, flags ) )
SIR_D3D_PROC( getBuffer, GetBuffer, pSwapChain, HRESULT,
    ( IDXGISwapChain *pSwapChain, UINT index, REFIID iid, void **ppSurface ),
    ( index, iid, ppSurface ) )
SIR_D3D_PROC( setFullscreenState, SetFullscreenState, pSwapChain, HRESULT,
    ( IDXGISwapChain *pSwapChain, BOOL fullscreen, IDXGIOutput *pTarget ),
    ( fullscreen, pTarget ) )
SIR_D3D_PROC( getFullscreenState, GetFullscreenState, pSwapChain, HRESULT,
    ( IDXGISwapChain *pSwapChain, BOOL *pFullscreen, IDXGIOutput **ppTarget ),
    ( pFullscreen, ppTarget ) )
SIR_D3D_PROC( getDesc, GetDesc, pSwapChain, HRESULT,
    ( IDXGISwapChain *pSwapChain, DXGI_SWAP_CHAIN_DESC *pDesc ),
    ( pDesc ) )
SIR_D3D_PROC( resizeBuffers, ResizeBuffers, pSwapChain, HRESULT,
    ( IDXGISwapChain *pSwapChain, UINT count, UINT width, UINT height, DXGI_FORMAT format, UINT flags ),
    ( count, width, height, format, flags ) )
SIR_D3D_PROC( resizeTarget, ResizeTarget, pSwapChain, HRESULT,
    ( IDXGISwapChain *pSwapChain, const DXGI_MODE_DESC *pDesc ),
    ( pDesc ) )
SIR_D3D_PROC( getContainingOutput, GetContainingOutput, pSwapChain, HRESULT,
    ( IDXGISwapChain *pSwapChain, IDXGIOutput **ppOutput ),
    ( ppOutput ) )
SIR_D3D_PROC( getFrameStatistics, GetFrameStatistics, pSwapChain, HRESULT,
    ( IDXGISwapChain *pSwapChain, DXGI_FRAME_STATISTICS *pStats ),
    ( pStats ) )
SIR_D3D_PROC( getLastPresentCount, GetLastPresentCount, pSwapChain, HRESULT,
    ( IDXGISwapChain *pSwapChain, UINT *pCount ),
    ( pCount ) )

// IDXGISwapChain1
#if defined(__IDXGISwapChain1_INTERFACE_DEFINED__)
SIR_D3D_PROC( getDesc1, GetDesc1, pSwapChain, HRESULT,
    ( IDXGISwapChain1 *pSwapChain, DXGI_SWAP_CHAIN_DESC1 *pDesc ),
    ( pDesc ) )
SIR_D3D_PROC( getFullscreenDesc, GetFullscreenDesc, pSwapChain, HRESULT,
    ( IDXGISwapChain1 *pSwapChain, DXGI_SWAP_CHAIN_FULLSCREEN_DESC *pDesc ),
    ( pDesc ) )
SIR_D3D_PROC( getHwnd, GetHwnd, pSwapChain, HRESULT,
    ( IDXGISwapChain1 *pSwapChain, HWND *pWindow ),
    ( pWindow ) )
SIR_D3D_PROC( getCoreWindow, GetCoreWindow, pSwapChain, HRESULT,
    ( IDXGISwapChain1 *pSwapChain, REFIID iid, void **ppWindow ),
    ( iid, ppWindow ) )
SIR_D3D_PROC( present1, Present1, pSwapChain, HRESULT,
    ( IDXGISwapChain1 *pSwapChain, UINT interval, UINT flags, const DXGI_PRESENT_PARAMETERS *pParameters ),
    ( interval, flags, pParameters ) )
SIR_D3D_PROC( isTemporaryMonoSupported, IsTemporaryMonoSupported, pSwapChain, BOOL,
    ( IDXGISwapChain1 *pSwapChain ),
    () )
SIR_D3D_PROC( getRestrictToOutput, GetRestrictToOutput, pSwapChain, HRESULT,
    ( IDXGISwapChain1 *pSwapChain, IDXGIOutput **ppOutput ),
    ( ppOutput ) )
SIR_D3D_PROC( setBackgroundColor, SetBackgroundColor, pSwapChain, HRESULT,
    ( IDXGISwapChain1 *pSwapChain, const DXGI_RGBA *pColor ),
    ( pColor ) )
SIR_D3D_PROC( getBackgroundColor, GetBackgroundColor, pSwapChain, HRESULT,
    ( IDXGISwapChain1 *pSwapChain, DXGI_RGBA *pColor ),
    ( pColor ) )
SIR_D3D_PROC( setRotation, SetRotation, pSwapChain, HRESULT,
    ( IDXGISwapChain1 *pSwapChain, DXGI_MODE_ROTATION rotation ),
    ( rotation ) )
SIR_D3D_PROC( getRotation, GetRotation, pSwapChain, HRESULT,
    ( IDXGISwapChain1 *pSwapChain, DXGI_MODE_ROTATION *pRotation ),
    ( pRotation ) )
#endif

// IDXGISwapChain2
#if defined(__IDXGISwapChain2_INTERFACE_DEFINED__)
SIR_D3D_PROC( setSourceSize, SetSourceSize, pSwapChain, HRESULT,
    ( IDXGISwapChain2 *pSwapChain, UINT width, UINT height ),
    ( width, height ) )
SIR_D3D_PROC( getSourceSize, GetSourceSize, pSwapChain, HRESULT,
    ( IDXGISwapChain2 *pSwapChain, UINT *pWidth, UINT *pHeight ),
    ( pWidth, pHeight ) )
SIR_D3D_PROC( setMaximumFrameLatency, SetMaximumFrameLatency, pSwapChain, HRESULT,
    ( IDXGISwapChain2 *pSwapChain, UINT latency ),
    ( latency ) )
SIR_D3D_PROC( getMaximumFrameLatency, GetMaximumFrameLatency, pSwapChain, HRESULT,
    ( IDXGISwapChain2 *pSwapChain, UINT *pLatency ),
    ( pLatency ) )
SIR_D3D_PROC( getFrameLatencyWaitableObject, GetFrameLatencyWaitableObject, pSwapChain, HANDLE,
    ( IDXGISwapChain2 *pSwapChain ),
    () )
SIR_D3D_PROC( setMatrixTransform, SetMatrixTransform, pSwapChain, HRESULT,
    ( IDXGISwapChain2 *pSwapChain, const DXGI_MATRIX_3X2_F *pMatrix ),
    ( pMatrix ) )
SIR_D3D_PROC( getMatrixTransform, GetMatrixTransform, pSwapChain, HRESULT,
    ( IDXGISwapChain2 *pSwapChain, DXGI_MATRIX_3X2_F *pMatrix ),
    ( pMatrix ) )
#endif

// IDXGISwapChain3
#if defined(__IDXGISwapChain3_INTERFACE_DEFINED__)
SIR_D3D_PROC( getCurrentBackBufferIndex, GetCurrentBackBufferIndex, pSwapChain, UINT,
    ( IDXGISwapChain3 *pSwapChain ),
    () )
SIR_D3D_PROC( checkColorSpaceSupport, CheckColorSpaceSupport, pSwapChain, HRESULT,
    ( IDXGISwapChain3 *pSwapChain, DXGI_COLOR_SPACE_TYPE colorSpace, UINT *pSupport ),
    ( colorSpace, pSupport ) )
SIR_D3D_PROC( setColorSpace1, SetColorSpace1, pSwapChain, HRESULT,
    ( IDXGISwapChain3 *pSwapChain, DXGI_COLOR_SPACE_TYPE colorSpace ),
    ( colorSpace ) )
SIR_D3D_PROC( resizeBuffers1, ResizeBuffers1, pSwapChain, HRESULT,
    ( IDXGISwapChain3 *pSwapChain, UINT count, UINT width, UINT height, DXGI_FORMAT format, UINT flags, const UINT *pNodeMasks, IUnknown *const *ppQueues ),
    ( count, width, height, format, flags, pNodeMasks, ppQueues ) )
#endif

// IDXGISwapChain4
#if defined(__IDXGISwapChain4_INTERFACE_DEFINED__)
SIR_D3D_PROC( setHDRMetaData, SetHDRMetaData, pSwapChain, HRESULT,
    ( IDXGISwapChain4 *pSwapChain, DXGI_HDR_METADATA_TYPE type, UINT size, void *pData ),
    ( type, size, pData ) )
#endif
