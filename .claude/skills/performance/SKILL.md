---
name: performance
description: Diagnose and improve speed, memory use or scalability. Use when something is slow, uses too much memory, or must handle more load.
---

# Performance

1. **Define the target:** metric and goal (e.g. p95 latency < 200 ms, memory < 500 MB).
2. **Measure first;** never optimize by guess.
   - Python CPU: `python -m cProfile -s cumtime script.py | head -30`, or `py-spy top`.
   - Python memory: `tracemalloc`, `memray`.
   - Micro-benchmarks: `timeit` or `pytest-benchmark`.
3. **Find the bottleneck:** usually I/O, N+1 queries, repeated work, wrong data structure, or quadratic loops.
4. **Fix the biggest cost first:** batching, caching with clear invalidation, indexes, streaming, better algorithms.
5. **Re-measure** and report before/after numbers.
6. Keep correctness: tests must still pass. Record significant trade-offs in an ADR.
