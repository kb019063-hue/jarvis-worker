# Web Platform Tests for WebAssembly

The tests browsers share for the JavaScript interface of WebAssembly and for
its Web interface (`compileStreaming`, `instantiateStreaming`): 46 test files of
`wasm/jsapi` and `wasm/webapi`, and what they include, copied unchanged from
[web-platform-tests](https://github.com/web-platform-tests/wpt) at
`f2b7b7add021b5f40e30c65dd348135058996249` (14 November 2026), the commit
`tests/wpt` is from. `tests/wpt/README.md` says how a test is run; the runner and
the form of `MANIFEST.txt` and `expected-failures.txt` are the same.

```bash
make wasm-conformance                                             # this and tests/wasm-spec
python3 tools/conformance/run_wpt.py --suite tests/wpt-wasm       # this alone
```

It is a directory of its own so that work on it and work on `tests/wpt` do not
change the same lines. What the instructions themselves do is
`tests/wasm-spec`'s to say.

## The failures that are listed

| Reason | Subtests | What it means |
| :--- | ---: | :--- |
| `no-resizable-memory` | 7 | `Memory.prototype.toFixedLengthBuffer` and `toResizableBuffer`, newer than WebAssembly 2.0 |
| `needs-server` | 6 | the test wants web-platform-tests' own server: `?pipe=header(...)`, or the names of its hosts put into a `.sub.js` |
| `no-shared-memory` | 5 | `shared: true`, from the threads proposal |
| `no-streams` | 4 | there is no `ReadableStream` in the engine |
| `no-response-blob` | 4 | `Response` has no `blob()` |
| `no-response-body-state` | 4 | the body of a `Response` can be read any number of times; the second reading should be refused |
| `no-proxy` | 3 | the test builds a `Proxy`; when the engine has one, take these lines out |

## What was left out

- `*.tentative.*`, `esm-integration/`, `jspi/`, `js-string/`, `exception/`,
  `tag/`, `function/`: proposals after 2.0, none of which the engine has.
- `idlharness`: it needs `/resources/idlharness.js` and the IDL files.
- `functions/entry*.html`: they open windows and wait, which the runner cannot answer.
- `contenttype`, `status`, `origin`: their answers come from the server, and
  without it a subtest passes or fails by accident. The suite
  `tests/suites/1368-*.cpp` checks the content type and the status instead.
- `historical`: it asks about IndexedDB.
- `wasm/core`: see the last paragraph of `tests/wasm-spec/README.md`.
