from pathlib import Path
p = Path("libs/vkd3d/device.c")
s = p.read_text()
anchor = '            *data = device->d3d12_caps.options11;'
replacement = anchor + r'''

            {
                char bypass[16];
                char program[VKD3D_PATH_MAX];
                if (vkd3d_get_env_var("VKD3D_RE9_A725_BYPASS", bypass, sizeof(bypass)) &&
                        !strcmp(bypass, "1") &&
                        vkd3d_get_program_name(program) &&
                        (strstr(program, "re9.exe") || strstr(program, "RE9.exe")) &&
                        strstr(device->device_info.properties2.properties.deviceName, "725"))
                {
                    WARN("RE9-A725 R13: OPTIONS11 override; native atomic64=%u. No emulation.\n",
                            data->AtomicInt64OnDescriptorHeapResourceSupported);
                    data->AtomicInt64OnDescriptorHeapResourceSupported = TRUE;
                }
            }
'''
if s.count(anchor) != 1:
    raise SystemExit("OPTIONS11 anchor missing or ambiguous")
p.write_text(s.replace(anchor, replacement))

# Older MinGW headers omit the zero-valued PathCch flag.
p = Path("libs/vkd3d-common/platform.c")
s = p.read_text()
if s.count("PATHCCH_NONE") != 4:
    raise SystemExit("PATHCCH_NONE anchor missing or ambiguous")
p.write_text(s.replace("PATHCCH_NONE", "0"))

# R02: retain original submission behavior; expose the first failed fence.
p = Path("libs/vkd3d/command.c")
s = p.read_text()
anchor = '            ERR("Failed to wait for Vulkan timeline semaphore, vr %d.\\n", vr);'
replacement = anchor + r'''
            ERR("RE9-A725 R13: timeline failure target=%llu.\n",
                    (unsigned long long)fence->fence_info.vk_semaphore_value);
'''
if s.count(anchor) != 1:
    raise SystemExit("R02 timeline anchor mismatch")
p.write_text(s.replace(anchor, replacement))

# R03: opt-in full memory dependency around direct compute dispatch.
p = Path("libs/vkd3d/command.c")
s = p.read_text()
anchor = "    if (!list->predication.fallback_enabled)\n        VK_CALL(vkCmdDispatch(list->cmd.vk_command_buffer, x, y, z));"
barrier = r'''
    {
        char mode[8];
        if (vkd3d_get_env_var("VKD3D_RE9_COMPUTE_SYNC", mode, sizeof(mode)) && !strcmp(mode, "1"))
        {
            VkMemoryBarrier2 memory = {0};
            VkDependencyInfo dependency = {0};
            memory.sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER_2;
            memory.srcStageMask = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT;
            memory.dstStageMask = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT;
            memory.srcAccessMask = VK_ACCESS_2_MEMORY_WRITE_BIT;
            memory.dstAccessMask = VK_ACCESS_2_MEMORY_READ_BIT | VK_ACCESS_2_MEMORY_WRITE_BIT;
            dependency.sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO;
            dependency.memoryBarrierCount = 1;
            dependency.pMemoryBarriers = &memory;
            VK_CALL(vkCmdPipelineBarrier2(list->cmd.vk_command_buffer, &dependency));
        }
    }
'''
if s.count(anchor) != 1:
    raise SystemExit("R03 dispatch anchor mismatch")
s = s.replace(anchor, barrier + anchor)
anchor = '    VKD3D_BREADCRUMB_AUX32(x);\n    VKD3D_BREADCRUMB_AUX32(y);\n    VKD3D_BREADCRUMB_AUX32(z);\n    VKD3D_BREADCRUMB_COMMAND(DISPATCH);'
if s.count(anchor) != 1:
    raise SystemExit("R03 post dispatch anchor mismatch")
s = s.replace(anchor, barrier + anchor)
p.write_text(s)

# R04: isolate only the repeated suspect direct dispatch; default is observe.
p = Path("libs/vkd3d/command.c")
s = p.read_text()
anchor = '    if (!list->predication.fallback_enabled)\n        VK_CALL(vkCmdDispatch(list->cmd.vk_command_buffer, x, y, z));'
replacement = r'''    if (list->state->compute.code.meta.hash == UINT64_C(0xd4a17001fc5d0f80) ||
            list->state->compute.code.meta.hash == UINT64_C(0xb677d48c0873c782))
    {
        char mode[8];
        const char *key = list->state->compute.code.meta.hash == UINT64_C(0xd4a17001fc5d0f80) ?
                "VKD3D_RE9_SKIP_SUSPECT" : "VKD3D_RE9_SKIP_SUSPECT2";
        bool skip = vkd3d_get_env_var(key, mode, sizeof(mode)) && !strcmp(mode, "1");
        TRACE("RE9-A725 R13: suspect %s dispatch %u %u %u, skip=%u.\n", key, x, y, z, (unsigned int)skip);
        if (skip)
            return;
    }

''' + anchor
if s.count(anchor) != 1:
    raise SystemExit("R04 suspect dispatch anchor mismatch")
p.write_text(s.replace(anchor, replacement))

# R06: request the smallest legal subgroup only for the two suspect shaders.
p = Path("libs/vkd3d/state.c")
s = p.read_text()
anchor = "            required_subgroup_size_info->requiredSubgroupSize = subgroup_size_alignment;"
replacement = r'''            {
                char mode[8];
                if (stage == VK_SHADER_STAGE_COMPUTE_BIT &&
                        (spirv_code->meta.hash == UINT64_C(0xd4a17001fc5d0f80) ||
                         spirv_code->meta.hash == UINT64_C(0xb677d48c0873c782)) &&
                        strstr(device->device_info.properties2.properties.deviceName, "725") &&
                        vkd3d_get_env_var("VKD3D_RE9_SUBGROUP_MIN", mode, sizeof(mode)) &&
                        !strcmp(mode, "1"))
                {
                    uint32_t candidate = device->d3d12_caps.options1.WaveLaneCountMin;
                    if (candidate && d3d12_device_supports_required_subgroup_size_for_stage(device, stage) &&
                            (!spirv_code->meta.cs_wave_size_min || candidate >= spirv_code->meta.cs_wave_size_min) &&
                            (!spirv_code->meta.cs_wave_size_max || candidate <= spirv_code->meta.cs_wave_size_max))
                    {
                        subgroup_size_alignment = candidate;
                        override_subgroup_size = true;
                        ERR("RE9-A725 R13: suspect subgroup override=%u.\n", candidate);
                    }
                    else
                        ERR("RE9-A725 R13: subgroup override unavailable; min=%u.\n", candidate);
                }
            }
''' + anchor
if s.count(anchor) != 1:
    raise SystemExit("R06 subgroup anchor mismatch")
p.write_text(s.replace(anchor, replacement))

# R07: log suspect pipeline metadata even when subgroup operations are not flagged.
p = Path("libs/vkd3d/state.c")
s = p.read_text()
anchor = "    if (!d3d12_device_validate_shader_meta(device, &spirv_code->meta))"
diagnostic = r'''    if (stage == VK_SHADER_STAGE_COMPUTE_BIT &&
            (spirv_code->meta.hash == UINT64_C(0xd4a17001fc5d0f80) ||
             spirv_code->meta.hash == UINT64_C(0xb677d48c0873c782)))
    {
        ERR("RE9-A725 R13: pipeline hash=%016llx flags=%llx workgroup=%u,%u,%u device-wave=%u..%u shader-wave=%u..%u preferred=%u required-stage=%u spirv-size=%llu identifier-size=%u.\n",
                (unsigned long long)spirv_code->meta.hash,
                (unsigned long long)spirv_code->meta.flags,
                spirv_code->meta.cs_workgroup_size[0], spirv_code->meta.cs_workgroup_size[1],
                spirv_code->meta.cs_workgroup_size[2],
                device->d3d12_caps.options1.WaveLaneCountMin,
                device->d3d12_caps.options1.WaveLaneCountMax,
                spirv_code->meta.cs_wave_size_min, spirv_code->meta.cs_wave_size_max,
                spirv_code->meta.cs_wave_size_preferred,
                (unsigned int)d3d12_device_supports_required_subgroup_size_for_stage(device, stage),
                (unsigned long long)spirv_code->size,
                identifier_create_info ? identifier_create_info->identifierSize : 0);
    }

'''
if s.count(anchor) != 1:
    raise SystemExit("R07 pipeline metadata anchor mismatch")
s = s.replace(anchor, diagnostic + anchor)
anchor = "    assert(state->root_signature->heap.mapping_info.pNext == NULL);"
diagnostic = r'''    if (stage == VK_SHADER_STAGE_COMPUTE_BIT &&
            (spirv_code->meta.hash == UINT64_C(0xd4a17001fc5d0f80) ||
             spirv_code->meta.hash == UINT64_C(0xb677d48c0873c782)))
        ERR("RE9-A725 R13: pipeline final hash=%016llx flags=%x override=%u wave=%u.\n",
                (unsigned long long)spirv_code->meta.hash, (unsigned int)stage_desc->flags,
                (unsigned int)override_subgroup_size,
                override_subgroup_size && required_subgroup_size_info ?
                required_subgroup_size_info->requiredSubgroupSize : 0);

'''
if s.count(anchor) != 1:
    raise SystemExit("R07 final pipeline anchor mismatch")
p.write_text(s.replace(anchor, diagnostic + anchor))

# R08: bypass cached SPIR-V and module identifiers for the two suspect compute shaders.
p = Path("libs/vkd3d/state.c")
s = p.read_text()
anchor = "    if (state->compute.identifier_create_info.identifierSize == 0)"
replacement = r'''    {
        if (code && code->pShaderBytecode && code->BytecodeLength &&
                1)
        {
            struct vkd3d_shader_code dxbc = {code->pShaderBytecode, code->BytecodeLength};
            vkd3d_shader_hash_t hash = vkd3d_shader_hash(&dxbc);
            if (hash == UINT64_C(0xd4a17001fc5d0f80) ||
                    hash == UINT64_C(0xb677d48c0873c782) ||
                    spirv_code->meta.hash == UINT64_C(0xd4a17001fc5d0f80) ||
                    spirv_code->meta.hash == UINT64_C(0xb677d48c0873c782))
            {
                ERR("RE9-A725 R13: fresh compile dxil=%016llx cached=%016llx identifier=%u.\n",
                        (unsigned long long)hash, (unsigned long long)spirv_code->meta.hash,
                        state->compute.identifier_create_info.identifierSize);
                state->compute.identifier_create_info.identifierSize = 0;
                vkd3d_shader_free_shader_code(spirv_code);
                memset(spirv_code, 0, sizeof(*spirv_code));
                vk_cache = VK_NULL_HANDLE;
            }
        }
    }

''' + anchor
if s.count(anchor) != 1:
    raise SystemExit("R08 fresh compile anchor mismatch")
p.write_text(s.replace(anchor, replacement))

# R09: explicitly apply existing translator quirks to the two suspect hashes.
p = Path("libs/vkd3d/state.c")
s = p.read_text()
anchor = "    struct vkd3d_shader_compile_arguments compile_args;"
if s.count(anchor) != 1:
    raise SystemExit("R09 compile arguments anchor mismatch")
s = s.replace(anchor, anchor + "\n    struct vkd3d_shader_quirk_info re9_quirks;")
anchor = "        d3d12_pipeline_state_init_compile_arguments(state, device, stage, &compile_args);"
replacement = anchor + r'''
        {
            char mode[8];
            vkd3d_shader_hash_t hash = vkd3d_shader_hash(&dxbc);
            if (stage == VK_SHADER_STAGE_COMPUTE_BIT &&
                    (hash == UINT64_C(0xd4a17001fc5d0f80) ||
                     hash == UINT64_C(0xb677d48c0873c782)) &&
                    strstr(device->device_info.properties2.properties.deviceName, "725") &&
                    vkd3d_get_env_var("VKD3D_RE9_TRANSLATOR_QUIRKS", mode, sizeof(mode)) &&
                    !strcmp(mode, "1"))
            {
                re9_quirks = *compile_args.quirks;
                re9_quirks.global_quirks |= VKD3D_SHADER_QUIRK_CLAMP_WAVE_SIZE_TO_THREAD_GROUP32 |
                        VKD3D_SHADER_QUIRK_ENABLE_FAIR_SCHEDULING;
                compile_args.quirks = &re9_quirks;
                ERR("RE9-A725 R13: explicit translator quirks hash=%016llx mask=%llx.\n",
                        (unsigned long long)hash, (unsigned long long)re9_quirks.global_quirks);
            }
        }
'''
if s.count(anchor) != 1:
    raise SystemExit("R09 translator anchor mismatch")
p.write_text(s.replace(anchor, replacement))



# R13: rewrite only relaxed 32-bit CAS memory semantics in the two known modules.
p = Path("libs/vkd3d/state.c")
s = p.read_text()
anchor = "static HRESULT vkd3d_compile_shader_stage("
helper = r'''
static void re9_r13_atomic_memory(struct vkd3d_shader_code *code)
{
    uint32_t *words = (uint32_t *)code->code;
    size_t n = code->size / sizeof(uint32_t), i, first_function = 0;
    uint32_t zero = 0, scope = 0, type = 0, success = 0, failure = 0;
    unsigned int count = 0;
    uint32_t *out;
    if (!words || n < 5 || words[0] != 0x07230203 ||
            (code->meta.hash != UINT64_C(0xd4a17001fc5d0f80) &&
             code->meta.hash != UINT64_C(0xb677d48c0873c782)))
        return;
    for (i = 5; i < n; )
    {
        uint32_t wc = words[i] >> 16, op = words[i] & 0xffff;
        if (!wc || wc > n - i) return;
        if (op == 230 && wc == 9)
        {
            if (count && (zero != words[i+5] || scope != words[i+4] ||
                    type != words[i+1])) return;
            if (words[i+5] != words[i+6]) return;
            zero = words[i+5]; scope = words[i+4]; type = words[i+1];
            count++;
        }
        if (op == 54 && !first_function) first_function = i;
        i += wc;
    }
    if (count != 2 || !first_function) return;
    {
        bool zero_ok = false, scope_ok = false, type_ok = false;
        for (i = 5; i < first_function; i += words[i] >> 16)
        {
            uint32_t wc = words[i] >> 16, op = words[i] & 0xffff;
            if (op == 21 && wc == 4 && words[i+1] == type && words[i+2] == 32)
                type_ok = true;
            if (op == 43 && wc == 4 && words[i+1] == type)
            {
                if (words[i+2] == zero && words[i+3] == 0) zero_ok = true;
                if (words[i+2] == scope && words[i+3] == 5) scope_ok = true;
            }
        }
        if (!zero_ok || !scope_ok || !type_ok)
        {
            ERR("RE9-A725 R13: CAS contract mismatch.\n");
            return;
        }
    }
    out = vkd3d_malloc((n + 8) * sizeof(uint32_t));
    if (!out) return;
    memcpy(out, words, first_function * sizeof(uint32_t));
    success = out[3]++;
    failure = out[3]++;
    out[first_function] = (4u << 16) | 43u;
    out[first_function+1] = type;
    out[first_function+2] = success;
    out[first_function+3] = 0x48; /* AcquireRelease | UniformMemory */
    out[first_function+4] = (4u << 16) | 43u;
    out[first_function+5] = type;
    out[first_function+6] = failure;
    out[first_function+7] = 0x42; /* Acquire | UniformMemory */
    memcpy(out + first_function + 8, words + first_function,
            (n - first_function) * sizeof(uint32_t));
    for (i = first_function + 8; i < n + 8; i += out[i] >> 16)
        if ((out[i] & 0xffff) == 230 && (out[i] >> 16) == 9)
        {
            out[i+5] = success;
            out[i+6] = failure;
        }
    vkd3d_free(words);
    code->code = out;
    code->size = (n + 8) * sizeof(uint32_t);
    ERR("RE9-A725 R13: strengthened CAS hash=%016llx count=%u.\n",
            (unsigned long long)code->meta.hash, count);
}

'''
if s.count(anchor) != 1:
    raise SystemExit("R13 helper anchor mismatch")
s = s.replace(anchor, helper + anchor)
anchor = '        TRACE("Called vkd3d_shader_compile_dxbc.\\n");'
if s.count(anchor) != 1:
    raise SystemExit("R13 compile anchor mismatch")
s = s.replace(anchor, '        re9_r13_atomic_memory(spirv_code);\n' + anchor)
p.write_text(s)
