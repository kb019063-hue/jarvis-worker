# An 800×600 render PNG writes 1,920,813 bytes

The reftest task named the 1.9 MB cost of stored DEFLATE in an 800×600 PNG,
but no test pinned it. `ImageDecoder::encode_png` writes a filter byte and four
bytes per pixel for every row: 1,920,600 raw bytes. Thirty stored blocks add
150 bytes, the zlib framing adds six, and PNG framing adds 57, for a total of
1,920,813 bytes. The file stays readable and pixel-exact; this finding is a
size contract, not a compression regression claim.

Phase 1308 adds a focused suite that checks the image dimensions, the IDAT
length and stored-block header, and the exact whole-file size. It does not
change the encoder. A future compression improvement can deliberately revise
the expectation alongside its own evidence.
