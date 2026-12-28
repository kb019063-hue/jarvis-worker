# Phase 691 — a serializer's refusal is bare, as Node's is

Task: row 83 of the Open tasks table, "A postMessage serialization refusal is
wrapped where Node's is plain". Found in Phase 670, which swapped the reasons
inside the wrap into Node v22.22.3's own words and left the wrap around them.
Finding 691; agent Auk.

## 1. What was wrong

`postMessage` answers three kinds of refusal, and only one kind is the DOM's:

- the serializer's own, where the value or the transfer list cannot be
  written — `Found invalid value in transferList.`, `Cannot transfer object of
  unsupported type.`, `Transfer list contains duplicate ArrayBuffer`, and
  `… could not be cloned.`;
- the DOM's, where the target origin is not a URL, or the port is closed.

All three left through one exit each — `throw_message_data_clone` in
`src/js/DomWindowBindings.cpp` (the port's and the window's) and
`throw_data_clone_error` in `src/js/Worker.cpp` (the worker scope's and the
worker object's) — and each exit prefixed
`Failed to execute 'postMessage' on '<receiver>': ` onto whatever it was
given. Probed on the engine before the change:

```
port {} transfer [{}] -> DataCloneError: Failed to execute 'postMessage' on 'MessagePort': Found invalid value in transferList.
port fn              -> DataCloneError: Failed to execute 'postMessage' on 'MessagePort': A function could not be cloned.
port sym             -> DataCloneError: Failed to execute 'postMessage' on 'MessagePort': A symbol could not be cloned.
port detached        -> DataCloneError: Failed to execute 'postMessage' on 'MessagePort': Cannot transfer object of unsupported type.
port dup             -> DataCloneError: Failed to execute 'postMessage' on 'MessagePort': Transfer list contains duplicate ArrayBuffer
sc fn                -> DataCloneError: a function could not be cloned.
window {} transfer [{}] -> ok
window fn            -> DataCloneError: Failed to execute 'postMessage' on 'Window': A function could not be cloned.
```

Node v22.22.3, the same six probes, answers every serializer's refusal as the
plain `DataCloneError` string — `DataCloneError: Found invalid value in
transferList.`, `DataCloneError: function(){} could not be cloned.`, and so
on — because the wrap is the Web IDL and HTML layer's, and a serializer's
refusal never reaches it. `structuredClone`, which has no DOM layer at all,
was already bare here; the two sinks disagreed with each other as well as
with Node.

## 2. The change

- `src/js/DomWindowBindings.cpp`: `throw_message_data_clone` loses its
  `receiver` parameter and is `throw_dom(realm, "DataCloneError", reason)` —
  the plain throw `structuredClone`'s `throw_data_clone_plain` already used.
  `clone_message_or_throw` loses its `receiver` too, and its two callers (the
  port's `postMessage` and the window's) pass one fewer argument.
- `src/js/Worker.cpp`: `throw_data_clone_error` loses `receiver` the same
  way, and `clone_message_or_throw` and its two callers follow.
- Nothing else moves. The reasons are Phase 670's and are not touched; the
  DOM's own refusals do not go through these exits, so the wrap the DOM keeps
  — `Invalid target origin '…'` — is still written where it is written.

Both natives are file-local (`throw_message_data_clone` /
`throw_data_clone_error`), so no header changes and no other caller exists.

## 3. Choices, and what was done

- **The DOM's own refusals were left alone.** A bad target origin still
  answers `SyntaxError: Failed to execute 'postMessage' on 'Window': Invalid
  target origin 'not a url'.`, which is what a browser answers and what the
  suite now pins. A closed port answers nothing at all, as before. The row
  named only the serializer's three, and this is that boundary.
- **The function's description was not touched.** Node quotes V8's
  `function(){}`; the engine says `A function could not be cloned.`. That is
  row 84, found in the same phase, and it is a question about
  `Function.prototype.toString` and parse-time source, not about the wrap.
- **One sentence, not three.** The three transfer-list refusals and the
  clone refusal are the same sink; the suite checks each separately rather
  than trusting one to stand for the others.

## 4. Verification

- `tests/suites/691-postmessage-clone-refusals-are-plain.cpp` — 14 checks
  over the port (six transfer-list refusals, three value refusals), the
  window (a function, a bad transfer entry, and the `SyntaxError` the DOM
  keeps), a closed port, and `structuredClone` agreeing with the port on the
  exception class; then a worker's own `postMessage` in both of its refusals,
  read back through `onmessage`.
- **Mutation, both ways.** Restoring the wrap to `throw_data_clone_error`
  alone makes the worker half of the suite fail (`Assertion 'seen.find("Failed
  to execute") == std::string::npos' failed`); restoring it to
  `throw_message_data_clone` alone makes eleven of the fourteen page checks
  fail. The sources were restored afterwards and the suite passes.
- `make -j2 test`: **708 engine test suites passed**, and the cross-origin
  Window/Location and MessageChannel suite's 114 checks.
- The one suite that pinned the old wrap, `tests/suites/605-message-packets-
  carry-the-clone-set.cpp`, asserted the whole wrapped sentence for the port;
  it now asserts `DataCloneError|A function could not be cloned.` — the
  class and the sentence Phase 670 wrote, without the wrap.
- `make security-worker`: 17 checks, 0 failures. `make security-fetch`:
  3 checks, 0 failures. `make js-conformance`: 1153/1158, everyday probe
  90/90.
- `make -j2 asan-suite SUITE=tests/suites/691-postmessage-clone-refusals-are-plain.cpp`:
  passes, no sanitizer report.

## 5. What is still open

- The descriptions inside the sentences are row 84's: `A function could not
  be cloned.` against Node's `function(){} could not be cloned.`, `A symbol`
  against `Symbol(s)`, `A WeakMap` against `#<WeakMap>`.
- A non-iterable transfer list says `5 is not iterable` here, where Node's
  Web IDL reading says `Optional transferList argument must be an iterable`.
  It is the same DOM-or-serializer boundary and was not in this row.
