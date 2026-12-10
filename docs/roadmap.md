# RE9 A725 roadmap

Target: EXP21 Turnip + VKD3D, reach gameplay with correct rendering.

R01: opt-in OPTIONS11 reporting override, not native Atomic64 support.
R02: preserve override, enable trace/breadcrumb compilation, report failed timeline target. Diagnostic only; no synchronization semantics changed.

Future: investigate indirect command synchronization, descriptor paths and correct Atomic64 UMax emulation. Dedicated image allocation (FORCE_DEDICATED_IMAGE_ALLOCATION) is reserved for optional future experiments, including The Last of Us Part II; RE9 test did not demonstrate benefit. Do not enable by default.

Keep game-local DLL and cache conditions documented when comparing runs. Avoid claiming causality from one run.
