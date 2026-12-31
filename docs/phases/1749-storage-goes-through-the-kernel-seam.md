# The persist file of storage goes through the kernel seam

## What was wrong

`Storage::save_to_disk` and `Storage::load_from_disk` asked the filesystem
directly: a `std::ofstream` truncated and wrote the persist file, a
`std::ifstream` read it back. Nothing stood between the engine and the user's
disk, so a broker (task 1368, step 3) had nothing to check, a sandbox (step 4)
nothing to deny, and no test could record what storage asked for without a
debugger. The task doc names the files that open or connect one by one;
`Storage.cpp` is the smallest of them and the first behind the interface.

## What changed

The seam exists: `litebird::Kernel` (`include/litebird/kernel/Kernel.hpp`) is
the one interface every ask of the kernel goes through as its file moves onto
it, and `src/kernel/Kernel.cpp` holds the default backend -- today's code, the
plain libc file I/O -- with `set_kernel` for a test's (and step 3's broker's)
own backend. `src/js/Storage.cpp` is the first file behind it: the persist
file is written and read through `write_whole_file` and `read_whole_file`, the
`key=value` line format and the silence on a failed open unchanged.
`Makefile` builds the new source.

The rest of the task's files follow on this interface, one a pull request:
`ResourceLoader.cpp`, `FontRenderer.cpp`, `ImageDecoder.cpp`,
`WebBrowserServer.cpp`, the connects of `ResourceLoader.cpp` and
`WebSocket.cpp`, and the OpenSSL `dlopen`.

## How it was verified

`make -j2 all && make test` -- every suite passes, among them
`tests/suites/1749-storage-persist-goes-through-the-kernel-seam.cpp`: a
recording backend in the seam sees the write arrive with the persist path and
the whole body (`theme=dark\n`); a read is answered from the backend while the
file cannot exist (its directory does not), so the data can only have come
through the seam; a read of nothing leaves the storage empty; and with the
default backend back, the persist file still round-trips on the real disk.

## Still open

The rest of step 2 (the files above), then the broker over the socket pair
(step 3, `https:` gets no `file:`), the seccomp filter and Landlock round the
renderer (step 4), a process for each site (step 5). The single-suite
sanitizer run, `make -j2 asan-suite
SUITE=tests/suites/1749-storage-persist-goes-through-the-kernel-seam.cpp`,
is CI's to make after the push.
