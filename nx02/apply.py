"""Apply to the pinned upstream after tools/apply_r01.py."""
from pathlib import Path
import shutil

src = Path('libs/vkd3d/command.c')
s = src.read_text()
def swap(old, new):
    global s
    if s.count(old) != 1:
        raise ValueError(old)
    s = s.replace(old, new)

a = '#include "vkd3d_timestamp_profiler.h"'
swap(a, a + '\nstatic void nx_timeline(VkSemaphore sem, uint64_t target, VkResult vr);')
a = '            ERR("Failed to wait for Vulkan timeline semaphore, vr %d.'
swap(a, '            nx_timeline(fence->fence_info.vk_semaphore, fence->fence_info.vk_semaphore_value, vr);\n' + a)
swap('/* ID3D12Fence */\nstatic void d3d12_fence_destroy_vk_objects', '#include "nx02.h"\n\n/* ID3D12Fence */\nstatic void d3d12_fence_destroy_vk_objects')
for cb in ['list->cmd.vk_command_buffer', 'iteration->vk_command_buffer']:
    a = f'    if ((vr = VK_CALL(vkBeginCommandBuffer({cb}, &begin_info))) < 0)'
    swap(a, f'    nx_begin({cb});\n' + a)
a = '        ERR("RE9-A725 R09: suspect %s dispatch %u %u %u, skip=%u.\\n", key, x, y, z, (unsigned int)skip);'
swap(a, '''        if (nx_enabled())
            nx_dispatch(list, list->state->compute.code.meta.hash, skip);
        else
    ''' + a)
a = '            buffer->commandBuffer = cmd_list->cmd.iterations[iter].vk_command_buffer;'
swap(a, a + '\n            nx_execute(cmd_list->device, buffer->commandBuffer);')
for args in ['1, &split_submission', '1, input_submission', 'num_submits, submit_desc']:
    swap(f'VK_CALL(vkQueueSubmit2(vk_queue, {args}, VK_NULL_HANDLE))',
         f'nx_queue_submit(vk_procs->vkQueueSubmit2, vk_queue, {args}, VK_NULL_HANDLE)')
a = '    VK_CALL(vkCmdCopyBuffer2(list->cmd.vk_command_buffer, &copy_info));\n\n    VKD3D_BREADCRUMB_COMMAND(COPY);'
pos = s.index(a, s.index('d3d12_command_list_CopyBufferRegion('))
s = s[:pos] + '''    nx_write(list->cmd.vk_command_buffer, copy_info.dstBuffer, buffer_copy.dstOffset,
            buffer_copy.size, 0, copy_info.srcBuffer);
''' + s[pos:]
for indent,off,length in [(16,'lo_va','hi_va - lo_va'),(12,'args->u.buffer.va','args->u.buffer.range')]:
    a = ' '*indent + 'VK_CALL(vkCmdFillBuffer(list->cmd.vk_command_buffer,\n' + ' '*(indent+8) + 'resource->res.vk_buffer,\n' + ' '*(indent+8) + f'resource->mem.offset + ({off} - resource->res.va),'
    swap(a, ' '*indent + 'nx_write(list->cmd.vk_command_buffer, resource->res.vk_buffer,\n' + ' '*(indent+8) + f'resource->mem.offset + ({off} - resource->res.va), {length}, fill_pattern, VK_NULL_HANDLE);\n' + a)
shutil.copyfile(Path(__file__).with_name('nx02.h'),src.with_name('nx02.h'))
src.write_text(s)
