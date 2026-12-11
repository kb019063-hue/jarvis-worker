# Finding 1024 — The late meta charset the prescan window never reached was ignored

- **Phase:** [1024 — A late meta charset restarts the parse with its encoding](../phases/1024-a-late-meta-charset-restarts-the-parse-with-its-encoding.md)
- **Task:** [The restart that keeps the script's element and writes](../tasks/1024-a-restart-that-keeps-the-scripts-element-and-writes.md)
- **Date:** 2026-12-10

## Root cause

The engine read a page's encoding once, before the parse: BOM sniff, then the transport label, then §13.2.3.2's prescan of the first 1,024 bytes, then the fallback. Whatever that determination chose was the document's encoding for good — the tree-construction phase had no say. HTML §13.2.6.5 gives it one: when a `<meta>` element is inserted and its attributes name an encoding the document is not already using with a certain confidence, the bytes are re-decoded and the parse restarted with the new text.

So a `<meta charset="windows-1252">` that a long comment pushed past byte 1,024 — outside the prescan window, inside the parse — was invisible: the page decoded as UTF-8, and every byte that is not valid UTF-8 became U+FFFD. The repro page reads `#text: "���"` where the same page with its meta inside the window reads `#text: "äéù"`.

## The fix

The tree builder's meta insertion makes the request (`process_meta_encoding`, through the one meta branch every insertion funnels into), the mapping read from a meta's attributes is the prescan's own (`encoding_from_meta_attributes`), and the caller that holds the raw bytes answers it: `parse_document_bytes` and `JsInterpreter::load_page`'s new source-bytes parameter re-decode and parse once more, with §13.2.3.1's confidence — BOM, transport and prescan are certain and cannot be changed; the fallback is tentative and can; one change per parse.

The request is refused once a script element has been reached, before the meta or after it. Chromium's restart is partial: the script runs once, its element and its `document.write` output survive, the remainder re-decodes. A fresh parse cannot answer that shape — replaying the page would run the script twice and lose what it wrote, which is worse than `main`'s never-restarting parse — so the engine keeps the first parse's tree there, and the partial restart is the follow-up task.

The landing watch's byte-file trial of the first push found two more things the browser answers differently. The query of a link is written in the document's encoding (URL Standard §4.4's "percent-encode after encoding" with the document's encoding as the override, through `parse_url` — a form's action resolves through the same door; an encoding without an encoder, UTF-16 and `replacement`, writes its query in UTF-8, its output encoding; a character the encoding cannot carry is written `&#N;`), and the change-the-encoding rule reads the *last* of a repeated attribute name — `<meta charset="koi8-r" charset="windows-1252">` changes to windows-1252 in the browser — so the token keeps what was written (repeats included) while the element keeps the first of each name. Whether a late meta in the body counts is the standard's rule (it does) and the browser's divergence (it does not, past the prescan window), put to the person to rule on.

## Bite proof

The suite loads the same windows-1252 page as decoded text (three replacement characters, the finding) and with its raw bytes (äéù, `windows-1252`); the header and the prescan keep their authority over a late meta; the first of two late metas wins; the second of two `charset` attributes on one meta wins; a link's query reads `%E4%E9%F9` in the document's encoding; and the script-reached page keeps its first parse whole with the script run exactly once.
