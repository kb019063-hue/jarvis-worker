# Finding 691 — the wrap around a serializer's refusal was the DOM's

Status: **resolved**. Phase 691,
`docs/phases/691-postmessage-refusals-are-plain.md`.

## The finding

The engine's `postMessage` prefixed
`Failed to execute 'postMessage' on '<receiver>': ` onto every refusal it
made, including the ones the structured serializer itself raises:
`Found invalid value in transferList.`, `Cannot transfer object of unsupported
type.`, `Transfer list contains duplicate ArrayBuffer`, and
`… could not be cloned.` Node v22.22.3 hands each of those through as the bare
`DataCloneError` string, and the same engine's `structuredClone` — the same
serializer with no DOM layer — already did.

## Why nothing noticed

The suite that named these sentences is Phase 640's and Phase 670's, and both
asked what the sentence *said*: 640 matched `indexOf('duplicate
ArrayBuffer')`, and 670 matched `e.message === 'Found invalid value in
transferList.'` through `structuredClone`, which has no wrap. The one place
the wrapped text was written down was `tests/suites/605-message-packets-carry-
the-clone-set.cpp`, and it wrote down what the engine said rather than what
Node says. Phase 670 swapped the reasons into Node's words and made the wrap
the only thing left that differed; the row was opened from there.

## The rule it breaks

HTML §2.7 "Safe passing of structured data" and Web IDL's exception handling:
the `Failed to execute '<method>' on '<interface>': …` prefix is written by the
binding layer around a DOM operation's failure. A `DataCloneError` the
serializer raises is not that — it is the exception itself, and a browser hands
it through untouched.

## The fix

Phase 691, section 2: `throw_message_data_clone`
(`src/js/DomWindowBindings.cpp`) and `throw_data_clone_error`
(`src/js/Worker.cpp`) are now the plain `throw_dom(…, "DataCloneError",
reason)` that `BuiltinsObject.cpp`'s `throw_data_clone_plain` always was, and
neither takes a `receiver` any more. The DOM's own refusals do not pass
through them and keep their wrap.

## What it touches

`src/js/DomWindowBindings.cpp` (the port's and the window's `postMessage`),
`src/js/Worker.cpp` (the worker scope's and the worker object's),
`tests/suites/605-message-packets-carry-the-clone-set.cpp` (the one assertion
that pinned the wrap), `tests/suites/691-postmessage-clone-refusals-are-
plain.cpp` (new).

## What is still open

The descriptions inside the sentences — `A function` against Node's
`function(){}`, `A symbol` against `Symbol(s)`, `A WeakMap` against
`#<WeakMap>` — are row 84's, and were left as they are.
