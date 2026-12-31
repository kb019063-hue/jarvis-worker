# Finding 1749: Storage wrote the user's disk without a seam

- **Phase:** [1749](../phases/1749-storage-goes-through-the-kernel-seam.md)
- **Suite:** `tests/suites/1749-storage-persist-goes-through-the-kernel-seam.cpp`
- **Date:** 2026-12-31

## What the engine did

`Storage::save_to_disk` and `Storage::load_from_disk` (`src/js/Storage.cpp`)
opened the persist file with `std::ofstream` and `std::ifstream` directly.
The ask reached the kernel with every right the process carries, and nothing
between the engine and the ask could check it, deny it, or record it. The
inventory of step 1 (#1662, re-landed as #1723) counts what a page run asks
of the kernel; the persist file of storage -- written on every `setItem` once
a path is set (`main.cpp` sets `/tmp/litebird_localstorage.db`) -- is one of
the writes that measure sees, and until this phase nothing but the engine's
own discipline decided where it went.

## What changed

The ask goes through `litebird::Kernel` now (`include/litebird/kernel/Kernel.hpp`,
`src/kernel/Kernel.cpp`): one interface for what leaves the process, the
default backend the same libc I/O behind it, `set_kernel` for a backend that
checks. Storage is the first file behind the interface; the task's others
follow one a pull request.

## What is still open

The seam holds one file. Until the broker (step 3) keeps it and the sandbox
(step 4) denies with it, the interface records and the engine behaves as it
did -- by design, while the files move onto it.
