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
                    WARN("RE9-A725 R02: OPTIONS11 override; native atomic64=%u. No emulation.\n",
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
            ERR("RE9-A725 R02: timeline failure target=%llu.\n",
                    (unsigned long long)fence->fence_info.vk_semaphore_value);
'''
if s.count(anchor) != 1:
    raise SystemExit("R02 timeline anchor mismatch")
p.write_text(s.replace(anchor, replacement))
