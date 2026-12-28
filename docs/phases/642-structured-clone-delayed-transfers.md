# Phase 642 — same-agent clone transfers commit after serialization

Agent: Virel. Task: same-agent structuredClone detaches transfers before
serialization. Finding 642. Base: `530f1f3b854f50ec192cb4791d0a0bff01a34671`.

## What was wrong

`transfer_buffers` validated and moved each listed buffer immediately, before
`structured_clone` read the graph. A later invalid/duplicate entry, uncloneable
value or throwing getter therefore detached sources even when the operation
failed. Getters could not read/write a listed buffer, and a transferred view
failed because its backing bytes were already detached. The native transfer
helper also fixed every buffer's size, losing resizability/maxByteLength.

The list used CreateListFromArrayLike rather than Web IDL sequence<object>:
Sets/custom iterators were ignored and malformed entries had the wrong error
category/order. The byte-view branch read an author-visible `buffer` property
instead of [[ViewedArrayBuffer]], and failed to restore DataView's auto length.

## Independent contract

Pinned WHATWG HTML:
[`30f7046075a1c19999caef3a52388f64d96acad7`](https://github.com/whatwg/html/blob/30f7046075a1c19999caef3a52388f64d96acad7/source),
StructuredSerializeWithTransfer / StructuredSerializeInternal /
StructuredDeserializeWithTransfer / StructuredDeserialize.

1. Web IDL converts options/transfer to a dictionary and sequence<object>.
   Primitive entries are TypeError during sequence conversion. An object of
   an unsupported transferable kind is DataCloneError during the later HTML
   validation, after the entire sequence has been consumed. Conversion has
   no IteratorClose step; the ECMAScript iterator-consumer helper, which
   closes on visitor exceptions, is deliberately not used.
2. HTML validates transferable kinds and duplicate identities, reserving
   memory entries **without** capturing bytes or detaching sources.
3. Serialize the value graph, reusing reserved buffer identities. View slots
   are captured when the view is encountered. Getters can still mutate bytes,
   resize buffers, perform nested transfers, throw or trigger collection.
4. Only after graph success, iterate the transfer list in order: check each
   source for detachment and move its then-current storage and resize slots.
   This phase is sequential, **not transactional**: an earlier successful
   transfer remains detached if a later transfer fails. Failure during
   serialization, in contrast, performs no transfers of its own. User getter
   or iterator side effects are not rolled back.
5. Deserialize using the one transferred buffer per identity, restoring view
   internal slots without invoking constructors or author `buffer` getters.

Web IDL's separately pinned sequence conversion source:
[`54a5f2de6a34e27a517a49370bc07d8943b0be11`](https://github.com/whatwg/webidl/blob/54a5f2de6a34e27a517a49370bc07d8943b0be11/index.bs),
"Creating a sequence from an iterable" and conversion to dictionary/object.
Node v22.22.3 is an independent oracle for 64 focused checks, **not** the
authority for every corner case.

### Four explicit Node disagreements

The second group of four assertions follows pinned HTML, not Node 22:

- An already-detached, unused transfer entry is checked **after** the value
  getter runs; Node rejects before the getter.
- With `[live, detached]`, after value serialization HTML moves the first
  then rejects the second. Node's preflight leaves the first attached and
  does not run the getter.
- If a graph getter itself transfers the later listed buffer, the outer
  transfer must throw when it reaches that now-detached buffer. Node accepts
  the outer operation when that buffer is unused by the graph.
- If a later graph getter shrinks the transferred resizable buffer beneath an
  already-serialized fixed view, HTML restores the saved view slots. It is
  out of bounds until the destination grows again. Node throws a generic
  `Error: Unable to deserialize cloned data.` instead.

These differences are isolated, reproducible assertions, not silently changed
Node expectations. The implementation follows the pinned algorithms.

## What changed

`CloneState` holds an ordered source list and reserved destination buffers.
`reserve_transfer_buffers` completes the Web IDL conversion and HTML
kind/duplicate checks without moving storage. References in the graph,
including Map keys, Set values, repeated views and cycles, point at those
reserved buffers. `finish_transfer_buffers` fills them after graph success.
No script runs while native transfer storage is committed.

The typed-array bridge adds `array_buffer_transfer_into`: move storage into
an existing destination's native backing record, retain resizable/max-length
slots, then detach the source. Existing view backing pointers and script
object identities remain valid. `array_buffer_transfer` and the public
ArrayBuffer prototype transfer methods retain their prior behavior. The
bridge's view info also supplies the native backing-buffer identity, and
`data_view_over` can restore auto length. Its default remains fixed length
for existing message-packet callers; no packet format or message transfer
logic changes here.

No shared property-enumeration or descriptor code changes. No general
ordinary-object clone or realm overhaul is attempted.

## How it was verified

- `tests/suites/642-structured-clone-delayed-transfers.cpp` is one standalone
  suite, independent of preceding suites: **64 Node-verified checks plus
  four pinned-HTML checks**. The saved pristine base fails **50/64** in the
  Node group. Fixed engine: **64/64 and 4/4**. Node `--expose-gc`: **64/64**;
  all four documented HTML-only checks differ from Node.
- Focused cases cover serialization rollback with mutated bytes, invalid and
  duplicate lists, primitive entry conversion, custom/Set iterators and
  failures, options getters, all nine supported typed array constructors,
  DataView geometry, aliases/cycles/collections, shadowed backing-buffer
  properties, nested cloning, explicit GC, multiple/unreachable/zero-sized
  transfers, fixed/tracking typed/DataView windows, resize effects and
  out-of-bounds view refusals.
- Reproducible focused commands:
  `make suite SUITE=tests/suites/642-structured-clone-delayed-transfers.cpp`
  and, after pushing,
  `make -j2 asan-suite SUITE=tests/suites/642-structured-clone-delayed-transfers.cpp`.

Measurements on implementation `465a8a1`:

- `make -j1 test`: **666/666 engine suites**, **114/114 cross-origin checks**;
  the focused plain suite also passes alone.
- HTML tree construction **1,973/1,973**; JavaScript **1,153/1,158** with
  everyday **90/90**; DOM **678/678**, everyday **68/68**. No crashes/timeouts.
- URL **1,188/1,188**; XML **1,718/1,718** with 261 canonical forms.
- WPT **9,570/9,824**, **zero unlisted failures**.
- Corrected parse5 differential **6,000/6,000**; XML differential **4,000**
  documents, **zero unexpected differences**, plus **3,000/3,000** round trips.
- Render conformance, including canvas **45,016/45,016** checks.
- Documentation/suite/number shape and whitespace checks pass.

- Full paired `run_test262.py --binary before=build/litebird-before-642
  --binary now=build/litebird built-ins language annexB`, pinned at
  `2e58f87d8350ad51224617a041c6e041d52f8444`: **37,759/47,967 pass before
  and after**, **zero gained/lost passes**, 830 module tests skipped and
  eight unexecutable arguments skipped in each binary. The initial baseline
  times out on `TypedArrayConstructors/ctors/object-arg/length-excessive-throws.js`
  while the fixed run fails it. An isolated single-job paired rerun fails
  identically on both: expected RangeError, got Error for Float64Array.
  That pre-existing excessive-allocation behavior is not changed here.
  ECMAScript test262 does not cover HTML structuredClone itself; the 68
  independent-contract checks above supply the defect coverage.
- Prescribed `make -j2 asan-suite SUITE=tests/suites/642-structured-clone-delayed-transfers.cpp`
  passes **all 68 checks**, suite alone, using canonical ASan/UBSan engine
  flags `-O1 -g` and suite `-O0 -g0`, leak detection off by repository
  convention. The first build attempt had cc1plus killed compiling
  DomHtmlBindings while paired full test262 was active; it never reached a
  test. After test262 finished, the **isolated** prescribed retry passed.
- Isolated short-loop cost check: seven rounds of 2,000 clones of `[b,b]`,
  each `b` a 64-byte buffer, explicit gc between rounds; original baseline,
  a second copy of that same binary, then fixed engine. All checksums
  **98,000**. Median copy times **29 / 21 / 21 ms**; median transfer times
  **22 / 22 / 30 ms**. The correct transfer path pays about **4 microseconds
  more per clone** in this microbenchmark (36% over the broken eager-detach
  path), including proper sequence iteration/reservation. The baseline-copy
  spread demonstrates noise; this is neither an across-workload speed claim
  nor a zero-cost fix. No other build/test job was active during measurement.

- Isolated `make -j3 fuzz` passes: **400** parser mutations, **400** pipeline
  runs, **1,927** XML documents plus **600** mutations, **2,400** media cases,
  **5,009** colour inputs, Brotli **53** valid / **49** bomb-cap / **six**
  invalid / **2,000** mutation inputs. No findings/crashes. Parser/pipeline/XML
  use the canonical sanitizer engine; no other check/build ran beside fuzz.

All generated probes, dependency installs, pinned source excerpts and logs
remain in ignored `build/` paths. No shared expected answers, metrics, floors
or suite counts are changed. Full local `make asan`, `make deep` and
`make asan-unit` are not run; those full gates belong to CI.

### Integration with newly landed GC-retention suite 645

The first short CI run (`46493908352`, head `e476bc5`) passed this phase's
suite, then failed Phase 645's `long_run - short_run == 0` assertion. Its
synthetic merge included newly landed main 609/645, unlike the original
local measurement tree. This was not ignored or called infrastructure:
Phase 642 was taken back to draft, main merged (`3e008e23`), and the failure
reproduced in a full local run.

An ignored standalone native diagnostic reduced it to **642 then 645**:
645 alone gives **0/0** cells for non-retaining shapes, **1/1** for the
retaining shape. After 642, the first shape instead gives **-55/0**; all
other shapes still match. After 642's page destruction, successive
collections report **55 -> 0 -> 0 -> 0** live cells. This is old page/native
payload garbage disappearing during 645's measured loop, not increasing
MappedArguments retention. Settling before measurement restores every exact
645 count.

The repair (`87c609ad`) is strictly this phase's **own suite teardown**:
destroy its TestPage explicitly, then collect the two teardown layers.
Neither the engine collector, Phase 645's assertions/expected counts, nor
any other suite is changed. No clone expectations are relaxed. Integrated
`make -j1 test` on `87c609ad`: **668/668 engine suites**, **114/114 cross-origin
checks**. Both 642 and the unchanged 645 also pass alone. The prescribed
canonical `make -j2 asan-suite SUITE=tests/suites/642-structured-clone-delayed-transfers.cpp`
also passes all **68 checks** on this integrated tree, with the build and
suite otherwise isolated. Node and both focused groups were repeated:
**64/64**, **64/64**, **4/4**. All nine browser/differential/render targets
listed above were then repeated successfully with the same totals. Finally,
`make -j3 fuzz` was repeated alone on the integrated tree, with the same
counts and **zero findings/crashes**. Thus the final suite cleanup and main
integration have their own full plain/focused-sanitizer/browser/fuzz gates;
the full paired language and micro-cost measurements above are explicitly
those of implementation `465a8a1`, before main's unrelated changes.

## Still open

- Non-transferred resizable buffers are independently cloned as fixed buffers
  on both base and fixed engine. This remains a separate
  [task](../tasks/642-non-transferred-clone-buffers-lose-resizability.md), not
  an expectation that this patch makes correct.
- MessagePort handoff, cross-agent port identity, messageerror, unsupported
  shared buffers/types, general ordinary-object serialization and DOM realm
  details remain separate tasks. Exception wording is still engine-specific.
- The frozen Phase 640/general clone task text may still mention this older
  detachment bug; this phase and the rewritten own transfer task record its
  resolution without rewriting another task's file.
