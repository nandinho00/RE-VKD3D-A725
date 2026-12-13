#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

typedef unsigned VkBuffer, VkPipeline, VkCommandBuffer;
typedef uint64_t VkDeviceSize;
enum { VK_NULL_HANDLE, VK_PIPELINE_BIND_POINT_COMPUTE,
       VK_STRUCTURE_TYPE_MEMORY_BARRIER_2, VK_STRUCTURE_TYPE_DEPENDENCY_INFO };
enum { VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT=1,
       VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT=2,
       VK_ACCESS_2_SHADER_STORAGE_READ_BIT=4,
       VK_ACCESS_2_SHADER_STORAGE_WRITE_BIT=8 };
enum { D3D12_COMMAND_LIST_TYPE_DIRECT, D3D12_COMMAND_LIST_TYPE_COMPUTE };
typedef struct { unsigned sType, srcStageMask, dstStageMask, srcAccessMask, dstAccessMask; } VkMemoryBarrier2;
typedef struct { unsigned sType, memoryBarrierCount; VkMemoryBarrier2 *pMemoryBarriers; } VkDependencyInfo;

struct d3d12_compute_pipeline_state { struct { struct { uint64_t hash; } meta; } code; VkPipeline umax_low, vk_pipeline; };
struct d3d12_command_list {
    struct MockDevice { struct vkd3d_vk_device_procs { int dummy; } vk_procs; } *device;
    struct MockState { struct d3d12_compute_pipeline_state compute; } *state;
    struct { VkCommandBuffer vk_command_buffer; } cmd;
    unsigned type;
};
#define VK_CALL(...) __VA_ARGS__
#define ERR(...) do {} while (0)

enum { BARRIER=1, DIRECT, INDIRECT, BIND };
struct operation { unsigned kind; unsigned xyz[3]; VkBuffer buffer; VkDeviceSize offset; VkMemoryBarrier2 barrier; };
static struct operation ops[16];
static unsigned nr;
static struct operation *op(VkCommandBuffer cb, unsigned kind)
{
    assert(cb == 15 && nr < sizeof(ops)/sizeof(*ops) && !ops[nr].kind);
    ops[nr].kind = kind;
    return &ops[nr++];
}
static void vkCmdPipelineBarrier2(VkCommandBuffer cb, VkDependencyInfo *d)
{
    assert(d->sType == VK_STRUCTURE_TYPE_DEPENDENCY_INFO && d->memoryBarrierCount == 1);
    op(cb,BARRIER)->barrier = *d->pMemoryBarriers;
}
static void vkCmdDispatch(VkCommandBuffer cb, unsigned x, unsigned y, unsigned z)
{
    struct operation *o=op(cb,DIRECT);
    o->xyz[0]=x; o->xyz[1]=y; o->xyz[2]=z;
}
static void vkCmdDispatchIndirect(VkCommandBuffer cb, VkBuffer b, VkDeviceSize offset)
{
    struct operation *o=op(cb,INDIRECT);
    o->buffer=b; o->offset=offset;
}
static void vkCmdBindPipeline(VkCommandBuffer cb, unsigned bind, VkPipeline pipeline)
{
    assert(bind==VK_PIPELINE_BIND_POINT_COMPUTE);
    op(cb,BIND)->xyz[0]=pipeline;
}
/* INSERT_TARGETS */
/* INSERT_RECORDER */

static struct operation *expect(unsigned i, unsigned kind) { assert(i<nr && ops[i].kind==kind); return &ops[i]; }
static void verify_barrier(unsigned i, unsigned dst)
{
    VkMemoryBarrier2 b=expect(i,BARRIER)->barrier;
    assert(b.sType == VK_STRUCTURE_TYPE_MEMORY_BARRIER_2);
    assert(b.srcStageMask == VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT);
    assert(b.dstStageMask == dst);
    assert(b.srcAccessMask == VK_ACCESS_2_SHADER_STORAGE_WRITE_BIT);
    assert(b.dstAccessMask == (VK_ACCESS_2_SHADER_STORAGE_READ_BIT | VK_ACCESS_2_SHADER_STORAGE_WRITE_BIT));
}

#define N 63
#define K 5
/* Synthetic persistent culling output consumed only during deferred replay.
 * Multiple items compete per 64-bit destination and old values may beat them. */
static uint64_t rng=1;
static unsigned next(void) { rng=rng*UINT64_C(6364136223846793005)+1;return rng>>32; }
static void replay(bool indirect, bool zero, unsigned seed)
{
    uint32_t argdata[] = {0xbaadfeed, 17, 17, 17, 0xbaadf00d};
    uint64_t input[N], src[N], result[K], expected[K];
    VkPipeline bound=1;
    unsigned high_count=0, low_count=0;
    rng=seed;
    const unsigned wanted=zero?0:N;
    for (unsigned i=0;i<N;i++) input[i]=((uint64_t)(next()%7)<<32)|next();
    memcpy(src,input,sizeof(src));
    for (unsigned i=0;i<K;i++) expected[i]=result[i]=((uint64_t)(next()%7)<<32)|next();
    for (unsigned i=0;i<wanted;i++) if(input[i]>expected[i%K]) expected[i%K]=input[i];

    /* Argument bytes are populated after recording, before replay. */
    argdata[1]=wanted/9; argdata[2]=3; argdata[3]=3;
    for (unsigned i=0;i<nr;i++)
    {
        const struct operation *o=&ops[i];
        unsigned x,y,z;
        if(o->kind==BARRIER) continue;
        if(o->kind==BIND) { bound=o->xyz[0];continue; }
        if(indirect)
        {
            assert(o->kind==INDIRECT && o->buffer==42 && o->offset==4);
            x=argdata[o->offset/4]; y=argdata[o->offset/4+1]; z=argdata[o->offset/4+2];
        }
        else
        {
            assert(o->kind==DIRECT);
            x=o->xyz[0]; y=o->xyz[1]; z=o->xyz[2];
        }
        assert(x==wanted/9 && y==3 && z==3);
        /* Reverse the second traversal to model a different invocation order. */
        for (unsigned t=0;t<x*y*z;t++)
        {
            unsigned j = bound==1?t:(x*y*z-t-1), k=j%K;
            uint32_t h=input[j]>>32, l=input[j], dh=result[k]>>32, dl=result[k];
            if (bound==1) { if(h>dh) result[k]=(uint64_t)h<<32; high_count++; }
            else if (bound==2) { if(h==dh && l>dl) result[k]=((uint64_t)dh<<32)|l; low_count++; }
            else assert(0);
        }
    }
    assert(high_count==wanted && low_count==wanted && bound==1);
    assert(!memcmp(src,input,sizeof(src)) && !memcmp(expected,result,sizeof(result)));
    assert(argdata[0]==0xbaadfeed && argdata[4]==0xbaadf00d);
}

int main(void)
{
    const uint64_t known[] = {
        0x07e43d096e42a457,0x2da56519650e5bc6,0x714a4b300eafeae8,
        0x0ba12036091e60e2,0x1cdc3417fdb87b17,0x75815e8c51168802,0x86b7ac3c3ba8ff47
    };
    struct d3d12_command_list list={.cmd={15}};
    /* Real locals with correctly sized/aligned state; no Vulkan execution. */
    list.device = &(struct MockDevice){0};
    list.state = &(struct MockState){0};
    for (unsigned h=0;h<7;h++) for(unsigned ind=0;ind<2;ind++)
    for(unsigned type=0;type<2;type++) for(unsigned zero=0;zero<2;zero++)
    {
        assert(umax02_index(known[h])==h);
        memset(ops,0,sizeof(ops)); nr=0;
        list.type=type;
        list.state->compute=(struct d3d12_compute_pipeline_state){{{known[h]}},2,1};
        umax02_dispatch(&list, ind?42:0, ind?4:0, zero?0:7, 3, 3);
        assert(nr==7);
        verify_barrier(0, VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT);
        expect(1,ind?INDIRECT:DIRECT);
        verify_barrier(2, VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT);
        assert(expect(3,BIND)->xyz[0]==2);
        expect(4,ind?INDIRECT:DIRECT);
        verify_barrier(5, VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT |
                (type==D3D12_COMMAND_LIST_TYPE_DIRECT?VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT:0));
        assert(expect(6,BIND)->xyz[0]==1);
        for (unsigned seed=1; seed<257; seed++) replay(ind,zero,seed);
    }
    for(unsigned ind=0;ind<2;ind++)
    {
        memset(ops,0,sizeof(ops)); nr=0;
        list.state->compute.umax_low=0;
        umax02_dispatch(&list, ind?42:0, ind?4:0, 7,3,3);
        assert(nr==1); expect(0,ind?INDIRECT:DIRECT);
    }
    puts("UMAX recorder: 7 hashes, direct/indirect, compute/direct queue types, zero/nonzero, 14,336 synthetic replays PASS");
}
