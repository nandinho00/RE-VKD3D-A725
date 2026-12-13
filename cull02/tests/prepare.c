/* Standalone stage guard against the captured b677; no game files are shipped.
 * The extracted production functions choose subgroup and pipeline acceptance.
 * Only Vulkan module creation, device caps and memory allocation are doubled. */
#include <assert.h>
#include <stdlib.h>
#include <stdio.h>
#include <stdint.h>
#include <stdbool.h>
#include <string.h>
#include <vulkan/vulkan.h>
#include "cull02.h"
#define VKD3D_SHADER_META_FLAG_USES_SUBGROUP_OPERATIONS (1ull<<1)
#define VKD3D_SHADER_META_FLAG_ALLOW_WAVE32 (1ull<<2)
#define VKD3D_CONFIG_FLAG_IS_SET(flag) false
#define VKD3D_VENDOR_ID_INTEL 0x8086
#define vkd3d_application_has_broken_wave128() false
#define vkd3d_get_env_var(k,b,s) (strcpy(b,"1"), true)
#define d3d12_device_use_descriptor_heap(d) false
#define d3d12_device_validate_shader_meta(d,m) true
#define min(a,b) ((a)<(b)?(a):(b))
#define max(a,b) ((a)>(b)?(a):(b))
#define vkd3d_free free
#define ERR(...) ((void)0)
#define vk_prepend_struct(dst,add) do { (add)->pNext = (dst)->pNext; (dst)->pNext = (add); } while (0)
typedef int HRESULT;
enum { S_OK=0, E_INVALIDARG=-1 };
struct vkd3d_shader_code {
    const void *code;
    size_t size;
    struct { uint64_t hash, flags; uint32_t cs_workgroup_size[3], cs_wave_size_min, cs_wave_size_max, cs_wave_size_preferred; } meta;
};
struct d3d12_device {
    bool cull02_local;
    struct { struct { uint32_t WaveLaneCountMin, WaveLaneCountMax; } options1; } d3d12_caps;
    struct { VkPhysicalDeviceProperties2 properties2; VkPhysicalDeviceVulkan13Properties vulkan_1_3_properties; } device_info;
};
struct signature { struct { VkBaseInStructure mapping_info; } heap; };
struct d3d12_pipeline_state {
    struct signature *root_signature;
    struct { bool cull02_local; struct vkd3d_shader_code code;
        VkPipelineShaderStageModuleIdentifierCreateInfoEXT identifier_create_info; } compute;
};
static bool fail_alloc;
static bool gs01_first(unsigned int *seen) { return !(*seen)++; }
static void *vkd3d_malloc(size_t n) { return fail_alloc ? NULL : malloc(n); }
static void vkd3d_shader_free_shader_code(struct vkd3d_shader_code *s)
{ free((void*)s->code); memset(s,0,sizeof(*s)); }
static bool d3d12_device_supports_required_subgroup_size_for_stage(struct d3d12_device *d,VkShaderStageFlagBits stage)
{ return (d->device_info.vulkan_1_3_properties.requiredSubgroupSizeStages & stage) != 0; }
static HRESULT d3d12_pipeline_state_create_shader_module(struct d3d12_device *d, VkShaderModule *m, const struct vkd3d_shader_code *s)
{ (void)d; assert(s->code && s->size==CULL02_DST_BYTES); *m=(VkShaderModule)(uintptr_t)1; return S_OK; }

#include "prepare.h"

static bool checked(struct d3d12_pipeline_state *state,struct d3d12_device *device)
{
    struct vkd3d_shader_code *spirv_code=&state->compute.code;
    VkPipelineShaderStageRequiredSubgroupSizeCreateInfo required_subgroup_size_info={0};
    VkComputePipelineCreateInfo pipeline_info={0};
    if (!cull02_prepare(state,device))
        return false;
    state->compute.cull02_local=true;
    assert(vkd3d_setup_shader_stage(state,device,&pipeline_info.stage,VK_SHADER_STAGE_COMPUTE_BIT,
        &required_subgroup_size_info,&state->compute.identifier_create_info,spirv_code)==S_OK);
#include "accept.h"
    return state->compute.cull02_local;
}

int main(void)
{
    struct d3d12_device device={.cull02_local=true,.d3d12_caps.options1={64,128}};
    struct signature rs={0};
    struct d3d12_pipeline_state state={.root_signature=&rs};
    uint32_t *src=malloc(CULL02_SRC_BYTES);
    assert(src && fread(src,1,CULL02_SRC_BYTES,stdin)==CULL02_SRC_BYTES && fgetc(stdin)==EOF);
    device.device_info.vulkan_1_3_properties.requiredSubgroupSizeStages=VK_SHADER_STAGE_COMPUTE_BIT;
    strcpy(device.device_info.properties2.properties.deviceName,"Wrapper(Turnip Adreno (TM) 725)");
    state.compute.code=(struct vkd3d_shader_code){.code=src,.size=CULL02_SRC_BYTES,
        .meta={.hash=CULL02_MAIN_HASH,.flags=2,.cs_workgroup_size={32,1,1}}};
#define BLOCK(x,v,orig) do { (x)=(v); assert(!checked(&state,&device)); assert(state.compute.code.code==src); (x)=(orig); } while(0)
    BLOCK(state.compute.code.meta.flags,0,2);
    BLOCK(state.compute.code.meta.hash,0,CULL02_MAIN_HASH);
    BLOCK(state.compute.code.meta.cs_workgroup_size[0],16,32);
    BLOCK(state.compute.code.meta.cs_wave_size_min,128,0);
    BLOCK(state.compute.code.meta.cs_wave_size_max,32,0);
    BLOCK(state.compute.identifier_create_info.identifierSize,32,0);
    BLOCK(device.device_info.vulkan_1_3_properties.requiredSubgroupSizeStages,0,VK_SHADER_STAGE_COMPUTE_BIT);
    BLOCK(device.d3d12_caps.options1.WaveLaneCountMin,32,64);
    BLOCK(device.d3d12_caps.options1.WaveLaneCountMax,64,128);
    BLOCK(fail_alloc,true,false);
    src[1845]^=1;
    assert(!checked(&state,&device));
    src[1845]^=1;
    assert(checked(&state,&device));
    assert(state.compute.code.meta.hash==CULL02_MAIN_HASH && state.compute.code.meta.flags==2);
    assert(fwrite(state.compute.code.code,1,state.compute.code.size,stdout)==CULL02_DST_BYTES);
    vkd3d_shader_free_shader_code(&state.compute.code);
}
