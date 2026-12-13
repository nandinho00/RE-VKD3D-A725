# CULL worker shape and Vulkan memory visibility regression

Execute after preparing the native tools and a Vulkan ICD/validation layer, e.g.:

    bash cull02/tests/queue/check_queue.sh upstream

This standalone synthetic Vulkan test extracts the real `cull01_dispatch_workers` helper from the patched VKD3D checkout and uses it without editing any shared source. Baseline dispatch is one 256×1×1 dispatch; tested split widths are 8 and 1. Queue structure is 512 uint32 slots plus four counters (2,064 bytes). Device support for VulkanMemoryModel is required, but VulkanMemoryModelDeviceScope is intentionally disabled. The worker uses QueueFamily scope 5 and relaxed semantics 0. The test chains:

1. Transfer clears all 2,064 queue bytes; targeted Clear/TransferWrite→Compute/Storage barrier.
2. Seed compute verifies the zeroed queue and populates jobs; Compute/Storage Write→Compute/Storage Read|Write barrier.
3. Workgroup leaders dequeue and republish slots with CAS32 and advance counters; all 32 lanes contribute to a per-ticket output. When a prior batch exists, the next batch tests both its predecessor slot and the completed sum. The production helper inserts its normal scoped dependencies.
4. A separate compute consumer validates outputs and produces nonzero indirect args. Compute/StorageWrite→Compute/Storage|DrawIndirect/IndirectCommandRead makes the data and args visible to a real indirect command.
5. The indirect shader contributes a nonzero cookie, then the CPU fences and verifies every slot, all four counters, independent expected result sums, the predecessor checks, args and cookie.

Lavapipe passes all 24 rounds for each width, with a common digest. Validation and synchronization validation are requested explicitly. This is an API-level visibility fixture; no game assets, no geometry interpretation, no busy waiting across workgroups, and no A725 result. The old/native route harness is under `../route/`, separately requiring Vulkan 1.3 native VKD3D build tools. It verifies complete API route/recording/retirement and does not spoof the GPU in the Vulkan layer.
