# formData() had no reader, and the round trip had no second half

**Finding 1513** — the reader `/tmp/chrom42/` measured Chromium's shape, and
five probes later, 131 of 132 lines agree.

## What I expected

That the reader would be the writer read backwards, and that the interesting
part would be the header grammar. Row 42 says `formData()` "wants a
`multipart/form-data` reader", as though the serializer one file over were the
model for it.

## What it was

The serializer is no model at all, in three ways.

**The two halves disagree about the boundary's quotes.** The writer puts the
boundary into the content type unquoted. The reader must accept it quoted
(`boundary="bnd"`) *and* unquoted, and of two `boundary` parameters it is the
last one a body is measured against — a body written to the first parses not at
all. A `boundary` with an unterminated quote is not an empty boundary but a
content type with no boundary: Chromium says `Invalid MIME type`, which is a
different sentence from the `Failed to fetch` a body that does not parse gets.
Three sentences, in fact, and the row named none of them:

- no `boundary` parameter in a `multipart/form-data` type → `TypeError: Invalid MIME type`;
- no body at all with a multipart or any non-urlencoded type → the same;
- a body with a boundary that is not where it should be → `TypeError: Failed to fetch`.

Whereas no body *with* a urlencoded type is `[]`, not an error. The engine's
`formData` inherited none of this, because it did not exist.

**A part's text is decoded strictly, and the writer never checks that its own
output survives.** A text part holding a byte that is not UTF-8 fails the
*whole body* — not the one part, not with U+FFFD. Windows-1252 text in a part
is therefore not a FormData at all, which is the opposite of what a lenient
`TextDecoder` would do, and of what the same bytes get in a urlencoded body
(`%FF` → U+FFFD). A byte order mark in a part is *kept* as U+FEFF, so a text
part reads back with one more character than was written if the writer wrote
one — and Phase 649's finding is that the writer does emit BOMs in header
parameters, which is a different place, but the asymmetry is worth naming.

**A file's type is the part's `Content-Type` as written, not as normalised.**
`TEXT/PLAIN` stays upper case, `text / plain` keeps its space, a type with
non-ASCII but valid UTF-8 (`téxt/plain`) becomes the empty string, and a header
line that is not valid UTF-8 is dropped, so the file gets `text/plain` — the
default — rather than the bytes in it. A `File` a script constructs in the same
engine lower-cases its own type and would have said `text/plain` for all four.
So `make_file` could not be reused: `DomFileBindings.cpp` gained
`make_file_from_part`, which is the same File with a type the browser does not
normalise. This was the last of the six defects the probes found and the only
one that needed a new function rather than a patch.

Two more, smaller: a `Content-Disposition` whose type is `Form-Data` or
`FORM-DATA` is not a form-data part (the disposition *type* compares
case-sensitively, while its *parameter names* do not — `NAME="a"` is a name),
and `filename*=utf-8''a.txt` with no plain `filename` is not a file at all but
a string part named `f` with the body as its value.

## What the probes were worth

Four rounds of them, and the ordering matters: round 1 (39 cases) caught the
shape, round 2 (32) caught the urlencoded half including `%FF` → U+FFFD, rounds
3 and 4 (25 and 20) caught the seven defects above that a "reasonable"
implementation gets wrong — strict UTF-8, BOM, verbatim file type, the
disposition type's case, unquoted vs quoted boundary, transport padding, and
`filename*`. A fifth (15 cases) checked the paths no page-shaped corpus has:
a `ReadableStream` body, a `Blob` body, 200 parts, 1000 urlencoded pairs, a
duplicated `boundary` parameter (the last wins — the reader's first attempt
returned the first and the probe caught it), and data ending in a bare CR.

The one line that still differs is the sentence for a body read twice:
`Body is unusable: Body has already been read.` where Chromium says
`Failed to execute 'formData' on 'Response': body stream already read`. That is
the engine's sentence for all five Body members and is not this row's to
change; the suite holds the error's name for it and nothing more.

## What is still open

- The streaming row under 42 itself: a body is sent and received whole, and a
  stream is a view of the finished bytes. `formData()` reads the whole body, so
  a large upload parses in one go — linear, but with no backpressure and no
  early exit on a bad part.
- The `body stream already read` wording, for all six readers at once.
- A multipart body that arrives over the network rather than from a page. The
  corpus is a page, so the round trip measured is the engine's own serializer
  read by the engine's own reader; a server's echo is not measured.
