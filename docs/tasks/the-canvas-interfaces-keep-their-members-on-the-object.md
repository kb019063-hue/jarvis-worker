# The canvas interfaces keep their members on the object: `CanvasRenderingContext2D.prototype` has 2 own names where the browser has 75, and `CanvasGradient`, `CanvasPattern`, `BroadcastChannel` and `SharedWorker` are not defined

**The canvas interfaces keep their members on the object: `CanvasRenderingContext2D.prototype` has 2 own names where the browser has 75, and `CanvasGradient`, `CanvasPattern`, `BroadcastChannel` and `SharedWorker` are not defined** — **TextMetrics done in Phase 1019** ([phase](docs/phases/1019-a-measured-text-has-the-textmetrics-interface.md), [task](docs/tasks/1009-the-canvas-interfaces-keep-their-members-on-the-object.md))

The full historical survey, Phase 1019 notes and the bounded **Phase 1037**
CanvasGradient completion are recorded in the existing
[task 1009 file](1009-the-canvas-interfaces-keep-their-members-on-the-object.md),
with [Phase 1037 acceptance](../phases/1037-canvas-gradients-have-their-interface.md).
**The event half is done in Phase 1050** ([phase](../phases/1050-the-event-interfaces-keep-their-members.md),
[finding](../findings/1050-two-doors-for-one-value-and-four-missing-names.md)):
`isTrusted` off `Event.prototype`, and `MessageEvent`, `UIEvent` and
`MouseEvent` at 8, 7 and 24 names of the browser's 8, 7 and 26.

**CanvasPattern in Phase 1068** ([phase](../phases/1068-canvas-patterns-have-their-interface.md),
[finding](../findings/1068-patterns-were-plain-objects-with-captured-methods.md))
adds its nonconstructible realm-local interface and shared receiver-checked
`setTransform`, retaining native payload/clone refusal and accepting
DOMMatrix2DInit. A bounded nearest-pattern coordinate fix avoids unsafe integer
narrowing and preserves repeat seams through extreme transforms. Sampling at
exact nearest-neighbour ties was accepted by Lander (7663581200); the
landing return instead requires ordinary nearest-fill cost to recover, with
bounded per-draw checks and guarded extreme-coordinate fallback. NaN scalar and zero-area pattern cases
are guarded by a four-colour pixel probe.

**Pattern factories in Phase 1108** ([phase](../phases/1108-both-contexts-make-patterns.md),
[finding](../findings/1108-the-pattern-factory-was-only-on-html-instances.md))
puts shared receiver-checked `createPattern` methods on both context prototypes,
adds offscreen sources and worker/offscreen factories, and corrects supported
source/repetition conversion, exception ordering and snapshot behavior. The
110-answer browser trial mends 76, with zero LOST; actual PNGs mend 2048 pixels,
with zero LOST. After Lander returned 38 namespace/source losses on a wider
page, repaired source `e44992ec` reproduces that 1985-answer page with 1199
mended, zero LOST, and a 721-answer namespace neighbour with all answers equal.
Unloaded SVG image sources now retain null, and foreign img/canvas names are
rejected before authored conversion. Other members/raster sampling are unchanged.

**Gradient factories in Phase 1117**
([phase](../phases/1117-both-contexts-make-gradients.md),
[finding](../findings/1117-gradient-factories-were-captured-instance-methods.md))
moves createLinearGradient/createRadialGradient/createConicGradient to both
branded context prototypes, with required finite-double conversion, radial
range checks, relevant-realm return identity and bounded large-angle narrowing.
The independent 929-answer page mends 502 with zero LOST; the original wider
752-answer gradient page mends 248 with zero LOST. Actual PNGs mend 4800 pixels
with zero LOST and unchanged instance-door controls. Renderer sampling and
other interface members are not changed; full acceptance is in the phase.

**Shared measurement in Phase 1127**
([phase](../phases/1127-both-contexts-measure-text.md),
[finding](../findings/1127-measure-text-kept-a-captured-context.md))
moves `measureText` to both branded context prototypes, validates the actual
receiver before required DOMString conversion, and returns snapshots in the
receiver's relevant realm without retaining its context. The 151-reading
browser trial mends 38 with zero LOST; all 634 historical metric answers
(including 360 renderer numbers) are unchanged. Actual PNGs mend 12800 pixels
with zero LOST. TextMetrics numbers/getters, text styles and renderer code are
unchanged; other interface members remain open.

**Shared dash snapshots in Phase 1139**
([phase](../phases/1139-both-contexts-return-line-dashes.md),
[finding](../findings/1139-the-dash-reader-kept-a-captured-context.md))
moves `getLineDash` to both branded context prototypes, reads the actual native
receiver and returns fresh independent ordinary arrays in its relevant realm.
The 143-reading browser trial mends 46 with zero LOST; all 30 dash state
readings and four historical neighbour pages are unchanged. Actual PNGs mend
12800 pixels with zero LOST, retaining native dashed-stroke controls. Setter
sequence conversion, finite-overflow admission (the native setter ignores
`[1e40,2]`, unlike Chromium's clamp), offsets and other members including
missing offscreen `reset` remain open; no renderer/state/setter code changes.

**Shared dash setter in Phase 1345**
([phase](../phases/1345-both-contexts-set-line-dashes.md),
[finding](../findings/1345-the-dash-setter-kept-a-captured-context.md))
moves `setLineDash` to both branded context prototypes with Blink sequence
conversion: brand then arity checks, direct length/index reads for true arrays
(length re-read per item, `@@iterator` ignored), the manual iterator protocol
with no `return()` close for other iterables, number-hint item conversion,
silent abandonment of any non-finite or negative double, and float narrowing
saturating at FLT_MAX — closing the setter conversion and finite-overflow
admission Phase 1139 left open. There is no document-lifetime rejection. The
270-reading browser trial mends 192 with zero LOST and zero wrong; Phase 1139's
page now also mends its two `numeric 11` overflow readings, leaving only
`off snapshot survives reset` wrong. `lineDashOffset` semantics, the missing
offscreen `reset` and other members remain open; native dash storage and
stroking are unchanged.

**Shared dash offset in Phase 1359**
([phase](../phases/1359-both-contexts-set-line-dash-offsets.md),
[finding](../findings/1359-the-dash-offset-kept-its-own-accessor.md))
moves `lineDashOffset` to both branded context prototypes as a shared
accessor pair with unrestricted-double conversion: brand checks on both
halves before any conversion, Phase 1345's number-hint item conversion with
this property's prefix, retention of the previous offset on any failure,
non-finite results ignored, and float narrowing saturating at FLT_MAX —
closing the "`lineDashOffset` semantics" Phase 1345 left open. There is no
document-lifetime rejection. The 153-reading browser trial mends 82 with
zero LOST and zero wrong. `globalAlpha`, `direction` and `font` keep the
same own-accessor conversion defects, the missing offscreen `reset` and
other members remain open; native dash storage, save/restore and stroking
are unchanged.

**Shared reset in Phase 1401**
([phase](../phases/1401-both-contexts-reset.md),
[finding](../findings/1401-reset-kept-a-captured-context.md))
moves `reset` to both context prototypes as one shared receiver-checked
method, replacing the HTML-only own installed closure and giving offscreen
contexts the operation Chromium exposes there. The method brand-checks the
actual receiver (`Illegal invocation` in the operation's realm, including
cross-interface receivers), then runs the already-exact native reset:
bitmap, path, clip and transform cleared, state stack discarded, every
drawing-state field restored. A retained removed-frame context still
resets, and no native Realm is captured. The 78-reading browser trial mends
43 with zero LOST and zero wrong, and Phase 1139's long-open
`off snapshot survives reset` reading now matches Chromium. `globalAlpha`,
`direction` and `font` keep the same own-accessor conversion defects and
other members remain open.

**Shared alpha in Phase 1424**
([phase](../phases/1424-both-contexts-global-alpha.md),
[finding](../findings/1424-global-alpha-kept-its-own-accessor.md))
moves `globalAlpha` to both branded context prototypes as a shared
accessor pair with unrestricted-double conversion: brand checks on both
halves before any conversion, Phase 1345's number-hint item conversion with
this property's prefix, retention of the previous alpha on any failure,
non-finite and out-of-range results ignored, and accepted values stored as
doubles for exact readback (`0.1` stays `0.1`, `5e-324` survives) — closing
the "`globalAlpha` semantics" Phases 1359 and 1401 left open. There is no
document-lifetime rejection. The 164-reading browser trial mends 96 with
zero LOST and zero wrong. `direction` and `font` keep the same
own-accessor conversion defects and other members remain open; painting
clamps the stored double as before, so raster output is unchanged.

**Shared direction in Phase 1456**
([phase](../phases/1456-both-contexts-direction.md),
[finding](../findings/1456-direction-kept-its-own-accessor.md))
moves `direction` to both branded context prototypes as a shared
accessor pair with DOMString conversion: brand checks on both halves
before any conversion, the string-hint
`@@toPrimitive`/`toString`/`valueOf` order with this property's prefix,
retention of the previous value on any failure, and only the exact
`"ltr"`/`"rtl"`/`"inherit"` strings assigned — closing the
"`direction` semantics" Phases 1359, 1401 and 1424 left open. There is
no document-lifetime rejection. The 160-reading browser trial mends 60
with zero LOST and zero wrong. `font` keeps the same own-accessor
conversion defects and other members remain open; native storage,
save/restore, `reset` and resize behaviour are unchanged.

**Shared font in Phase 1484**
([phase](../phases/1484-both-contexts-font.md),
[finding](../findings/1484-font-kept-its-own-accessor.md))
moves `font` to both branded context prototypes as a shared
accessor pair with DOMString conversion, and replaces the raw-string
renderer parser with a full CSS shorthand parse and serialise:
brand checks on both halves before any conversion, retention of the
previous font on any failure, any-order-once components with the
oblique/weight/size-keyword/family rules, system fonts, the 10000px
cap, and Chromium's per-owner relative references (connected
computed style, detached 10px with root rem, offscreen percentages
against 0px), resolved lazily by kind — closing the "`font`
semantics" Phases 1359, 1401, 1424 and 1456 left open. After the
owner document is discarded an HTML context's `font` reads the
default and ignores sets while conversions still throw. The
368-reading browser trial mends 239 with zero LOST and zero wrong.
Viewport units, `ch`/`ex`/`lh` and `calc()` sizes, and other members
remain open; native storage holds the serialised form, and
`measureText` and rendering are unchanged.

**Shared save/restore in Phase 1526**
([phase](../phases/1526-both-contexts-save-restore.md),
[finding](../findings/1526-save-and-restore-kept-their-own-closures.md))
completes the pair's move to both branded context prototypes: HTML's
already were prototype methods, and offscreen's move from
per-context closures (keeping their paint-mirror stack, now keyed
off the receiver verbatim — valid ordinary mirrors only, direct
mirror writes on restore, deleted slots capturing the native value),
with brand checks and `Illegal invocation` on both halves and no
argument conversion. A discarded document's HTML pair is inert,
like `font`; offscreen is unaffected — closing the
"`save`/`restore` prototype placement" Phases 1359–1484 left open.
The 99-reading browser trial mends 21 with zero LOST and zero wrong.
Discarded-document state reads, offscreen paint accessors'
placement and other members remain open; native stack behaviour and
rendering are unchanged.

**Shared textAlign/textBaseline in Phase 1544**
([phase](../phases/1544-both-contexts-text-align-baseline.md),
[finding](../findings/1544-text-align-and-text-baseline-kept-their-own-accessors.md))
moves both to both branded context prototypes as shared accessor
pairs with DOMString conversion (the Phase 1456 machinery): brand
checks on both halves before any conversion, the string-hint
`@@toPrimitive`/`toString`/`valueOf` order with each property's
prefix, retention of the previous value on any failure, and only
the exact enum strings assigned. There is no document-lifetime
rejection, like `direction`. The 157-reading browser trial mends 69
with zero LOST and zero wrong. Discarded-document untouched reads,
the `textBaseline: "top"` measure ascent divergence (pre-existing
on main) and other members remain open; native storage,
save/restore, `reset`, resize and `measureText` behaviour are
unchanged.

**Shared smoothing in Phase 1602**
([phase](../phases/1602-both-contexts-canvas-smoothing.md),
[finding](../findings/1602-canvas-smoothing-kept-its-own-accessors.md))
puts `imageSmoothingEnabled` and `imageSmoothingQuality` on both branded
context prototypes. The boolean never coerces objects; quality uses
DOMString conversion with a string hint and only `low`, `medium` and `high`
are accepted. HTML document disposal resets only these two fields; later
setters still work, and offscreen state is independent. Native sampling,
`drawImage` and the other context members are unchanged.

**Shared line style in Phase 1580**
([phase](../phases/1580-both-contexts-line-cap-join-miter.md),
[finding](../findings/1580-line-cap-line-join-and-miter-limit-kept-their-own-accessors.md))
moves `lineCap`, `lineJoin` and `miterLimit` to both branded context
prototypes as shared accessor pairs: DOMString conversion and exact
enum assignment for the two strings, unrestricted-double conversion
with finite-positive admission and saturating float narrowing
(tiny positives underflow to float `0`) for `miterLimit`, brand
checks before conversion on both halves, retention on failure, and
operation-realm errors. There is no document-lifetime rejection,
like `direction`. The 386-reading browser trial mends 213 with zero
LOST and zero wrong. Discarded-document untouched reads and other
members remain open; native storage, save/restore, `reset`, resize
and stroke rendering are unchanged.

**Relative font sizes in Phase 1607**
([phase](../phases/1607-both-contexts-font-relative-units.md),
[finding](../findings/1607-canvas-font-left-viewport-and-calc-sizes-unresolved.md))
closes the "viewport units, `ch`/`ex`/`lh`, `calc()` sizes"
residual Phase 1484 left open: the shorthand now resolves every
viewport variant against the document window, `ch`/`ex`/`cap`/
`ic`/`lh` and their root variants against the determinant
element's (or root's) font — `ex`/`cap` from hinted-bitmap ink
for connected normal-style fonts, raw outline ink for italic,
detached and unset/nonexistent determinants — and typed
`calc()`/`min()`/`max()`/`clamp()` sizes, weights and oblique
angles with CSS arithmetic and saturation. Detached
root-relative units read root metrics captured once per
document (live at the first connected assignment, phantom 16px
if a detached resolution came first), and the lone-monospace
detached scaling extends into calc() (lengths and comparisons
unscaled, pure-percentage results scaled). Weight serialisation
is quarter-floored as Chromium's. The 281-reading browser trial
mends 223 with zero LOST and zero wrong. Hinted-`ex`/`cap` ±1px
at some sizes, the detached-subtree capture corner, unloaded-
iframe viewports and other members remain open; native storage
still holds the serialised form, and rendering is unchanged.

**Shadow members in Phase 1665**
([phase](../phases/1665-both-contexts-shadow-members.md),
[finding](../findings/1665-canvas-shadows-had-no-js-accessors.md))
moves `shadowColor`, `shadowBlur`, `shadowOffsetX` and
`shadowOffsetY` to both branded context prototypes as shared
accessor pairs: brand checks before conversion, DOMString
colour conversion with CSS parse and retain-on-unparseable,
Chromium serialisation (`#rrggbb` opaque, else
`rgba(r, g, b, a)` with shortest round-trip alpha), and
unrestricted-double lengths with non-finite retention (blur
also on negatives) and saturating float narrowing. The legacy
bridge's own accessors are erased on DOM contexts (kept for
the standalone renderer), and a discarded document's fields
reset at discard with no lifetime rejection, like smoothing.
The 114-reading browser trial mends 73 with zero LOST and zero
wrong. Blurred-shadow rasterisation still diverges from
Chromium (pre-existing native painter) and other members
remain open; native storage, save/restore, `reset`, resize
and painting are unchanged.

**Path boundaries in Phase 1154**
([phase](../phases/1154-both-contexts-bound-paths.md),
[finding](../findings/1154-path-boundaries-kept-a-captured-context.md))
moves `beginPath` and `closePath` to both branded context prototypes and acts
on the actual receiver without argument conversion. Native path geometry,
state and rendering are unchanged. The own143-reading browser page mends92
with zero LOST, preserving30 native path/state/raster readings; actual PNGs
mend32000 pixels with zero LOST. A separate removed-frame19-reading control
mends3 and loses3 through the existing realm-shutdown guard (task1111), with
unchanged-main shared `measureText` as control in both interfaces: these cases
require landing-session classification/record before landing. Other members
and native path gaps remain open.

**Shared coordinates in Phase 1169**
([phase](../phases/1169-both-contexts-move-and-line.md),
[finding](../findings/1169-coordinate-operations-kept-a-captured-context.md))
puts `moveTo` and `lineTo` on both branded context prototypes, validates the
actual receiver, and converts two required unrestricted-double coordinates in
order. Native precision/geometry/rendering and the standalone bridge are
unchanged. The own269-reading page mends156 with zero LOST and zero remaining
wrong;92 primitive numeric/state controls are unchanged. A separate17-reading
removed-frame control originally mended7 and lost3. Lander returned it, and
Junco rejected the docs-only response. The source follow-up instead requires
zero losses: numeric operations remain callable after their function realm
ends, while receiver-owned HTML coordinate drawing state is lost at its current
document's disposal/navigation. Conversions still run before the loss check;
OffscreenCanvas is independent, and a traced error prototype preserves the
originating TypeError realm. A new113-question lifetime page and unchanged
17-question control measure the repair without any row waiver. The separate
[retained-HTML-path task](1169-a-removed-frames-html-canvas-keeps-recording-paths.md)
remains open for other operations (`rect` control unchanged); task1111's
generic retained-object faults are not claimed fixed. The broader task and
other operations remain open.

**Still open:** all other context/canvas/Path2D/worker/broadcast/shared-worker
interface members, unsupported pattern source kinds (including video/loaded SVG image),
general pattern-taint handling, singular/noninvertible and non-repeating sampling
behavior, and general matrix/mirror/setter semantics. This task is not closed.

The second #1108 landing trial adds asynchronous source readiness: the
454-reading pla page exposed two losses for no-Window-document images that
main got right accidentally. The bounded factory repair now gives 273 mended,
zero LOST and preserves all earlier wider-page/PNG controls. The original async
page, sentinel-waiting browser harness and native regression are in #1108;
image loading/drawImage and loaded SVG/video remain outside this slice.
