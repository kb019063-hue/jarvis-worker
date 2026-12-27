# Finding 1368: a page that asked for WebAssembly got a ReferenceError

- **Phase:** [1368](../phases/1368-webassembly-modules-are-decoded-validated-and-run.md)
- **Suite:** `tests/suites/1368-webassembly-runs-in-a-page.cpp`; `make wasm-conformance`
- **Date:** 2026-12-23

## What a page saw

```js
WebAssembly.instantiateStreaming(fetch("app.wasm"), imports);
// ReferenceError: WebAssembly is not defined
```

Nothing in the repository measured it: test262 does not cover it, and no
vendored web-platform-tests asked. It stood in `ROADMAP.md` as a non-goal, so it
was no defect of a phase; it was a door that was not there.

## What was found on the way

1. **`new Response(new Uint8Array([0, 97]))` had the body `"0,97"`.** The
   constructor called `to_string()` on whatever it was given, while `fetch`'s own
   body reader, fifty lines further up in the same file, knew buffers, blobs and
   forms. Over a hundred web-platform-tests of the streaming functions failed on
   this alone. Fixed.
2. **A `.wasm` file had the type `application/octet-stream`**, which the streaming
   functions must refuse. Fixed.
3. **A `Response`'s body could be read any number of times**, and there was no
   `bodyUsed`, `blob()` or `body`. Fixed by
   [Phase 1389](../phases/1389-the-streams-api.md) while this was waiting to land.
4. **A generator is a thread.** Anything a native call keeps in a `thread_local` for
   its own duration is not seen by a generator that a callback resumes, although
   both are one script. What has to be seen by both is kept for
   `Heap::current_agent()`.

## What the tests of others could not be used for

web-platform-tests has the specification's scripts under `wasm/core/`. Of 74,113
subtests there 16,774 passed on the first run, and that says nothing about the
engine: the harness wraps even a check of `f32.add` in a module that uses the
garbage collection types, and its imports are a `Proxy`. The same scripts at the 2.0 tag,
converted here, passed 27,283 of 27,292 on their first correct run: the ninth
was a mistake in the harness. A score like that first one is worth a look at what
is being run before a look at the engine.
