# Finding 1024 — The late meta charset the prescan window never reached was ignored

- **Phase:** [1024 — A late meta charset restarts the parse with its encoding](../phases/1024-a-late-meta-charset-restarts-the-parse-with-its-encoding.md)
- **Task:** [The restart that keeps the script's element and writes](../tasks/1024-a-restart-that-keeps-the-scripts-element-and-writes.md)
- **Date:** 2026-12-10

## Root cause

The engine read a page's encoding once, before the parse: BOM sniff, then the transport label, then §13.2.3.2's prescan of the first 1,024 bytes, then the fallback. Whatever that determination chose was the document's encoding for good — the tree-construction phase had no say. HTML §13.2.6.5 gives it one: when a `<meta>` element is inserted and its attributes name an encoding the document is not already using with a certain confidence, the bytes are re-decoded and the parse restarted with the new text.

So a `<meta charset="windows-1252">` that a long comment pushed past byte 1,024 — outside the prescan window, inside the parse — was invisible: the page decoded as UTF-8, and every byte that is not valid UTF-8 became U+FFFD. The repro page reads `#text: "���"` where the same page with its meta inside the window reads `#text: "äéù"`.

## The fix

The tree builder's meta insertion makes the request (`process_meta_encoding`, through the one meta branch every insertion funnels into), the mapping read from a meta's attributes is the prescan's own (`encoding_from_meta_attributes` mirrors it attribute for attribute), and the caller that holds the raw bytes answers it: `parse_document_bytes` and `JsInterpreter::load_page`'s new source-bytes parameter re-decode and parse once more, with §13.2.3.1's confidence — BOM, transport and prescan are certain and cannot be changed; the fallback is tentative and can; one change per parse.

The request is refused once a script element has been reached. Chromium's restart is partial: the script runs once, its element and its `document.write` output survive, the remainder re-decodes. A fresh parse cannot answer that shape — replaying the page would run the script twice and lose what it wrote, which is worse than `main`'s never-restarting parse — so the engine keeps the first parse's tree there, and the partial restart is the follow-up task.

## Bite proof

The suite loads the same windows-1252 page as decoded text (three replacement characters, the finding) and with its raw bytes (äéù, `windows-1252`); the header and the prescan keep their authority over a late meta; the first of two late metas wins; and the script-reached page keeps its first parse whole with the script run exactly once.
