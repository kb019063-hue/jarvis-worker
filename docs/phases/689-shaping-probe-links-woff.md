# Phase 689: the shaping probe links the WOFF decoder it needs

Task: row 73, "The shaping-probe make target omits its WOFF dependencies
(discovered in Phase 684)". Finding 689.

## 1. What was wrong

`make build/shaping-probe` compiles `tools/shaping/probe.cpp` with
`FontRenderer.cpp` and `StringUnicodeTables.cpp` only. `FontRenderer` calls
`decode_woff1` (since Phase 652), so the link failed:

```
FontRenderer.cpp:(.text+0x2794b): undefined reference to `litebird::decode_woff1(...)'
make: *** [Makefile:545: build/shaping-probe] Error 2
```

The target's prerequisites had the same omission: touching
`src/render/WoffDecoder.cpp` or `src/net/Deflate.cpp` did not rebuild it.

## 2. The change

`Makefile`, the `$(BUILD_DIR)/shaping-probe` rule only:

- The link line adds `src/render/WoffDecoder.cpp` and `src/net/Deflate.cpp`,
  which `WoffDecoder.cpp` includes through `Deflate.hpp`.
- The prerequisites add those two sources and the headers
  `include/litebird/render/WoffDecoder.hpp` and `include/litebird/net/Deflate.hpp`.

No other source changes. The probe is not given a stub or a second WOFF
implementation, and it still refuses a font it cannot load.

## 3. Verification

- Before: `rm -f build/shaping-probe && make build/shaping-probe` exits 2 with
  the undefined reference above.
- After, from no `build/shaping-probe`: `make -j2 build/shaping-probe` exits 0.
- Incremental: a second `make build/shaping-probe` reports "up to date", and
  after `touch src/render/WoffDecoder.cpp` it relinks (`make -n` lists the
  compile and link).
- Behaviour: `build/shaping-probe tests/font/652-ahem.woff ltr 41 42` and the
  `-raw.woff` file print the same advances as the TrueType copy
  (`[[35,1000,0,0,0,0],[36,1000,0,0,0,1]]`). A missing font exits 2 with
  `cannot load font`.
- `make shaping-oracle-self-test` passes. The oracle itself needs
  `SHAPING_FONT` and the Python requirements, so it was not run here.

## 4. What is still open

Nothing in this row. The oracle run against a font is left to the environment
that has one (`SHAPING_FONT`), as before.
