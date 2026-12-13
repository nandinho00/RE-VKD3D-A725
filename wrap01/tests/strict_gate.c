/* Shader and device doubles, but the selector, actual target array, compile block
 * and filter come from the production source. No title input is required. */
#include <assert.h>
#include <stdint.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#include <vulkan/vulkan.h>
#include "umax02_targets.h"
#include "extensions.inc"

struct vkd3d_shader_compile_arguments
{
    unsigned int target_extension_count;
    const enum vkd3d_shader_target_extension *target_extensions;
};

struct d3d12_device
{
    bool wrap01_strict, db, heap;
    struct {
        struct { struct { const char *deviceName; } properties; } properties2;
        struct { bool deviceGeneratedCommands; } device_generated_commands_features;
    } device_info;
    struct { struct { bool AtomicInt64OnDescriptorHeapResourceSupported; } options11; } d3d12_caps;
};
static bool vkd3d_umax02;
static bool d3d12_device_uses_descriptor_buffers(struct d3d12_device *d) {return d->db;}
static bool d3d12_device_use_descriptor_heap(struct d3d12_device *d) {return d->heap;}
#include "selector.inc"

static void check(struct d3d12_device *device, uint64_t hash, VkShaderStageFlagBits stage, bool eligible)
{
    enum vkd3d_shader_target_extension full[VKD3D_SHADER_TARGET_EXTENSION_COUNT];
    enum vkd3d_shader_target_extension wrap_exts[VKD3D_SHADER_TARGET_EXTENSION_COUNT];
    struct vkd3d_shader_compile_arguments compile_args = {VKD3D_SHADER_TARGET_EXTENSION_COUNT, full};
    unsigned int i, n=0;
    uint64_t wrap_hash=0;
    bool wrap_removed=false;
    for (i=0;i<VKD3D_SHADER_TARGET_EXTENSION_COUNT;i++)
        full[i]=(enum vkd3d_shader_target_extension)i;
#include "gate.inc"
    assert(wrap_hash==(eligible ? hash : 0));
    assert(wrap_removed==eligible);
    assert(compile_args.target_extensions==(eligible ? wrap_exts : full));
    for (i=0;i<VKD3D_SHADER_TARGET_EXTENSION_COUNT;i++)
    {
        assert((unsigned int)full[i]==i);
        if (eligible && i==VKD3D_SHADER_TARGET_EXTENSION_ASSUME_SSBO_32BIT_WRAPPING) continue;
        assert(compile_args.target_extensions[n++]==full[i]);
    }
    assert(n==compile_args.target_extension_count);
    if (eligible) assert(!wrap01_strict_addressing(&compile_args,full));
}

int main(void)
{
    const uint64_t hashes[]={
        0x07e43d096e42a457ull,0x2da56519650e5bc6ull,0x714a4b300eafeae8ull,
        0x0ba12036091e60e2ull,0x1cdc3417fdb87b17ull,0x75815e8c51168802ull,0x86b7ac3c3ba8ff47ull,
        0xa6abd6924b9550dcull,0xb677d48c0873c782ull,0xd4a17001fc5d0f80ull,0x07e43d096e42a456ull,0
    };
    unsigned mask, i, hits=0;
    for (mask=0;mask<128;mask++)
    {
        struct d3d12_device d={0};
        d.wrap01_strict=mask&1;
        vkd3d_umax02=mask&2;
        d.device_info.properties2.properties.deviceName=(mask&4)?"Wrapper(Turnip Adreno (TM) 725)":"Adreno (TM) 740";
        d.db=mask&8;
        d.heap=mask&16;
        d.device_info.device_generated_commands_features.deviceGeneratedCommands=mask&32;
        d.d3d12_caps.options11.AtomicInt64OnDescriptorHeapResourceSupported=mask&64;
        for (i=0;i<sizeof(hashes)/sizeof(*hashes);i++)
        {
            bool eligible=mask==15 && i<7;
            check(&d,hashes[i],VK_SHADER_STAGE_COMPUTE_BIT,eligible);
            check(&d,hashes[i],VK_SHADER_STAGE_FRAGMENT_BIT,false);
            check(&d,hashes[i],VK_SHADER_STAGE_VERTEX_BIT,false);
            hits+=eligible;
        }
    }
    assert(hits==7);
    puts("PASS: WRAP01 gate, 4608 combinations, exactly seven eligible, extension order and original environment preserved.");
}
