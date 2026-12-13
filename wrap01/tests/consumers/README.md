# Vulkan differential: packed visibility record byte-address semantics

Run with a Lavapipe Vulkan ICD, Khronos validation layer, GLSLang,
SPIRV-Tools, C11 compiler and Vulkan headers, e.g.:

    bash check.sh /path/to/Vulkan-Headers/include

The standalone synthetic fixture contains no game data, captured shaders or
driver binary. It models only the CULL02-produced visibility/geometry
consumer ABI: remap index → stride-8 (object, packedLeaf) → two 16-byte
loads from a stride-4 raw geometry buffer. A 12-record permuted mix uses
tagged/untagged inputs and separate marked headers at byte offsets 0, 80
and 224. The 32-byte header at offset 224 exactly reaches the end of the
256-byte descriptor; byte offset 228 must not be treated as a valid header.
The shader checks all eight words via digest, preserves the full packed
value and object id in its output, and confirms the remap ordering.

Reference calculation: `B0 = (uint32_t)((uint64_t)packed * 4)` and
`B1 = (uint32_t)((uint64_t)packed * 4 + 16)`. Compare each result with
the shader's explicit 32-bit shift/add and with the unmasked stride-4
positions, both sign-extended and zero-extended. Test signed modelling
because SPIR-V OpAccessChain indices are always interpreted as signed;
Vulkan does also permit shader implementations with 32-bit byte-offset
arithmetic. Source:
[the Vulkan SPIR-V environment](https://docs.vulkan.org/spec/latest/appendices/spirvenv.html).
Neither wide model is a prediction of the tested Adreno driver's code
generation. The raw shader path does not dereference out-of-range indices;
the large 4 GiB wrapping cases operate purely on numbers. In particular,
the valid-input interpretation of individual rawBufferLoad vectors is not
derived by this arithmetic-only boundary probe.

Example: packed 0x80000038 should load the valid leaf at byte 224. The
unmasked index is negative when sign-extended as a 32-bit access-chain
index, and otherwise corresponds to byte 0x2000000e0 with wide arithmetic.
Even a correction implemented as an index mask must preserve the modulo
of each separate byte-address expression: a mask only once followed by
unbounded index addition is not generally equivalent at the 4 GiB edge.

Result on Lavapipe, SPIR-V validation and runtime validation passed:
12 records, 8 strict valid headers, 3 guarded unmasked in-range headers,
8 wide address differences, and 5 strict valid headers rejected by the
guarded unmasked path. This demonstrates an address-translation
counterexample, not the root cause of a game frame freeze, an A725
reproduction, or a full visibility rasterization test.
