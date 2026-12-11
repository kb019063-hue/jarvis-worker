# Phase 1058 — The change-the-encoding restart keeps what a script has done

- **Finding:** [1058 — The change-the-encoding restart could not keep what a script had done](../findings/1058-the-change-the-encoding-restart-could-not-keep-what-a-script-had-done.md)
- **Task:** [The restart that keeps the script's element and writes](../tasks/1024-a-restart-that-keeps-the-scripts-element-and-writes.md)
- **Suite:** `tests/suites/1058-the-encoding-restart-keeps-what-a-script-has-done.cpp`
- **Pull request:** `#1058`
- **Date:** 2026-12-11

## What changed

### 1. The restart is a responder, not a second parse (`include/litebird/html/HtmlTreeBuilder.hpp`, `src/html/HtmlTreeBuilder.cpp`)

Phase 1024 restarted by re-decoding the whole page and parsing it again, which
cannot keep what a script has executed and written, so the builder refused the
change once a script element had been reached. The restart is in place now:
the builder carries `EncodingRestart`, a responder the byte-holder installs —
it receives the offset just past the asking meta in the text being parsed and
the asked encoding's canonical name, and answers the remainder as re-decoded
text (empty for "no restart"). `pending_encoding_change` is gone. The parse
loop checks, after every token, whether a meta's ask was answered, and when it
was, swaps the tokenizer's remaining input for the answer and continues the
same parse: the document, its open element stack, its forms and everything a
script has run and written stand; only the text not yet tokenised changes. The
ask is made at a meta's insertion — a void element, so the swap lands between
tokens — and the fragment parse never asks, so its loop has no swap.

### 2. The swap-input setter copies what it is given (`include/litebird/html/HtmlTokenizer.hpp`, `src/html/HtmlTokenizer.cpp`)

`set_input_after_encoding_change` always copies its input into the tokenizer's
own storage with the input preprocessing's CRLF normalisation, resets the
cursor to zero, the content model to data and the text-tag buffer, and never
aliases the caller's view. The first build aliased it, and the parse loop's
`clear()` on its scratch string wrote libstdc++'s NUL terminator over the
first byte of the aliased buffer: the remainder began `\0script>`, the rest of
the head parsed as text, and the page lost its script to a terminator byte
(see the finding). A `cursor()` accessor reports the offset the responder
asked with.

### 3. The meta's rule asks, and commits only when the answer comes (`src/html/HtmlTreeBuilderModes.cpp`)

`process_meta_encoding` runs §13.2.6.5's order: a meta that names the encoding
in use sets the confidence to certain and asks for nothing; a document whose
confidence is certain — the transport label, the byte order mark, the prescan
or an earlier change named its encoding — cannot change; a fragment parse
never asks. Then it asks the responder, and the change commits only when the
answer is not empty: the cannot-change flag, the document's character set and
its certain confidence are all written after the answer, so a load with no
bytes to re-decode keeps its encoding and its tentative confidence, and a meta
whose bytes cannot be placed leaves the field to a later meta. The
script-reached refusal of Phase 1024 is deleted — the in-place restart is the
answer it stood for.

### 4. The byte-holder answers with a deterministic re-decode (`src/html/HtmlParser.cpp`, `include/litebird/html/HtmlParser.hpp`, `src/js/JsInterpreter.cpp`)

`parse_into` takes the responder instead of a pending-encoding out-parameter,
and `parse_document_bytes` is one parse: it installs a responder that calls
the new `redecode_remainder`, which places the offset in the raw bytes and
answers the re-decoded tail. Placement is a binary search on the decoded
length walked both ways, bounded, with equality the only arbiter — and every
string in the compare is normalised the way the tokenizer normalises, so the
cursor's count matches the bytes on a CRLF page. The tail's encoding is
deterministic: the transport label keeps the authority §13.2.3.1's order gives
it (a header keeps the tail under its own encoding, and the ask is refused
then), the pending encoding otherwise, and no byte order mark and no prescan
run again — a re-run prescan let a second late meta inside the remainder
decide what the tree builder had already decided, and a re-run BOM sniff is
mid-stream text. `load_page`'s drop-tree restart loop is deleted; its
responder is the same `redecode_remainder` over the bytes it holds, so the
page's first tree — scripts, writes and all — is the only tree it ever has.

### 5. What the browser answers, the engine answers

The two probe pages of the task (Chromium 158): a windows-1252 page whose
late meta sits behind a script that increments a counter, sets an attribute
and writes markup — the script runs once (`windows-1252:1` in the counter,
`data-ran="yes"`), the written `<b id=w>` stands, and the tail re-decodes
(`äéù`, no replacement characters); a page whose script sits after the meta —
the script's source reaches it re-decoded, it runs once, and the element
stands in the head with the tail's text right behind it. The engine gives both
answers now, and a CRLF copy of the first page answers the same, which is the
normalised compare of §4. The suite asks both shapes, the write's placement,
and the loads that keep Phase 1024's answers: no bytes (a fragment's only
choice), a certain confidence, a header's authority, and the first of two late
metas winning — the two-metas page is why the re-decode does not prescan.

### 6. What did not change

Loads without bytes — fragment parses, the html5lib corpus — never ask, and
every conformance score stands. A document that reaches a script with its
prescan- or header-named encoding is certain and refuses every later meta, as
§13.2.6.5 has it. The suite of Phase 1024 keeps its blocks and its answers;
the one block that pinned the script-reached refusal pins the restart now.
