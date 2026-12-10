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
                    WARN("RE9-A725 R03: OPTIONS11 override; native atomic64=%u. No emulation.\n",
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
            ERR("RE9-A725 R03: timeline failure target=%llu.\n",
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
