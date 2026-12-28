# Phase 1389: the Streams API

[Task: `FormData` bodies reach the wire](../tasks/formdata-bodies-reach-the-wire-as-multipart-form-data-since.md)
(its open streaming bodies) and
[task: `TextDecoder` and `TextEncoder`](../tasks/textdecoder-and-textencoder-reach-script-and-the-decoder.md)
(its open codec streams); [finding 1389](../findings/1389-a-throw-in-for-await-left-the-iterator-open.md).

## What changed

- `src/js/BuiltinsStreams.cpp` (new): the thirteen interfaces of the Streams
  Standard, in pages and workers. Every stream, reader, writer and controller is
  a script object whose state the collector traces; one refers to another by a
  value it reports, never by a closure, so a stream nobody reaches is collected
  with everything around it. The standard's read requests and algorithms are
  small virtual classes, script's and the engine's own through one interface.
- `include/litebird/js/Streams.hpp` (new): what the rest of the engine uses: a
  stream over bytes, all the bytes of a stream, a tee, a transform.
- `Fetch.cpp`: a `Request` and a `Response` have one kind of body. It is a string
  until `body` is asked for or a stream is given. `Response` got its members on
  the prototype, `body`, `bodyUsed` and `blob()`, reads its body once, and
  refuses one with a status that has none. A `ReadableStream` is a request body
  when `duplex` is given.
- `TextCodec.cpp`: `TextDecoderStream` and `TextEncoderStream`.
  `DomFileBindings.cpp`: `Blob.stream()` and `Blob.bytes()`.
- `JsEval.cpp`: `for await` closes its iterator however it is left.

## Verification

Measured 23 December 2026, before = `16932b77f`.

- WPT: 10,135 / 10,390 → **11,512 / 11,770**. Of `streams/` and
  `encoding/streams/` 78 files are here and all 1,284 subtests pass; of
  `fetch/api/response` 93 of 96, the 3 for want of `formData()`. The same 89 files
  with a collection about every eighth allocation (`--gc-stress=7:8`): the same.
- The whole of test262: 47,967 run, 40,954 → **40,955**, 1 gained and 0 lost.
- A probe of 39 answers (interfaces, bodies, blobs, codecs, abort, microtask
  order) here and in Node v22.22.3. Three differ. Two are Node's names for the
  codec streams; the third is when a pipe's first write starts, which is a
  microtask after the read here, as WPT's `general-addition.any.js` asks.
- A page and a server: 300,000 bytes through `body.getReader()`, a three-chunk
  stream posted, a stream that errors rejecting its `fetch()`.
- `make test`: 1,219 suites. Suite 276, which asserted that the stream classes
  are absent so that it would fail on this day, asserts them now.
- js-conformance 1,201 / 1,203, dom 678 / 678, url 1,188 / 1,188;
  `verify-gc-stress`, `gc-oracle`, `verify-bytecode`, `verify-text-codec`,
  `diff-trees`: pass, 0 differ.
- `BuiltinsStreams`, `TextCodec`, `Fetch` and `Promise` built with
  `-fsanitize=address,undefined` in an otherwise ordinary binary, with
  `--gc-stress=5:20`: the 89 WPT files and the probe, no report. The whole
  sanitizer build was not run here.
- 20,000 chunks through a `TransformStream` in a `for await`: 0.77 s, Node 0.17 s.
  A 20 MB blob through a `Response`: 0.16 s, Node 0.10 s.

## Still open

- The loader reads and sends a body whole. `body` is a stream over bytes that
  have all arrived, so a page sees no progress, and `cancel()` stops no transfer.
- `formData()` of a body does not exist.
- A stream cannot be transferred with `postMessage`.
- A pipe, or a byte stream's tee, whose source never answers and which nothing
  reaches is not collected: the engine keeps every pending promise that has a
  reaction, and these two wait on promises they also hold. A plain
  `p.then(() => p)` has done the same all along.
- Aborting a `fetch()` that is still reading its request's stream rejects it and
  does not cancel the stream.
