# The restart that keeps the script's element and writes

~~**Still open:** the change-the-encoding restart of Phase 1024
([phase](../phases/1024-a-late-meta-charset-restarts-the-parse-with-its-encoding.md),
[finding](../findings/1024-the-late-meta-charset-the-prescan-window-never-reached-was-ignored.md))
refuses the request once a script element has been reached, because a fresh
parse cannot keep what a script has already executed and written. Chromium 158
answers the shape anyway, as a *partial* restart: the script runs once
(`{"count":1,"same_script":true}`), the script's own element and its
`document.write` output survive the restart (`{"written":true,"text":"äéù"}`),
and only the remainder of the page re-decodes. Matching that needs the
re-decode to begin at the byte the meta ends at and the first parse's tree to
stand — a re-decoder fed a sub-view and a tree that survives a second parse
walking into it, neither of which this engine has today.~~

**Done in Phase 1058** ([phase](../phases/1058-the-change-the-encoding-restart-keeps-what-a-script-has-done.md),
[finding](../findings/1058-the-change-the-encoding-restart-could-not-keep-what-a-script-had-done.md)):
the restart is in place, and no second parse is needed for the tree to stand —
the tree builder asks the byte-holder for the raw bytes re-decoded in the
asked encoding, and where the ask begins is what the browser keeps: a script
that has executed pins what stands (the parse continues on the tail after the
meta — the script runs once, its element and its `document.write` output
stand), and when nothing has, the browser reads the page again from its first
byte (the tree built so far is dropped whole and the parse begins again on the
re-decoded page — the title before a late meta re-decodes with the rest). The
re-decode is deterministic — the transport label keeps its authority, no byte
order mark and no prescan run again — and the swap-input copy keeps the CRLF
normalisation the cursor's offsets count, on a `\r\n` page as on any other.

What the gate costs: a windows-1252 page whose late meta is followed by a
script keeps the transport encoding and the replacement characters, where the
browser re-decodes the tail. The suite pins that this is never worse than the
old behaviour: the script runs exactly once and the first parse's tree stands.

## Files

`src/html/HtmlParser.cpp` (`parse_document_bytes`, the straight-line
two-attempt flow a partial restart would replace with a byte-offset one),
`src/html/HtmlTreeBuilderModes.cpp` (`process_meta_encoding`, whose
script-reached refusal would become the marker of where the restart begins),
`src/js/JsInterpreter.cpp` (`load_page`'s restart loop, which drops the first
tree whole today).

## Described in

Phase 1024, finding 1024; the Chromium 158 probes posted on pull request
#1024.
