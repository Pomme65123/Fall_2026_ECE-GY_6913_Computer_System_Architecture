# Instructional RISC-V vector simulator

This project implements a **small instructional RVV-inspired subset**, not a
binary emulator or a complete RISC-V Vector implementation.

The convolution workload computes valid cross-correlation (the kernel is not
reversed). Its accumulator starts with the first product, so the sign of a
zero result can differ from accumulation starting at positive zero. SpMV uses
separate register numbers for values and indices, though
the functional model has separate float and index register banks rather than
the shared register bank of real RVV.

The analytical cycle model assumes idealized memory bandwidth for indexed
gathers, with the same cost as contiguous loads. In particular, SpMV estimates
do not account for caches, bank conflicts, or irregular memory access.
Speedup is undefined when either modeled cycle count is zero; the benchmark
reports an error instead of printing a non-finite value.

## Build and run

From the `Vector_Simulator` directory in WSL, with CMake 3.16 or later and a
C++17 compiler installed:

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build --output-on-failure
./build/vector_bench
```

The benchmark prints its results as CSV.

If the project moves and CMake reports a cache path mismatch, regenerate the
cache with CMake 3.24 or later, then rebuild:

```sh
cmake --fresh -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
```