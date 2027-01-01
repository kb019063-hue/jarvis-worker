# The image decoder goes through the kernel seam

## What was wrong

`ImageDecoder::save_png` truncated and wrote its path with a `std::ofstream`,
and `ImageDecoder::decode_file` read its path with a `std::ifstream` -- the
second file of the task that asked the kernel for the user's disk directly
(`Storage.cpp` went behind the interface in #1749). Nothing between the
decoder and the ask could check it, deny it, or record it.

## What changed

Both asks go through the seam of #1749 now: `save_png` encodes the PNG and
hands the whole bytes to `kernel().write_whole_file`, `decode_file` takes the
whole bytes from `kernel().read_whole_file` and decodes them. The answers are
what the streams were: a failed write is false, a failed read decodes to
nothing. `src/render/ImageDecoder.cpp` has no `fstream` left.

## How it was verified

`make -j2 all && make test` -- every suite passes, among them
`tests/suites/1788-image-decoder-goes-through-the-kernel-seam.cpp`: with a
recording backend in the seam, `save_png` writes to a path whose directory
does not exist (the bytes can only have gone through the seam, and they
begin with the PNG magic), the carried bytes decode back to the image that
was saved, `decode_file` answers from the backend's bytes while the file is
still not there, a read of nothing decodes to nothing, and with the default
backend back the PNG still round-trips through the real disk, pixel for
pixel.

## Still open

The rest of step 2 (`FontRenderer.cpp`, held by an open pull request today;
`ResourceLoader.cpp`, `WebBrowserServer.cpp`, the connects, the OpenSSL
`dlopen`), then the broker over the socket pair (step 3), the seccomp filter
and Landlock round the renderer (step 4), a process for each site (step 5).
The single-suite sanitizer run, `make -j2 asan-suite
SUITE=tests/suites/1788-image-decoder-goes-through-the-kernel-seam.cpp`, is
CI's to make after the push.
