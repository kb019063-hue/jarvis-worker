# Finding 897: a collection inside a transfer walk freed what only the walk held

A page that reads the computed style of thirty-five elements of one document
left a later `postMessage` transfer with its ArrayBuffer whole: no throw, and
`ab.byteLength` still 8 where the list should have emptied it (row 34; the
canary was suite 851, `a_malformed_iterator_in_a_transfer_list_is_refused`).
The row's two suspects — `array_buffer_transfer` over `sources` that no longer
resolve, or an aliased `item.identity()` — named the detach loop, and the
detachment never got there.

**The trip is a collection beside the walk.** A MessagePort's transfer list is
read by script: `message_port_transfer_list` looks up `Symbol.iterator`, and
`js_transfer_list_of` (`src/js/JsOps.cpp`) calls the method and then `next()`
until `done`. Each of those calls is script, and every statement boundary
inside one is a safe point (`JsInterpreter::exec` → `gc_stress_point`, and the
VM loop's own take in `src/js/VM.cpp`). What the walk held at that moment
lived only in its native frame: `iterator`, `next`, the entries read so far,
the iterable and the method — and, in `js_write_structured_clone` over the
transfer list, `value`, `sources` and `port_sources` between the writer's
getters. None of those is on a stack the collector scans (the heap's roots are
registered providers, environments and the VM stack — `Heap.cpp`,
`JsEval.cpp`'s ScopeStackRegistry, `VM::collect_garbage`). A collection
served there freed them.

**What the repro's collection actually hit first.** The deterministic
repro — an iterator whose first `next()` allocates past the per-agent
threshold — showed the walk coming out with its entry (`entries=1`) and the
transfer still whole. `postMessage` had returned before
`clone_message_or_throw`: the peer check. `new MessageChannel().port1` keeps
only `port1`; the channel object that owns `port2` is a temporary, and
`MessagePortState::peer` is a `weak_ptr` — the trace marked each endpoint's
own `object` and nothing else (`MessagePortState::trace`). The collection
freed the channel, `port2`'s object went with it, the weak peer expired, and
`postMessage` answered the dead-peer early return: nothing sent, nothing
detached, no throw — the row's symptom exactly. Suite 851's checks take their
ports the same way (`new MessageChannel().port1`).

**Why thirty-five, and per document.** The reads are not read for their
style: each `getComputedStyle` read allocates (a `CSSStyleDeclaration`, a
`StyleState`, the cascade's temporaries), and thirty-five of them push the
agent's `allocs_since_gc` to where the *next* walk's own allocations arm the
threshold — the collection then lands inside the walk rather than at some
later statement. Thirty-four leave the count short (the row's measurement);
the count is per document because the reads are. The row's literal scratch
never read a style at all: `js.eval(html)` parses the markup as JavaScript
(`</div>` opens an unterminated regex — `Uncaught SyntaxError: Invalid
regular expression: missing /`), loads no document, and each read then throws
a TypeError whose `undefined` passes `assert(!…to_string().empty())`. The
repro needs `js.load_page(html)` to have divs to read.

**What looked like the same bug and is not.** The uncaught reports of that
vacuous scratch (`js_report_uncaught`) only count and print; they queue no
task and root nothing. `ComputedStylePool`'s interning, `m_desc_prefix_cache`
and the other per-element caches sit on a resolver rebuilt per pass
(`DocumentStyles::build_resolver`) and never meet a transfer walk. And the
detach loop itself was never reached in the repro: `sources` held the live
buffer the whole time once the peer check stopped short-circuiting the call.

## Verified

- Repro before the fix, one suite that reads thirty-five computed styles and
  then transfers on a `MessagePort` in the same process:
  `scratch transfer: no throw byteLength=8`, assertion at
  `tests/suites/897-a-collection-inside-a-transfer-walk-keeps-the-list.cpp`.
- After the fix: `make test` → `All 868 engine test suites passed
  successfully!` (the pin suite among them), and
  `make -j2 asan-suite SUITE=tests/suites/897-a-collection-inside-a-transfer-walk-keeps-the-list.cpp`
  → the suite passes in the sanitizer build.

## Still open

Nothing of row 34. The class stays a rule rather than a defect: a native walk
that runs script beside its own locals roots them with `WalkRoots`
(`src/js/JsOps.cpp`), the same shape as `describe_uncaught_value`'s `Root`.
