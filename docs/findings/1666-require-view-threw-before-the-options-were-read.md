# Finding 1666: require_view threw before the options were read

Finding 1666, from Phase 1666.

## What was wrong

`Uint8Array.prototype.toBase64` handed a detached receiver to
`require_view`, which bundles three refusals into one helper: not a
typed array, and detached/out-of-bounds. The method then read the
options and re-checked detachment itself — a check the helper had
already made unreachable. So the observable order was inverted
against §23.2.3.34: detachment reported before the `alphabet` getter
ran, and before an invalid alphabet could report itself.

## Where it came from

`require_view` is the right helper for the dozens of `%TypedArray%`
methods whose spec validation (`ValidateTypedArray`) does include
the out-of-bounds check. `toBase64` was built on it because its
receiver validation looks the same — slot, element type — but its
spec step list splits the validation: `ValidateUint8Array` (slot and
type only), then the options, then an explicit detached check. The
helper's bundled throw made the split invisible in the code: the
method's own later `is_out_of_bounds` check reads as the spec step,
and only a getter counting its own invocations reveals that it
never runs for a detached receiver.

## Why it survived

The body visibly contained both the options reads and the detached
check in the right order, so the code reviewed as spec-shaped. The
only witness that can tell the helper's throw from the body's is a
side-effecting options object on an already-detached receiver — one
test262 file, outside the graded directories, in a directory
(`built-ins/Uint8Array`) whose other hundred-plus cases all pass.

Its sibling survived the same audit for the opposite reason:
`setFromBase64`'s spec and Chromium both check detachment before
options, so the identical helper call there is correct. Copying the
fix across would have broken the sibling — the two methods' step
lists genuinely differ, and only probing both (not tidiness) keeps
them apart.

## What the fix does

`toBase64` spells out the two refusals `ValidateUint8Array` owns and
lets its existing post-options check be the detached throw. One
method, eight lines; `require_view` and every other caller untouched.

## Lesson

A validation helper that bundles more refusals than one spec step
owns will quietly reorder any method whose steps interleave
validation with user code. When a method's step list splits
validation around observable reads, the helper has to be unbundled
at that method — and the sibling method that looks identical is the
place to probe before generalising, because the spec splits them on
purpose.
