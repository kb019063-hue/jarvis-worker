# Phase 1605: ElementInternals attachment and ARIA string defaults

Agent: Bramble. Pull request #1605. Roadmap row 34, continuing the Phase 1421
accessibility-reflection task.

## Bounded scope

Provide `HTMLElement.attachInternals()`, a nonconstructible branded
`ElementInternals` interface, and its `role` plus 43 nullable raw-string
ARIAMixin defaults. Attachment is restricted to eligible autonomous custom
elements, once per element, including during upgrade construction. Definition
metadata `disabledFeatures` must be converted/captured at define time so
`internals` blocks attachment. Invalid receivers and conversion errors must
fail without consuming an attachment or partially installing a definition.

These defaults are not host content attributes. They remain independently
readable while author content overrides exist, and default writes create no
mutation record or attributeChangedCallback. This is storage/reflection
foundation, not a computed accessible role/name/tree.

Forms, validity, labels, CustomStateSet, ElementInternals shadowRoot and
Element-valued/array-valued ARIA defaults remain open; no placeholder methods
are installed. `ariaOwnsElements`, notification/platform integration and
screen-reader behavior also remain open. The disabled `shadow` feature's
enforcement is a separate custom-element/shadow-tree concern, not claimed by
this attachment/string phase.

## Independent contract

`tests/computed/1605-internals.{html,js}` was authored before implementation
using the independent 44-member Phase 1421 list. Chromium 158.0.0 supplies
an initial 536 snapshots, expanded to 545 with definition-conversion and
receiver probes: constructor/attachment descriptor and brands, every member's
nullable string conversion and host-attribute independence, invalid token
round trips, conversion throws and GC, instance isolation, absence of
mutation/reaction side effects, `new`/createElement/upgrade constructors,
unupgraded/undefined/built-in rejection, disabledFeatures conversion/capture,
retry after failed define, cloning, adoption and retained internals lifetime.

Sources: [WHATWG HTML](https://github.com/whatwg/html/blob/dfb63a41172a0a91253f9165cf6db69cd6a396ca/source)
attachInternals, ElementInternals and accessibility semantics/defaults;
[WAI-ARIA ARIAMixin](https://github.com/w3c/aria/blob/7c5538393f1653df2170e16c5912f1e4ba4bc71b/index.html)
nullable string IDL. The baseline `01bc640a9` differs on 540 of the expanded
545 browser answers. The original 536-answer native negative control failed
its assertion before implementation (signal 6, make exit 2).

## Implementation and verification

The binding stores a branded exotic with a raw-string defaults map and a
GC-traced target wrapper. A private slot on that wrapper keeps the attached
internals object: a traceable collector graph, not native shared ownership or
a process-wide root. Host content attributes, mutation hooks and CE callbacks
are untouched by default setters. ToString completes before a default changes;
receiver/argument roots span conversion callbacks and GC.

Custom-element definitions capture the `internals` disabled-feature bit after
streaming sequence conversion. A failed getter/entry conversion leaves no
definition installed and the existing defining guard unwinds. The attachment
gate reads the existing definition/state and taken construction-stack entry,
which recognizes the upgrade's precustomized window without admitting a
permanently failed or unupgraded element. No custom-element state transition
is changed. The element's wrapper slot records the single attachment.

Attachment resolves the autonomous definition by local name, ignoring a
later `is` content-attribute write. The existing native is_value helper has
a legacy mutable-attribute fallback used by other CE readers; that helper is
not changed or reused for this new gate. Customized built-ins have a different
local name and cannot attach. Adoption into a document without the registry
rejects a first attachment, but a retained internals object's defaults survive.

## Focused verification

On implementation `34a8dc7d6`, `make -j1 suite
SUITE=tests/suites/1605-element-internals-aria-string-defaults.cpp` passes all
545 snapshots. A native weak-target check additionally proves that holding
only internals keeps the target wrapper alive, and dropping both lets the
collector release the hidden host/internals cycle.

`WATCH_STATE=build/bramble1605-state TRY_LOT=build/litebird bash
tools/watch/try.sh tests/computed/1605-internals` reports 545 questions,
main 540 differences, fixed 0; 540 mended, LOST 0. No standard exclusions,
expectation ledgers or floors changed.

The new page also ran against jsdom 31.0.0: 536/545 answers agree. The nine
differences are explicit: an empty `is` option on an autonomous element;
a double read of a custom iterator getter; null/string disabledFeatures
conversion and definition installation; true-Array iterator bypass; and
iterator closing on conversion failure. The implementation follows the
independent Chromium measurements for those, rather than changing expected
answers to fit jsdom. The original Phase 1421 raw-string page remains 238/238
against jsdom.

## Plain regression verification

On implementation `34a8dc7d6`:

- `make -j2 test`: 1,372 native suites pass, plus 114 cross-origin checks with 0 failures.
- Required corpora (`make conformance js-conformance dom-conformance url-conformance xml-conformance wpt`): HTML 1,973/1,973; JS 1,202/1,203 (existing recorded failure); DOM 678/678; URL 1,188/1,188; XML 1,718/1,718; WPT 19,729/20,800 in 507 files, 1,071 listed failures and 0 unlisted. No expectation ledger or floor changed.
- `make diff-trees`: four 1,500-page sets, 0 differences against corrected parse5 8.1.1.
- `PATH="$PWD/build/xml-venv/bin:$PATH" make diff-xml`: 4,000 generated documents, 0 disagreements where Expat/libxml2 agree; 3,000 serializer round trips, 0 losses. lxml lives only in the isolated build/xml-venv.

- After pushing, `make -j1 asan-suite SUITE=tests/suites/1605-element-internals-aria-string-defaults.cpp SUITE_FILES=tests/suites/1605-element-internals-aria-string-defaults.cpp`: exit 0, the 545-snapshot suite and native target-retention/cycle-release checks pass under ASan/UBSan. Engine compilation was serial; only this PR's dedicated suite file was included. No local full sanitizer-unit/deep run.
- After sanitizer completion, with no other heavy process running, `make -j1 fuzz`: exit 0, seven lanes clean. Parser 400 mutations; pipeline 400 runs; XML 1,927 originals plus 600 mutations; media 2,400; CSS color 5,009; Brotli 53 valid/49 cap/6 invalid/2,000 mutations; network 57 curated plus 150 mutations. Zero findings, 4/4 planted network controls caught.
- Suite/doc shape and whitespace checks pass. The short PR run and landing-lot full CI remain the remote gates; only the landing session merges.

## Added-work cost

`build/litebird --run-script tests/computed/1605-internals-cost.js
tests/computed/1605-internals.html` runs three batches of 2,000 operations,
collecting between batches. Two copies of baseline `01bc640a9` and the fixed
code `34a8dc7d6` were timed with no other check running. Medians in ms:

| operation | main copy 1 | main copy 2 | fixed |
| --- | ---: | ---: | ---: |
| internals two string write/reads | 1.640 | 1.915 | 3.785 |
| existing host string write/read | 2.410 | 2.605 | 2.775 |
| existing host array write/read | 5.670 | 5.775 | 5.325 |

The baseline has neither attachment nor defaults and uses an ordinary object
as a stand-in, so this is added API work, not equivalent work or a speedup.
The stand-in varies about 17% between copies; the string control is 7–15%
above the copies while the array control is 6–8% below. Timer quantization,
short loops and this variation preclude a precise performance claim. Default
lookups are hash-map reads, writes convert before storing, and attachment
checks the definition plus its construction stack rather than walking a DOM
tree. No process-global map or lifetime root is added.

## Still open

All omitted ElementInternals members above, semantic accessibility and
platform integration remain in the Phase 1421 task. Nothing here claims that
assistive technology can inspect the defaults, or that host `element.role`
becomes a computed role.
