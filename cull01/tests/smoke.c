#include <stdbool.h>
#include <stdint.h>
#include <assert.h>
#include <stdio.h>
#include <string.h>
#define VKD3D_PATH_MAX 260
#define CULL01_INCOMPATIBLE_BATCH (~0u)
#define ARRAY_SIZE(a) (sizeof(a)/sizeof((a)[0]))
#define VK_DRIVER_ID_MESA_TURNIP 18
#define D3D12_COMMAND_LIST_TYPE_DIRECT 0
#define D3D12_COMMAND_LIST_TYPE_COMPUTE 2
#define VK_STRUCTURE_TYPE_MEMORY_BARRIER_2 1000314000u
#define VK_STRUCTURE_TYPE_DEPENDENCY_INFO 1000314003u
#define VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT (1ull<<11)
#define VK_ACCESS_2_SHADER_STORAGE_READ_BIT (1ull<<33)
#define VK_ACCESS_2_SHADER_STORAGE_WRITE_BIT (1ull<<34)
#define ERR(...) ((void)0)
#define VK_CALL(fn) (((void)vk_procs), fn)
typedef unsigned int VkCommandBuffer;
typedef struct { uint32_t sType; uint64_t srcStageMask, dstStageMask, srcAccessMask, dstAccessMask; } VkMemoryBarrier2;
typedef struct { uint32_t sType, memoryBarrierCount; const VkMemoryBarrier2 *pMemoryBarriers; } VkDependencyInfo;
struct vkd3d_vk_device_procs {int stub;};
struct d3d12_device {
    struct vkd3d_vk_device_procs vk_procs;
    struct {
        struct { unsigned int driverID; } vulkan_1_2_properties;
        struct { struct { const char *deviceName; } properties; } properties2;
    } device_info;
    bool uses_descriptor_buffers, uses_descriptor_heap, uses_embedded;
    unsigned int cull01_batch;
};
struct pipeline_state { struct { struct { struct { uint64_t hash; } meta; } code; bool umax_low; } compute; };
struct d3d12_command_list {
    struct d3d12_device *device;
    struct { VkCommandBuffer vk_command_buffer; } cmd;
    struct { bool va, fallback_enabled, enabled_on_command_buffer, current_enabled; } predication;
    int type;
    bool is_inside_render_pass;
    struct pipeline_state *state;
};
static bool vkd3d_gs01_re9 = true, vkd3d_umax02 = true;
static char vkd3d_gs011_mode[] = "000";
static const char *batch_env, *main_skip, *shadow_skip;

static bool d3d12_device_uses_descriptor_buffers(const struct d3d12_device *device) { return device->uses_descriptor_buffers; }
static bool d3d12_device_use_descriptor_heap(const struct d3d12_device *device) { return device->uses_descriptor_heap; }
static bool d3d12_device_use_embedded_mutable_descriptors(const struct d3d12_device *d) { return d->uses_embedded; }
static bool vkd3d_get_env_var(const char *key, char *out, size_t n)
{
    const char *val = !strcmp(key, "VKD3D_RE9_CULL01_BATCH") ? batch_env :
            !strcmp(key, "VKD3D_RE9_SKIP_SUSPECT") ? shadow_skip : main_skip;
    if (!val) return false;
    snprintf(out,n,"%s",val);
    return true;
}
static bool gs01_first(unsigned int *seen) { return !(*seen)++; }

static unsigned int barriers, dispatches, worker_groups, expected_x;
static void vkCmdDispatch(VkCommandBuffer cb, unsigned int x, unsigned int y, unsigned int z)
{
    assert(cb == 42 && x == expected_x && y == 1 && z == 1);
    assert(barriers == dispatches);
    dispatches++;
    worker_groups += x;
}
static void vkCmdPipelineBarrier2(VkCommandBuffer cb, const VkDependencyInfo *d)
{
    const VkMemoryBarrier2 *m = d->pMemoryBarriers;
    assert(cb == 42 && dispatches == barriers + 1);
    assert(d->sType == VK_STRUCTURE_TYPE_DEPENDENCY_INFO && d->memoryBarrierCount == 1);
    assert(m->sType == VK_STRUCTURE_TYPE_MEMORY_BARRIER_2);
    assert(m->srcStageMask == VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT);
    assert(m->dstStageMask == VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT);
    assert(m->srcAccessMask == VK_ACCESS_2_SHADER_STORAGE_WRITE_BIT);
    assert(m->dstAccessMask == (VK_ACCESS_2_SHADER_STORAGE_READ_BIT | VK_ACCESS_2_SHADER_STORAGE_WRITE_BIT));
    barriers++;
}

/* @SELECTOR@ */
/* @RECORDER@ */
static unsigned int gate(struct d3d12_command_list *list, unsigned int x, unsigned int y, unsigned int z)
{
    unsigned int cull01_batch = 0;
    /* @GATE@ */
    return skip ? CULL01_INCOMPATIBLE_BATCH : cull01_batch;
}

#undef ERR
static unsigned retirements;
#define ERR(...) ((void)++retirements)
/* @RETIRE@ */
int main(void)
{
    struct d3d12_device dev = {0};
    struct pipeline_state state = {0};
    struct d3d12_command_list list = { .device = &dev, .cmd.vk_command_buffer = 42, .state = &state };
    char mode[16];
    unsigned int width;

    dev.device_info.vulkan_1_2_properties.driverID = VK_DRIVER_ID_MESA_TURNIP;
    dev.device_info.properties2.properties.deviceName = "Wrapper(Turnip Adreno (TM) 725)";
    dev.uses_descriptor_buffers = true;
    state.compute.code.meta.hash = UINT64_C(0xb677d48c0873c782);
    assert(cull01_worker_batch(&dev) == 0);
    assert(gate(&list, 256, 1, 1) == 0);
    main_skip = "1";
    assert(gate(&list, 256, 1, 1) == CULL01_INCOMPATIBLE_BATCH);
    main_skip = NULL;
    batch_env = "256";
    assert(cull01_worker_batch(&dev) == CULL01_INCOMPATIBLE_BATCH);
    batch_env = "4junk";
    assert(cull01_worker_batch(&dev) == CULL01_INCOMPATIBLE_BATCH);
    batch_env = "0";
    assert(cull01_worker_batch(&dev) == 0);
    batch_env = "4";
    vkd3d_gs01_re9 = false;
    assert(cull01_worker_batch(&dev) == 0);
    vkd3d_gs01_re9 = true;
    vkd3d_umax02 = false;
    assert(cull01_worker_batch(&dev) == CULL01_INCOMPATIBLE_BATCH);
    vkd3d_umax02 = true;
    vkd3d_gs011_mode[2] = '1';
    assert(cull01_worker_batch(&dev) == CULL01_INCOMPATIBLE_BATCH);
    vkd3d_gs011_mode[2] = '0';
    dev.uses_descriptor_heap = true;
    assert(cull01_worker_batch(&dev) == CULL01_INCOMPATIBLE_BATCH);
    dev.uses_descriptor_heap = false;
    dev.uses_embedded = true;
    assert(cull01_worker_batch(&dev) == CULL01_INCOMPATIBLE_BATCH);
    dev.uses_embedded = false;
    dev.device_info.vulkan_1_2_properties.driverID = 0;
    assert(cull01_worker_batch(&dev) == CULL01_INCOMPATIBLE_BATCH);
    dev.device_info.vulkan_1_2_properties.driverID = VK_DRIVER_ID_MESA_TURNIP;
    dev.device_info.properties2.properties.deviceName = "Adreno (TM) 840";
    assert(cull01_worker_batch(&dev) == CULL01_INCOMPATIBLE_BATCH);
    dev.device_info.properties2.properties.deviceName = "Wrapper(Turnip Adreno (TM) 725)";
    for (width = 1; width <= 128; width <<= 1)
    {
        snprintf(mode,sizeof(mode),"%u",width);
        batch_env = mode;
        dev.cull01_batch = cull01_worker_batch(&dev);
        assert(dev.cull01_batch == width);
        assert(gate(&list,256,1,1) == width);
        assert(gate(&list,128,1,1) == CULL01_INCOMPATIBLE_BATCH);
        assert(gate(&list,256,2,1) == CULL01_INCOMPATIBLE_BATCH);
        list.predication.fallback_enabled = true;
        assert(gate(&list,256,1,1) == CULL01_INCOMPATIBLE_BATCH);
        list.predication.fallback_enabled = false;
        list.predication.current_enabled = true;
        assert(gate(&list,256,1,1) == CULL01_INCOMPATIBLE_BATCH);
        list.predication.current_enabled = false;
        list.type = 1;
        assert(gate(&list,256,1,1) == CULL01_INCOMPATIBLE_BATCH);
        list.type = D3D12_COMMAND_LIST_TYPE_COMPUTE;
        assert(gate(&list,256,1,1) == width);
        list.type = D3D12_COMMAND_LIST_TYPE_DIRECT;
        list.is_inside_render_pass = true;
        assert(gate(&list,256,1,1) == CULL01_INCOMPATIBLE_BATCH);
        list.is_inside_render_pass = false;
        main_skip = "1";
        assert(gate(&list,256,1,1) == CULL01_INCOMPATIBLE_BATCH);
        main_skip = NULL;
        state.compute.code.meta.hash = UINT64_C(0xd4a17001fc5d0f80);
        assert(gate(&list,256,1,1) == CULL01_INCOMPATIBLE_BATCH);
        shadow_skip = "0";
        assert(gate(&list,256,1,1) == 0);
        shadow_skip = NULL;
        state.compute.code.meta.hash = UINT64_C(0xb677d48c0873c782);
        barriers = dispatches = worker_groups = 0;
        expected_x = width;
        cull01_dispatch_workers(&list, width);
        assert(dispatches == 256 / width && barriers == dispatches - 1 && worker_groups == 256);
    }
    cull01_note_retirement(7,false);
    cull01_note_retirement(0,true);
    assert(!retirements);
    cull01_note_retirement(1,true);
    cull01_note_retirement(3,true);
    assert(retirements==2);
    cull01_note_retirement(7,true);
    cull01_note_retirement(7,true);
    assert(retirements==3);
    puts("CULL01 recorded workgroup totals, scopes, order and fail-closed gates PASS (C recorder stubs, not GPU)");
    return 0;
}
