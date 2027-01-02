# Finding 1788: the image decoder opened files by itself

- **Phase:** [1788](../phases/1788-image-decoder-goes-through-the-kernel-seam.md)
- **Suite:** `tests/suites/1788-image-decoder-goes-through-the-kernel-seam.cpp`
- **Date:** 2026-12-31

## What the engine did

`ImageDecoder::save_png` and `ImageDecoder::decode_file`
(`src/render/ImageDecoder.cpp`) opened their paths with `std::ofstream` and
`std::ifstream` directly. Whatever called them -- the browser's save of a
canvas, a decode of a file a page named -- reached the kernel with every
right the process carries, and nothing between the decoder and the ask could
check it, deny it, or record it. The inventory of step 1 (#1662, re-landed as
#1723) counts what a page run asks of the kernel; the decoder's file asks are
two of the disk calls that measure sees when a page or a save uses it.

## What changed

Both asks go through `litebird::Kernel` (#1749's seam): `write_whole_file`
for the encoded PNG, `read_whole_file` for the bytes to decode. The decoder
is the second file behind the interface; the task's others follow one a pull
request.

## What is still open

The seam holds two files. Until the broker (step 3) keeps it and the sandbox
(step 4) denies with it, the interface records and the engine behaves as it
did -- by design, while the files move onto it.
