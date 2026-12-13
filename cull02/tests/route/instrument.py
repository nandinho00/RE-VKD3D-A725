#!/usr/bin/env python3
"""Apply test-only identity/logging hooks to a disposable writable upstream copy."""
from pathlib import Path
import re, struct, sys
root=Path(sys.argv[1])
here=Path(__file__).resolve().parent
assert (root / ".cull-route-disposable").is_file(), "Use setup.sh; refusing to instrument a shared checkout."

def put(path, fn):
    p=root/path
    old=p.read_text()
    new=fn(old)
    assert old!=new,path
    p.write_text(new)

tests=root/'tests'
header=(tests/'shaders/command/headers/execute_indirect_multi_dispatch.h').read_text()
words=list(map(lambda s:int(s,16),re.findall(r'0x[0-9a-f]{8}',header)))
assert words[28:32] == [0x0400009B, 1, 1, 1]
words[29]=32 # DCL_THREAD_GROUP x; use one synthetic invocation atomic per lane.
b=struct.pack(f'<{len(words)}I',*words)
h=0xcbf29ce484222325
for c in b: h=(h*0x100000001b3 ^ c) & ((1<<64)-1)

def spoof_shader(s):
    start=s.index('vkd3d_shader_hash_t vkd3d_shader_hash(')
    end=s.index('    return h;',start)
    return s[:end]+f'''    if (h == UINT64_C(0x{h:016x}))
    {{
        char mode[32];
        if (vkd3d_get_env_var("CULL_ROUTE_MODE", mode, sizeof(mode)))
            return !strncmp(mode,"shadow",6) ? UINT64_C(0xd4a17001fc5d0f80) : UINT64_C(0xb677d48c0873c782);
    }}
'''+s[end:]
put('libs/vkd3d-shader/vkd3d_shader_main.c',spoof_shader)

def spoof_hw(s):
    # Leave the SKU gate in place; emulate only its hardware/descriptor predicates.
    start=s.index('static unsigned int cull01_worker_batch(')
    end=s.index('\n}',start)
    body=s[start:end]
    before=body
    declaration = ('    char route_mode[32];\n'
                   '    const bool route_mock_hw = vkd3d_get_env_var("CULL_ROUTE_MODE",route_mode,sizeof(route_mode));\n')
    hardware = (r'!d3d12_device_uses_descriptor_buffers\(device\) \|\| d3d12_device_use_descriptor_heap\(device\) \|\|\s*'
        r'd3d12_device_use_embedded_mutable_descriptors\(device\) \|\|\s*'
        r'device->device_info.vulkan_1_2_properties.driverID != VK_DRIVER_ID_MESA_TURNIP')
    if 'bool have_batch, guard, fd725;' in body:
        body=body.replace('    char mode[16];\n','    char mode[16];\n'+declaration)
        body=body.replace('    if (!have_batch || guard)','    fd725 |= route_mock_hw;\n    if (!have_batch || guard)')
    else:
        body=body.replace('    unsigned int i;\n','    unsigned int i;\n'+declaration)
        hardware+=r' \|\|\s*!strstr\(device->device_info.properties2.properties.deviceName, "Adreno \(TM\) 725"\)'
    body,count=re.subn(hardware,lambda m: '(!route_mock_hw && ('+m[0]+'))',body,count=1)
    assert count==1,before
    return s[:start]+body+s[end:]
put('libs/vkd3d/device.c',spoof_hw)

def trace_vulkan(s):
    start=s.index('static void cull01_dispatch_workers(')
    end=s.index('\n}',start)
    body=s[start:end]
    needle='''        if (base)
            VK_CALL(vkCmdPipelineBarrier2(list->cmd.vk_command_buffer, &dependency));
        VK_CALL(vkCmdDispatch(list->cmd.vk_command_buffer, batch, 1, 1));'''
    traced='''        if (base)
        {
            ERR("ROUTE_VK barrier base=%u src_stage=%llx dst_stage=%llx src_access=%llx dst_access=%llx.\\n",
                base, (unsigned long long)memory.srcStageMask, (unsigned long long)memory.dstStageMask,
                (unsigned long long)memory.srcAccessMask, (unsigned long long)memory.dstAccessMask);
            VK_CALL(vkCmdPipelineBarrier2(list->cmd.vk_command_buffer, &dependency));
        }
        ERR("ROUTE_VK dispatch base=%u groups=%u,1,1.\\n", base, batch);
        VK_CALL(vkCmdDispatch(list->cmd.vk_command_buffer, batch, 1, 1));'''
    assert needle in body
    return s[:start]+body.replace(needle,traced)+s[end:]
put('libs/vkd3d/command.c',trace_vulkan)
put('tests/d3d12_command.c',lambda s:s+'\n'+(here/'route_test.c').read_text())
put('tests/d3d12_tests.h',lambda s:s+'\ndecl_test(test_cull_route_native);\n')

def seed_test_recognizer_mark(s):
    start=s.index('static HRESULT vkd3d_create_compute_pipeline(')
    end=s.index('\n}',start)
    body=s[start:end]
    finish=body.rindex('    return S_OK;')
    injected='''    /* Test-only positive recognizer seed for the redistributable DXBC.
     * Synthetic negative paths use the production recognizer verdict. */
    if (device->cull02_local && spirv_code->meta.hash == UINT64_C(0xb677d48c0873c782))
    {
        char route_mode[64];
        if (vkd3d_get_env_var("CULL_ROUTE_MODE",route_mode,sizeof(route_mode)) &&
                strstr(route_mode,"-local"))
        {
            ERR("ROUTE_TEST seeded synthetic CULL02 PSO recognition.\\n");
            state->compute.cull02_local = true;
        }
    }
'''
    return s[:start]+body[:finish]+injected+body[finish:]+s[end:]

if 'cull02_local' in (root/'libs/vkd3d/vkd3d_private.h').read_text():
    put('libs/vkd3d/state.c',seed_test_recognizer_mark)
