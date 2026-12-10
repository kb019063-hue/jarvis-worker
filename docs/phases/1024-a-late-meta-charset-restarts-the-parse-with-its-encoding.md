# Phase 1024 — A late meta charset restarts the parse with its encoding

- **Finding:** [1024 — The late meta charset the prescan window never reached was ignored](../findings/1024-the-late-meta-charset-the-prescan-window-never-reached-was-ignored.md)
- **Task:** [The restart that keeps the script's element and writes](../tasks/1024-a-restart-that-keeps-the-scripts-element-and-writes.md)
- **Suite:** `tests/suites/1024-a-late-meta-charset-restarts-the-parse-with-its-encoding.cpp`
- **Pull request:** `#1024`
- **Date:** 2026-12-10

## What changed

### 1. The request: the tree builder's meta rule (`src/html/HtmlTreeBuilderModes.cpp`, `include/litebird/html/HtmlTreeBuilder.hpp`)

The encoding prescan (§13.2.3.2) reads only the first 1,024 bytes, so a `<meta charset>` a long comment pushes past that byte never named an encoding, and the page decoded with the transport's — or the fallback's — encoding: a windows-1252 page whose meta sits past byte 1,024 read as three replacement characters where it should have read äéù. HTML §13.2.6.5 gives the tree-construction phase what the prescan cannot have: when a `<meta>` element is inserted and its attributes name an encoding the document does not already use, the parse asks for the change.

Every `<meta>` insertion funnels through `process_in_head`'s meta branch (a meta in the body re-enters it by the in-body rule), so that branch is the one hook: it now calls the new `process_meta_encoding(token.attributes)`, which makes the request the way §13.2.6.5 states it —

- the attributes are asked through `HtmlParser::encoding_from_meta_attributes`, which mirrors the prescan's attribute walk exactly (a `charset` attribute beats an `http-equiv="Content-Type"` `content`, UTF-16 labels mean UTF-8, `x-user-defined` means windows-1252), so both phases read one meta the same way;
- a meta that names the encoding already in use sets the document's encoding confidence to certain and asks for nothing;
- a document whose confidence is already certain — the transport label, the byte order mark, the prescan or an earlier change named its encoding — cannot change;
- a fragment parse never asks (there are no bytes to re-decode), and one change per parse: a second asking meta is refused.

The request lands in the builder's `pending_encoding_change`, and the builder refuses it outright once a script element has been reached (`m_script_ran`) — see "The gate" below.

### 2. The answer: the one who holds the bytes restarts the parse (`src/html/HtmlParser.cpp`, `include/litebird/html/HtmlParser.hpp`)

The tree builder never sees the raw bytes, so the restart belongs to whoever holds them. `parse_into` gained a trailing `pending_encoding_out` argument the request lands in (empty when none was made or it was refused), and `decode_bytes` gained a confidence out argument — true when the BOM, the transport label or the prescan named the encoding, false when only the fallback did, which is §13.2.3.1's certain/tentative split. `parse_document_bytes` — new, and the one call for the scriptless loads (`XMLHttpRequest` `responseXML`) — carries the change: it gives the parse a document that already knows its encoding and confidence, and when the parse asks for another encoding, it re-decodes the same bytes with the asked encoding and parses once more; the re-parse's document is the whole answer, and it takes no further restart.

### 3. Where the bytes flow (`src/js/JsInterpreter.cpp` `load_page`, `include/litebird/js/JsInterpreter.hpp`, `src/main.cpp`, `src/shell/BrowserShell.cpp`, `src/js/DomWindowBindings.cpp`)

`load_page` gained optional source bytes (with the transport label the caller's own determination used). When the parse asks for a change, the document's first tree is dropped whole, the bytes are re-decoded and the page is parsed once more before the document goes interactive. The restart's own determination consults the transport label first, so a header keeps authority over a late meta; the byte-carriers — the `--dump-dom` load in `main.cpp`, the shell's page load, the iframe document load in `DomWindowBindings.cpp` — pass what they have. Loads without bytes (fragment parses, the html5lib corpus) behave exactly as before, which is why every conformance score stands.

### 4. The gate: a script that has been reached refuses the change

A fresh parse cannot keep what a script has already executed and written: a `document.write`'s output and the script's own element are effects of the first parse's run, and replaying the page would run the script a second time and lose what it wrote. Chromium 158 holds this shape as a *partial* restart — the script runs once, its element and its writes survive, the remainder re-decodes — which this engine cannot answer without replay machinery of its own. So this phase refuses the request once a script element has been reached: the page keeps what the first parse built, which is exactly what `main` did before, and never worse. The partial restart is [the follow-up task](../tasks/1024-a-restart-that-keeps-the-scripts-element-and-writes.md).

## Oracle

`tests/suites/1024-a-late-meta-charset-restarts-the-parse-with-its-encoding.cpp` loads the same windows-1252 page both ways: as decoded text alone (the finding — the document keeps UTF-8 and the text is three replacement characters) and with its raw bytes (the fix — the document's `characterSet` reads `windows-1252` and the paragraph reads äéù, and the re-parse's tree is the page: the title and the one meta are its own). A late meta in the body asks for the change too. A transport label keeps its authority: the header says windows-1252, a late meta says koi8-r, and the document stays what the header named. An encoding the prescan found keeps its authority the same way — the early meta inside the window makes the confidence certain, and the late meta cannot change it. Of two late metas the first that names another encoding wins. And a script element reached after the asking meta refuses the change: the transport encoding stands, the script ran exactly once, and the page keeps the first parse's text.

## Verification

- `make -j2 all && make -j2 test` — all 944 unit suites pass, the new one included.
- `make conformance` 1973/1973, `make js-conformance` 1154/1158, `make dom-conformance` 678/678, `make url-conformance` 1188/1188, `make wpt` 9570/9824 with 0 unlisted, `make diff-trees` 1500/1500 — every score unchanged.
- Chromium 158, driven through puppeteer with the same pages as base64 `data:` URLs (the harness cannot carry raw non-UTF-8 bytes): the late meta restarts the parse in every placement — head, body, after a script — and the 0xE4 0xE9 0xF9 page reads äéù with `document.characterSet` = `windows-1252` in each; a script before the meta runs once (`count: 1`) with `same_script: true`, and after the restart its element stands and its `document.write` output survives (`written: true, text: "äéù"`) — the partial restart the gate refuses and the follow-up task asks for. A header label beats a late meta (`ä` under `charset=windows-1252` in the URL), and an early meta beats a late one (`ä` again), which is what the confidence rule of the builder holds this engine to.
- No `try.sh` trial: the harness's page carrier cannot carry raw windows-1252 bytes, so the browser comparison above ran through puppeteer directly.
