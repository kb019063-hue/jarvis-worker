# Phase 649 — FormData headers are well-formed UTF-8

Phase 488 percent-encoded four ASCII characters in multipart field names and filenames, then copied all other bytes unchanged into `Content-Disposition`. That was safe for well-formed text, but `JsString` can expose an unpaired UTF-16 surrogate through its WTF-8 view. A `FormData` key or `File.name` containing a lone surrogate therefore put an invalid UTF-8 encoding of that surrogate on the wire. Node.js v22.22.3 replaces those halves with U+FFFD; valid non-ASCII characters are emitted as UTF-8 bytes, not as `filename*=`.

`multipart_encode_name` now first calls `JsString(raw).to_well_formed().str()`, so adjacent surrogate halves form their scalar value and isolated halves become U+FFFD in valid UTF-8. It then preserves the existing escaping of percent, quote, carriage return and line feed. This applies uniformly to field names and filenames; valid non-ASCII text remains UTF-8 and no `filename*=` parameter is added. The change is limited to serialization and does not alter stored FormData keys or File names.

`tests/suites/649-formdata-filename-encoding.cpp` covers `café`, `résumé-😀.txt`, and a lone surrogate in both a FormData key and a File name. The case failed before the change, when the multipart headers contained the surrogate bytes, and passes after scalar-value conversion.

## Verification

- `make suite SUITE=tests/suites/649-formdata-filename-encoding.cpp`: **1/1**.
- `make -j2 asan-suite SUITE=tests/suites/649-formdata-filename-encoding.cpp`: **1/1**, ASan/UBSan.
- `make suite SUITE=tests/suites/488-formdata-bodies-are-multipart.cpp`: **1/1**.
- `python3 tools/conformance/verify_formdata_body.py`: fetch and XHR loopback POSTs pass; `Content-Length` and multipart bodies agree.
- `make test`: **669 engine suites**, plus **114/114** cross-origin checks.
- `make conformance`: **1973/1973**; `make js-conformance`: **1153/1158**.
- `make dom-conformance`: **678/678**; `make url-conformance`: **1188/1188**; `make xml-conformance`: **1718/1718**.
- `make wpt`: **9570/9824**, 254 listed failures, **0 unlisted**.
- `make diff-trees`: 1500 generated trees agree with corrected parse5 in each of four modes; `make diff-xml`: 3958/4000 differential documents agree with both Expat and libxml2, with 3000/3000 round trips.
- `make fuzz`: 400 mutation cases, 400 pipeline cases, 600 XML mutations, 2400 image mutations, 5009 CSS Color inputs and 2000 Brotli mutations; **0 findings/crashes**.
- `python3 tools/ci/check_suites.py`, `python3 tools/ci/check_docs.py`, and `git diff --check`: pass.

## Still open

Streaming `ReadableStream` bodies and multipart bodies for HTML form navigation remain separate work. The previously noted empty-name `File` behavior (`filename="blob"`) was not re-audited here.
