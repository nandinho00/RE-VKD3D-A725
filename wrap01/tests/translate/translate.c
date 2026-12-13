/* Offline capture translation miter. No module material is embedded. */
#define VKD3D_DBG_CHANNEL VKD3D_DBG_CHANNEL_SHADER
#include "vkd3d_shader.h"
#include <assert.h>
#include <inttypes.h>
#include "wrap01.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Minimal globals usually provided by the core. None changes this profile. */
bool vkd3d_gs01_re9, vkd3d_umax02;
char vkd3d_gs011_mode[4] = "000";

static void die(const char *what)
{
    fprintf(stderr, "%s\n", what);
    exit(2);
}

static void *read_file(const char *path, size_t *len)
{
    FILE *f = fopen(path, "rb");
    void *data;
    long sz;
    if (!f || fseek(f, 0, SEEK_END) || (sz = ftell(f)) < 0 || fseek(f, 0, SEEK_SET))
        die("input open/seek failure");
    *len = (size_t)sz;
    data = malloc(*len);
    if (!data || fread(data, 1, *len, f) != *len || fclose(f))
        die("input read failure");
    return data;
}

int main(int argc, char **argv)
{
    struct vkd3d_shader_code input = {0}, output = {0};
    struct vkd3d_shader_interface_info info = {0};
    struct vkd3d_shader_compile_arguments compile = {0};
    struct vkd3d_shader_quirk_info quirks = {0};
    struct vkd3d_shader_resource_binding *bindings;
    enum vkd3d_shader_target_extension exts[VKD3D_SHADER_TARGET_EXTENSION_COUNT];
    enum vkd3d_shader_target_extension strict[VKD3D_SHADER_TARGET_EXTENSION_COUNT];
    uint64_t enabled_exts;
    unsigned n, stg;
    FILE *m;
    char line[768];
    int r;
    if (argc != 5)
        die("usage: translate DXIL binding_map output.spv unmasked|strict");
    input.code = read_file(argv[1], &input.size);
    m = fopen(argv[2], "r");
    if (!m || !fgets(line, sizeof(line), m) ||
            sscanf(line, "hash=%*s pipeline=%*s stage=%x flags=%*x workgroup=%*u,%*u,%*u spv_bytes=%*u root_bindings=%u",
                   &stg, &n) != 2 || !n || n > 4096)
        die("invalid root mapping header");
    info.stage = stg;
    bindings = calloc(n, sizeof(*bindings));
    if (!bindings)
        die("binding allocation failure");
    while (fgets(line, sizeof(line), m))
    {
        unsigned type, space, reg, count, table, offset, visibility, flags, set, binding;
        struct vkd3d_shader_resource_binding *b;
        if (strncmp(line, "type=", 5))
            continue;
        if (info.binding_count >= n ||
                sscanf(line, "type=%u space=%u reg=%u count=%u table=%u offset=%u visibility=%u flags=%x set=%u binding=%u",
                    &type, &space, &reg, &count, &table, &offset, &visibility, &flags, &set, &binding) != 10)
            die("invalid binding entry");
        b = &bindings[info.binding_count++];
        *b = (struct vkd3d_shader_resource_binding){type, space, reg, count, table, offset, visibility, flags, {set, binding}};
    }
    if (fclose(m) || info.binding_count != n)
        die("incomplete binding map");
    info.bindings = bindings;
    info.descriptor_tables.count = 12;
    info.min_ssbo_alignment = 16;
    info.descriptor_size_cbv_srv_uav = 64;
    info.descriptor_size_sampler = 16;
    compile.target = VKD3D_SHADER_TARGET_SPIRV_VULKAN_1_0;
    compile.min_subgroup_size = 64;
    compile.max_subgroup_size = 128;
    compile.promote_wave_size_heuristics = true;
    compile.nv_shader_extn_uav_slot = ~0u;
    compile.nv_shader_extn_uav_space = ~0u;
    compile.quirks = &quirks;
    quirks.global_quirks = VKD3D_SHADER_QUIRK_INVARIANT_POSITION;
    enabled_exts = (UINT64_C(1) << VKD3D_SHADER_TARGET_EXTENSION_SCALAR_BLOCK_LAYOUT);
    enabled_exts |= UINT64_C(1) << VKD3D_SHADER_TARGET_EXTENSION_ASSUME_SSBO_32BIT_WRAPPING;
    for (n = 1; n < VKD3D_SHADER_TARGET_EXTENSION_COUNT; ++n)
        if (enabled_exts & (UINT64_C(1) << n))
            exts[compile.target_extension_count++] = n;
    compile.target_extensions = exts;
    if (!strcmp(argv[4], "strict"))
    {
        if (!wrap01_strict_addressing(&compile, strict) || compile.target_extensions != strict ||
                compile.target_extension_count != 1 || strict[0] != VKD3D_SHADER_TARGET_EXTENSION_SCALAR_BLOCK_LAYOUT ||
                wrap01_strict_addressing(&compile, exts))
            die("unexpected WRAP01 production filter behavior");
    }
    else if (strcmp(argv[4], "unmasked"))
        die("invalid wrap mode");
    r = vkd3d_shader_compile_dxbc(&input, &output, NULL, 0, &info, &compile);
    if (r < 0 || !output.code)
    {
        fprintf(stderr, "translation failed (%d)\n", r);
        return 1;
    }
    m = fopen(argv[3], "wb");
    if (!m || fwrite(output.code, 1, output.size, m) != output.size || fclose(m))
        die("output write failure");
    printf("hash=%016"PRIx64" size=%zu flags=%"PRIx64" mode=%s\n",
            (uint64_t)output.meta.hash, output.size, (uint64_t)output.meta.flags, argv[4]);
    vkd3d_shader_free_shader_code(&output);
    free((void *)input.code);
    free(bindings);
    return 0;
}
