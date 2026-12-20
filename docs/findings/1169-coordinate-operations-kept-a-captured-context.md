# Finding 1169: coordinate operations kept a captured context

## What was wrong

The renderer's per-context bridge exposed `moveTo` and `lineTo` as own captured
closures. Neither context prototype had the operations. Borrowing targeted the
captured context, accepted unrelated receivers, and did not apply WebIDL's
ordered numeric conversion. Missing arguments were ignored; `undefined` was
read as zero rather than NaN; object/array and symbol conversion did not follow
JavaScript ToNumber. This is the bounded coordinate-operation slice of ROADMAP
Wave 1 Canvas 2D completion, not a geometry/precision/raster change.

## What changed

Phase 1169 puts shared length-two nonconstructible operations on both branded
context prototypes. They validate the actual receiver, require two arguments,
convert x and y left-to-right using ToNumber, then invoke the unchanged native
move/line method with the same float storage. CanvasPath's coordinates are
unrestricted doubles: both are converted before the native operation ignores
non-finites. Extra arguments are not converted. DOM association removes only
the corresponding two own legacy closures; the standalone bridge is unchanged.

## Verification

```
make -j2 suite SUITE=tests/suites/1169-both-contexts-move-and-line.cpp
PYTHONPATH=build/python python3 tests/canvas/check_1169.py \
  --main build/1169/pm/litebird --candidate build/litebird
```

On baseline `b6d455b` against Chromium 158, source `68fd1d6` fixes **156 of
269 readings, zero LOST, zero remaining wrong**. The suite is red on unchanged
main at its first shared-operation assertion and green with this source. The
phase records full normal, pixel, cost and focused sanitizer acceptance as it
completes, with exact commands and measured trees.

## Source follow-up after the second return

Junco's [return7795474377](https://github.com/kb019063-hue/jarvis-worker/pull/1169#issuecomment-7795474377)
rejects the documentation-only head: the three losses must be repaired, not
carried by a task row. The follow-up does so:

- Shared numeric operations are realm-independent native methods: they retain
  no raw Realm/interpreter pointer and remain callable after frame disposal.
  A traced captured TypeError prototype preserves their originating error realm
  even after GC. A ToNumber overload selects that prototype for engine-created
  conversion errors, without catching/replacing an authored exception or
  changing the conversion algorithm. Existing callers keep the original API.
- HTML coordinate drawing uses weak receiver-owned loss state notified at
  document disposal/navigation. The current canvas owner document is checked
  then, so adoption before disposal preserves drawing and adoption afterwards
  cannot revive it. OffscreenCanvas is independent. Loss is consulted **after**
  both IDL conversions, so even a removed HTML context still checks branding,
  arity and conversions and propagates authored exceptions correctly.
- No native geometry/float/raster routine, other path operation, broad
  make_function guard or general retained-realm behavior is changed. The weak
  registry keeps neither native contexts nor JS objects/documents alive.

Freshly rebuilt current main **`311889eed`** versus the merged follow-up
**`c3c53528c`** gives ordinary 269 questions **156 mended, 0 LOST, 0 wrong**,
the unchanged original 17 questions **7 mended, 0 LOST** (only two unchanged
`measureText` faults), and the new 113 questions **89 mended, 0 LOST, 0 wrong**.
These check saved/live-local methods, attached/windowless/removed HTML and
offscreen contexts, removal during conversion, adoption ordering, error realms
and authored exception identity. The broad retained-path task remains open for
the unchanged three-question `rect` control (one baseline HTML difference),
measured separately without exempting any coordinate loss. All six historical
maps and seven actual PNG controls pass, including the unchanged native numeric
band; 1066 engine suites + 114 cross-origin checks and all normal gates pass.
The canonical post-push own ASan/UBSan suite passes (after the first compiler
OOM was recovered by precompiling one object alone with identical flags).
Exclusive seven-lane sanitizer fuzz has zero findings and 4/4 planted controls
caught; strict 78 + 41 pages have zero pixel differences/errors. Isolated
17-rotation main/copy/candidate costs are 0.158004747 / 0.168850385 /
0.184086355 s for 160000 pairs (+16.507%, copy +6.864%) and 0.364179200 /
0.370556167 / 0.375545287 s for 16000 strokes (+3.121%, copy +1.751%); 35140 KiB
median RSS in all cells, checksums agree. The phase records commands, build
recovery and control variation; this is no optimization or zero-overhead claim.

## Reconciliation on `e310ba64` after `#1182` and `#1178`

After Junco's trial hold on `2d14567` ([7819938208](https://github.com/kb019063-hue/jarvis-worker/pull/1169#issuecomment-7819938208),
**8 mended, 0 LOST**), lot run `50169287165` failed
`1169-both-contexts-move-and-line.cpp:69` alongside `#1182` (`ca163bc`), which
keeps detached frame realms alive without calling `shutdown_realm` when an
`iframe` disconnects ([7823753463](https://github.com/kb019063-hue/jarvis-worker/pull/1169#issuecomment-7823753463)).
Merged onto `origin/main` **`e310ba64`** in **`8d1083040`**, `DomBindings.cpp`
`hook_connected` now runs `discard_disconnected_frame_documents` when
`!connected` before `note_connected` clears `iframe` `content_document()`,
marking removed and nested-removed `iframe` HTML canvases lost while keeping
`#1182`'s detached frame realm and accessors live, and `DomHtmlBindings.cpp`
emits Chromium 158 / `#1178`'s exact `"Illegal invocation"` and missing-argument
`TypeError` strings. Against clean `e310ba64`, `check_1169.py` passes with
ordinary `269` (`156 mended, 0 LOST, 0 wrong`), removed-frame `17` (`7 mended,
0 LOST, 0 wrong` — all **17/17** now match Chromium 158 with `#1182`'s
`measureText` fix), coordinate-lifetime `113` (`89 mended, 0 LOST, 0 wrong`),
all six historical maps unchanged, and all seven PNGs `480000/480000` exact;
all `1075` suites + `114` cross-origin checks, conformance gates, strict
`78 + 41` render diffs (`0` differ), post-push canonical `asan-suite`, 7-lane
ASan/UBSan `fuzz` (`0` findings, `4/4` planted controls), and fresh 17-rotation
`cost_1169.py` (`0.182250980 / 0.181953141 / 0.215338175 s` pairs,
`0.339700117 / 0.353696072 / 0.340845009 s` strokes, `35288 KiB` RSS) pass.

## Historical lifecycle losses in the first two heads

The separate removed-frame page has **17 readings, 7 mended, 3 LOST**. Two
are saved offscreen coordinate operations stopping at the existing shared
`make_function` dead-realm guard; saved `measureText` shows that fault on
unchanged main in both interfaces. The third is live-local HTML drawing after
frame removal: the new prototype door acts on a retained native context where
Chromium no longer records geometry. Main already shows that fault through
saved own move/line calls (its probes true where Chromium's are false).

These are **two mechanisms**, not three instances of the same guard.
They now have explicit task destinations, not just a generic lifecycle caveat:

| Mechanism / lost readings | Main control in the same committed generator | Open task |
|---|---|---|
| Saved offscreen `moveTo` and `lineTo` stop at the unchanged dead-realm operation guard: `off saved move path` and `off saved line path`, browser/main true, candidate false | `off removed measure control` on unchanged main: undefined, browser object; `html removed measure control` is the second interface control. Both are pre-existing, not losses. | [1111: a removed frame's retained objects lose their operations](../tasks/1111-a-removed-frames-document-loses-its-accessors.md), existing row/root, two newly exposed cases; no duplicate guard row |
| A live-local operation changes retained native HTML path state: `html local path`, browser/main false, candidate true | `html saved move path` and `html saved line path` on unchanged main: true, browser false; native `isPointInStroke` measures recording through saved own closures | [1169: a removed frame's retained HTML canvas keeps recording paths](../tasks/1169-a-removed-frames-html-canvas-keeps-recording-paths.md), distinct new task/row, one newly exposed case |

On 17 December at 03:04 UTC Lander independently reproduced **all 17 lines**
on current main `ad47f922` with exact head `f8cc3362`, confirmed **7 mended,
3 LOST**, and returned it for a fix or explicit lifecycle rows/findings.
The full comparison and return are comments
[7793544702](https://github.com/kb019063-hue/jarvis-worker/pull/1169#issuecomment-7793544702)
and [7793541177](https://github.com/kb019063-hue/jarvis-worker/pull/1169#issuecomment-7793541177).
The follow-up is documentation only: no production or test bytes changed.

That docs-only request was rejected by the second return. These historical
task destinations do not waive any of the three losses: the source follow-up
above must instead pass a fresh zero-loss trial. Previous Phase 1139/1154
decisions grant no permission for a loss in this head.
Native precision/geometry/raster, other coordinate operations and Path2D's
separate bindings, save/restore/reset and the broader interface task remain
open and unchanged.
