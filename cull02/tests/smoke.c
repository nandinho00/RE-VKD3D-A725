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
static void discard(const char *fmt, ...) { (void)fmt; }
#define ERR discard
#define VKD3D_PIPELINE_TYPE_COMPUTE 2
#define VK_CALL(fn) (((void)vk_procs), fn)
typedef unsigned int VkCommandBuffer;
typedef struct { uint32_t sType; uint64_t srcStageMask, dstStageMask, srcAccessMask, dstAccessMask; } VkMemoryBarrier2;
typedef struct { uint32_t sType, memoryBarrierCount; const VkMemoryBarrier2 *pMemoryBarriers; } VkDependencyInfo;
struct vkd3d_vk_device_procs {int stub;};
struct d3d12_device {
    struct vkd3d_vk_device_procs vk_procs;
    struct {
        struct { unsigned int driverID; } vulkan_1_2_properties;
        unsigned int layer_driver_id;
        struct { struct { const char *deviceName; } properties; } properties2;
    } device_info;
    bool uses_descriptor_buffers, uses_descriptor_heap, uses_embedded;
    unsigned int cull01_batch;
    bool cull01_skip_shadow, cull02_local;
};
struct pipeline_state { int pipeline_type; struct { struct { struct { uint64_t hash; } meta; } code; bool umax_low, cull02_local; } compute; };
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

#ifdef TEST_WIN32
/* Win32 returns the size INCLUDING NUL when the result would not fit.
 * Verify missing/empty/truncated reads without requiring Wine. */
#define _WIN32 1
#define ERROR_SUCCESS 0
#define ERROR_ENVVAR_NOT_FOUND 203
typedef unsigned int DWORD;
static DWORD last_error;
static void SetLastError(DWORD value) { last_error = value; }
static DWORD GetLastError(void) { return last_error; }
static DWORD GetEnvironmentVariableA(const char *key,char *out,size_t size)
{
    char big[128];
    size_t len;
    if (!vkd3d_get_env_var(key,big,sizeof(big))) {
        SetLastError(ERROR_ENVVAR_NOT_FOUND);
        return 0;
    }
    len = strlen(big);
    if (len >= size) {
        memset(out,'8',size);
        return len+1;
    }
    memcpy(out,big,len+1);
    return len;
}
#endif

/* @SELECTOR@ */
/* @HASH@ */
static uint64_t select_key(struct d3d12_device *device)
{
    uint64_t key = UINT64_C(0x90ec9ba48a2056b9);
    /* @KEY@ */
    return key;
}
struct d3d12_command_signature {
    int pipeline_type;
    bool requires_state_template;
};
static unsigned int flushes, clears;
static bool d3d12_pipeline_state_is_compute(struct pipeline_state *state)
{
    return state && state->pipeline_type == VKD3D_PIPELINE_TYPE_COMPUTE;
}
static void d3d12_command_list_flush_dgc_batch(struct d3d12_command_list *list)
{
    (void)list;
    flushes++;
}
static void d3d12_command_list_clear_signature_state(struct d3d12_command_list *list,
        struct d3d12_command_signature *signature)
{
    (void)list;
    assert(signature->requires_state_template);
    clears++;
}
/* @INDIRECT@ */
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
    const uint64_t main_hash = UINT64_C(0xb677d48c0873c782), shadow_hash = UINT64_C(0xd4a17001fc5d0f80);
    const uint64_t baseline = UINT64_C(0x90ec9ba48a2056b9), active = UINT64_C(0x107fb85a05fa4cd6);
    const uint64_t other[] = {UINT64_C(0x07e43d096e42a457), UINT64_C(0x2da56519650e5bc6),
        UINT64_C(0x714a4b300eafeae8), UINT64_C(0x0ba12036091e60e2), UINT64_C(0x1cdc3417fdb87b17),
        UINT64_C(0x75815e8c51168802), UINT64_C(0x86b7ac3c3ba8ff47), 0};
    const char *bad[] = {"", " ", "0 ", "08", "4junk", "3", "256", "GUARD8",
        "guard8!", "local8?", "LOCAL8", "1234567890123456", "guard8____________________________________"};
    const char *skip[] = {NULL, "", "0", "1", "01", "10000000", "invalid"};
    struct pipeline_state state = {.pipeline_type=VKD3D_PIPELINE_TYPE_COMPUTE};
    struct d3d12_command_signature sig = {VKD3D_PIPELINE_TYPE_COMPUTE, false};
    struct d3d12_command_list list = {.device=&dev,.cmd.vk_command_buffer=42,.state=&state};
    char mode[16];
    unsigned int width, i, j;

    dev.device_info.vulkan_1_2_properties.driverID = VK_DRIVER_ID_MESA_TURNIP;
    dev.device_info.properties2.properties.deviceName = "Wrapper(Turnip Adreno (TM) 725)";
    dev.uses_descriptor_buffers = true;
    state.compute.code.meta.hash = main_hash;
    assert(select_key(&dev) == baseline);
    assert(gate(&list,256,1,1) == CULL01_INCOMPATIBLE_BATCH);
    shadow_skip = "1";
    main_skip = "0";
    assert(select_key(&dev) == active && gate(&list,256,1,1)==8); /* absent batch */
    batch_env = "0";
    assert(select_key(&dev)==baseline && gate(&list,256,1,1)==0); /* explicit rollback */
    assert(!cull011_skip_indirect(&list,&sig));
    main_skip = "1";
    assert(gate(&list,256,1,1)==CULL01_INCOMPATIBLE_BATCH);
    batch_env = NULL;
    assert(select_key(&dev)==baseline && gate(&list,256,1,1)==CULL01_INCOMPATIBLE_BATCH);

    batch_env = "local8";
    for (i=0;i<ARRAY_SIZE(skip);i++)
        for (j=0;j<ARRAY_SIZE(skip);j++)
        {
            bool ok = i==3 && j==3;
            main_skip=skip[i];
            shadow_skip=skip[j];
            assert(select_key(&dev)==(ok ? UINT64_C(0x9eaf17ddf7b5c7d4) : baseline));
            assert(dev.cull02_local == ok);
            state.compute.code.meta.hash = main_hash;
            state.compute.cull02_local = false;
            assert(gate(&list,256,1,1)==CULL01_INCOMPATIBLE_BATCH);
            state.compute.cull02_local = true;
            assert(gate(&list,256,1,1)==(ok ? 8 : CULL01_INCOMPATIBLE_BATCH));
            assert(gate(&list,255,1,1)==CULL01_INCOMPATIBLE_BATCH);
            assert(cull011_skip_indirect(&list,&sig));
            state.compute.code.meta.hash = shadow_hash;
            assert(gate(&list,256,1,1)==CULL01_INCOMPATIBLE_BATCH);
            assert(cull011_skip_indirect(&list,&sig));
        }
    state.compute.cull02_local = false;
    batch_env = "guard8";
    for (i=0;i<ARRAY_SIZE(skip);i++)
        for (j=0;j<ARRAY_SIZE(skip);j++)
        {
            bool ok = i==3 && j==3;
            main_skip=skip[i];
            shadow_skip=skip[j];
            assert(select_key(&dev)==(ok ? active : baseline));
            state.compute.code.meta.hash = main_hash;
            assert(gate(&list,256,1,1)==(ok ? 8 : CULL01_INCOMPATIBLE_BATCH));
            assert(cull011_skip_indirect(&list,&sig));
            state.compute.code.meta.hash = shadow_hash;
            assert(gate(&list,256,1,1)==CULL01_INCOMPATIBLE_BATCH);
            assert(cull011_skip_indirect(&list,&sig));
        }
    main_skip = shadow_skip = "1";
    state.compute.code.meta.hash = main_hash;
    assert(select_key(&dev)==active);
    /* Changing live environment after device/cache selection cannot change a guard. */
    main_skip = shadow_skip = "0";
    assert(gate(&list,256,1,1)==8);
    state.compute.code.meta.hash = shadow_hash;
    assert(gate(&list,256,1,1)==CULL01_INCOMPATIBLE_BATCH);
    main_skip = shadow_skip = "1";
    state.compute.code.meta.hash = main_hash;
    flushes=clears=0;
    assert(cull011_skip_indirect(&list,&sig) && flushes==1 && clears==0);
    sig.requires_state_template=true;
    assert(cull011_skip_indirect(&list,&sig) && flushes==2 && clears==1);
    sig.pipeline_type=1;
    assert(!cull011_skip_indirect(&list,&sig));
    sig.pipeline_type=VKD3D_PIPELINE_TYPE_COMPUTE;
    list.state=NULL;
    assert(!cull011_skip_indirect(&list,&sig));
    list.state=&state;
    state.pipeline_type=0;
    assert(!cull011_skip_indirect(&list,&sig));
    state.pipeline_type=VKD3D_PIPELINE_TYPE_COMPUTE;
    for (i=0;i<ARRAY_SIZE(other);i++) {
        state.compute.code.meta.hash=other[i];
        assert(!cull011_skip_indirect(&list,&sig));
    }
    assert(flushes==2 && clears==1);
    state.compute.code.meta.hash=main_hash;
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
    dev.uses_descriptor_buffers = false;
    assert(cull01_worker_batch(&dev) == CULL01_INCOMPATIBLE_BATCH);
    dev.uses_descriptor_buffers = true;
    dev.device_info.vulkan_1_2_properties.driverID = 0;
    assert(cull01_worker_batch(&dev) == CULL01_INCOMPATIBLE_BATCH);
    dev.device_info.vulkan_1_2_properties.driverID = VK_DRIVER_ID_MESA_TURNIP;
    dev.device_info.properties2.properties.deviceName = "Adreno (TM) 7250";
    assert(cull01_worker_batch(&dev) == CULL01_INCOMPATIBLE_BATCH);
    dev.device_info.properties2.properties.deviceName = "Adreno (TM) 840";
    assert(cull01_worker_batch(&dev) == CULL01_INCOMPATIBLE_BATCH);
    batch_env=NULL;
    assert(cull01_worker_batch(&dev)==0);
    dev.device_info.properties2.properties.deviceName = "Wrapper(Turnip Adreno (TM) 725)";
    for (i=0;i<ARRAY_SIZE(bad);i++) {
        batch_env=bad[i];
        main_skip="0";
        assert(select_key(&dev)==baseline && gate(&list,256,1,1)==CULL01_INCOMPATIBLE_BATCH);
    }
    for (width=1;width<=128;width<<=1)
    {
        snprintf(mode,sizeof(mode),"%u",width);
        batch_env=mode;
        main_skip="1";
        assert(select_key(&dev)==baseline && gate(&list,256,1,1)==CULL01_INCOMPATIBLE_BATCH);
        main_skip="0";
        assert(select_key(&dev)!=baseline && gate(&list,256,1,1)==width);
        assert(gate(&list,128,1,1)==CULL01_INCOMPATIBLE_BATCH);
        assert(gate(&list,256,2,1)==CULL01_INCOMPATIBLE_BATCH);
        assert(gate(&list,256,1,2)==CULL01_INCOMPATIBLE_BATCH);
#define BLOCK_WHEN(member) list.member=true; assert(gate(&list,256,1,1)==CULL01_INCOMPATIBLE_BATCH); list.member=false
        BLOCK_WHEN(predication.va);
        BLOCK_WHEN(predication.fallback_enabled);
        BLOCK_WHEN(predication.enabled_on_command_buffer);
        BLOCK_WHEN(predication.current_enabled);
        BLOCK_WHEN(is_inside_render_pass);
#undef BLOCK_WHEN
        state.compute.umax_low=true;
        assert(gate(&list,256,1,1)==CULL01_INCOMPATIBLE_BATCH);
        state.compute.umax_low=false;
        list.type=1;
        assert(gate(&list,256,1,1)==CULL01_INCOMPATIBLE_BATCH);
        list.type=D3D12_COMMAND_LIST_TYPE_COMPUTE;
        assert(gate(&list,256,1,1)==width);
        list.type=D3D12_COMMAND_LIST_TYPE_DIRECT;
        state.compute.code.meta.hash=shadow_hash;
        assert(gate(&list,256,1,1)==CULL01_INCOMPATIBLE_BATCH);
        shadow_skip="0";
        assert(select_key(&dev)!=baseline && gate(&list,256,1,1)==0);
        assert(!cull011_skip_indirect(&list,&sig));
        shadow_skip="1";
        state.compute.code.meta.hash=main_hash;
        barriers=dispatches=worker_groups=0;
        expected_x=width;
        cull01_dispatch_workers(&list,width);
        assert(dispatches==256/width && barriers==dispatches-1 && worker_groups==256);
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
    puts("CULL02 selector/skip/ExecuteIndirect, cache, retirement and barrier tests passed (CPU stubs)");
    return 0;
}
