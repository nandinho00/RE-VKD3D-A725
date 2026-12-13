/* Synthetic native D3D12 regression; append to tests/d3d12_command.c. */
void test_cull_consumers_native(void)
{
#include "shaders/command/headers/execute_indirect_vs.h"
#include "shaders/command/headers/execute_indirect_ps.h"
#include "shaders/command/headers/execute_indirect_multi_dispatch.h"
    static const D3D12_INPUT_ELEMENT_DESC elems[]={
        {"SV_POSITION",0,DXGI_FORMAT_R32G32B32A32_FLOAT,0,0,D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA,0},
        {"COLOR",0,DXGI_FORMAT_R8G8B8A8_UNORM,0,16,D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA,0},
    };
    static const struct { float pos[4];uint32_t color; } vertices[]={
        {{-1,-1,0,1},0xff00feff},{{-1,3,0,1},0xff00feff},{{3,-1,0,1},0xff00feff},
    };
    static const uint32_t indices[]={0,1,1};
    static const D3D12_DRAW_INDEXED_ARGUMENTS in={2,1,0,0,0};
    static const float white[]={1,1,1,1};
    struct test_context_desc desc={.root_signature_flags=D3D12_ROOT_SIGNATURE_FLAG_ALLOW_INPUT_ASSEMBLER_INPUT_LAYOUT,.no_pipeline=true};
    D3D12_ROOT_PARAMETER root={.ParameterType=D3D12_ROOT_PARAMETER_TYPE_UAV,.ShaderVisibility=D3D12_SHADER_VISIBILITY_ALL};
    D3D12_ROOT_SIGNATURE_DESC rs={.NumParameters=1,.pParameters=&root};
    D3D12_INPUT_LAYOUT_DESC layout={elems,ARRAY_SIZE(elems)};
    struct test_context context;
    ID3D12PipelineState *compute_pso;
    ID3D12RootSignature *compute_root;
    ID3D12Resource *vb,*ib,*arg;
    ID3D12CommandSignature *sig;
    D3D12_VERTEX_BUFFER_VIEW vv;
    D3D12_INDEX_BUFFER_VIEW iv;
    ID3D12GraphicsCommandList *list;
    if(!init_test_context(&context,&desc)) return;
    list=context.list;
    context.pipeline_state=create_pipeline_state(context.device,context.root_signature,context.render_target_desc.Format,
            &execute_indirect_vs_dxbc,&execute_indirect_ps_dxbc,&layout);
    create_root_signature(context.device,&rs,&compute_root);
    compute_pso=create_compute_pipeline_state(context.device,compute_root,execute_indirect_multi_dispatch_dxbc);
    vb=create_default_buffer(context.device,sizeof(vertices),D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS,D3D12_RESOURCE_STATE_COPY_DEST);
    ib=create_default_buffer(context.device,sizeof(indices),D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS,D3D12_RESOURCE_STATE_COPY_DEST);
    arg=create_default_buffer(context.device,sizeof(in),D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS,D3D12_RESOURCE_STATE_COPY_DEST);
    upload_buffer_data(vb,0,sizeof(vertices),vertices,context.queue,list);
    reset_command_list(list,context.allocator);
    upload_buffer_data(ib,0,sizeof(indices),indices,context.queue,list);
    reset_command_list(list,context.allocator);
    upload_buffer_data(arg,0,sizeof(in),&in,context.queue,list);
    reset_command_list(list,context.allocator);
    transition_resource_state(list,vb,D3D12_RESOURCE_STATE_COPY_DEST,D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
    transition_resource_state(list,ib,D3D12_RESOURCE_STATE_COPY_DEST,D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
    transition_resource_state(list,arg,D3D12_RESOURCE_STATE_COPY_DEST,D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
    vv=(D3D12_VERTEX_BUFFER_VIEW){ID3D12Resource_GetGPUVirtualAddress(vb),sizeof(vertices),sizeof(*vertices)};
    iv=(D3D12_INDEX_BUFFER_VIEW){ID3D12Resource_GetGPUVirtualAddress(ib),sizeof(indices),DXGI_FORMAT_R32_UINT};
    ID3D12GraphicsCommandList_SetComputeRootSignature(list,compute_root);
    ID3D12GraphicsCommandList_SetPipelineState(list,compute_pso);
    for(unsigned i=0;i<3;i++) {
        ID3D12GraphicsCommandList_SetComputeRootUnorderedAccessView(list,0,vv.BufferLocation+i*sizeof(*vertices)+16);
        ID3D12GraphicsCommandList_Dispatch(list,1,1,1);
    }
    ID3D12GraphicsCommandList_SetComputeRootUnorderedAccessView(list,0,iv.BufferLocation+8);
    ID3D12GraphicsCommandList_Dispatch(list,1,1,1);
    ID3D12GraphicsCommandList_SetComputeRootUnorderedAccessView(list,0,ID3D12Resource_GetGPUVirtualAddress(arg));
    ID3D12GraphicsCommandList_Dispatch(list,1,1,1);
    if (getenv("CULL_ENHANCED_CONSUMERS"))
    {
        ID3D12GraphicsCommandList7 *list7=NULL;
        HRESULT hr=ID3D12GraphicsCommandList_QueryInterface(list,&IID_ID3D12GraphicsCommandList7,(void **)&list7);
        ok(hr==S_OK && list7!=NULL,"Enhanced barrier interface missing, hr=%#x.\n",(int)hr);
        if (list7)
        {
            D3D12_BUFFER_BARRIER barriers[]={
                {D3D12_BARRIER_SYNC_COMPUTE_SHADING,D3D12_BARRIER_SYNC_VERTEX_SHADING,
                    D3D12_BARRIER_ACCESS_UNORDERED_ACCESS,D3D12_BARRIER_ACCESS_VERTEX_BUFFER,vb,0,sizeof(vertices)},
                {D3D12_BARRIER_SYNC_COMPUTE_SHADING,D3D12_BARRIER_SYNC_INDEX_INPUT,
                    D3D12_BARRIER_ACCESS_UNORDERED_ACCESS,D3D12_BARRIER_ACCESS_INDEX_BUFFER,ib,0,sizeof(indices)},
                {D3D12_BARRIER_SYNC_COMPUTE_SHADING,D3D12_BARRIER_SYNC_EXECUTE_INDIRECT,
                    D3D12_BARRIER_ACCESS_UNORDERED_ACCESS,D3D12_BARRIER_ACCESS_INDIRECT_ARGUMENT,arg,0,sizeof(in)},
            };
            D3D12_BARRIER_GROUP group={.Type=D3D12_BARRIER_TYPE_BUFFER,.NumBarriers=ARRAY_SIZE(barriers),.pBufferBarriers=barriers};
            ID3D12GraphicsCommandList7_Barrier(list7,1,&group);
            ID3D12GraphicsCommandList7_Release(list7);
        }
    }
    else
    {
        transition_resource_state(list,vb,D3D12_RESOURCE_STATE_UNORDERED_ACCESS,D3D12_RESOURCE_STATE_VERTEX_AND_CONSTANT_BUFFER);
        transition_resource_state(list,ib,D3D12_RESOURCE_STATE_UNORDERED_ACCESS,D3D12_RESOURCE_STATE_INDEX_BUFFER);
        transition_resource_state(list,arg,D3D12_RESOURCE_STATE_UNORDERED_ACCESS,D3D12_RESOURCE_STATE_INDIRECT_ARGUMENT);
    }
    sig=create_command_signature(context.device,D3D12_INDIRECT_ARGUMENT_TYPE_DRAW_INDEXED);
    ID3D12GraphicsCommandList_ClearRenderTargetView(list,context.rtv,white,0,NULL);
    ID3D12GraphicsCommandList_OMSetRenderTargets(list,1,&context.rtv,false,NULL);
    ID3D12GraphicsCommandList_SetGraphicsRootSignature(list,context.root_signature);
    ID3D12GraphicsCommandList_SetPipelineState(list,context.pipeline_state);
    ID3D12GraphicsCommandList_IASetPrimitiveTopology(list,D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    ID3D12GraphicsCommandList_IASetVertexBuffers(list,0,1,&vv);
    ID3D12GraphicsCommandList_IASetIndexBuffer(list,&iv);
    ID3D12GraphicsCommandList_RSSetViewports(list,1,&context.viewport);
    ID3D12GraphicsCommandList_RSSetScissorRects(list,1,&context.scissor_rect);
    ID3D12GraphicsCommandList_ExecuteIndirect(list,sig,1,arg,0,NULL,0);
    transition_resource_state(list,context.render_target,D3D12_RESOURCE_STATE_RENDER_TARGET,D3D12_RESOURCE_STATE_COPY_SOURCE);
    check_sub_resource_uint(context.render_target,0,context.queue,list,0xff00ff00,0);
    ID3D12CommandSignature_Release(sig);
    ID3D12Resource_Release(arg);
    ID3D12Resource_Release(vb);
    ID3D12Resource_Release(ib);
    ID3D12RootSignature_Release(compute_root);
    ID3D12PipelineState_Release(compute_pso);
    destroy_test_context(&context);
}
