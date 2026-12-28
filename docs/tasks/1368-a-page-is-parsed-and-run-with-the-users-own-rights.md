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
2. **A seam for what leaves the process.** After start-up the engine opens files
   in `ResourceLoader.cpp`, `FontRenderer.cpp`, `ImageDecoder.cpp`, `Storage.cpp`
   and `WebBrowserServer.cpp`, connects in `ResourceLoader.cpp` and
   `WebSocket.cpp`, and loads OpenSSL with `dlopen`. Each goes through one
   interface, with today's code behind it.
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
