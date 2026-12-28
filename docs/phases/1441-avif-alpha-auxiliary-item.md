# Phase 1441 — an AVIF's alpha auxiliary item reaches the pixels

Agent: Corncrake. Finding 1441. Roadmap: **Wave 1 item 4, Image codecs** —
"AVIF still pictures read alpha and orientation", taken as its **alpha half**;
`irot`/`imir`/`clap` are another open pull request's piece and are not read
here. Base `5b755339…`, carried on `bfffbc926…`.

## What was wrong

An AVIF still decoded to a fully opaque picture while everything around it
was verified: `AvifContainer` read the primary item byte-exact (Phase 172),
`make verify-avif` graded it (Phase 218) and the AV1 intra decoder produced
real pixels (Phase 745) — but the container had parsed `auxC` and `iref` as
boxes and thrown the answers away. The alpha auxiliary image — a second
`av01` item whose `auxC` names an alpha URN and whose `iref` box of type
`auxl` points at the primary (ISO/IEC 23000-22 §2.3.2.1, MIAF §7.3.6.3) —
was never connected to the picture, so every transparent pixel painted its
underlying colour at full opacity. `tools/media_check.cpp` had no way to
report an alpha item, the corpus held no alpha fixture, and the oracle's
independent parser could not see one either.

## Contract and implementation

The alpha item is found by **relationship, not position**: every item whose
`auxC` names one of the three URNs the references accept
(`urn:mpeg:mpegB:cicp:systems:auxiliary:alpha`, `urn:mpeg:avc:2015:auxid:1`,
`urn:mpeg:hevc:2015:auxid:1`) and which an `auxl` reference points *from*
toward the primary is an alpha; the first one wins. `iref` version 0 (16-bit
ids) and version 1 (32-bit ids) are both read; other reference types
(`thmb`, `cdsc`, …) are walked past. The refusals:

- a malformed `auxC` (too short to hold its version word) or an `iref`
  entry that runs out of bytes is **Malformed** — it may be the very alpha
  the file is about, so it is not read as "no auxiliary type";
- an alpha whose item is not `av01`, or that declares no `ispe`, is
  **Unsupported** with its reason;
- an alpha whose `ispe` differs from the primary's is **Unsupported** —
  upsampling is not read here;
- an alpha whose bytes are nowhere (empty `iloc` extent) is **Malformed**.

The alpha payload is decoded by the same `Av1IntraDecoder::decode_still` the
primary goes through — usually monochrome, which that decoder already
handles — and its luma lands in the pixels' alpha channel as **straight**
alpha (the `prem` box is not read; premultiplied files keep their reason).
The composited picture is the engine's usual `0xAARRGGBB`. A decoded alpha
that comes back another size than the picture is a file that lied: no pixels.

`tools/media_check.cpp --probe-avif` now answers `alpha_id`,
`alpha_aux_type`, `alpha_ispe` and `alpha_payload_bytes`, and the oracle
cross-checks all four against its independent parser.

## The fixtures, and why they are spliced

`tools/conformance/make_avif_fixtures.py` builds the three `alpha_*`
fixtures the corpus gained (checker 16x16, ramp 32x20, ring 18x18). Each is
a real libavif container — written by the `pillow-avif-plugin` wheel, which
stores alpha exactly as the format says — with one splice: the primary
item's coded colour stream is replaced by the same picture coded by
ImageMagick's libavif, and only `iloc`'s extents, the mdat size and the
colour item's `av1C` are rewritten, all in place. The splice exists because
of two measured facts, both recorded honestly here:

1. **A decoder defect this pull request does not fix.** The engine's
   `Av1EntropyDecoder::finish()` (`src/render/Av1EntropyDecoder.cpp`, the
   trailing-bit check) is stricter than dav1d: it refuses colour streams the
   pillow wheel's libavif writes at several speed settings ("AV1 symbol
   decoder trailing-bit check failed"), while dav1d — and therefore libheif
   and every honest reader — accepts them. That is an observed defect of the
   decoder, to be fixed by a pull request of its own; this phase routes
   around it (speed 10 streams, where measured, decode) instead of changing
   the check inside a fixture pull request.
2. **Two honest decoders disagree on hard 4:2:0 chroma.** On hard-edged
   colour and steep synthetic gradients the engine's reconstruction and
   libheif's drift apart (measured up to 33 on the worst channel at 20x14,
   65 on a hard-edged checker; 2–6 on gentle gradients of the same shapes),
   because their chroma upsampling conventions part ways exactly where the
   chroma planes carry edges. The fixture patterns are therefore chosen so
   that honest decoders agree: gentle colour gradients, and hard edges only
   in the alpha — which is monochrome, carries no chroma, and so has no
   convention to disagree about. The alpha channel itself matched libheif's
   sample for sample on every fixture.

Ground truth is libheif's decode of the spliced file (straight 8-bit RGBA),
zlib-compressed into the corpus. ImageMagick is **not** a reference for
these entries — its AVIF delegate answers an opaque alpha plane — so the
fixtures carry `alpha: true` and the oracle's live ImageMagick cross-check
skips them.

## Verification

`make verify-avif`: **12/12 pictures PASS** against libheif (9 committed,
three of them the alpha fixtures; 3 live libheif encodings), 12/12 container
checks, **9/9 refusals** (the eight of Phase 218 plus the new
`unsupported_alpha_ispe_mismatch`), 200 deterministic fuzz mutations
crash-free. `tests/suites/1441-avif-alpha-auxiliary-item.cpp` embeds
`alpha_checker_16x16` and grades the compositing (exact alpha, gradient
within the corpus tolerance), the opaque answer of a foreign URN, the
refusal of a short `auxC`, the opaque answer of a severed `auxl`, and the
refusal of a non-`av01` alpha and of an alpha whose bytes are nowhere.
`make -j2 asan-suite SUITE=tests/suites/1441-avif-alpha-auxiliary-item.cpp`
runs the same suite under ASan.
