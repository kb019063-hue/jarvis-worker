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
it receives the offset the asked bytes begin at in the text being parsed and
the asked encoding's canonical name, and answers the re-decoded text (empty
for "no restart"). `pending_encoding_change` is gone. What the offset is, is
what the browser keeps. A script that has executed pins what stands — its
effects cannot be rebuilt without running it again — so the responder is asked
for the bytes from the asking meta on, and the parse continues on the tail:
the document, its open element stack, its forms and everything a script has
run and written stand; only the text not yet tokenised changes. Nothing has
executed: the browser reads the page again from its first byte — the bytes
read so far are not the same in both encodings, so the title before a late
meta re-decodes with the rest, and with the `replacement` encoding the
document comes out empty — and the responder is asked for the whole page
(offset zero), which the builder parses from the beginning:
`restart_the_parse_from_the_beginning` drops the tree built so far whole and
puts the parse state back to what the first token of a document parse finds —
the modes, the stack of open elements and its parallel indexes (where each
open element sits, which of them bound a scope or is special, how deep each
is), the formatting list, the head and form pointers, the tokenizer's pending
state. The parallel indexes matter: stale ones from the dropped parse had the
adoption agency chase a "furthest block" past the end of the fresh stack, and
the re-parsed page built scrambled. The ask is made at a meta's insertion — a
void element, so the swap lands between tokens — and the fragment parse never
asks, so its loop has no swap.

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
never asks. Then it asks the responder, and what commits depends on what a
script has done. Nothing has executed: the whole page is asked for and the
parse begins again on it, whatever the bytes read so far mean — that is the
standard's "begin again", and nothing has run whose effects a rebuild would
lose. A script has executed — its end tag processed, or the tokens written by
the running script's own `document.write`, which count as script activity
because a page read again would run the writing script a second time: the
re-decode begins at the meta, and the change is kept only where every byte
read up to the meta reads the same in both encodings (the answer says so,
§1); where they do not, the change is refused — the standard's remaining road,
"set the confidence to certain and ignore the new encoding", which is what
the browser answers on those pages. The cannot-change flag, the document's
character set and its certain confidence are written only after a taken
answer, so a refused ask changes nothing and a later meta may still ask.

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
answers now, and a CRLF copy of each answers the same, which is the normalised
compare of §4. The trial page of the return (`enc`, 471 pages as files of
bytes, 28 questions a page, against Chromium 158 and `main`) went from 295
lost to 37: the title and the markup length before a late meta re-decode on
153 pages, the pre-meta paragraphs and the link's query with them, and the
`replacement` pages give the browser's empty document — the rewind is what
those wanted. The 37 that stay are the return's second kind: a meta in the
body after a script, and one written by `document.write`, which the browser
refuses and this engine takes by the family decision of Phase 1024 (a meta
outside the head, where the standard leads and not the browser); the landing
session decides whether the pattern grows. The suite asks both restart
points: the script that runs once with its element and its write standing,
the script whose source re-decodes, the write's placement, the title and the
paragraph before a meta re-decoding when nothing has run, the whole-parse
shape of a re-parsed page (the adoption agency's indexes), and the loads that
keep Phase 1024's answers: no bytes (a fragment's only choice), a certain
confidence, a header's authority, and the first of two late metas winning —
the two-metas page is why the re-decode does not prescan.

### 6. What did not change

Loads without bytes — fragment parses, the html5lib corpus — never ask, and
every conformance score stands. A document that reaches a script with its
prescan- or header-named encoding is certain and refuses every later meta, as
§13.2.6.5 has it. The suite of Phase 1024 keeps its blocks and its answers;
the one block that pinned the script-reached refusal pins the restart now.
