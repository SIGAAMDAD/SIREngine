// SPDX-License-Identifier: MPL-2.0
// Guardless native procedure inventory. Include through the matching DeviceProcMethods.inl.
// Method, native method, COM receiver, result, declaration, forwarded arguments.
// The SDK and runtime must support each optional COM interface before the method is called.
// These declarations retain the native raw-pointer ABI: pass ComPtr inputs with Get(),
// and pass ComPtr output storage with GetAddressOf() (or ReleaseAndGetAddressOf() to replace it).

// ID3D11DeviceContext
SIR_D3D_PROC( vsSetConstantBuffers, VSSetConstantBuffers, SIR_D3D11_NATIVE_CONTEXT, void,
    ( UINT startSlot, UINT count, ID3D11Buffer *const *ppValues ),
    ( startSlot, count, ppValues ) )
SIR_D3D_PROC( vsSetConstantBuffers, VSSetConstantBuffers, pContext, void,
    ( ID3D11DeviceContext *pContext, UINT startSlot, UINT count, ID3D11Buffer *const *ppValues ),
    ( startSlot, count, ppValues ) )
SIR_D3D_PROC( vsGetConstantBuffers, VSGetConstantBuffers, SIR_D3D11_NATIVE_CONTEXT, void,
    ( UINT startSlot, UINT count, ID3D11Buffer **ppValues ),
    ( startSlot, count, ppValues ) )
SIR_D3D_PROC( vsGetConstantBuffers, VSGetConstantBuffers, pContext, void,
    ( ID3D11DeviceContext *pContext, UINT startSlot, UINT count, ID3D11Buffer **ppValues ),
    ( startSlot, count, ppValues ) )
SIR_D3D_PROC( vsSetShaderResources, VSSetShaderResources, SIR_D3D11_NATIVE_CONTEXT, void,
    ( UINT startSlot, UINT count, ID3D11ShaderResourceView *const *ppValues ),
    ( startSlot, count, ppValues ) )
SIR_D3D_PROC( vsSetShaderResources, VSSetShaderResources, pContext, void,
    ( ID3D11DeviceContext *pContext, UINT startSlot, UINT count, ID3D11ShaderResourceView *const *ppValues ),
    ( startSlot, count, ppValues ) )
SIR_D3D_PROC( vsGetShaderResources, VSGetShaderResources, SIR_D3D11_NATIVE_CONTEXT, void,
    ( UINT startSlot, UINT count, ID3D11ShaderResourceView **ppValues ),
    ( startSlot, count, ppValues ) )
SIR_D3D_PROC( vsGetShaderResources, VSGetShaderResources, pContext, void,
    ( ID3D11DeviceContext *pContext, UINT startSlot, UINT count, ID3D11ShaderResourceView **ppValues ),
    ( startSlot, count, ppValues ) )
SIR_D3D_PROC( vsSetSamplers, VSSetSamplers, SIR_D3D11_NATIVE_CONTEXT, void,
    ( UINT startSlot, UINT count, ID3D11SamplerState *const *ppValues ),
    ( startSlot, count, ppValues ) )
SIR_D3D_PROC( vsSetSamplers, VSSetSamplers, pContext, void,
    ( ID3D11DeviceContext *pContext, UINT startSlot, UINT count, ID3D11SamplerState *const *ppValues ),
    ( startSlot, count, ppValues ) )
SIR_D3D_PROC( vsGetSamplers, VSGetSamplers, SIR_D3D11_NATIVE_CONTEXT, void,
    ( UINT startSlot, UINT count, ID3D11SamplerState **ppValues ),
    ( startSlot, count, ppValues ) )
SIR_D3D_PROC( vsGetSamplers, VSGetSamplers, pContext, void,
    ( ID3D11DeviceContext *pContext, UINT startSlot, UINT count, ID3D11SamplerState **ppValues ),
    ( startSlot, count, ppValues ) )
SIR_D3D_PROC( vsSetShader, VSSetShader, SIR_D3D11_NATIVE_CONTEXT, void,
    ( ID3D11VertexShader *pShader, ID3D11ClassInstance *const *ppInstances, UINT instanceCount ),
    ( pShader, ppInstances, instanceCount ) )
SIR_D3D_PROC( vsSetShader, VSSetShader, pContext, void,
    ( ID3D11DeviceContext *pContext, ID3D11VertexShader *pShader, ID3D11ClassInstance *const *ppInstances, UINT instanceCount ),
    ( pShader, ppInstances, instanceCount ) )
SIR_D3D_PROC( vsGetShader, VSGetShader, SIR_D3D11_NATIVE_CONTEXT, void,
    ( ID3D11VertexShader **ppShader, ID3D11ClassInstance **ppInstances, UINT *pInstanceCount ),
    ( ppShader, ppInstances, pInstanceCount ) )
SIR_D3D_PROC( vsGetShader, VSGetShader, pContext, void,
    ( ID3D11DeviceContext *pContext, ID3D11VertexShader **ppShader, ID3D11ClassInstance **ppInstances, UINT *pInstanceCount ),
    ( ppShader, ppInstances, pInstanceCount ) )
SIR_D3D_PROC( psSetConstantBuffers, PSSetConstantBuffers, SIR_D3D11_NATIVE_CONTEXT, void,
    ( UINT startSlot, UINT count, ID3D11Buffer *const *ppValues ),
    ( startSlot, count, ppValues ) )
SIR_D3D_PROC( psSetConstantBuffers, PSSetConstantBuffers, pContext, void,
    ( ID3D11DeviceContext *pContext, UINT startSlot, UINT count, ID3D11Buffer *const *ppValues ),
    ( startSlot, count, ppValues ) )
SIR_D3D_PROC( psGetConstantBuffers, PSGetConstantBuffers, SIR_D3D11_NATIVE_CONTEXT, void,
    ( UINT startSlot, UINT count, ID3D11Buffer **ppValues ),
    ( startSlot, count, ppValues ) )
SIR_D3D_PROC( psGetConstantBuffers, PSGetConstantBuffers, pContext, void,
    ( ID3D11DeviceContext *pContext, UINT startSlot, UINT count, ID3D11Buffer **ppValues ),
    ( startSlot, count, ppValues ) )
SIR_D3D_PROC( psSetShaderResources, PSSetShaderResources, SIR_D3D11_NATIVE_CONTEXT, void,
    ( UINT startSlot, UINT count, ID3D11ShaderResourceView *const *ppValues ),
    ( startSlot, count, ppValues ) )
SIR_D3D_PROC( psSetShaderResources, PSSetShaderResources, pContext, void,
    ( ID3D11DeviceContext *pContext, UINT startSlot, UINT count, ID3D11ShaderResourceView *const *ppValues ),
    ( startSlot, count, ppValues ) )
SIR_D3D_PROC( psGetShaderResources, PSGetShaderResources, SIR_D3D11_NATIVE_CONTEXT, void,
    ( UINT startSlot, UINT count, ID3D11ShaderResourceView **ppValues ),
    ( startSlot, count, ppValues ) )
SIR_D3D_PROC( psGetShaderResources, PSGetShaderResources, pContext, void,
    ( ID3D11DeviceContext *pContext, UINT startSlot, UINT count, ID3D11ShaderResourceView **ppValues ),
    ( startSlot, count, ppValues ) )
SIR_D3D_PROC( psSetSamplers, PSSetSamplers, SIR_D3D11_NATIVE_CONTEXT, void,
    ( UINT startSlot, UINT count, ID3D11SamplerState *const *ppValues ),
    ( startSlot, count, ppValues ) )
SIR_D3D_PROC( psSetSamplers, PSSetSamplers, pContext, void,
    ( ID3D11DeviceContext *pContext, UINT startSlot, UINT count, ID3D11SamplerState *const *ppValues ),
    ( startSlot, count, ppValues ) )
SIR_D3D_PROC( psGetSamplers, PSGetSamplers, SIR_D3D11_NATIVE_CONTEXT, void,
    ( UINT startSlot, UINT count, ID3D11SamplerState **ppValues ),
    ( startSlot, count, ppValues ) )
SIR_D3D_PROC( psGetSamplers, PSGetSamplers, pContext, void,
    ( ID3D11DeviceContext *pContext, UINT startSlot, UINT count, ID3D11SamplerState **ppValues ),
    ( startSlot, count, ppValues ) )
SIR_D3D_PROC( psSetShader, PSSetShader, SIR_D3D11_NATIVE_CONTEXT, void,
    ( ID3D11PixelShader *pShader, ID3D11ClassInstance *const *ppInstances, UINT instanceCount ),
    ( pShader, ppInstances, instanceCount ) )
SIR_D3D_PROC( psSetShader, PSSetShader, pContext, void,
    ( ID3D11DeviceContext *pContext, ID3D11PixelShader *pShader, ID3D11ClassInstance *const *ppInstances, UINT instanceCount ),
    ( pShader, ppInstances, instanceCount ) )
SIR_D3D_PROC( psGetShader, PSGetShader, SIR_D3D11_NATIVE_CONTEXT, void,
    ( ID3D11PixelShader **ppShader, ID3D11ClassInstance **ppInstances, UINT *pInstanceCount ),
    ( ppShader, ppInstances, pInstanceCount ) )
SIR_D3D_PROC( psGetShader, PSGetShader, pContext, void,
    ( ID3D11DeviceContext *pContext, ID3D11PixelShader **ppShader, ID3D11ClassInstance **ppInstances, UINT *pInstanceCount ),
    ( ppShader, ppInstances, pInstanceCount ) )
SIR_D3D_PROC( gsSetConstantBuffers, GSSetConstantBuffers, SIR_D3D11_NATIVE_CONTEXT, void,
    ( UINT startSlot, UINT count, ID3D11Buffer *const *ppValues ),
    ( startSlot, count, ppValues ) )
SIR_D3D_PROC( gsSetConstantBuffers, GSSetConstantBuffers, pContext, void,
    ( ID3D11DeviceContext *pContext, UINT startSlot, UINT count, ID3D11Buffer *const *ppValues ),
    ( startSlot, count, ppValues ) )
SIR_D3D_PROC( gsGetConstantBuffers, GSGetConstantBuffers, SIR_D3D11_NATIVE_CONTEXT, void,
    ( UINT startSlot, UINT count, ID3D11Buffer **ppValues ),
    ( startSlot, count, ppValues ) )
SIR_D3D_PROC( gsGetConstantBuffers, GSGetConstantBuffers, pContext, void,
    ( ID3D11DeviceContext *pContext, UINT startSlot, UINT count, ID3D11Buffer **ppValues ),
    ( startSlot, count, ppValues ) )
SIR_D3D_PROC( gsSetShaderResources, GSSetShaderResources, SIR_D3D11_NATIVE_CONTEXT, void,
    ( UINT startSlot, UINT count, ID3D11ShaderResourceView *const *ppValues ),
    ( startSlot, count, ppValues ) )
SIR_D3D_PROC( gsSetShaderResources, GSSetShaderResources, pContext, void,
    ( ID3D11DeviceContext *pContext, UINT startSlot, UINT count, ID3D11ShaderResourceView *const *ppValues ),
    ( startSlot, count, ppValues ) )
SIR_D3D_PROC( gsGetShaderResources, GSGetShaderResources, SIR_D3D11_NATIVE_CONTEXT, void,
    ( UINT startSlot, UINT count, ID3D11ShaderResourceView **ppValues ),
    ( startSlot, count, ppValues ) )
SIR_D3D_PROC( gsGetShaderResources, GSGetShaderResources, pContext, void,
    ( ID3D11DeviceContext *pContext, UINT startSlot, UINT count, ID3D11ShaderResourceView **ppValues ),
    ( startSlot, count, ppValues ) )
SIR_D3D_PROC( gsSetSamplers, GSSetSamplers, SIR_D3D11_NATIVE_CONTEXT, void,
    ( UINT startSlot, UINT count, ID3D11SamplerState *const *ppValues ),
    ( startSlot, count, ppValues ) )
SIR_D3D_PROC( gsSetSamplers, GSSetSamplers, pContext, void,
    ( ID3D11DeviceContext *pContext, UINT startSlot, UINT count, ID3D11SamplerState *const *ppValues ),
    ( startSlot, count, ppValues ) )
SIR_D3D_PROC( gsGetSamplers, GSGetSamplers, SIR_D3D11_NATIVE_CONTEXT, void,
    ( UINT startSlot, UINT count, ID3D11SamplerState **ppValues ),
    ( startSlot, count, ppValues ) )
SIR_D3D_PROC( gsGetSamplers, GSGetSamplers, pContext, void,
    ( ID3D11DeviceContext *pContext, UINT startSlot, UINT count, ID3D11SamplerState **ppValues ),
    ( startSlot, count, ppValues ) )
SIR_D3D_PROC( gsSetShader, GSSetShader, SIR_D3D11_NATIVE_CONTEXT, void,
    ( ID3D11GeometryShader *pShader, ID3D11ClassInstance *const *ppInstances, UINT instanceCount ),
    ( pShader, ppInstances, instanceCount ) )
SIR_D3D_PROC( gsSetShader, GSSetShader, pContext, void,
    ( ID3D11DeviceContext *pContext, ID3D11GeometryShader *pShader, ID3D11ClassInstance *const *ppInstances, UINT instanceCount ),
    ( pShader, ppInstances, instanceCount ) )
SIR_D3D_PROC( gsGetShader, GSGetShader, SIR_D3D11_NATIVE_CONTEXT, void,
    ( ID3D11GeometryShader **ppShader, ID3D11ClassInstance **ppInstances, UINT *pInstanceCount ),
    ( ppShader, ppInstances, pInstanceCount ) )
SIR_D3D_PROC( gsGetShader, GSGetShader, pContext, void,
    ( ID3D11DeviceContext *pContext, ID3D11GeometryShader **ppShader, ID3D11ClassInstance **ppInstances, UINT *pInstanceCount ),
    ( ppShader, ppInstances, pInstanceCount ) )
SIR_D3D_PROC( hsSetConstantBuffers, HSSetConstantBuffers, SIR_D3D11_NATIVE_CONTEXT, void,
    ( UINT startSlot, UINT count, ID3D11Buffer *const *ppValues ),
    ( startSlot, count, ppValues ) )
SIR_D3D_PROC( hsSetConstantBuffers, HSSetConstantBuffers, pContext, void,
    ( ID3D11DeviceContext *pContext, UINT startSlot, UINT count, ID3D11Buffer *const *ppValues ),
    ( startSlot, count, ppValues ) )
SIR_D3D_PROC( hsGetConstantBuffers, HSGetConstantBuffers, SIR_D3D11_NATIVE_CONTEXT, void,
    ( UINT startSlot, UINT count, ID3D11Buffer **ppValues ),
    ( startSlot, count, ppValues ) )
SIR_D3D_PROC( hsGetConstantBuffers, HSGetConstantBuffers, pContext, void,
    ( ID3D11DeviceContext *pContext, UINT startSlot, UINT count, ID3D11Buffer **ppValues ),
    ( startSlot, count, ppValues ) )
SIR_D3D_PROC( hsSetShaderResources, HSSetShaderResources, SIR_D3D11_NATIVE_CONTEXT, void,
    ( UINT startSlot, UINT count, ID3D11ShaderResourceView *const *ppValues ),
    ( startSlot, count, ppValues ) )
SIR_D3D_PROC( hsSetShaderResources, HSSetShaderResources, pContext, void,
    ( ID3D11DeviceContext *pContext, UINT startSlot, UINT count, ID3D11ShaderResourceView *const *ppValues ),
    ( startSlot, count, ppValues ) )
SIR_D3D_PROC( hsGetShaderResources, HSGetShaderResources, SIR_D3D11_NATIVE_CONTEXT, void,
    ( UINT startSlot, UINT count, ID3D11ShaderResourceView **ppValues ),
    ( startSlot, count, ppValues ) )
SIR_D3D_PROC( hsGetShaderResources, HSGetShaderResources, pContext, void,
    ( ID3D11DeviceContext *pContext, UINT startSlot, UINT count, ID3D11ShaderResourceView **ppValues ),
    ( startSlot, count, ppValues ) )
SIR_D3D_PROC( hsSetSamplers, HSSetSamplers, SIR_D3D11_NATIVE_CONTEXT, void,
    ( UINT startSlot, UINT count, ID3D11SamplerState *const *ppValues ),
    ( startSlot, count, ppValues ) )
SIR_D3D_PROC( hsSetSamplers, HSSetSamplers, pContext, void,
    ( ID3D11DeviceContext *pContext, UINT startSlot, UINT count, ID3D11SamplerState *const *ppValues ),
    ( startSlot, count, ppValues ) )
SIR_D3D_PROC( hsGetSamplers, HSGetSamplers, SIR_D3D11_NATIVE_CONTEXT, void,
    ( UINT startSlot, UINT count, ID3D11SamplerState **ppValues ),
    ( startSlot, count, ppValues ) )
SIR_D3D_PROC( hsGetSamplers, HSGetSamplers, pContext, void,
    ( ID3D11DeviceContext *pContext, UINT startSlot, UINT count, ID3D11SamplerState **ppValues ),
    ( startSlot, count, ppValues ) )
SIR_D3D_PROC( hsSetShader, HSSetShader, SIR_D3D11_NATIVE_CONTEXT, void,
    ( ID3D11HullShader *pShader, ID3D11ClassInstance *const *ppInstances, UINT instanceCount ),
    ( pShader, ppInstances, instanceCount ) )
SIR_D3D_PROC( hsSetShader, HSSetShader, pContext, void,
    ( ID3D11DeviceContext *pContext, ID3D11HullShader *pShader, ID3D11ClassInstance *const *ppInstances, UINT instanceCount ),
    ( pShader, ppInstances, instanceCount ) )
SIR_D3D_PROC( hsGetShader, HSGetShader, SIR_D3D11_NATIVE_CONTEXT, void,
    ( ID3D11HullShader **ppShader, ID3D11ClassInstance **ppInstances, UINT *pInstanceCount ),
    ( ppShader, ppInstances, pInstanceCount ) )
SIR_D3D_PROC( hsGetShader, HSGetShader, pContext, void,
    ( ID3D11DeviceContext *pContext, ID3D11HullShader **ppShader, ID3D11ClassInstance **ppInstances, UINT *pInstanceCount ),
    ( ppShader, ppInstances, pInstanceCount ) )
SIR_D3D_PROC( dsSetConstantBuffers, DSSetConstantBuffers, SIR_D3D11_NATIVE_CONTEXT, void,
    ( UINT startSlot, UINT count, ID3D11Buffer *const *ppValues ),
    ( startSlot, count, ppValues ) )
SIR_D3D_PROC( dsSetConstantBuffers, DSSetConstantBuffers, pContext, void,
    ( ID3D11DeviceContext *pContext, UINT startSlot, UINT count, ID3D11Buffer *const *ppValues ),
    ( startSlot, count, ppValues ) )
SIR_D3D_PROC( dsGetConstantBuffers, DSGetConstantBuffers, SIR_D3D11_NATIVE_CONTEXT, void,
    ( UINT startSlot, UINT count, ID3D11Buffer **ppValues ),
    ( startSlot, count, ppValues ) )
SIR_D3D_PROC( dsGetConstantBuffers, DSGetConstantBuffers, pContext, void,
    ( ID3D11DeviceContext *pContext, UINT startSlot, UINT count, ID3D11Buffer **ppValues ),
    ( startSlot, count, ppValues ) )
SIR_D3D_PROC( dsSetShaderResources, DSSetShaderResources, SIR_D3D11_NATIVE_CONTEXT, void,
    ( UINT startSlot, UINT count, ID3D11ShaderResourceView *const *ppValues ),
    ( startSlot, count, ppValues ) )
SIR_D3D_PROC( dsSetShaderResources, DSSetShaderResources, pContext, void,
    ( ID3D11DeviceContext *pContext, UINT startSlot, UINT count, ID3D11ShaderResourceView *const *ppValues ),
    ( startSlot, count, ppValues ) )
SIR_D3D_PROC( dsGetShaderResources, DSGetShaderResources, SIR_D3D11_NATIVE_CONTEXT, void,
    ( UINT startSlot, UINT count, ID3D11ShaderResourceView **ppValues ),
    ( startSlot, count, ppValues ) )
SIR_D3D_PROC( dsGetShaderResources, DSGetShaderResources, pContext, void,
    ( ID3D11DeviceContext *pContext, UINT startSlot, UINT count, ID3D11ShaderResourceView **ppValues ),
    ( startSlot, count, ppValues ) )
SIR_D3D_PROC( dsSetSamplers, DSSetSamplers, SIR_D3D11_NATIVE_CONTEXT, void,
    ( UINT startSlot, UINT count, ID3D11SamplerState *const *ppValues ),
    ( startSlot, count, ppValues ) )
SIR_D3D_PROC( dsSetSamplers, DSSetSamplers, pContext, void,
    ( ID3D11DeviceContext *pContext, UINT startSlot, UINT count, ID3D11SamplerState *const *ppValues ),
    ( startSlot, count, ppValues ) )
SIR_D3D_PROC( dsGetSamplers, DSGetSamplers, SIR_D3D11_NATIVE_CONTEXT, void,
    ( UINT startSlot, UINT count, ID3D11SamplerState **ppValues ),
    ( startSlot, count, ppValues ) )
SIR_D3D_PROC( dsGetSamplers, DSGetSamplers, pContext, void,
    ( ID3D11DeviceContext *pContext, UINT startSlot, UINT count, ID3D11SamplerState **ppValues ),
    ( startSlot, count, ppValues ) )
SIR_D3D_PROC( dsSetShader, DSSetShader, SIR_D3D11_NATIVE_CONTEXT, void,
    ( ID3D11DomainShader *pShader, ID3D11ClassInstance *const *ppInstances, UINT instanceCount ),
    ( pShader, ppInstances, instanceCount ) )
SIR_D3D_PROC( dsSetShader, DSSetShader, pContext, void,
    ( ID3D11DeviceContext *pContext, ID3D11DomainShader *pShader, ID3D11ClassInstance *const *ppInstances, UINT instanceCount ),
    ( pShader, ppInstances, instanceCount ) )
SIR_D3D_PROC( dsGetShader, DSGetShader, SIR_D3D11_NATIVE_CONTEXT, void,
    ( ID3D11DomainShader **ppShader, ID3D11ClassInstance **ppInstances, UINT *pInstanceCount ),
    ( ppShader, ppInstances, pInstanceCount ) )
SIR_D3D_PROC( dsGetShader, DSGetShader, pContext, void,
    ( ID3D11DeviceContext *pContext, ID3D11DomainShader **ppShader, ID3D11ClassInstance **ppInstances, UINT *pInstanceCount ),
    ( ppShader, ppInstances, pInstanceCount ) )
SIR_D3D_PROC( csSetConstantBuffers, CSSetConstantBuffers, SIR_D3D11_NATIVE_CONTEXT, void,
    ( UINT startSlot, UINT count, ID3D11Buffer *const *ppValues ),
    ( startSlot, count, ppValues ) )
SIR_D3D_PROC( csSetConstantBuffers, CSSetConstantBuffers, pContext, void,
    ( ID3D11DeviceContext *pContext, UINT startSlot, UINT count, ID3D11Buffer *const *ppValues ),
    ( startSlot, count, ppValues ) )
SIR_D3D_PROC( csGetConstantBuffers, CSGetConstantBuffers, SIR_D3D11_NATIVE_CONTEXT, void,
    ( UINT startSlot, UINT count, ID3D11Buffer **ppValues ),
    ( startSlot, count, ppValues ) )
SIR_D3D_PROC( csGetConstantBuffers, CSGetConstantBuffers, pContext, void,
    ( ID3D11DeviceContext *pContext, UINT startSlot, UINT count, ID3D11Buffer **ppValues ),
    ( startSlot, count, ppValues ) )
SIR_D3D_PROC( csSetShaderResources, CSSetShaderResources, SIR_D3D11_NATIVE_CONTEXT, void,
    ( UINT startSlot, UINT count, ID3D11ShaderResourceView *const *ppValues ),
    ( startSlot, count, ppValues ) )
SIR_D3D_PROC( csSetShaderResources, CSSetShaderResources, pContext, void,
    ( ID3D11DeviceContext *pContext, UINT startSlot, UINT count, ID3D11ShaderResourceView *const *ppValues ),
    ( startSlot, count, ppValues ) )
SIR_D3D_PROC( csGetShaderResources, CSGetShaderResources, SIR_D3D11_NATIVE_CONTEXT, void,
    ( UINT startSlot, UINT count, ID3D11ShaderResourceView **ppValues ),
    ( startSlot, count, ppValues ) )
SIR_D3D_PROC( csGetShaderResources, CSGetShaderResources, pContext, void,
    ( ID3D11DeviceContext *pContext, UINT startSlot, UINT count, ID3D11ShaderResourceView **ppValues ),
    ( startSlot, count, ppValues ) )
SIR_D3D_PROC( csSetSamplers, CSSetSamplers, SIR_D3D11_NATIVE_CONTEXT, void,
    ( UINT startSlot, UINT count, ID3D11SamplerState *const *ppValues ),
    ( startSlot, count, ppValues ) )
SIR_D3D_PROC( csSetSamplers, CSSetSamplers, pContext, void,
    ( ID3D11DeviceContext *pContext, UINT startSlot, UINT count, ID3D11SamplerState *const *ppValues ),
    ( startSlot, count, ppValues ) )
SIR_D3D_PROC( csGetSamplers, CSGetSamplers, SIR_D3D11_NATIVE_CONTEXT, void,
    ( UINT startSlot, UINT count, ID3D11SamplerState **ppValues ),
    ( startSlot, count, ppValues ) )
SIR_D3D_PROC( csGetSamplers, CSGetSamplers, pContext, void,
    ( ID3D11DeviceContext *pContext, UINT startSlot, UINT count, ID3D11SamplerState **ppValues ),
    ( startSlot, count, ppValues ) )
SIR_D3D_PROC( csSetShader, CSSetShader, SIR_D3D11_NATIVE_CONTEXT, void,
    ( ID3D11ComputeShader *pShader, ID3D11ClassInstance *const *ppInstances, UINT instanceCount ),
    ( pShader, ppInstances, instanceCount ) )
SIR_D3D_PROC( csSetShader, CSSetShader, pContext, void,
    ( ID3D11DeviceContext *pContext, ID3D11ComputeShader *pShader, ID3D11ClassInstance *const *ppInstances, UINT instanceCount ),
    ( pShader, ppInstances, instanceCount ) )
SIR_D3D_PROC( csGetShader, CSGetShader, SIR_D3D11_NATIVE_CONTEXT, void,
    ( ID3D11ComputeShader **ppShader, ID3D11ClassInstance **ppInstances, UINT *pInstanceCount ),
    ( ppShader, ppInstances, pInstanceCount ) )
SIR_D3D_PROC( csGetShader, CSGetShader, pContext, void,
    ( ID3D11DeviceContext *pContext, ID3D11ComputeShader **ppShader, ID3D11ClassInstance **ppInstances, UINT *pInstanceCount ),
    ( ppShader, ppInstances, pInstanceCount ) )
SIR_D3D_PROC( draw, Draw, SIR_D3D11_NATIVE_CONTEXT, void,
    ( UINT vertexCount, UINT firstVertex ),
    ( vertexCount, firstVertex ) )
SIR_D3D_PROC( draw, Draw, pContext, void,
    ( ID3D11DeviceContext *pContext, UINT vertexCount, UINT firstVertex ),
    ( vertexCount, firstVertex ) )
SIR_D3D_PROC( drawIndexed, DrawIndexed, SIR_D3D11_NATIVE_CONTEXT, void,
    ( UINT indexCount, UINT firstIndex, INT baseVertex ),
    ( indexCount, firstIndex, baseVertex ) )
SIR_D3D_PROC( drawIndexed, DrawIndexed, pContext, void,
    ( ID3D11DeviceContext *pContext, UINT indexCount, UINT firstIndex, INT baseVertex ),
    ( indexCount, firstIndex, baseVertex ) )
SIR_D3D_PROC( drawInstanced, DrawInstanced, SIR_D3D11_NATIVE_CONTEXT, void,
    ( UINT vertexCount, UINT instanceCount, UINT firstVertex, UINT firstInstance ),
    ( vertexCount, instanceCount, firstVertex, firstInstance ) )
SIR_D3D_PROC( drawInstanced, DrawInstanced, pContext, void,
    ( ID3D11DeviceContext *pContext, UINT vertexCount, UINT instanceCount, UINT firstVertex, UINT firstInstance ),
    ( vertexCount, instanceCount, firstVertex, firstInstance ) )
SIR_D3D_PROC( drawIndexedInstanced, DrawIndexedInstanced, SIR_D3D11_NATIVE_CONTEXT, void,
    ( UINT indexCount, UINT instanceCount, UINT firstIndex, INT baseVertex, UINT firstInstance ),
    ( indexCount, instanceCount, firstIndex, baseVertex, firstInstance ) )
SIR_D3D_PROC( drawIndexedInstanced, DrawIndexedInstanced, pContext, void,
    ( ID3D11DeviceContext *pContext, UINT indexCount, UINT instanceCount, UINT firstIndex, INT baseVertex, UINT firstInstance ),
    ( indexCount, instanceCount, firstIndex, baseVertex, firstInstance ) )
SIR_D3D_PROC( drawAuto, DrawAuto, SIR_D3D11_NATIVE_CONTEXT, void,
    ( void ),
    () )
SIR_D3D_PROC( drawAuto, DrawAuto, pContext, void,
    ( ID3D11DeviceContext *pContext ),
    () )
SIR_D3D_PROC( iaSetInputLayout, IASetInputLayout, SIR_D3D11_NATIVE_CONTEXT, void,
    ( ID3D11InputLayout *pLayout ),
    ( pLayout ) )
SIR_D3D_PROC( iaSetInputLayout, IASetInputLayout, pContext, void,
    ( ID3D11DeviceContext *pContext, ID3D11InputLayout *pLayout ),
    ( pLayout ) )
SIR_D3D_PROC( iaGetInputLayout, IAGetInputLayout, SIR_D3D11_NATIVE_CONTEXT, void,
    ( ID3D11InputLayout **ppLayout ),
    ( ppLayout ) )
SIR_D3D_PROC( iaGetInputLayout, IAGetInputLayout, pContext, void,
    ( ID3D11DeviceContext *pContext, ID3D11InputLayout **ppLayout ),
    ( ppLayout ) )
SIR_D3D_PROC( iaSetVertexBuffers, IASetVertexBuffers, SIR_D3D11_NATIVE_CONTEXT, void,
    ( UINT startSlot, UINT count, ID3D11Buffer *const *ppBuffers, const UINT *pStrides, const UINT *pOffsets ),
    ( startSlot, count, ppBuffers, pStrides, pOffsets ) )
SIR_D3D_PROC( iaSetVertexBuffers, IASetVertexBuffers, pContext, void,
    ( ID3D11DeviceContext *pContext, UINT startSlot, UINT count, ID3D11Buffer *const *ppBuffers, const UINT *pStrides, const UINT *pOffsets ),
    ( startSlot, count, ppBuffers, pStrides, pOffsets ) )
SIR_D3D_PROC( iaGetVertexBuffers, IAGetVertexBuffers, SIR_D3D11_NATIVE_CONTEXT, void,
    ( UINT startSlot, UINT count, ID3D11Buffer **ppBuffers, UINT *pStrides, UINT *pOffsets ),
    ( startSlot, count, ppBuffers, pStrides, pOffsets ) )
SIR_D3D_PROC( iaGetVertexBuffers, IAGetVertexBuffers, pContext, void,
    ( ID3D11DeviceContext *pContext, UINT startSlot, UINT count, ID3D11Buffer **ppBuffers, UINT *pStrides, UINT *pOffsets ),
    ( startSlot, count, ppBuffers, pStrides, pOffsets ) )
SIR_D3D_PROC( iaSetIndexBuffer, IASetIndexBuffer, SIR_D3D11_NATIVE_CONTEXT, void,
    ( ID3D11Buffer *pBuffer, DXGI_FORMAT format, UINT offset ),
    ( pBuffer, format, offset ) )
SIR_D3D_PROC( iaSetIndexBuffer, IASetIndexBuffer, pContext, void,
    ( ID3D11DeviceContext *pContext, ID3D11Buffer *pBuffer, DXGI_FORMAT format, UINT offset ),
    ( pBuffer, format, offset ) )
SIR_D3D_PROC( iaGetIndexBuffer, IAGetIndexBuffer, SIR_D3D11_NATIVE_CONTEXT, void,
    ( ID3D11Buffer **ppBuffer, DXGI_FORMAT *pFormat, UINT *pOffset ),
    ( ppBuffer, pFormat, pOffset ) )
SIR_D3D_PROC( iaGetIndexBuffer, IAGetIndexBuffer, pContext, void,
    ( ID3D11DeviceContext *pContext, ID3D11Buffer **ppBuffer, DXGI_FORMAT *pFormat, UINT *pOffset ),
    ( ppBuffer, pFormat, pOffset ) )
SIR_D3D_PROC( iaSetPrimitiveTopology, IASetPrimitiveTopology, SIR_D3D11_NATIVE_CONTEXT, void,
    ( D3D11_PRIMITIVE_TOPOLOGY topology ),
    ( topology ) )
SIR_D3D_PROC( iaSetPrimitiveTopology, IASetPrimitiveTopology, pContext, void,
    ( ID3D11DeviceContext *pContext, D3D11_PRIMITIVE_TOPOLOGY topology ),
    ( topology ) )
SIR_D3D_PROC( iaGetPrimitiveTopology, IAGetPrimitiveTopology, SIR_D3D11_NATIVE_CONTEXT, void,
    ( D3D11_PRIMITIVE_TOPOLOGY *pTopology ),
    ( pTopology ) )
SIR_D3D_PROC( iaGetPrimitiveTopology, IAGetPrimitiveTopology, pContext, void,
    ( ID3D11DeviceContext *pContext, D3D11_PRIMITIVE_TOPOLOGY *pTopology ),
    ( pTopology ) )
SIR_D3D_PROC( setPredication, SetPredication, SIR_D3D11_NATIVE_CONTEXT, void,
    ( ID3D11Predicate *pPredicate, BOOL value ),
    ( pPredicate, value ) )
SIR_D3D_PROC( setPredication, SetPredication, pContext, void,
    ( ID3D11DeviceContext *pContext, ID3D11Predicate *pPredicate, BOOL value ),
    ( pPredicate, value ) )
SIR_D3D_PROC( getPredication, GetPredication, SIR_D3D11_NATIVE_CONTEXT, void,
    ( ID3D11Predicate **ppPredicate, BOOL *pValue ),
    ( ppPredicate, pValue ) )
SIR_D3D_PROC( getPredication, GetPredication, pContext, void,
    ( ID3D11DeviceContext *pContext, ID3D11Predicate **ppPredicate, BOOL *pValue ),
    ( ppPredicate, pValue ) )
SIR_D3D_PROC( omSetRenderTargets, OMSetRenderTargets, SIR_D3D11_NATIVE_CONTEXT, void,
    ( UINT count, ID3D11RenderTargetView *const *ppTargets, ID3D11DepthStencilView *pDepth ),
    ( count, ppTargets, pDepth ) )
SIR_D3D_PROC( omSetRenderTargets, OMSetRenderTargets, pContext, void,
    ( ID3D11DeviceContext *pContext, UINT count, ID3D11RenderTargetView *const *ppTargets, ID3D11DepthStencilView *pDepth ),
    ( count, ppTargets, pDepth ) )
SIR_D3D_PROC( omGetRenderTargets, OMGetRenderTargets, SIR_D3D11_NATIVE_CONTEXT, void,
    ( UINT count, ID3D11RenderTargetView **ppTargets, ID3D11DepthStencilView **ppDepth ),
    ( count, ppTargets, ppDepth ) )
SIR_D3D_PROC( omGetRenderTargets, OMGetRenderTargets, pContext, void,
    ( ID3D11DeviceContext *pContext, UINT count, ID3D11RenderTargetView **ppTargets, ID3D11DepthStencilView **ppDepth ),
    ( count, ppTargets, ppDepth ) )
SIR_D3D_PROC( omSetBlendState, OMSetBlendState, SIR_D3D11_NATIVE_CONTEXT, void,
    ( ID3D11BlendState *pState, const FLOAT blendFactor[4], UINT sampleMask ),
    ( pState, blendFactor, sampleMask ) )
SIR_D3D_PROC( omSetBlendState, OMSetBlendState, pContext, void,
    ( ID3D11DeviceContext *pContext, ID3D11BlendState *pState, const FLOAT blendFactor[4], UINT sampleMask ),
    ( pState, blendFactor, sampleMask ) )
SIR_D3D_PROC( omGetBlendState, OMGetBlendState, SIR_D3D11_NATIVE_CONTEXT, void,
    ( ID3D11BlendState **ppState, FLOAT blendFactor[4], UINT *pSampleMask ),
    ( ppState, blendFactor, pSampleMask ) )
SIR_D3D_PROC( omGetBlendState, OMGetBlendState, pContext, void,
    ( ID3D11DeviceContext *pContext, ID3D11BlendState **ppState, FLOAT blendFactor[4], UINT *pSampleMask ),
    ( ppState, blendFactor, pSampleMask ) )
SIR_D3D_PROC( omSetDepthStencilState, OMSetDepthStencilState, SIR_D3D11_NATIVE_CONTEXT, void,
    ( ID3D11DepthStencilState *pState, UINT stencilRef ),
    ( pState, stencilRef ) )
SIR_D3D_PROC( omSetDepthStencilState, OMSetDepthStencilState, pContext, void,
    ( ID3D11DeviceContext *pContext, ID3D11DepthStencilState *pState, UINT stencilRef ),
    ( pState, stencilRef ) )
SIR_D3D_PROC( omGetDepthStencilState, OMGetDepthStencilState, SIR_D3D11_NATIVE_CONTEXT, void,
    ( ID3D11DepthStencilState **ppState, UINT *pStencilRef ),
    ( ppState, pStencilRef ) )
SIR_D3D_PROC( omGetDepthStencilState, OMGetDepthStencilState, pContext, void,
    ( ID3D11DeviceContext *pContext, ID3D11DepthStencilState **ppState, UINT *pStencilRef ),
    ( ppState, pStencilRef ) )
SIR_D3D_PROC( soSetTargets, SOSetTargets, SIR_D3D11_NATIVE_CONTEXT, void,
    ( UINT count, ID3D11Buffer *const *ppTargets, const UINT *pOffsets ),
    ( count, ppTargets, pOffsets ) )
SIR_D3D_PROC( soSetTargets, SOSetTargets, pContext, void,
    ( ID3D11DeviceContext *pContext, UINT count, ID3D11Buffer *const *ppTargets, const UINT *pOffsets ),
    ( count, ppTargets, pOffsets ) )
SIR_D3D_PROC( rsSetState, RSSetState, SIR_D3D11_NATIVE_CONTEXT, void,
    ( ID3D11RasterizerState *pState ),
    ( pState ) )
SIR_D3D_PROC( rsSetState, RSSetState, pContext, void,
    ( ID3D11DeviceContext *pContext, ID3D11RasterizerState *pState ),
    ( pState ) )
SIR_D3D_PROC( rsGetState, RSGetState, SIR_D3D11_NATIVE_CONTEXT, void,
    ( ID3D11RasterizerState **ppState ),
    ( ppState ) )
SIR_D3D_PROC( rsGetState, RSGetState, pContext, void,
    ( ID3D11DeviceContext *pContext, ID3D11RasterizerState **ppState ),
    ( ppState ) )
SIR_D3D_PROC( rsSetViewports, RSSetViewports, SIR_D3D11_NATIVE_CONTEXT, void,
    ( UINT count, const D3D11_VIEWPORT *pViewports ),
    ( count, pViewports ) )
SIR_D3D_PROC( rsSetViewports, RSSetViewports, pContext, void,
    ( ID3D11DeviceContext *pContext, UINT count, const D3D11_VIEWPORT *pViewports ),
    ( count, pViewports ) )
SIR_D3D_PROC( rsGetViewports, RSGetViewports, SIR_D3D11_NATIVE_CONTEXT, void,
    ( UINT *pCount, D3D11_VIEWPORT *pViewports ),
    ( pCount, pViewports ) )
SIR_D3D_PROC( rsGetViewports, RSGetViewports, pContext, void,
    ( ID3D11DeviceContext *pContext, UINT *pCount, D3D11_VIEWPORT *pViewports ),
    ( pCount, pViewports ) )
SIR_D3D_PROC( rsSetScissorRects, RSSetScissorRects, SIR_D3D11_NATIVE_CONTEXT, void,
    ( UINT count, const D3D11_RECT *pRects ),
    ( count, pRects ) )
SIR_D3D_PROC( rsSetScissorRects, RSSetScissorRects, pContext, void,
    ( ID3D11DeviceContext *pContext, UINT count, const D3D11_RECT *pRects ),
    ( count, pRects ) )
SIR_D3D_PROC( rsGetScissorRects, RSGetScissorRects, SIR_D3D11_NATIVE_CONTEXT, void,
    ( UINT *pCount, D3D11_RECT *pRects ),
    ( pCount, pRects ) )
SIR_D3D_PROC( rsGetScissorRects, RSGetScissorRects, pContext, void,
    ( ID3D11DeviceContext *pContext, UINT *pCount, D3D11_RECT *pRects ),
    ( pCount, pRects ) )
SIR_D3D_PROC( copySubresourceRegion, CopySubresourceRegion, SIR_D3D11_NATIVE_CONTEXT, void,
    ( ID3D11Resource *pDst, UINT dstSubresource, UINT dstX, UINT dstY, UINT dstZ, ID3D11Resource *pSrc, UINT srcSubresource, const D3D11_BOX *pBox ),
    ( pDst, dstSubresource, dstX, dstY, dstZ, pSrc, srcSubresource, pBox ) )
SIR_D3D_PROC( copySubresourceRegion, CopySubresourceRegion, pContext, void,
    ( ID3D11DeviceContext *pContext, ID3D11Resource *pDst, UINT dstSubresource, UINT dstX, UINT dstY, UINT dstZ, ID3D11Resource *pSrc, UINT srcSubresource, const D3D11_BOX *pBox ),
    ( pDst, dstSubresource, dstX, dstY, dstZ, pSrc, srcSubresource, pBox ) )
SIR_D3D_PROC( copyResource, CopyResource, SIR_D3D11_NATIVE_CONTEXT, void,
    ( ID3D11Resource *pDst, ID3D11Resource *pSrc ),
    ( pDst, pSrc ) )
SIR_D3D_PROC( copyResource, CopyResource, pContext, void,
    ( ID3D11DeviceContext *pContext, ID3D11Resource *pDst, ID3D11Resource *pSrc ),
    ( pDst, pSrc ) )
SIR_D3D_PROC( updateSubresource, UpdateSubresource, SIR_D3D11_NATIVE_CONTEXT, void,
    ( ID3D11Resource *pDst, UINT subresource, const D3D11_BOX *pBox, const void *pData, UINT rowPitch, UINT depthPitch ),
    ( pDst, subresource, pBox, pData, rowPitch, depthPitch ) )
SIR_D3D_PROC( updateSubresource, UpdateSubresource, pContext, void,
    ( ID3D11DeviceContext *pContext, ID3D11Resource *pDst, UINT subresource, const D3D11_BOX *pBox, const void *pData, UINT rowPitch, UINT depthPitch ),
    ( pDst, subresource, pBox, pData, rowPitch, depthPitch ) )
SIR_D3D_PROC( clearRenderTargetView, ClearRenderTargetView, SIR_D3D11_NATIVE_CONTEXT, void,
    ( ID3D11RenderTargetView *pView, const FLOAT color[4] ),
    ( pView, color ) )
SIR_D3D_PROC( clearRenderTargetView, ClearRenderTargetView, pContext, void,
    ( ID3D11DeviceContext *pContext, ID3D11RenderTargetView *pView, const FLOAT color[4] ),
    ( pView, color ) )
SIR_D3D_PROC( clearDepthStencilView, ClearDepthStencilView, SIR_D3D11_NATIVE_CONTEXT, void,
    ( ID3D11DepthStencilView *pView, UINT flags, FLOAT depth, UINT8 stencil ),
    ( pView, flags, depth, stencil ) )
SIR_D3D_PROC( clearDepthStencilView, ClearDepthStencilView, pContext, void,
    ( ID3D11DeviceContext *pContext, ID3D11DepthStencilView *pView, UINT flags, FLOAT depth, UINT8 stencil ),
    ( pView, flags, depth, stencil ) )
SIR_D3D_PROC( generateMips, GenerateMips, SIR_D3D11_NATIVE_CONTEXT, void,
    ( ID3D11ShaderResourceView *pView ),
    ( pView ) )
SIR_D3D_PROC( generateMips, GenerateMips, pContext, void,
    ( ID3D11DeviceContext *pContext, ID3D11ShaderResourceView *pView ),
    ( pView ) )
SIR_D3D_PROC( resolveSubresource, ResolveSubresource, SIR_D3D11_NATIVE_CONTEXT, void,
    ( ID3D11Resource *pDst, UINT dstSubresource, ID3D11Resource *pSrc, UINT srcSubresource, DXGI_FORMAT format ),
    ( pDst, dstSubresource, pSrc, srcSubresource, format ) )
SIR_D3D_PROC( resolveSubresource, ResolveSubresource, pContext, void,
    ( ID3D11DeviceContext *pContext, ID3D11Resource *pDst, UINT dstSubresource, ID3D11Resource *pSrc, UINT srcSubresource, DXGI_FORMAT format ),
    ( pDst, dstSubresource, pSrc, srcSubresource, format ) )
SIR_D3D_PROC( clearState, ClearState, SIR_D3D11_NATIVE_CONTEXT, void,
    ( void ),
    () )
SIR_D3D_PROC( clearState, ClearState, pContext, void,
    ( ID3D11DeviceContext *pContext ),
    () )
SIR_D3D_PROC( flush, Flush, SIR_D3D11_NATIVE_CONTEXT, void,
    ( void ),
    () )
SIR_D3D_PROC( flush, Flush, pContext, void,
    ( ID3D11DeviceContext *pContext ),
    () )
SIR_D3D_PROC( soGetTargets, SOGetTargets, SIR_D3D11_NATIVE_CONTEXT, void,
    ( UINT count, ID3D11Buffer **ppTargets ),
    ( count, ppTargets ) )
SIR_D3D_PROC( soGetTargets, SOGetTargets, pContext, void,
    ( ID3D11DeviceContext *pContext, UINT count, ID3D11Buffer **ppTargets ),
    ( count, ppTargets ) )

// ID3D11Device
SIR_D3D_PROC( createBuffer, CreateBuffer, SIR_D3D11_NATIVE_DEVICE, HRESULT,
    ( const D3D11_BUFFER_DESC *pDesc, const D3D11_SUBRESOURCE_DATA *pInitialData, ID3D11Buffer **ppBuffer ),
    ( pDesc, pInitialData, ppBuffer ) )
SIR_D3D_PROC( createTexture1D, CreateTexture1D, SIR_D3D11_NATIVE_DEVICE, HRESULT,
    ( const D3D11_TEXTURE1D_DESC *pDesc, const D3D11_SUBRESOURCE_DATA *pInitialData, ID3D11Texture1D **ppTexture ),
    ( pDesc, pInitialData, ppTexture ) )
SIR_D3D_PROC( createTexture2D, CreateTexture2D, SIR_D3D11_NATIVE_DEVICE, HRESULT,
    ( const D3D11_TEXTURE2D_DESC *pDesc, const D3D11_SUBRESOURCE_DATA *pInitialData, ID3D11Texture2D **ppTexture ),
    ( pDesc, pInitialData, ppTexture ) )
SIR_D3D_PROC( createTexture3D, CreateTexture3D, SIR_D3D11_NATIVE_DEVICE, HRESULT,
    ( const D3D11_TEXTURE3D_DESC *pDesc, const D3D11_SUBRESOURCE_DATA *pInitialData, ID3D11Texture3D **ppTexture ),
    ( pDesc, pInitialData, ppTexture ) )
SIR_D3D_PROC( createShaderResourceView, CreateShaderResourceView, SIR_D3D11_NATIVE_DEVICE, HRESULT,
    ( ID3D11Resource *pResource, const D3D11_SHADER_RESOURCE_VIEW_DESC *pDesc, ID3D11ShaderResourceView **ppView ),
    ( pResource, pDesc, ppView ) )
SIR_D3D_PROC( createRenderTargetView, CreateRenderTargetView, SIR_D3D11_NATIVE_DEVICE, HRESULT,
    ( ID3D11Resource *pResource, const D3D11_RENDER_TARGET_VIEW_DESC *pDesc, ID3D11RenderTargetView **ppView ),
    ( pResource, pDesc, ppView ) )
SIR_D3D_PROC( createDepthStencilView, CreateDepthStencilView, SIR_D3D11_NATIVE_DEVICE, HRESULT,
    ( ID3D11Resource *pResource, const D3D11_DEPTH_STENCIL_VIEW_DESC *pDesc, ID3D11DepthStencilView **ppView ),
    ( pResource, pDesc, ppView ) )
SIR_D3D_PROC( createInputLayout, CreateInputLayout, SIR_D3D11_NATIVE_DEVICE, HRESULT,
    ( const D3D11_INPUT_ELEMENT_DESC *pElements, UINT count, const void *pBytecode, SIZE_T length, ID3D11InputLayout **ppLayout ),
    ( pElements, count, pBytecode, length, ppLayout ) )
SIR_D3D_PROC( createBlendState, CreateBlendState, SIR_D3D11_NATIVE_DEVICE, HRESULT,
    ( const D3D11_BLEND_DESC *pDesc, ID3D11BlendState **ppState ),
    ( pDesc, ppState ) )
SIR_D3D_PROC( createDepthStencilState, CreateDepthStencilState, SIR_D3D11_NATIVE_DEVICE, HRESULT,
    ( const D3D11_DEPTH_STENCIL_DESC *pDesc, ID3D11DepthStencilState **ppState ),
    ( pDesc, ppState ) )
SIR_D3D_PROC( createRasterizerState, CreateRasterizerState, SIR_D3D11_NATIVE_DEVICE, HRESULT,
    ( const D3D11_RASTERIZER_DESC *pDesc, ID3D11RasterizerState **ppState ),
    ( pDesc, ppState ) )
SIR_D3D_PROC( createSamplerState, CreateSamplerState, SIR_D3D11_NATIVE_DEVICE, HRESULT,
    ( const D3D11_SAMPLER_DESC *pDesc, ID3D11SamplerState **ppState ),
    ( pDesc, ppState ) )
SIR_D3D_PROC( createQuery, CreateQuery, SIR_D3D11_NATIVE_DEVICE, HRESULT,
    ( const D3D11_QUERY_DESC *pDesc, ID3D11Query **ppQuery ),
    ( pDesc, ppQuery ) )
SIR_D3D_PROC( createPredicate, CreatePredicate, SIR_D3D11_NATIVE_DEVICE, HRESULT,
    ( const D3D11_QUERY_DESC *pDesc, ID3D11Predicate **ppPredicate ),
    ( pDesc, ppPredicate ) )
SIR_D3D_PROC( createCounter, CreateCounter, SIR_D3D11_NATIVE_DEVICE, HRESULT,
    ( const D3D11_COUNTER_DESC *pDesc, ID3D11Counter **ppCounter ),
    ( pDesc, ppCounter ) )
SIR_D3D_PROC( checkFormatSupport, CheckFormatSupport, SIR_D3D11_NATIVE_DEVICE, HRESULT,
    ( DXGI_FORMAT format, UINT *pSupport ),
    ( format, pSupport ) )
SIR_D3D_PROC( checkMultisampleQualityLevels, CheckMultisampleQualityLevels, SIR_D3D11_NATIVE_DEVICE, HRESULT,
    ( DXGI_FORMAT format, UINT samples, UINT *pQualityLevels ),
    ( format, samples, pQualityLevels ) )
SIR_D3D_PROC( checkCounterInfo, CheckCounterInfo, SIR_D3D11_NATIVE_DEVICE, void,
    ( D3D11_COUNTER_INFO *pInfo ),
    ( pInfo ) )
SIR_D3D_PROC( checkCounter, CheckCounter, SIR_D3D11_NATIVE_DEVICE, HRESULT,
    ( const D3D11_COUNTER_DESC *pDesc, D3D11_COUNTER_TYPE *pType, UINT *pActiveCounters, LPSTR pName, UINT *pNameLength, LPSTR pUnits, UINT *pUnitsLength, LPSTR pDescription, UINT *pDescriptionLength ),
    ( pDesc, pType, pActiveCounters, pName, pNameLength, pUnits, pUnitsLength, pDescription, pDescriptionLength ) )
SIR_D3D_PROC( getPrivateData, GetPrivateData, SIR_D3D11_NATIVE_DEVICE, HRESULT,
    ( REFGUID guid, UINT *pSize, void *pData ),
    ( guid, pSize, pData ) )
SIR_D3D_PROC( setPrivateData, SetPrivateData, SIR_D3D11_NATIVE_DEVICE, HRESULT,
    ( REFGUID guid, UINT size, const void *pData ),
    ( guid, size, pData ) )
SIR_D3D_PROC( setPrivateDataInterface, SetPrivateDataInterface, SIR_D3D11_NATIVE_DEVICE, HRESULT,
    ( REFGUID guid, const IUnknown *pData ),
    ( guid, pData ) )
SIR_D3D_PROC( getCreationFlags, GetCreationFlags, SIR_D3D11_NATIVE_DEVICE, UINT,
    ( void ),
    () )
SIR_D3D_PROC( getDeviceRemovedReason, GetDeviceRemovedReason, SIR_D3D11_NATIVE_DEVICE, HRESULT,
    ( void ),
    () )
SIR_D3D_PROC( setExceptionMode, SetExceptionMode, SIR_D3D11_NATIVE_DEVICE, HRESULT,
    ( UINT flags ),
    ( flags ) )
SIR_D3D_PROC( getExceptionMode, GetExceptionMode, SIR_D3D11_NATIVE_DEVICE, UINT,
    ( void ),
    () )
SIR_D3D_PROC( openSharedResource, OpenSharedResource, SIR_D3D11_NATIVE_DEVICE, HRESULT,
    ( HANDLE resource, REFIID iid, void **ppResource ),
    ( resource, iid, ppResource ) )
SIR_D3D_PROC( createVertexShader, CreateVertexShader, SIR_D3D11_NATIVE_DEVICE, HRESULT,
    ( const void *pBytecode, SIZE_T length, ID3D11ClassLinkage *pLinkage, ID3D11VertexShader **ppShader ),
    ( pBytecode, length, pLinkage, ppShader ) )
SIR_D3D_PROC( createGeometryShader, CreateGeometryShader, SIR_D3D11_NATIVE_DEVICE, HRESULT,
    ( const void *pBytecode, SIZE_T length, ID3D11ClassLinkage *pLinkage, ID3D11GeometryShader **ppShader ),
    ( pBytecode, length, pLinkage, ppShader ) )
SIR_D3D_PROC( createPixelShader, CreatePixelShader, SIR_D3D11_NATIVE_DEVICE, HRESULT,
    ( const void *pBytecode, SIZE_T length, ID3D11ClassLinkage *pLinkage, ID3D11PixelShader **ppShader ),
    ( pBytecode, length, pLinkage, ppShader ) )
SIR_D3D_PROC( createHullShader, CreateHullShader, SIR_D3D11_NATIVE_DEVICE, HRESULT,
    ( const void *pBytecode, SIZE_T length, ID3D11ClassLinkage *pLinkage, ID3D11HullShader **ppShader ),
    ( pBytecode, length, pLinkage, ppShader ) )
SIR_D3D_PROC( createDomainShader, CreateDomainShader, SIR_D3D11_NATIVE_DEVICE, HRESULT,
    ( const void *pBytecode, SIZE_T length, ID3D11ClassLinkage *pLinkage, ID3D11DomainShader **ppShader ),
    ( pBytecode, length, pLinkage, ppShader ) )
SIR_D3D_PROC( createComputeShader, CreateComputeShader, SIR_D3D11_NATIVE_DEVICE, HRESULT,
    ( const void *pBytecode, SIZE_T length, ID3D11ClassLinkage *pLinkage, ID3D11ComputeShader **ppShader ),
    ( pBytecode, length, pLinkage, ppShader ) )
SIR_D3D_PROC( createGeometryShaderWithStreamOutput, CreateGeometryShaderWithStreamOutput, SIR_D3D11_NATIVE_DEVICE, HRESULT,
    ( const void *pBytecode, SIZE_T length, const D3D11_SO_DECLARATION_ENTRY *pDeclaration, UINT count, const UINT *pStrides, UINT strideCount, UINT rasterizedStream, ID3D11ClassLinkage *pLinkage, ID3D11GeometryShader **ppShader ),
    ( pBytecode, length, pDeclaration, count, pStrides, strideCount, rasterizedStream, pLinkage, ppShader ) )
SIR_D3D_PROC( createUnorderedAccessView, CreateUnorderedAccessView, SIR_D3D11_NATIVE_DEVICE, HRESULT,
    ( ID3D11Resource *pResource, const D3D11_UNORDERED_ACCESS_VIEW_DESC *pDesc, ID3D11UnorderedAccessView **ppView ),
    ( pResource, pDesc, ppView ) )
SIR_D3D_PROC( createClassLinkage, CreateClassLinkage, SIR_D3D11_NATIVE_DEVICE, HRESULT,
    ( ID3D11ClassLinkage **ppLinkage ),
    ( ppLinkage ) )
SIR_D3D_PROC( createDeferredContext, CreateDeferredContext, SIR_D3D11_NATIVE_DEVICE, HRESULT,
    ( UINT flags, ID3D11DeviceContext **ppContext ),
    ( flags, ppContext ) )
SIR_D3D_PROC( checkFeatureSupport, CheckFeatureSupport, SIR_D3D11_NATIVE_DEVICE, HRESULT,
    ( D3D11_FEATURE feature, void *pData, UINT size ),
    ( feature, pData, size ) )
SIR_D3D_PROC( getFeatureLevel, GetFeatureLevel, SIR_D3D11_NATIVE_DEVICE, D3D_FEATURE_LEVEL,
    ( void ),
    () )
SIR_D3D_PROC( getImmediateContext, GetImmediateContext, SIR_D3D11_NATIVE_DEVICE, void,
    ( ID3D11DeviceContext **ppContext ),
    ( ppContext ) )

// ID3D11DeviceContext
SIR_D3D_PROC( map, Map, SIR_D3D11_NATIVE_CONTEXT, HRESULT,
    ( ID3D11Resource *pResource, UINT subresource, D3D11_MAP mapType, UINT flags, D3D11_MAPPED_SUBRESOURCE *pMapped ),
    ( pResource, subresource, mapType, flags, pMapped ) )
SIR_D3D_PROC( map, Map, pContext, HRESULT,
    ( ID3D11DeviceContext *pContext, ID3D11Resource *pResource, UINT subresource, D3D11_MAP mapType, UINT flags, D3D11_MAPPED_SUBRESOURCE *pMapped ),
    ( pResource, subresource, mapType, flags, pMapped ) )
SIR_D3D_PROC( unmap, Unmap, SIR_D3D11_NATIVE_CONTEXT, void,
    ( ID3D11Resource *pResource, UINT subresource ),
    ( pResource, subresource ) )
SIR_D3D_PROC( unmap, Unmap, pContext, void,
    ( ID3D11DeviceContext *pContext, ID3D11Resource *pResource, UINT subresource ),
    ( pResource, subresource ) )
SIR_D3D_PROC( begin, Begin, SIR_D3D11_NATIVE_CONTEXT, void,
    ( ID3D11Asynchronous *pAsync ),
    ( pAsync ) )
SIR_D3D_PROC( begin, Begin, pContext, void,
    ( ID3D11DeviceContext *pContext, ID3D11Asynchronous *pAsync ),
    ( pAsync ) )
SIR_D3D_PROC( end, End, SIR_D3D11_NATIVE_CONTEXT, void,
    ( ID3D11Asynchronous *pAsync ),
    ( pAsync ) )
SIR_D3D_PROC( end, End, pContext, void,
    ( ID3D11DeviceContext *pContext, ID3D11Asynchronous *pAsync ),
    ( pAsync ) )
SIR_D3D_PROC( getData, GetData, SIR_D3D11_NATIVE_CONTEXT, HRESULT,
    ( ID3D11Asynchronous *pAsync, void *pData, UINT size, UINT flags ),
    ( pAsync, pData, size, flags ) )
SIR_D3D_PROC( getData, GetData, pContext, HRESULT,
    ( ID3D11DeviceContext *pContext, ID3D11Asynchronous *pAsync, void *pData, UINT size, UINT flags ),
    ( pAsync, pData, size, flags ) )
SIR_D3D_PROC( omSetRenderTargetsAndUnorderedAccessViews, OMSetRenderTargetsAndUnorderedAccessViews, SIR_D3D11_NATIVE_CONTEXT, void,
    ( UINT targetCount, ID3D11RenderTargetView *const *ppTargets, ID3D11DepthStencilView *pDepth, UINT startSlot, UINT uavCount, ID3D11UnorderedAccessView *const *ppViews, const UINT *pInitialCounts ),
    ( targetCount, ppTargets, pDepth, startSlot, uavCount, ppViews, pInitialCounts ) )
SIR_D3D_PROC( omSetRenderTargetsAndUnorderedAccessViews, OMSetRenderTargetsAndUnorderedAccessViews, pContext, void,
    ( ID3D11DeviceContext *pContext, UINT targetCount, ID3D11RenderTargetView *const *ppTargets, ID3D11DepthStencilView *pDepth, UINT startSlot, UINT uavCount, ID3D11UnorderedAccessView *const *ppViews, const UINT *pInitialCounts ),
    ( targetCount, ppTargets, pDepth, startSlot, uavCount, ppViews, pInitialCounts ) )
SIR_D3D_PROC( omGetRenderTargetsAndUnorderedAccessViews, OMGetRenderTargetsAndUnorderedAccessViews, SIR_D3D11_NATIVE_CONTEXT, void,
    ( UINT targetCount, ID3D11RenderTargetView **ppTargets, ID3D11DepthStencilView **ppDepth, UINT startSlot, UINT uavCount, ID3D11UnorderedAccessView **ppViews ),
    ( targetCount, ppTargets, ppDepth, startSlot, uavCount, ppViews ) )
SIR_D3D_PROC( omGetRenderTargetsAndUnorderedAccessViews, OMGetRenderTargetsAndUnorderedAccessViews, pContext, void,
    ( ID3D11DeviceContext *pContext, UINT targetCount, ID3D11RenderTargetView **ppTargets, ID3D11DepthStencilView **ppDepth, UINT startSlot, UINT uavCount, ID3D11UnorderedAccessView **ppViews ),
    ( targetCount, ppTargets, ppDepth, startSlot, uavCount, ppViews ) )
SIR_D3D_PROC( csSetUnorderedAccessViews, CSSetUnorderedAccessViews, SIR_D3D11_NATIVE_CONTEXT, void,
    ( UINT startSlot, UINT count, ID3D11UnorderedAccessView *const *ppViews, const UINT *pInitialCounts ),
    ( startSlot, count, ppViews, pInitialCounts ) )
SIR_D3D_PROC( csSetUnorderedAccessViews, CSSetUnorderedAccessViews, pContext, void,
    ( ID3D11DeviceContext *pContext, UINT startSlot, UINT count, ID3D11UnorderedAccessView *const *ppViews, const UINT *pInitialCounts ),
    ( startSlot, count, ppViews, pInitialCounts ) )
SIR_D3D_PROC( csGetUnorderedAccessViews, CSGetUnorderedAccessViews, SIR_D3D11_NATIVE_CONTEXT, void,
    ( UINT startSlot, UINT count, ID3D11UnorderedAccessView **ppViews ),
    ( startSlot, count, ppViews ) )
SIR_D3D_PROC( csGetUnorderedAccessViews, CSGetUnorderedAccessViews, pContext, void,
    ( ID3D11DeviceContext *pContext, UINT startSlot, UINT count, ID3D11UnorderedAccessView **ppViews ),
    ( startSlot, count, ppViews ) )
SIR_D3D_PROC( drawIndexedInstancedIndirect, DrawIndexedInstancedIndirect, SIR_D3D11_NATIVE_CONTEXT, void,
    ( ID3D11Buffer *pArgs, UINT offset ),
    ( pArgs, offset ) )
SIR_D3D_PROC( drawIndexedInstancedIndirect, DrawIndexedInstancedIndirect, pContext, void,
    ( ID3D11DeviceContext *pContext, ID3D11Buffer *pArgs, UINT offset ),
    ( pArgs, offset ) )
SIR_D3D_PROC( drawInstancedIndirect, DrawInstancedIndirect, SIR_D3D11_NATIVE_CONTEXT, void,
    ( ID3D11Buffer *pArgs, UINT offset ),
    ( pArgs, offset ) )
SIR_D3D_PROC( drawInstancedIndirect, DrawInstancedIndirect, pContext, void,
    ( ID3D11DeviceContext *pContext, ID3D11Buffer *pArgs, UINT offset ),
    ( pArgs, offset ) )
SIR_D3D_PROC( dispatch, Dispatch, SIR_D3D11_NATIVE_CONTEXT, void,
    ( UINT x, UINT y, UINT z ),
    ( x, y, z ) )
SIR_D3D_PROC( dispatch, Dispatch, pContext, void,
    ( ID3D11DeviceContext *pContext, UINT x, UINT y, UINT z ),
    ( x, y, z ) )
SIR_D3D_PROC( dispatchIndirect, DispatchIndirect, SIR_D3D11_NATIVE_CONTEXT, void,
    ( ID3D11Buffer *pArgs, UINT offset ),
    ( pArgs, offset ) )
SIR_D3D_PROC( dispatchIndirect, DispatchIndirect, pContext, void,
    ( ID3D11DeviceContext *pContext, ID3D11Buffer *pArgs, UINT offset ),
    ( pArgs, offset ) )
SIR_D3D_PROC( copyStructureCount, CopyStructureCount, SIR_D3D11_NATIVE_CONTEXT, void,
    ( ID3D11Buffer *pDst, UINT offset, ID3D11UnorderedAccessView *pSrc ),
    ( pDst, offset, pSrc ) )
SIR_D3D_PROC( copyStructureCount, CopyStructureCount, pContext, void,
    ( ID3D11DeviceContext *pContext, ID3D11Buffer *pDst, UINT offset, ID3D11UnorderedAccessView *pSrc ),
    ( pDst, offset, pSrc ) )
SIR_D3D_PROC( clearUnorderedAccessViewUint, ClearUnorderedAccessViewUint, SIR_D3D11_NATIVE_CONTEXT, void,
    ( ID3D11UnorderedAccessView *pView, const UINT values[4] ),
    ( pView, values ) )
SIR_D3D_PROC( clearUnorderedAccessViewUint, ClearUnorderedAccessViewUint, pContext, void,
    ( ID3D11DeviceContext *pContext, ID3D11UnorderedAccessView *pView, const UINT values[4] ),
    ( pView, values ) )
SIR_D3D_PROC( clearUnorderedAccessViewFloat, ClearUnorderedAccessViewFloat, SIR_D3D11_NATIVE_CONTEXT, void,
    ( ID3D11UnorderedAccessView *pView, const FLOAT values[4] ),
    ( pView, values ) )
SIR_D3D_PROC( clearUnorderedAccessViewFloat, ClearUnorderedAccessViewFloat, pContext, void,
    ( ID3D11DeviceContext *pContext, ID3D11UnorderedAccessView *pView, const FLOAT values[4] ),
    ( pView, values ) )
SIR_D3D_PROC( setResourceMinLOD, SetResourceMinLOD, SIR_D3D11_NATIVE_CONTEXT, void,
    ( ID3D11Resource *pResource, FLOAT lod ),
    ( pResource, lod ) )
SIR_D3D_PROC( setResourceMinLOD, SetResourceMinLOD, pContext, void,
    ( ID3D11DeviceContext *pContext, ID3D11Resource *pResource, FLOAT lod ),
    ( pResource, lod ) )
SIR_D3D_PROC( getResourceMinLOD, GetResourceMinLOD, SIR_D3D11_NATIVE_CONTEXT, FLOAT,
    ( ID3D11Resource *pResource ),
    ( pResource ) )
SIR_D3D_PROC( getResourceMinLOD, GetResourceMinLOD, pContext, FLOAT,
    ( ID3D11DeviceContext *pContext, ID3D11Resource *pResource ),
    ( pResource ) )
SIR_D3D_PROC( executeCommandList, ExecuteCommandList, SIR_D3D11_NATIVE_CONTEXT, void,
    ( ID3D11CommandList *pList, BOOL restoreState ),
    ( pList, restoreState ) )
SIR_D3D_PROC( executeCommandList, ExecuteCommandList, pContext, void,
    ( ID3D11DeviceContext *pContext, ID3D11CommandList *pList, BOOL restoreState ),
    ( pList, restoreState ) )
SIR_D3D_PROC( getType, GetType, SIR_D3D11_NATIVE_CONTEXT, D3D11_DEVICE_CONTEXT_TYPE,
    ( void ),
    () )
SIR_D3D_PROC( getType, GetType, pContext, D3D11_DEVICE_CONTEXT_TYPE,
    ( ID3D11DeviceContext *pContext ),
    () )
SIR_D3D_PROC( getContextFlags, GetContextFlags, SIR_D3D11_NATIVE_CONTEXT, UINT,
    ( void ),
    () )
SIR_D3D_PROC( getContextFlags, GetContextFlags, pContext, UINT,
    ( ID3D11DeviceContext *pContext ),
    () )
SIR_D3D_PROC( finishCommandList, FinishCommandList, SIR_D3D11_NATIVE_CONTEXT, HRESULT,
    ( BOOL restoreState, ID3D11CommandList **ppList ),
    ( restoreState, ppList ) )
SIR_D3D_PROC( finishCommandList, FinishCommandList, pContext, HRESULT,
    ( ID3D11DeviceContext *pContext, BOOL restoreState, ID3D11CommandList **ppList ),
    ( restoreState, ppList ) )

// ID3D11Device1
#if defined(__ID3D11Device1_INTERFACE_DEFINED__)
SIR_D3D_PROC( getImmediateContext1, GetImmediateContext1, pNative, void,
    ( ID3D11Device1 *pNative, ID3D11DeviceContext1 **ppContext ),
    ( ppContext ) )
SIR_D3D_PROC( createDeferredContext1, CreateDeferredContext1, pNative, HRESULT,
    ( ID3D11Device1 *pNative, UINT flags, ID3D11DeviceContext1 **ppContext ),
    ( flags, ppContext ) )
SIR_D3D_PROC( createBlendState1, CreateBlendState1, pNative, HRESULT,
    ( ID3D11Device1 *pNative, const D3D11_BLEND_DESC1 *pDesc, ID3D11BlendState1 **ppState ),
    ( pDesc, ppState ) )
SIR_D3D_PROC( createRasterizerState1, CreateRasterizerState1, pNative, HRESULT,
    ( ID3D11Device1 *pNative, const D3D11_RASTERIZER_DESC1 *pDesc, ID3D11RasterizerState1 **ppState ),
    ( pDesc, ppState ) )
SIR_D3D_PROC( createDeviceContextState, CreateDeviceContextState, pNative, HRESULT,
    ( ID3D11Device1 *pNative, UINT flags, const D3D_FEATURE_LEVEL *pLevels, UINT count, UINT sdkVersion, REFIID iid, D3D_FEATURE_LEVEL *pChosen, ID3DDeviceContextState **ppState ),
    ( flags, pLevels, count, sdkVersion, iid, pChosen, ppState ) )
SIR_D3D_PROC( openSharedResource1, OpenSharedResource1, pNative, HRESULT,
    ( ID3D11Device1 *pNative, HANDLE resource, REFIID iid, void **ppResource ),
    ( resource, iid, ppResource ) )
SIR_D3D_PROC( openSharedResourceByName, OpenSharedResourceByName, pNative, HRESULT,
    ( ID3D11Device1 *pNative, LPCWSTR pName, DWORD access, REFIID iid, void **ppResource ),
    ( pName, access, iid, ppResource ) )
#endif

// ID3D11DeviceContext1
#if defined(__ID3D11DeviceContext1_INTERFACE_DEFINED__)
SIR_D3D_PROC( copySubresourceRegion1, CopySubresourceRegion1, pNative, void,
    ( ID3D11DeviceContext1 *pNative, ID3D11Resource *pDst, UINT dstSubresource, UINT x, UINT y, UINT z, ID3D11Resource *pSrc, UINT srcSubresource, const D3D11_BOX *pBox, UINT flags ),
    ( pDst, dstSubresource, x, y, z, pSrc, srcSubresource, pBox, flags ) )
SIR_D3D_PROC( updateSubresource1, UpdateSubresource1, pNative, void,
    ( ID3D11DeviceContext1 *pNative, ID3D11Resource *pDst, UINT subresource, const D3D11_BOX *pBox, const void *pData, UINT rowPitch, UINT depthPitch, UINT flags ),
    ( pDst, subresource, pBox, pData, rowPitch, depthPitch, flags ) )
SIR_D3D_PROC( discardResource, DiscardResource, pNative, void,
    ( ID3D11DeviceContext1 *pNative, ID3D11Resource *pResource ),
    ( pResource ) )
SIR_D3D_PROC( discardView, DiscardView, pNative, void,
    ( ID3D11DeviceContext1 *pNative, ID3D11View *pView ),
    ( pView ) )
SIR_D3D_PROC( swapDeviceContextState, SwapDeviceContextState, pNative, void,
    ( ID3D11DeviceContext1 *pNative, ID3DDeviceContextState *pState, ID3DDeviceContextState **ppPrevious ),
    ( pState, ppPrevious ) )
SIR_D3D_PROC( clearView, ClearView, pNative, void,
    ( ID3D11DeviceContext1 *pNative, ID3D11View *pView, const FLOAT color[4], const D3D11_RECT *pRects, UINT count ),
    ( pView, color, pRects, count ) )
SIR_D3D_PROC( discardView1, DiscardView1, pNative, void,
    ( ID3D11DeviceContext1 *pNative, ID3D11View *pView, const D3D11_RECT *pRects, UINT count ),
    ( pView, pRects, count ) )
SIR_D3D_PROC( vsSetConstantBuffers1, VSSetConstantBuffers1, pNative, void,
    ( ID3D11DeviceContext1 *pNative, UINT slot, UINT count, ID3D11Buffer *const *ppBuffers, const UINT *pFirst, const UINT *pCounts ),
    ( slot, count, ppBuffers, pFirst, pCounts ) )
SIR_D3D_PROC( vsGetConstantBuffers1, VSGetConstantBuffers1, pNative, void,
    ( ID3D11DeviceContext1 *pNative, UINT slot, UINT count, ID3D11Buffer **ppBuffers, UINT *pFirst, UINT *pCounts ),
    ( slot, count, ppBuffers, pFirst, pCounts ) )
SIR_D3D_PROC( psSetConstantBuffers1, PSSetConstantBuffers1, pNative, void,
    ( ID3D11DeviceContext1 *pNative, UINT slot, UINT count, ID3D11Buffer *const *ppBuffers, const UINT *pFirst, const UINT *pCounts ),
    ( slot, count, ppBuffers, pFirst, pCounts ) )
SIR_D3D_PROC( psGetConstantBuffers1, PSGetConstantBuffers1, pNative, void,
    ( ID3D11DeviceContext1 *pNative, UINT slot, UINT count, ID3D11Buffer **ppBuffers, UINT *pFirst, UINT *pCounts ),
    ( slot, count, ppBuffers, pFirst, pCounts ) )
SIR_D3D_PROC( gsSetConstantBuffers1, GSSetConstantBuffers1, pNative, void,
    ( ID3D11DeviceContext1 *pNative, UINT slot, UINT count, ID3D11Buffer *const *ppBuffers, const UINT *pFirst, const UINT *pCounts ),
    ( slot, count, ppBuffers, pFirst, pCounts ) )
SIR_D3D_PROC( gsGetConstantBuffers1, GSGetConstantBuffers1, pNative, void,
    ( ID3D11DeviceContext1 *pNative, UINT slot, UINT count, ID3D11Buffer **ppBuffers, UINT *pFirst, UINT *pCounts ),
    ( slot, count, ppBuffers, pFirst, pCounts ) )
SIR_D3D_PROC( hsSetConstantBuffers1, HSSetConstantBuffers1, pNative, void,
    ( ID3D11DeviceContext1 *pNative, UINT slot, UINT count, ID3D11Buffer *const *ppBuffers, const UINT *pFirst, const UINT *pCounts ),
    ( slot, count, ppBuffers, pFirst, pCounts ) )
SIR_D3D_PROC( hsGetConstantBuffers1, HSGetConstantBuffers1, pNative, void,
    ( ID3D11DeviceContext1 *pNative, UINT slot, UINT count, ID3D11Buffer **ppBuffers, UINT *pFirst, UINT *pCounts ),
    ( slot, count, ppBuffers, pFirst, pCounts ) )
SIR_D3D_PROC( dsSetConstantBuffers1, DSSetConstantBuffers1, pNative, void,
    ( ID3D11DeviceContext1 *pNative, UINT slot, UINT count, ID3D11Buffer *const *ppBuffers, const UINT *pFirst, const UINT *pCounts ),
    ( slot, count, ppBuffers, pFirst, pCounts ) )
SIR_D3D_PROC( dsGetConstantBuffers1, DSGetConstantBuffers1, pNative, void,
    ( ID3D11DeviceContext1 *pNative, UINT slot, UINT count, ID3D11Buffer **ppBuffers, UINT *pFirst, UINT *pCounts ),
    ( slot, count, ppBuffers, pFirst, pCounts ) )
SIR_D3D_PROC( csSetConstantBuffers1, CSSetConstantBuffers1, pNative, void,
    ( ID3D11DeviceContext1 *pNative, UINT slot, UINT count, ID3D11Buffer *const *ppBuffers, const UINT *pFirst, const UINT *pCounts ),
    ( slot, count, ppBuffers, pFirst, pCounts ) )
SIR_D3D_PROC( csGetConstantBuffers1, CSGetConstantBuffers1, pNative, void,
    ( ID3D11DeviceContext1 *pNative, UINT slot, UINT count, ID3D11Buffer **ppBuffers, UINT *pFirst, UINT *pCounts ),
    ( slot, count, ppBuffers, pFirst, pCounts ) )
#endif

// ID3D11Device2
#if defined(__ID3D11Device2_INTERFACE_DEFINED__)
SIR_D3D_PROC( getImmediateContext2, GetImmediateContext2, pNative, void,
    ( ID3D11Device2 *pNative, ID3D11DeviceContext2 **ppContext ),
    ( ppContext ) )
SIR_D3D_PROC( createDeferredContext2, CreateDeferredContext2, pNative, HRESULT,
    ( ID3D11Device2 *pNative, UINT flags, ID3D11DeviceContext2 **ppContext ),
    ( flags, ppContext ) )
SIR_D3D_PROC( getResourceTiling, GetResourceTiling, pNative, void,
    ( ID3D11Device2 *pNative, ID3D11Resource *pResource, UINT *pTileCount, D3D11_PACKED_MIP_DESC *pMipDesc, D3D11_TILE_SHAPE *pShape, UINT *pSubresourceCount, UINT firstSubresource, D3D11_SUBRESOURCE_TILING *pTilings ),
    ( pResource, pTileCount, pMipDesc, pShape, pSubresourceCount, firstSubresource, pTilings ) )
SIR_D3D_PROC( checkMultisampleQualityLevels1, CheckMultisampleQualityLevels1, pNative, HRESULT,
    ( ID3D11Device2 *pNative, DXGI_FORMAT format, UINT samples, UINT flags, UINT *pLevels ),
    ( format, samples, flags, pLevels ) )
#endif

// ID3D11DeviceContext2
#if defined(__ID3D11DeviceContext2_INTERFACE_DEFINED__)
SIR_D3D_PROC( updateTileMappings, UpdateTileMappings, pNative, HRESULT,
    ( ID3D11DeviceContext2 *pNative, ID3D11Resource *pResource, UINT regionCount, const D3D11_TILED_RESOURCE_COORDINATE *pCoordinates, const D3D11_TILE_REGION_SIZE *pSizes, ID3D11Buffer *pPool, UINT rangeCount, const UINT *pFlags, const UINT *pOffsets, const UINT *pCounts, UINT flags ),
    ( pResource, regionCount, pCoordinates, pSizes, pPool, rangeCount, pFlags, pOffsets, pCounts, flags ) )
SIR_D3D_PROC( copyTileMappings, CopyTileMappings, pNative, HRESULT,
    ( ID3D11DeviceContext2 *pNative, ID3D11Resource *pDst, const D3D11_TILED_RESOURCE_COORDINATE *pDstCoord, ID3D11Resource *pSrc, const D3D11_TILED_RESOURCE_COORDINATE *pSrcCoord, const D3D11_TILE_REGION_SIZE *pSize, UINT flags ),
    ( pDst, pDstCoord, pSrc, pSrcCoord, pSize, flags ) )
SIR_D3D_PROC( copyTiles, CopyTiles, pNative, void,
    ( ID3D11DeviceContext2 *pNative, ID3D11Resource *pResource, const D3D11_TILED_RESOURCE_COORDINATE *pCoordinate, const D3D11_TILE_REGION_SIZE *pSize, ID3D11Buffer *pBuffer, UINT64 offset, UINT flags ),
    ( pResource, pCoordinate, pSize, pBuffer, offset, flags ) )
SIR_D3D_PROC( updateTiles, UpdateTiles, pNative, void,
    ( ID3D11DeviceContext2 *pNative, ID3D11Resource *pDst, const D3D11_TILED_RESOURCE_COORDINATE *pCoordinate, const D3D11_TILE_REGION_SIZE *pSize, const void *pData, UINT flags ),
    ( pDst, pCoordinate, pSize, pData, flags ) )
SIR_D3D_PROC( resizeTilePool, ResizeTilePool, pNative, HRESULT,
    ( ID3D11DeviceContext2 *pNative, ID3D11Buffer *pPool, UINT64 size ),
    ( pPool, size ) )
SIR_D3D_PROC( tiledResourceBarrier, TiledResourceBarrier, pNative, void,
    ( ID3D11DeviceContext2 *pNative, ID3D11DeviceChild *pBefore, ID3D11DeviceChild *pAfter ),
    ( pBefore, pAfter ) )
SIR_D3D_PROC( isAnnotationEnabled, IsAnnotationEnabled, pNative, BOOL,
    ( ID3D11DeviceContext2 *pNative ),
    () )
SIR_D3D_PROC( setMarkerInt, SetMarkerInt, pNative, void,
    ( ID3D11DeviceContext2 *pNative, const WCHAR *pLabel, int data ),
    ( pLabel, data ) )
SIR_D3D_PROC( beginEventInt, BeginEventInt, pNative, void,
    ( ID3D11DeviceContext2 *pNative, const WCHAR *pLabel, int data ),
    ( pLabel, data ) )
SIR_D3D_PROC( endEvent, EndEvent, pNative, void,
    ( ID3D11DeviceContext2 *pNative ),
    () )
#endif

// ID3D11Device3
#if defined(__ID3D11Device3_INTERFACE_DEFINED__)
SIR_D3D_PROC( createTexture2D1, CreateTexture2D1, pNative, HRESULT,
    ( ID3D11Device3 *pNative, const D3D11_TEXTURE2D_DESC1 *pDesc, const D3D11_SUBRESOURCE_DATA *pData, ID3D11Texture2D1 **ppTexture ),
    ( pDesc, pData, ppTexture ) )
SIR_D3D_PROC( createTexture3D1, CreateTexture3D1, pNative, HRESULT,
    ( ID3D11Device3 *pNative, const D3D11_TEXTURE3D_DESC1 *pDesc, const D3D11_SUBRESOURCE_DATA *pData, ID3D11Texture3D1 **ppTexture ),
    ( pDesc, pData, ppTexture ) )
SIR_D3D_PROC( createRasterizerState2, CreateRasterizerState2, pNative, HRESULT,
    ( ID3D11Device3 *pNative, const D3D11_RASTERIZER_DESC2 *pDesc, ID3D11RasterizerState2 **ppState ),
    ( pDesc, ppState ) )
SIR_D3D_PROC( createShaderResourceView1, CreateShaderResourceView1, pNative, HRESULT,
    ( ID3D11Device3 *pNative, ID3D11Resource *pResource, const D3D11_SHADER_RESOURCE_VIEW_DESC1 *pDesc, ID3D11ShaderResourceView1 **ppView ),
    ( pResource, pDesc, ppView ) )
SIR_D3D_PROC( createUnorderedAccessView1, CreateUnorderedAccessView1, pNative, HRESULT,
    ( ID3D11Device3 *pNative, ID3D11Resource *pResource, const D3D11_UNORDERED_ACCESS_VIEW_DESC1 *pDesc, ID3D11UnorderedAccessView1 **ppView ),
    ( pResource, pDesc, ppView ) )
SIR_D3D_PROC( createRenderTargetView1, CreateRenderTargetView1, pNative, HRESULT,
    ( ID3D11Device3 *pNative, ID3D11Resource *pResource, const D3D11_RENDER_TARGET_VIEW_DESC1 *pDesc, ID3D11RenderTargetView1 **ppView ),
    ( pResource, pDesc, ppView ) )
SIR_D3D_PROC( createQuery1, CreateQuery1, pNative, HRESULT,
    ( ID3D11Device3 *pNative, const D3D11_QUERY_DESC1 *pDesc, ID3D11Query1 **ppQuery ),
    ( pDesc, ppQuery ) )
SIR_D3D_PROC( getImmediateContext3, GetImmediateContext3, pNative, void,
    ( ID3D11Device3 *pNative, ID3D11DeviceContext3 **ppContext ),
    ( ppContext ) )
SIR_D3D_PROC( createDeferredContext3, CreateDeferredContext3, pNative, HRESULT,
    ( ID3D11Device3 *pNative, UINT flags, ID3D11DeviceContext3 **ppContext ),
    ( flags, ppContext ) )
SIR_D3D_PROC( writeToSubresource, WriteToSubresource, pNative, void,
    ( ID3D11Device3 *pNative, ID3D11Resource *pDst, UINT subresource, const D3D11_BOX *pBox, const void *pData, UINT rowPitch, UINT depthPitch ),
    ( pDst, subresource, pBox, pData, rowPitch, depthPitch ) )
SIR_D3D_PROC( readFromSubresource, ReadFromSubresource, pNative, void,
    ( ID3D11Device3 *pNative, void *pData, UINT rowPitch, UINT depthPitch, ID3D11Resource *pSrc, UINT subresource, const D3D11_BOX *pBox ),
    ( pData, rowPitch, depthPitch, pSrc, subresource, pBox ) )
#endif

// ID3D11DeviceContext3
#if defined(__ID3D11DeviceContext3_INTERFACE_DEFINED__)
SIR_D3D_PROC( flush1, Flush1, pNative, void,
    ( ID3D11DeviceContext3 *pNative, D3D11_CONTEXT_TYPE type, HANDLE eventHandle ),
    ( type, eventHandle ) )
SIR_D3D_PROC( setHardwareProtectionState, SetHardwareProtectionState, pNative, void,
    ( ID3D11DeviceContext3 *pNative, BOOL enable ),
    ( enable ) )
SIR_D3D_PROC( getHardwareProtectionState, GetHardwareProtectionState, pNative, void,
    ( ID3D11DeviceContext3 *pNative, BOOL *pEnabled ),
    ( pEnabled ) )
#endif

// ID3D11DeviceContext4
#if defined(__ID3D11DeviceContext4_INTERFACE_DEFINED__)
SIR_D3D_PROC( signal, Signal, pNative, HRESULT,
    ( ID3D11DeviceContext4 *pNative, ID3D11Fence *pFence, UINT64 value ),
    ( pFence, value ) )
SIR_D3D_PROC( wait, Wait, pNative, HRESULT,
    ( ID3D11DeviceContext4 *pNative, ID3D11Fence *pFence, UINT64 value ),
    ( pFence, value ) )
#endif

// ID3D11Device4
#if defined(__ID3D11Device4_INTERFACE_DEFINED__)
SIR_D3D_PROC( registerDeviceRemovedEvent, RegisterDeviceRemovedEvent, pNative, HRESULT,
    ( ID3D11Device4 *pNative, HANDLE eventHandle, DWORD *pCookie ),
    ( eventHandle, pCookie ) )
SIR_D3D_PROC( unregisterDeviceRemoved, UnregisterDeviceRemoved, pNative, void,
    ( ID3D11Device4 *pNative, DWORD cookie ),
    ( cookie ) )
#endif

// ID3D11Device5
#if defined(__ID3D11Device5_INTERFACE_DEFINED__)
SIR_D3D_PROC( openSharedFence, OpenSharedFence, pNative, HRESULT,
    ( ID3D11Device5 *pNative, HANDLE handle, REFIID iid, void **ppFence ),
    ( handle, iid, ppFence ) )
SIR_D3D_PROC( createFence, CreateFence, pNative, HRESULT,
    ( ID3D11Device5 *pNative, UINT64 value, D3D11_FENCE_FLAG flags, REFIID iid, void **ppFence ),
    ( value, flags, iid, ppFence ) )
#endif

// ID3D11Fence
#if defined(__ID3D11Fence_INTERFACE_DEFINED__)
SIR_D3D_PROC( createSharedHandle, CreateSharedHandle, pNative, HRESULT,
    ( ID3D11Fence *pNative, const SECURITY_ATTRIBUTES *pAttributes, DWORD access, const WCHAR *pName, HANDLE *pHandle ),
    ( pAttributes, access, pName, pHandle ) )
SIR_D3D_PROC( getCompletedValue, GetCompletedValue, pNative, UINT64,
    ( ID3D11Fence *pNative ),
    () )
SIR_D3D_PROC( setEventOnCompletion, SetEventOnCompletion, pNative, HRESULT,
    ( ID3D11Fence *pNative, UINT64 value, HANDLE eventHandle ),
    ( value, eventHandle ) )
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

