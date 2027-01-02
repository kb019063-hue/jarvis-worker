# A page is parsed and run with the user's own rights

One process loads, parses, decodes, runs script and paints. A memory error in a
decoder or in the script engine, reached from a page, can do whatever the user
can: read their files, open connections. `grep -r "seccomp\|prctl\|fork()\|unshare" src`
finds nothing. The fuzzers and the sanitizer builds lower the odds of such an
error; nothing bounds what one costs. The WebAssembly of Phase 1368 adds to what
a page can reach. ROADMAP.md, Wave 6 row 33, has "multi-process isolation /
renderer sandbox (Linux seccomp at minimum)" open. (Read on 23 December 2026, at
`2fcd5e95f`.)

**Still open**, in an order where each can land alone:

1. **An inventory.** What a page's process asks the kernel for after start-up,
   for the corpora this repository has (`strace -f -c`), as a table: which calls
   come from the network, the fonts, the disk, the threads.

   Measured, 23 December 2026 (#1662, re-landed as #1723): `python3 tools/inventory/run_inventory.py`
   (`--self-test` has the table's arithmetic) runs the corpora under
   `tools/inventory/libcount.c`, an LD_PRELOAD interposer -- `strace -f -c`
   needs ptrace and the measure has to work unprivileged. 36 pages of
   `tests/reference/corpus`, one empty page apart for the start-up's own line;
   the counts are the same on every run:

   | family | calls | per page | pages with |
   | :--- | ---: | ---: | ---: |
   | disk read | 1025 | 28.5 | 36 |
   | disk write | 36 | 1.0 | 36 |
   | network | 0 | 0 | 0 |
   | threads | 0 | 0 | 0 |
   | process start | 0 | 0 | 0 |
   | dynamic load | 0 | 0 | 0 |
   | memory map | 0 | 0 | 0 |
   | event loop | 0 | 0 | 0 |

   Where the disk calls went, by the class of the pathname: the page's own
   files (`fopen64` 36 -- the engine reads the page through stdio), the
   inventory's own output (`fopen64` 36, written -- the `--render-bmp`), and
   the fonts (`stat` 340, `openat` 340, `fopen64` 273 -- the roots of
   `/usr/share/fonts` in `FontRenderer.cpp`, walked with a directory fd). A
   `-w` row is the write half of the same `fopen64` calls, not calls on top.
   What the run did not do, on any page: no `socket`, no `connect`, no name
   lookup, no `dlopen`, no `fork`/`exec`, no thread, no `mmap`, no pipe.
   Nothing outside the page, the fonts and the inventory's own output was
   asked for -- no `/etc`, no `/proc`, no `$HOME`. Start-up alone (the empty
   page) opens nothing but the page and the output. A page that calls
   `fetch("http://…")` makes no kernel call either: the loader fails the
   request before the kernel is asked. The socket paths of
   `ResourceLoader.cpp` and `WebSocket.cpp`, and the browser server of
   `--gui`, do not reach the kernel from a headless page run and are measured
   when step 2's seam exists.

   What an interposer does not see, the same as any: libc's own direct
   `syscall`s (the allocator's `mmap` and `brk`, `futex`, the vDSO clocks,
   `getdents64` behind `readdir`). The filter of step 4 is cut from this table
   plus the libc core (`brk`, `mmap`, `munmap`, `mprotect`, `futex`, clock,
   `rt_sig*`).
2. **A seam for what leaves the process.** After start-up the engine opens files
   in `ResourceLoader.cpp`, `FontRenderer.cpp`, `ImageDecoder.cpp`, `Storage.cpp`
   and `WebBrowserServer.cpp`, connects in `ResourceLoader.cpp` and
   `WebSocket.cpp`, and loads OpenSSL with `dlopen`. Each goes through one
   interface, with today's code behind it.

   Begun (#1749): the interface is `litebird::Kernel`
   (`include/litebird/kernel/Kernel.hpp`, `src/kernel/Kernel.cpp`, the default
   backend today's libc I/O, `set_kernel` for a backend that checks or
   records), and `Storage.cpp` is behind it. The rest of the files follow, one
   a pull request. `ImageDecoder.cpp` is behind it too (#1788): `save_png`
   writes and `decode_file` reads through the seam.
3. **Two processes.** A broker keeps that interface and the user's rights; the
   renderer asks over a socket pair, and what arrives is untrusted. Requests are
   checked in the broker: a page from `https:` gets no `file:`.
4. **The sandbox** round the renderer: `PR_SET_NO_NEW_PRIVS`, a seccomp filter
   from step 1's table (no `open`, no `socket`, no `execve`), Landlock where the
   kernel has it. It says so when it cannot be set up, and does not go on
   silently without.
5. **A process for each site**, once one page in one process holds.

## Files

`src/net/ResourceLoader.cpp`, `src/net/WebSocket.cpp`,
`src/render/FontRenderer.cpp`, `src/js/Storage.cpp`, `src/main.cpp`,
`src/shell/WebBrowserServer.cpp`; new ones for the broker and the filter

## Described in

ROADMAP.md Wave 6 row 33; `ARCHITECTURE.md`, "Single process, no sandbox";
`seccomp(2)`, `landlock(7)`

## Note

`ResourceLoader.cpp` is in work often: step 2 is best cut into one file a pull
request. A test of step 4 is a program that runs under the filter and tries
`open("/etc/passwd")` and `socket()`: both have to fail, and every corpus has to
score what it scored.
