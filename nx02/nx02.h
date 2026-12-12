/* Included once by command.c. No Vulkan reads, references or queue waits. */
static uint32_t nx_mode;
static bool nx_enabled(void)
{
    uint32_t mode = vkd3d_atomic_uint32_load_explicit(&nx_mode, vkd3d_memory_order_relaxed);
    if (!mode)
    {
        char value[8];
        mode = vkd3d_get_env_var("VKD3D_RE9_NX02", value, sizeof(value)) && !strcmp(value, "1") ? 2 : 1;
        if (!vkd3d_atomic_uint32_compare_exchange(&nx_mode, 0, mode,
                vkd3d_memory_order_relaxed, vkd3d_memory_order_relaxed) && mode == 2)
            ERR("NX02v1 active set=2 binding=0 push=8 cpu-only\n");
    }
    return mode == 2;
}

struct nx_event
{
    uint64_t serial, hash, va, size, offset, buffer, src;
    struct d3d12_descriptor_heap *heap;
    const char *source, *status;
    unsigned int index, param, pattern;
    bool skip, indirect, copy;
};

struct nx_record
{
    VkCommandBuffer cb;
    unsigned int count;
    bool ready;
    struct nx_event events[12];
};

/* Direct mapped. Discard a colliding entry, never substitute another CB. */
static struct nx_record nx_records[1024];
static pthread_mutex_t nx_lock = PTHREAD_MUTEX_INITIALIZER;
static uint64_t nx_serial, nx_submit;
static unsigned int nx_overflow, nx_samples[2][2], nx_returns, nx_failures;

static struct nx_record *nx_slot(VkCommandBuffer cb)
{
    uintptr_t h = (uintptr_t)cb >> 3;
    return &nx_records[(h ^ (h >> 10) ^ (h >> 20)) & 1023];
}

static void nx_begin(VkCommandBuffer cb)
{
    struct nx_record *r;
    if (!nx_enabled()) return;
    pthread_mutex_lock(&nx_lock);
    r = nx_slot(cb);
    if (r->cb == cb) r->cb = NULL;
    pthread_mutex_unlock(&nx_lock);
}

static void nx_append(VkCommandBuffer cb, struct nx_event e)
{
    struct nx_record *r;
    unsigned int i;
    pthread_mutex_lock(&nx_lock);
    r = nx_slot(cb);
    if (r->cb != cb)
    {
        if (r->cb) ++nx_overflow;
        r->cb = cb;
        r->count = 0;
        r->ready = false;
    }
    if (r->count == ARRAY_SIZE(r->events))
    {
        ++nx_overflow;
        for (i = 0; i < r->count && r->events[i].hash; ++i) {}
        if (i == r->count) goto out;
        --r->count;
        memmove(&r->events[i], &r->events[i+1], (r->count-i)*sizeof(e));
    }
    e.serial = ++nx_serial;
    r->events[r->count++] = e;
out:
    pthread_mutex_unlock(&nx_lock);
}

static void nx_write(VkCommandBuffer cb, VkBuffer dst, uint64_t off,
        uint64_t size, uint32_t pattern, VkBuffer src)
{
    struct nx_event e = {0};
    if (!nx_enabled() || !size) return;
    e.buffer = (uint64_t)dst;
    e.offset = off;
    e.size = size;
    e.pattern = pattern;
    e.src = (uint64_t)src;
    e.copy = !!src;
    nx_append(cb, e);
}

/* Mirror the two CPU sources used by push constants and the uniform block.
 * The shader already uses the DWORD as an absolute descriptor array index. */
static void nx_dispatch(struct d3d12_command_list *list, uint64_t hash, bool skip)
{
    const struct vkd3d_pipeline_bindings *b = &list->compute_bindings;
    const struct d3d12_root_signature *s = b->root_signature;
    struct nx_event e = {0};
    unsigned int i;
    if (hash != UINT64_C(0xd4a17001fc5d0f80) && hash != UINT64_C(0xb677d48c0873c782)) return;
    e.hash = hash;
    e.skip = skip;
    e.indirect = list->predication.fallback_enabled;
    e.index = e.param = UINT32_MAX;
    e.source = "unknown";
    if (s && d3d12_device_uses_descriptor_buffers(list->device) &&
            !d3d12_device_use_descriptor_heap(list->device) &&
            !d3d12_device_use_embedded_mutable_descriptors(list->device))
    {
        for (i = 0; i < s->parameter_count; i++)
        {
            const struct vkd3d_shader_root_parameter *p = &s->parameters[i];
            if (p->parameter_type == D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE &&
                    !(s->descriptor_table_mask_sampler & (UINT64_C(1) << i)) &&
                    s->descriptor_table_offset + 4 * p->descriptor_table.table_index == 8)
            {
                e.source = "table";
                e.index = b->descriptor_tables[i];
            }
            else if (p->parameter_type == D3D12_ROOT_PARAMETER_TYPE_32BIT_CONSTANTS &&
                    p->constant.constant_index <= 2 && 2 - p->constant.constant_index < p->constant.constant_count)
            {
                e.source = "constant";
                e.index = b->root_constants[2];
            }
            else continue;
            e.param = i;
            e.heap = list->descriptor_heap.buffers.resource.heap;
            break;
        }
    }
    nx_append(list->cmd.vk_command_buffer, e);
}

/* Sample host metadata when ExecuteCommandLists consumes the recorded list,
 * under the application's D3D12 descriptor lifetime contract. Never read
 * mapped GPU descriptor contents or dereference a heap on the worker. */
static const char *nx_resolve(struct d3d12_device *device, struct nx_event *e)
{
    const struct vkd3d_unique_resource *a;
    struct vkd3d_descriptor_metadata_buffer_view view;
    struct d3d12_desc_split d;
    const struct vkd3d_bindless_set_info *set;
    e->buffer = e->va = e->size = e->offset = 0;
    if (!e->heap || e->heap->device != device) return "no-heap-or-layout";
    if (e->index >= e->heap->desc.NumDescriptors) return "index-oob";
    if (device->bindless_state.legacy.set_count <= 2) return "no-set";
    set = &device->bindless_state.legacy.set_info[2];
    if (set->binding_index || !(set->flags & VKD3D_BINDLESS_SET_RAW_SSBO) ||
            !(set->flags & VKD3D_BINDLESS_SET_UAV)) return "layout-mismatch";
    d = d3d12_desc_decode_va(e->heap->cpu_va.ptr);
    if (d.heap != e->heap || d.offset || !(d.types[e->index].set_info_mask & 4)) return "unbound";
    if (!(d.view[e->index].info.flags & VKD3D_DESCRIPTOR_FLAG_BUFFER_VA_RANGE)) return "no-view";
    view = d.view[e->index].info.buffer;
    if (!view.va || !view.range) return "empty";
    if (view.flags & VKD3D_DESCRIPTOR_FLAG_BUFFER_OFFSET) return "aux-offset";
    e->va = view.va;
    e->size = view.range;
    a = vkd3d_va_map_deref(&device->memory_allocator.va_map, view.va);
    if (!a || !a->vk_buffer || view.va < a->va || view.va - a->va >= a->size) return "unmapped";
    e->buffer = (uint64_t)a->vk_buffer;
    e->offset = view.va - a->va;
    if (e->size > a->size - e->offset) return "outside-allocation";
    return e->size < 2064 ? "short" : "mapped";
}

static void nx_execute(struct d3d12_device *device, VkCommandBuffer cb)
{
    struct nx_record *r;
    unsigned int i;
    if (!nx_enabled()) return;
    pthread_mutex_lock(&nx_lock);
    r = nx_slot(cb);
    if (r->cb == cb)
    {
        for (i = 0; i < r->count; ++i)
            if (r->events[i].hash)
                r->events[i].status = nx_resolve(device, &r->events[i]);
        r->ready = true;
    }
    pthread_mutex_unlock(&nx_lock);
}

struct nx_write_record
{
    struct nx_event event;
    uint64_t submit;
    VkQueue queue;
    unsigned int batch, pos;
};
static struct nx_write_record nx_recent[256];
static unsigned int nx_cursor, nx_matches;
static struct nx_write_record nx_last[2];
static bool nx_failed;

static void nx_timeline(VkSemaphore sem, uint64_t target, VkResult vr)
{
    unsigned int i;
    if (!nx_enabled()) return;
    pthread_mutex_lock(&nx_lock);
    if (!nx_failed)
    {
        nx_failed = true;
        ERR("NX02v1 first-wait-error semaphore=%llx target=%llu vr=%d\n",
                (unsigned long long)sem, (unsigned long long)target, (int)vr);
        for (i = 0; i < 2; i++)
        {
            const struct nx_write_record *w = &nx_last[i];
            const struct nx_event *e = &w->event;
            if (!e->hash) continue;
            ERR("NX02v1 last-observed submit=%llu queue=%p batch=%u pos=%u record=%llu hash=%016llx "
                "skip=%u index=%u status=%s va=%llx range=%llu buffer=%llx offset=%llu\n",
                (unsigned long long)w->submit, (void *)w->queue, w->batch, w->pos,
                (unsigned long long)e->serial, (unsigned long long)e->hash, (unsigned)e->skip,
                e->index, e->status, (unsigned long long)e->va, (unsigned long long)e->size,
                (unsigned long long)e->buffer, (unsigned long long)e->offset);
        }
    }
    pthread_mutex_unlock(&nx_lock);
}

static bool nx_observe(const struct nx_event *e, VkQueue queue, uint64_t seq,
        unsigned int batch, unsigned int pos, const VkSubmitInfo2 *info)
{
    unsigned int k, n;
    if (!e->hash)
    {
        nx_recent[nx_cursor++ % ARRAY_SIZE(nx_recent)] = (struct nx_write_record){*e,seq,queue,batch,pos};
        return false;
    }
    nx_last[e->hash == UINT64_C(0xb677d48c0873c782)] = (struct nx_write_record){*e,seq,queue,batch,pos};
    n = ++nx_samples[e->hash == UINT64_C(0xb677d48c0873c782)][e->skip];
    if (n > 8 && (n > 4096 || (n & (n-1)))) return false;
    ERR("NX02v1 submit=%llu queue=%p batch=%u pos=%u record=%llu hash=%016llx skip=%u fallback=%u "
        "pc=%s root=%u index=%u status=%s va=%llx range=%llu buffer=%llx offset=%llu evictions=%u signal0=%llx value=%llu\n",
        (unsigned long long)seq, (void *)queue, batch, pos, (unsigned long long)e->serial,
        (unsigned long long)e->hash, (unsigned)e->skip, (unsigned)e->indirect, e->source, e->param,
        e->index, e->status, (unsigned long long)e->va, (unsigned long long)e->size,
        (unsigned long long)e->buffer, (unsigned long long)e->offset, nx_overflow,
        info->signalSemaphoreInfoCount ? (unsigned long long)info->pSignalSemaphoreInfos[0].semaphore : 0ull,
        info->signalSemaphoreInfoCount ? (unsigned long long)info->pSignalSemaphoreInfos[0].value : 0ull);
    for (k = 0; e->buffer && k < ARRAY_SIZE(nx_recent) && nx_matches < 24; ++k)
    {
        const struct nx_write_record *w = &nx_recent[(nx_cursor-1-k) % ARRAY_SIZE(nx_recent)];
        const struct nx_event *x = &w->event;
        if (x->buffer != e->buffer || w->queue != queue) continue;
        if (x->offset <= e->offset ? e->offset - x->offset >= x->size :
                x->offset - e->offset >= min(e->size, UINT64_C(2064))) continue;
        ++nx_matches;
        ERR("NX02v1 prior-candidate target=%llu submit=%llu batch=%u pos=%u record=%llu "
            "kind=%s offset=%llu bytes=%llu pattern=%08x src=%llx\n",
            (unsigned long long)e->serial, (unsigned long long)w->submit, w->batch, w->pos,
            (unsigned long long)x->serial, x->copy ? "copy" : "fill",
            (unsigned long long)x->offset, (unsigned long long)x->size,
            x->pattern, (unsigned long long)x->src);
        break;
    }
    return true;
}

static VkResult nx_queue_submit(PFN_vkQueueSubmit2 call, VkQueue queue, uint32_t count,
        const VkSubmitInfo2 *infos, VkFence fence)
{
    uint64_t seq;
    unsigned int i, j, k;
    bool report = false;
    VkResult vr;
    if (!nx_enabled()) return call(queue, count, infos, fence);
    pthread_mutex_lock(&nx_lock);
    seq = ++nx_submit;
    for (i = 0; i < count; ++i)
        for (j = 0; j < infos[i].commandBufferInfoCount; ++j)
        {
            VkCommandBuffer cb = infos[i].pCommandBufferInfos[j].commandBuffer;
            struct nx_record *r = nx_slot(cb);
            if (r->cb == cb && r->ready)
                for (k = 0; k < r->count; ++k)
                    report |= nx_observe(&r->events[k], queue, seq, i, j, &infos[i]);
        }
    pthread_mutex_unlock(&nx_lock);
    vr = call(queue, count, infos, fence);
    pthread_mutex_lock(&nx_lock);
    if ((report && nx_returns++ < 68) || (vr != VK_SUCCESS && nx_failures++ < 4))
        ERR("NX02v1 return submit=%llu vr=%d\n", (unsigned long long)seq, (int)vr);
    pthread_mutex_unlock(&nx_lock);
    return vr;
}
