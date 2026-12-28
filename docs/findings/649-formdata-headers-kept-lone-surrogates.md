# 649. FormData headers retained lone surrogate code units

Phase 488's multipart encoder percent-encoded its four chosen ASCII characters and copied every other byte. JavaScript strings are UTF-16, and the engine's WTF-8 view can preserve an unpaired surrogate as three bytes. When such a value appeared in a FormData field name or a File name, serialization wrote those bytes directly into the `Content-Disposition` header, producing text that was not well-formed UTF-8.

The multipart header encoding step now converts its input to a well-formed JavaScript string before escaping and emitting UTF-8. This keeps valid non-ASCII names as UTF-8 (as observed in Node.js v22.22.3) and converts each unpaired surrogate to U+FFFD. It does not add `filename*=` or change FormData/File storage semantics.

`tests/suites/649-formdata-filename-encoding.cpp` verifies accented and supplementary characters survive, and isolated surrogates in both keys and filenames become U+FFFD. Before the fix the new check failed; afterward `make suite SUITE=tests/suites/649-formdata-filename-encoding.cpp` and its ASan/UBSan run pass **1/1**. See [Phase 649](../phases/649-formdata-headers-are-well-formed-utf8.md).
