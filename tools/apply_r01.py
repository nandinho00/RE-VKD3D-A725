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
                    WARN("RE9-A725 R01: OPTIONS11 override; native atomic64=%u. No emulation.\\n",
                            data->AtomicInt64OnDescriptorHeapResourceSupported);
                    data->AtomicInt64OnDescriptorHeapResourceSupported = TRUE;
                }
            }
'''
if s.count(anchor) != 1:
    raise SystemExit("OPTIONS11 anchor missing or ambiguous")
p.write_text(s.replace(anchor, replacement))
