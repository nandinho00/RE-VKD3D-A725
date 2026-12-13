/* Inserted in local upstream tests/d3d12_command.c by instrument.py. */
void test_cull_route_native(void)
{
#include "shaders/command/headers/execute_indirect_multi_dispatch.h"
    DWORD code[ARRAY_SIZE(execute_indirect_multi_dispatch_code_dxbc)];
    const D3D12_SHADER_BYTECODE cs={code,sizeof(code)};
    const char *expect_env = getenv("CULL_ROUTE_EXPECT");
    const char *mode = getenv("CULL_ROUTE_MODE");
    const D3D12_DISPATCH_ARGUMENTS args = {256, 1, 1};
    const uint64_t predicate=1;
    ID3D12Resource *args_buffer, *pred_buffer=NULL, *output;
    ID3D12CommandSignature *signature;
    D3D12_ROOT_SIGNATURE_DESC rs = {0};
    D3D12_ROOT_PARAMETER root = {0};
    struct test_context ctx;
    struct resource_readback rb;
    uint32_t zero=0, expect, actual;
    if (!mode || !expect_env || !init_compute_test_context(&ctx))
    {
        ok(false, "CULL route native context or mode missing.\n");
        return;
    }
    root.ParameterType = D3D12_ROOT_PARAMETER_TYPE_UAV;
    root.ShaderVisibility = D3D12_SHADER_VISIBILITY_ALL;
    rs.NumParameters=1;
    rs.pParameters=&root;
    create_root_signature(ctx.device,&rs,&ctx.root_signature);
    memcpy(code,execute_indirect_multi_dispatch_code_dxbc,sizeof(code));
    ok(code[28]==0x0400009b && code[29]==1, "Synthetic group size token changed.\n");
    code[29]=32;
    ctx.pipeline_state = create_compute_pipeline_state(ctx.device,ctx.root_signature,cs);
    if (strstr(mode,"cached"))
    {
        D3D12_COMPUTE_PIPELINE_STATE_DESC desc={0};
        ID3DBlob *blob=NULL;
        ID3D12PipelineState *from_blob=NULL;
        HRESULT hr = ID3D12PipelineState_GetCachedBlob(ctx.pipeline_state,&blob);
        ok(hr==S_OK && blob!=NULL,"Expected serialized first PSO, hr=%#x.\n",(int)hr);
        if (hr==S_OK && blob) {
            desc.pRootSignature=ctx.root_signature;
            desc.CS=cs;
            desc.CachedPSO.pCachedBlob=ID3D10Blob_GetBufferPointer(blob);
            desc.CachedPSO.CachedBlobSizeInBytes=ID3D10Blob_GetBufferSize(blob);
            hr=ID3D12Device_CreateComputePipelineState(ctx.device,&desc,&IID_ID3D12PipelineState,(void **)&from_blob);
            ok(hr==S_OK && from_blob!=NULL,"Expected recreated PSO, hr=%#x.\n",(int)hr);
            if (hr==S_OK && from_blob) {
                ID3D12PipelineState_Release(ctx.pipeline_state);
                ctx.pipeline_state=from_blob;
            }
            ID3D10Blob_Release(blob);
        }
    }
    output = create_default_buffer(ctx.device, sizeof(zero), D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS,
            D3D12_RESOURCE_STATE_COPY_DEST);
    upload_buffer_data(output,0,sizeof(zero),&zero,ctx.queue,ctx.list);
    reset_command_list(ctx.list,ctx.allocator);
    transition_resource_state(ctx.list,output,D3D12_RESOURCE_STATE_COPY_DEST,D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
    signature = create_command_signature(ctx.device,D3D12_INDIRECT_ARGUMENT_TYPE_DISPATCH);
    args_buffer = create_upload_buffer(ctx.device,sizeof(args),&args);
    ID3D12GraphicsCommandList_SetComputeRootSignature(ctx.list,ctx.root_signature);
    ID3D12GraphicsCommandList_SetPipelineState(ctx.list,ctx.pipeline_state);
    ID3D12GraphicsCommandList_SetComputeRootUnorderedAccessView(ctx.list,0,
            ID3D12Resource_GetGPUVirtualAddress(output));
    if (!strncmp(mode,"predicated",10))
    {
        pred_buffer=create_upload_buffer(ctx.device,sizeof(predicate),&predicate);
        ID3D12GraphicsCommandList_SetPredication(ctx.list,pred_buffer,0,D3D12_PREDICATION_OP_EQUAL_ZERO);
    }
    if (strstr(mode,"indirect"))
        ID3D12GraphicsCommandList_ExecuteIndirect(ctx.list,signature,1,args_buffer,0,NULL,0);
    else
        ID3D12GraphicsCommandList_Dispatch(ctx.list,!strncmp(mode,"wrongshape",10) ? 128 : 256,1,1);
    if (pred_buffer)
        ID3D12GraphicsCommandList_SetPredication(ctx.list,NULL,0,D3D12_PREDICATION_OP_EQUAL_ZERO);
    expect=(uint32_t)strtoul(expect_env,NULL,10);
    transition_resource_state(ctx.list,output,D3D12_RESOURCE_STATE_UNORDERED_ACCESS,D3D12_RESOURCE_STATE_COPY_SOURCE);
    get_buffer_readback_with_command_list(output,DXGI_FORMAT_R32_UINT,&rb,ctx.queue,ctx.list);
    actual = get_readback_uint(&rb,0,0,0);
    printf("ROUTE_RESULT mode=%s expected=%u actual=%u\n",mode,expect,actual);
    ok(expect==actual, "CULL route mode=%s expected atomic counter %u, got %u.\n", mode,expect,actual);
    release_resource_readback(&rb);
    ID3D12Resource_Release(args_buffer);
    if (pred_buffer)
        ID3D12Resource_Release(pred_buffer);
    ID3D12CommandSignature_Release(signature);
    ID3D12Resource_Release(output);
    destroy_test_context(&ctx);
}
