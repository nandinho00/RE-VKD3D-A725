/* Deterministic host fixture for the actual observer. No device or Wine needed. */
#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <pthread.h>
#define ARRAY_SIZE(x) (sizeof(x)/sizeof((x)[0]))
#define min(a,b) ((a)<(b)?(a):(b))
#define ERR(...) printf(__VA_ARGS__)
#define vkd3d_atomic_uint32_load_explicit(x,o) (*(x))
#define vkd3d_atomic_uint32_compare_exchange(x,e,d,o,p) __sync_val_compare_and_swap(x,e,d)
static bool vkd3d_get_env_var(const char *k,char *v,size_t n)
{ const char *s=getenv(k); if(!s)return false; snprintf(v,n,"%s",s);return true; }
typedef void *VkCommandBuffer; typedef uintptr_t VkBuffer, VkQueue, VkSemaphore, VkFence;
typedef int VkResult;
#define VK_SUCCESS 0
typedef struct { unsigned commandBufferInfoCount; struct { VkCommandBuffer commandBuffer; } *pCommandBufferInfos;
    unsigned signalSemaphoreInfoCount; struct { VkSemaphore semaphore; uint64_t value; } *pSignalSemaphoreInfos; } VkSubmitInfo2;
typedef int (*PFN_vkQueueSubmit2)(VkQueue,uint32_t,const VkSubmitInfo2*,VkFence);
enum {D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE=1,D3D12_ROOT_PARAMETER_TYPE_32BIT_CONSTANTS,
      VKD3D_BINDLESS_SET_RAW_SSBO=64,VKD3D_BINDLESS_SET_UAV=8,VKD3D_DESCRIPTOR_FLAG_BUFFER_VA_RANGE=8,
      VKD3D_DESCRIPTOR_FLAG_BUFFER_OFFSET=4};
struct vkd3d_shader_root_parameter {int parameter_type; struct {unsigned table_index;}descriptor_table;
    struct {unsigned constant_index, constant_count;}constant;};
struct d3d12_root_signature {unsigned parameter_count, descriptor_table_offset; uint64_t descriptor_table_mask_sampler;
    struct vkd3d_shader_root_parameter parameters[4];};
struct vkd3d_pipeline_bindings {struct d3d12_root_signature *root_signature; unsigned descriptor_tables[4], root_constants[4];};
struct vkd3d_bindless_set_info {unsigned binding_index, flags;};
struct d3d12_device {struct {struct {unsigned set_count; struct vkd3d_bindless_set_info set_info[3];}legacy;}bindless_state;
    struct {int va_map;}memory_allocator;};
struct d3d12_descriptor_heap {struct d3d12_device *device; struct {unsigned NumDescriptors;}desc; struct {uintptr_t ptr;}cpu_va;};
struct d3d12_command_list {struct vkd3d_pipeline_bindings compute_bindings; struct d3d12_device *device;
    struct {bool fallback_enabled;}predication;struct {struct {struct {struct d3d12_descriptor_heap *heap;}resource;}buffers;}descriptor_heap;
    struct {VkCommandBuffer vk_command_buffer;}cmd;};
struct vkd3d_descriptor_metadata_buffer_view {uint32_t flags,range; uint64_t va;};
struct d3d12_desc_split {struct d3d12_descriptor_heap *heap; unsigned offset;struct {unsigned set_info_mask;}types[8];
    struct {union {uint32_t flags;struct vkd3d_descriptor_metadata_buffer_view buffer;} info;}view[8];};
struct vkd3d_unique_resource {uint64_t va,size,vk_buffer;};
static struct d3d12_desc_split descriptors;
static struct vkd3d_unique_resource allocation={0x100000000ull,0x10000,0xabc};
#define d3d12_device_uses_descriptor_buffers(d) true
#define d3d12_device_use_descriptor_heap(d) false
#define d3d12_device_use_embedded_mutable_descriptors(d) false
#define d3d12_desc_decode_va(x) descriptors
#define vkd3d_va_map_deref(m,v) (&allocation)
#include "nx02.h"
static int calls;
static int submit(VkQueue q,uint32_t n,const VkSubmitInfo2 *s,VkFence f)
{assert(q==3 && n==1 && s && !f);calls++;return -4;}
int main(void)
{
    struct d3d12_root_signature s={.parameter_count=4,.descriptor_table_offset=4};
    struct d3d12_device dev={0};
    struct d3d12_descriptor_heap heap={.device=&dev,.desc={8}};
    struct d3d12_command_list l={.device=&dev,.cmd={((void *)0x100)}};
    struct nx_record *r=nx_slot(((void *)0x100));
    VkSubmitInfo2 info={0};
    struct nx_event e={.heap=&heap,.index=8};
    unsigned i;
    uint64_t first=UINT64_C(0xd4a17001fc5d0f80),second=UINT64_C(0xb677d48c0873c782);
    struct {VkCommandBuffer commandBuffer;} cb={((void *)0x100)};
    struct {VkSemaphore semaphore; uint64_t value;} sig={0xff,101};
    info.commandBufferInfoCount=info.signalSemaphoreInfoCount=1;
    info.pCommandBufferInfos=(void *)&cb;info.pSignalSemaphoreInfos=(void *)&sig;
    unsetenv("VKD3D_RE9_NX02");
    assert(!nx_enabled());
    assert(nx_queue_submit(submit,3,1,&info,0)==-4 && nx_submit==0);
    nx_mode=0;setenv("VKD3D_RE9_NX02","1",1);
    assert(nx_enabled());
    dev.bindless_state.legacy.set_count=3;
    dev.bindless_state.legacy.set_info[2].flags=72;
    descriptors.heap=&heap;
    descriptors.types[7].set_info_mask=4;
    l.compute_bindings.root_signature=&s;
    l.descriptor_heap.buffers.resource.heap=&heap;
    s.parameters[3].parameter_type=1;s.parameters[3].descriptor_table.table_index=1;
    l.compute_bindings.descriptor_tables[3]=7;
    nx_dispatch(&l,42,false);assert(!r->count);
    nx_write(((void *)0x100),0xabc,512,2064,0,0);
    nx_dispatch(&l,first,true);
    s.parameters[3].parameter_type=2;s.parameters[3].constant.constant_index=1;
    s.parameters[3].constant.constant_count=2;l.compute_bindings.root_constants[2]=7;
    nx_dispatch(&l,second,false);
    descriptors.view[7].info.buffer=(struct vkd3d_descriptor_metadata_buffer_view){8,2064,allocation.va+512};
    nx_execute(&dev,((void *)0x100));
    assert(r->count==3 && r->events[1].index==7 && r->events[1].skip && !r->events[2].skip);
    assert(!strcmp(r->events[1].source,"table") && !strcmp(r->events[2].source,"constant"));
    assert(r->events[2].buffer==0xabc && r->events[2].offset==512 && r->events[1].size==2064);
    assert(!strcmp(nx_resolve(&dev,&e),"index-oob"));
    e.index=7;descriptors.view[7].info.buffer.range=2063;
    assert(!strcmp(nx_resolve(&dev,&e),"short"));
    descriptors.types[7].set_info_mask=0;
    assert(!strcmp(nx_resolve(&dev,&e),"unbound"));
    for(i=0;i<10000;i++)assert(nx_queue_submit(submit,3,1,&info,0)==-4);
    assert(calls==10001 && nx_matches==24);
    nx_timeline(0xff,101,-4);nx_timeline(0xff,102,-4);
    nx_begin(((void *)0x100));assert(!r->cb);
    return 0;
}
