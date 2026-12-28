# Phase 1208: The faces a host holds are tried in one order

`src/render/FontRenderer.cpp`'s font discovery, [finding 1208](../findings/1208-the-first-sans-the-walk-met.md).

## What was wrong

`discover_font_files` walks the system font directories and stops the moment it
has as many paths as its limit:

```cpp
out.push_back(it->path().string());
if (out.size() >= limit) return out;   // ...and std::sort below is never reached
```

Then it sorts — but only on a host that ran out of fonts before it ran out of
limit. On a host holding more faces than the limit, the answer is the first
`limit` paths a `readdir` happened to hand over, in `readdir`'s order. Two
machines with the same font packages then disagree about which faces they have
and in what order they are tried.

That order is load-bearing. `register_font_file` decides what each generic name
means from the first family it meets:

```cpp
} else if (key.find("sans") != std::string::npos) {
    if (m_generic_sans == kNoFamily) m_generic_sans = id_of_key;
```

So `sans-serif` is DejaVu Sans on a runner whose walk reaches `dejavu/` first
and Liberation Sans or Noto Sans on one whose walk does not — and a line laid
out at 20px normal on the second. That is what the landing session traced on
18 December (board #219, 20:07:33Z): a lot's whole run died in
`1198-line-height-normal-is-the-fonts-own-metrics`, which pins DejaVu's metrics
at 19px, on a runner where the font order had nothing to do with the pull
request under test.

## The second thing the walk did

The roots it walks nest on purpose — `/usr/share/fonts` for a host that keeps
its faces directly there, `/usr/share/fonts/truetype` for one that keeps them a
directory deeper — so every face under `truetype/` arrives **twice**. The old
walk's early return usually hid that, because it stopped before the outer root
was reached; the fallback list on this machine still showed it plainly: eight
entries, four distinct faces.

```
[0] /usr/share/fonts/truetype/dejavu/DejaVuSansMono-Bold.ttf
[1] /usr/share/fonts/truetype/dejavu/DejaVuSansMono-Bold.ttf
[2] /usr/share/fonts/truetype/dejavu/DejaVuSansMono.ttf
...
```

Half the `kMaxFallbackFaces` budget was spent on faces already in the list.

## What changed

- **`ordered_face_paths`**, a function of the header now, so the question the
  walk cannot be asked can be asked: it sorts by path, removes a path that
  arrives twice, and cuts to `limit` **after** the sort. The cut is the same
  number as before — 64 — and now it means "the first 64 faces in one order"
  rather than "whichever 64 the host reached first".
- **`discover_font_files`** collects every `.ttf` it finds and hands the whole
  list to it. Nothing is parsed during the walk, and a host with a thousand
  faces costs a thousand `stat`s once, at construction, which is what the walk
  already cost until it hit its limit.
- **No engine layout code, no rendering code, no suite other than this phase's
  own.** The fallback list a host builds is now a list of distinct faces in a
  fixed order.

## What it was measured with

```
make test                        # All 1087 engine test suites passed
                                 # (1086 before this phase's suite, the cross-origin suite 114/114)
make suite SUITE=tests/suites/1208-a-host-offers-the-same-faces-in-the-same-order.cpp
                                 # PASSED
python3 tools/ci/check_docs.py   # 0 failure(s); AGENTS.md 79,595 / 80,000
python3 tools/ci/check_numbers.py, check_suites.py   # clean
```

The suite pins the three things the bug got wrong: with 80 paths handed over
backwards and a limit of 64, the 64 kept are `f000..f063` (the first 64 in
order, not the first 64 the walk met); a path that arrives twice is one face;
and the fallbacks the renderer built on this host are in order, once each, and
cut to the cap.

## What is still open

Nothing this phase found is left undone. The generic-name judgement itself is
unchanged: `sans-serif` is still "the first family registered whose name
contains `sans` and not `mono`", which is a judgement about a host, not a
defect — what was wrong was that the same host could make it two ways.
