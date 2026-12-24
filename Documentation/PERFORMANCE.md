# PERFORMANCE — THE LIVING FRONTIER

Measure first (Unreal Insights, frame-time percentiles — averages hide hitches). 60 FPS ≈ 16.67 ms/frame budget.

## Reference development machine (audited 2026-12-24)
Core i7-240H · 24 GB RAM · RTX 5050 Laptop 8 GB VRAM (~4 GB was available at audit time — close apps).
Editor settings for this machine: reduced scalability, small dev maps, incremental builds, async asset processing.
Epic's recommended UE dev spec (32 GB RAM / 8 GB+ GPU) exceeds this laptop — better workstation/cloud GPU is a planned upgrade, not an assumption.

## Budgets to establish in Phase 1 (then enforce)
GPU/CPU frame-time percentiles per scalability profile · VRAM/resident texture budget ·
draw-call & triangle budgets per zone · server tick (20–30 Hz target) CPU per player ·
replication bandwidth per client · load/streaming times. Record every measurement in CURRENT_STATUS.md.

## Rules
Profile before optimizing. Interest management before raw replication tuning. No polygon-count vanity —
visual quality per millisecond is the metric. Free cloud GPU = best-effort batch/experiments only,
never production game servers.
