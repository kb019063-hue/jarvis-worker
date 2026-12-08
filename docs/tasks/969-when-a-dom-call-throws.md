# When a DOM call throws, and with what, by three implementations

**When a DOM call throws, and with what** since Phase 969 ([phase](docs/phases/969-when-a-dom-call-throws.md), [finding](docs/findings/969-what-a-refusal-agrees-with.md)): the twelfth differential here, and the one the ten before it pointed at. Ten findings said the defects live in *the strictness of a refusal*; this lane asks that phrase directly.

A refusal is graded as **three facts**: the `DOMException`'s name (`NotFoundError`, `HierarchyRequestError`, `SyntaxError`, `InvalidCharacterError`, `NamespaceError`, `NotSupportedError`, `InUseAttributeError`, `IndexSizeError`), whether it **is** a `DOMException` at all (a `TypeError` is not), and its legacy **code** (8, 3, 12, 5, 14, 9, 10, 1). Plus the calls that are **silent** where a neighbour throws — `insertBefore(node, null)` appends, `append('x', 1, null, undefined)` appends four nodes, `getElementsByTagName('')` answers an empty list, `removeAttribute('nope')` is a no-op — because an implementation that refuses too much is as wrong as one that refuses too little.

200 pages, ten to fourteen questions each from 34: a node that is not there, a tree that cannot hold what it is given, a name that is not one, a selector that does not parse, a shadow root twice or with a bad mode, an attribute node moved to another element, `splitText` past the end, `importNode(document)`, and `DOMException`'s own shape and constants. The run is **4,426 answers graded, 0 excluded, 0 disagreements**: the fifth lane in a row with nothing to fix, and the finding retires the hypothesis those ten findings shared — the refusal paths are the engine's strongest surface, not its weakest.

**Excluded, not asked:** `setPointerCapture(99)` (jsdom has no pointer capture and answers `TypeError`, Blink `NotFoundError`), and any `message` text (a browser owns its wording).

**Still open:** the `InvalidStateError`/`AbortError` paths that need a network or a user, `QuotaExceededError`, and `requestFullscreen` — each needs a platform the two references do not both have.

## Files

`tools/computed/refusals_corpus.py`, `tools/computed/diff_refusals.py`, `tests/computed/refusals-ledger.txt`, `Makefile`, `.github/workflows/ci.yml`

## Described in

DOM §1.3 (`DOMException` and its codes), §4.2.3 (`insertBefore`/`removeChild`/`replaceChild` and their throws), §4.9 (`setAttributeNode`, `removeNamedItem`), DOM Parsing §2.2 (`createElement`/`createAttribute` validation), Selectors §3.9 (`querySelector`'s `SyntaxError`), `docs/phases/969-when-a-dom-call-throws.md`

## Note

`make diff-refusals` is the lane against its (empty) ledger; `python3 tools/computed/diff_refusals.py --verbose` prints every graded answer with the question that produced it. The corpus is 200 cases at seed 1, every question builds its own nodes, and `grading.vacuous()` fails the run on a question that is the same exception in all three implementations — which is why the refusal shapes are asked as `attempt()` results (a returned string) and not as throws.
