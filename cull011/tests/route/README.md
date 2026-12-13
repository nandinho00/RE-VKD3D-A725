# Native CULL01 route regression

Configure Meson/ninja, WIDL, Lavapipe ICD and Khronos validation layer. Run:

`bash cull011/tests/route/setup.sh upstream cull011`

For the original CULL01 use `bash cull011/tests/route/setup.sh /path/to/old/upstream cull01`. Tests only write under their own temporary working directory and never execute the game or process a game shader. The test forks a disposable VKD3D source copy, builds native COM tests, and hardlinks the binary as `re9.exe` so the actual GS01.1 app match is exercised. Instrumentation maps one synthetic DXBC hash to main/shadow route ID before production compiler/cache handling, and treats the synthetic test as if it passed the A725/DB hardware predicates only inside the production batch selector. Device initialization and real Vulkan pipeline/queue use unchanged Lavapipe capabilities. The test logs dimensions and masks adjacent to the original Vulkan calls and executes those calls. The synthetic shader (32 threads per group) atomically increments a root UAV. The real command list is closed/submitted via VKD3D; readback (which waits on the queue) must be 8192 or 0 depending on route. The actual retirement callback is checked separately, in addition to Vulkan validation logs.

This verifies branch selection and exact recorded/retired work through COM and native Vulkan, not portability of the game shader itself, the physical FD725 gate, shader correctness on Adreno, or recovered game rendering. In the original CULL01 the unguarded indirect main-culling call is deliberately demonstrated using its known nonzero readback. In CULL01.1 the corresponding API path must be rejected.
