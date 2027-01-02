CXX ?= g++
CXXFLAGS ?= -std=c++20 -O2 -Wall -Wextra -Iinclude -MMD -MP
BUILD_DIR ?= build

## -fno-var-tracking: with -g and optimisation GCC works out, for a
## debugger, where every variable lives at every instruction. Under the
## sanitizers that one pass was more than half of the compile time of the
## two files it was measured on here: 54 seconds of src/layout/LayoutBox.cpp
## against 22 without it, 87 of src/css/StyleResolver.cpp against 37 (24
## November 2026, g++ 12, one core). In CI, where the whole engine was
## compiled without it once (run 45471158220), a job's build took 2.3 to
## 3.0 seconds for each object it had to compile, against 3.5 and 4.3 in
## the two lots measured with it (other objects, so the two are not the
## same work). Nothing a sanitizer reports comes from the pass: a report
## names functions, files and lines, and those stay. A debugger on this
## build may say "optimized out" of a variable where it used to show it.
ASAN_FLAGS = -std=c++20 -O1 -g -fno-var-tracking -Wall -Wextra -Iinclude -MMD -MP \
             -fsanitize=address,undefined -fno-omit-frame-pointer

SRCS = src/common/Color.cpp \
       src/common/TerminalText.cpp \
       src/dom/Node.cpp \
       src/dom/Selector.cpp \
       src/dom/FormState.cpp \
       src/dom/Document.cpp \
       src/dom/ImportMap.cpp \
       src/dom/Comment.cpp \
      src/dom/ShadowRoot.cpp \
      src/dom/AccessibleRole.cpp \
      src/dom/CustomElementRegistry.cpp \
       src/dom/IntersectionObserver.cpp \
       src/dom/ResizeObserver.cpp \
       src/dom/History.cpp \
       src/html/HtmlTokenizer.cpp \
       src/html/HtmlParser.cpp \
       src/html/TreeDump.cpp \
       src/html/EntityTable.cpp \
       src/html/HtmlTreeBuilder.cpp \
       src/html/HtmlTreeBuilderModes.cpp \
       src/xml/XmlParser.cpp \
       src/xml/XmlTools.cpp \
       src/xml/XmlDom.cpp \
       src/css/CssParser.cpp \
       src/css/DocumentStyles.cpp \
       src/css/StyleResolver.cpp \
       src/layout/LayoutBox.cpp \
       src/layout/LayoutTree.cpp \
       src/layout/FloatTableLayout.cpp \
       src/render/PaintCommand.cpp \
       src/render/AnimatedImage.cpp \
       src/render/ImageDecoder.cpp \
       src/render/AvifContainer.cpp \
       src/render/Mp4Container.cpp \
       src/render/OggContainer.cpp \
       src/render/WebmContainer.cpp \
       src/render/Mp3Container.cpp \
       src/render/MpegTsContainer.cpp \
       src/render/MpegPsContainer.cpp \
       src/render/Av1CdfTables.cpp \
       src/render/Av1EntropyDecoder.cpp \
       src/render/Av1TileEntropyDecoder.cpp \
       src/render/Av1Decoder.cpp \
       src/render/Av1SpecTables.cpp \
       src/render/Av1IntraDecoder.cpp \
       src/render/FontRenderer.cpp \
       src/render/WoffDecoder.cpp \
       src/render/Woff2Decoder.cpp \
       src/render/JpegDecoder.cpp \
       src/render/GifDecoder.cpp \
       src/render/Vp8Decoder.cpp src/render/Vp8Tables.cpp src/render/WebPDecoder.cpp \
       src/render/Canvas2D.cpp \
       src/render/MediaAudioCodecs.cpp \
       src/render/WebGL.cpp \
       src/render/SvgRenderer.cpp \
       src/render/TerminalRenderer.cpp \
       src/render/TerminalWidthTables.cpp \
       src/render/TerminalGraphemeTables.cpp \
       src/render/GraphemeBounds.cpp \
       src/render/WordBounds.cpp \
       src/render/SentenceBounds.cpp \
       src/render/IndicConjunctTables.cpp \
       src/render/BitmapRenderer.cpp \
       src/render/ImageFilter.cpp \
       src/kernel/Kernel.cpp \
       src/js/JsValue.cpp \
       src/js/BigInt.cpp \
       src/js/JsString.cpp \
       src/js/JsLexer.cpp \
       src/js/JsParser.cpp \
       src/js/Bytecode.cpp \
       src/js/BytecodeCompiler.cpp \
       src/js/Heap.cpp \
       src/js/VM.cpp \
       src/js/JsInterpreter.cpp \
       src/js/TypedArray.cpp \
       src/js/TextCodec.cpp \
       src/js/BuiltinsWebAssembly.cpp \
       src/wasm/WasmModule.cpp \
       src/wasm/WasmInstance.cpp \
       src/js/JsEval.cpp \
       src/js/JsOps.cpp \
       src/js/BuiltinsObject.cpp \
       src/js/BuiltinsArray.cpp \
       src/js/BuiltinsIterator.cpp \
       src/js/BuiltinsString.cpp \
       src/js/StringUnicodeTables.cpp \
       src/js/BuiltinsNumber.cpp \
       src/js/BuiltinsBigInt.cpp \
       src/js/BuiltinsCollections.cpp \
       src/js/BuiltinsProxy.cpp \
       src/js/BuiltinsJson.cpp \
       src/js/BuiltinsRegExp.cpp \
       src/js/BuiltinsIntl.cpp \
       src/js/RegExpUnicodeTables.cpp \
       src/js/BuiltinsDate.cpp \
       src/js/BuiltinsStreams.cpp \
       src/js/BuiltinsWeakRef.cpp \
       src/js/Json.cpp \
       src/js/Promise.cpp \
       src/js/Storage.cpp \
       src/js/EventLoop.cpp \
       src/js/CacheStorage.cpp \
       src/js/IndexedDb.cpp \
       src/js/Worker.cpp \
       src/js/ServiceWorker.cpp \
       src/js/DomWebrtcBindings.cpp \
       src/js/DomBindings.cpp \
       src/js/DomEventBindings.cpp \
       src/js/DomNodeBindings.cpp \
       src/js/DomCollectionBindings.cpp \
       src/js/DomElementBindings.cpp \
       src/js/DomStyleBindings.cpp \
       src/js/DomDocumentBindings.cpp \
       src/js/DomTraversalBindings.cpp \
       src/js/DomHtmlBindings.cpp \
       src/js/DomMediaBindings.cpp \
       src/js/DomFormBindings.cpp \
       src/js/DomFileBindings.cpp \
       src/js/DomCryptoBindings.cpp \
       src/js/DomUrlBindings.cpp \
       src/js/DomObserverBindings.cpp \
       src/js/DomWindowBindings.cpp \
       src/js/Generator.cpp \
       src/net/ResourceLoader.cpp \
       src/net/Brotli.cpp \
       src/net/BrotliTables.cpp \
       src/net/Deflate.cpp \
       src/net/UrlParser.cpp \
       src/net/DataUrl.cpp \
       src/net/ObjectUrl.cpp \
       src/net/TextEncoding.cpp \
       src/net/TextEncodingTables.cpp \
       src/net/Idna.cpp \
       src/net/IdnaTables.cpp \
       src/net/Fetch.cpp \
       src/net/WebSocket.cpp \
       src/net/AbortController.cpp \
       src/net/ContentSecurityPolicy.cpp \
       src/shell/BrowserShell.cpp \
       src/shell/WebBrowserServer.cpp \
       src/text/Bidi.cpp \
       src/text/BidiTables.cpp

OBJS = $(SRCS:src/%.cpp=$(BUILD_DIR)/%.o)

TARGET = $(BUILD_DIR)/litebird
TEST_TARGET = $(BUILD_DIR)/test_suite
CROSS_ORIGIN_TARGET = $(BUILD_DIR)/cross_origin_test
MEDIA_CHECK_TARGET = $(BUILD_DIR)/media_check
COLOR_CHECK_TARGET = $(BUILD_DIR)/color_check
BROTLI_CHECK_TARGET = $(BUILD_DIR)/brotli_check
BIDI_CHECK_TARGET = $(BUILD_DIR)/bidi_check
SENTENCE_CHECK_TARGET = $(BUILD_DIR)/sentence_check
CONFORMANCE = python3 tools/conformance/run_tree_construction.py
JS_CONFORMANCE = python3 tools/conformance/run_js_conformance.py
DOM_CONFORMANCE = python3 tools/conformance/run_dom_conformance.py
XML_CONFORMANCE = python3 tools/conformance/run_xml_conformance.py
WPT = python3 tools/conformance/run_wpt.py
# Documents of the W3C XML suite that must be read as the suite says: every
# one that applies to a parser of this kind (tests/xml/README.md says which).
XML_FLOOR ?= 1718
# Subtests of the web-platform-tests in tests/wpt that must pass. Each of the
# others is listed with its reason in tests/wpt/expected-failures.txt; the
# runner also fails on one that fails and is not listed.
WPT_FLOOR ?= 20336
# The same corpus in the sanitizer build is a second measurement, the way
# JS_ASAN_FLOOR is a second floor beside the JS one: under ASan the runner
# reports 20,712 subtests rather than 20,856 — a page whose first `promise_test`
# never settles names fewer of its neighbours at the sanitizer lane's 600 s wall
# clock — and it passes 20,281 of them where Release passes 20,328, the
# difference being the timing-sensitive tests a slower build was already
# losing. The figure is CI's, from run 53077084922 (1 January 2027, on main
# 01681e5b8 with the floors raised past any count so the failure's annotations
# carried the summary line, the job log being on a host a sandbox cannot
# reach): it read 20,281, and the floor below is 35 under it. A sandbox is not
# run for `make asan-wpt`, as `make asan` is not (AGENTS.md, "What done
# means"). Leave 35 subtests of runner headroom.
WPT_ASAN_FLOOR ?= 20246
# How many lines of `expected-failures.txt` the sanitizer lane may not name.
# A listed line the run never reports is a stale line and `make wpt` fails on it,
# because that is the run the listing is written from; the sanitizer lane reads
# the same file at a 600 s file limit, and a page whose first `promise_test`
# never settles spends that whole limit inside the one test, so it never reaches
# the neighbours the sixty-second run names. The state measured for this bound
# is CI's sanitizer lane on 1 January 2027 (run 53077084922): 91 listed lines
# unnamed at that clock, all of them `dom/events`, with the lane's own totals
# (20,281 of 20,712, 431 listed subtests named) — it is the clock that moves
# the set, not the sanitizer, and the score is measurable here in nine minutes
# while the memory errors are not. Phase 1525 measured the same 91 lines on a
# Release binary at this clock, on the then-copy. The bound is above the
# figure with room for a slower runner — 120 is 29 lines over 91, the room
# this bound has always kept over the larger of its two figures: it is a
# ceiling on a listing that rots, not a target,
# and `make wpt` is still where a stale line is actually caught. Raise it only
# with the two files beside it said: `python3 tools/conformance/run_wpt.py
# --timeout 600 --max-absent-listing 0` prints them by name.
WPT_ASAN_ABSENT ?= 120
# Days a pinned copy of the tests may go unsaid before `make wpt` says so:
# the head of tests/wpt/MANIFEST.txt carries the commit and its date, and
# nothing else here notices a copy that is right and old at once (Phase
# 1357 found one a week older than the standard it was measured against).
WPT_PIN_AGE ?= 60
# The same clock on the second vendored copy: the head of
# tests/wpt-reftests/MANIFEST.txt carries its pin's date (written by
# tools/reftests/vendor.py), and `make reftests` fails past this many days
# for the reason Phase 1357 found on the first copy.
REFTTESTS_PIN_AGE ?= 60
# Generated documents for `make diff-xml`, and trees for its round trip; the
# sanitizer build runs fewer of each.
XML_DIFF_COUNT ?= 4000
XML_ROUNDTRIP_COUNT ?= 3000
XML_ASAN_DIFF_COUNT ?= 1000
XML_ASAN_ROUNDTRIP_COUNT ?= 1000
# URL cases that must pass (tests/url). The UTS #46 host handling makes all
# of them pass.
URL_FLOOR ?= 1188
# Cases that must pass in the sanitizer build. One below what the sanitizer build
# scores: a sanitizer build's stack frames are too large for one deep-recursion
# case that the normal build passes. With Phases 37, 43, 44, 45, 55, 59, and 60
# together, 1019 of 1034 pass under ASan and 1020 in Release (which is what
# the CI floor requires). Leave one case of runner headroom. Phase 63 added
# iteration.dat: 65 of its 78 cases pass, under ASan as in Release. Phase 65
# added eval.dat (37 cases, all passing) and fixed two cases construct.dat
# recorded as failing, so 1122 of 1149 pass under ASan and 1123 in Release.
# Phase 81 made `delete a[1]` leave a hole, which is what arrays.dat's *delete
# leaves a hole* had always expected: 1 more, so leave one case of headroom
# under 1129 (one deep-recursion case passes in Release and not under ASan).
# The corpus has since grown to 1,203 cases in 30 files, and the deep-recursion
# case passes under ASan too: CI run 53077084922 (1 January 2027) read 1,203
# of 1,203 in the sanitizer build, as Release reads here, so the floor is one
# case under today's count — measured against today's corpus, not December's
# 1,149.
JS_ASAN_FLOOR ?= 1202
# The DOM corpus must pass whole in the sanitizer build: none of its cases
# is about depth.
DOM_ASAN_FLOOR ?= 678

# The string type stands alone, so its stress tests can be built without the
# rest of the engine and run under sanitizers the whole engine cannot use yet.
STRING_STRESS_SRCS = src/js/JsString.cpp tests/js_string_stress_main.cpp
STRING_STRESS_FLAGS = -std=c++20 -O1 -g -Wall -Wextra -Iinclude -fno-omit-frame-pointer

# How many results of the string grid may differ from Node's. Phase 55 removed
# the 24 \p{L} RegExp mismatches (95 -> 71); Phase 60 landed Unicode 17.0
# normalization, full/locale case mapping, and CLDR 48 root collation, bringing
# all 50,580 results to 0 diffs against Node.js.
STRING_DIFF_CEILING ?= 0

# Random pages at the parser's nesting limit, on top of the fixed deep pages:
# how many `make deep` runs, and how many the sanitizer build runs. The
# sanitizer build also nests its pages less deep (see asan-deep).
DEEP_RANDOM ?= 300
DEEP_ASAN_RANDOM ?= 150
DEEP_ASAN_DEPTH ?= 10000

.PHONY: all clean test test-in-stretches run conformance js-conformance test262 dom-conformance url-conformance xml-conformance wpt diff-strings verify-regexp verify-string-unicode diff-trees diff-xml fuzz fuzz-media verify-media verify-avif fuzz-color verify-color verify-svg-ctm verify-brotli fuzz-brotli fuzz-network verify-gc-stress verify-gc-stress-full gc-oracle deep asan asan-core asan-deep tsan bench bench-floats bench-collections bench-styles check-numbers metrics metrics-suites bench-css bench-attributes bench-tokenizer-attributes bench-surrogates bench-js-core bench-pages verify-promise-iterators verify-collection-iterators security-fetch security-https security-worker security-websocket check-suites help check-srcs

all: $(TARGET)

## Compare query/fragment-only resolution with Node's URL implementation.
.PHONY: verify-relative-navigation
.PHONY: verify-bytecode
verify-relative-navigation: $(BUILD_DIR)/relative_navigation_fixture
	@python3 tools/conformance/verify_relative_navigation.py --binary $(BUILD_DIR)/relative_navigation_fixture

## Compare path-bearing URL references against Node's URL implementation.
.PHONY: verify-path-resolution
verify-path-resolution: $(BUILD_DIR)/relative_navigation_fixture
	@python3 tools/conformance/verify_path_resolution.py --binary $(BUILD_DIR)/relative_navigation_fixture

$(BUILD_DIR)/relative_navigation_fixture: $(OBJS) tools/conformance/relative_navigation_fixture.cpp
	$(CXX) $(CXXFLAGS) $(OBJS) tools/conformance/relative_navigation_fixture.cpp -o $@

## Compare TextDecoder and TextEncoder with Node, case by case.
.PHONY: verify-text-codec
verify-text-codec: $(TARGET)
	@python3 tools/conformance/verify_text_codec.py $(TARGET)

## Compare Intl.Segmenter's three granularities with Node, string by string: the
## sentence rules' real text (the UAX #29 cases themselves are
## `make sentence-conformance`), and the word and grapheme boundaries the change
## must not move. Two word rows are listed in the tool (ICU's dictionary words).
.PHONY: verify-intl-segmenter
verify-intl-segmenter: $(TARGET)
	@python3 tools/conformance/verify_intl_segmenter.py $(TARGET)

## The rows of "Open tasks" that Phase 1201 verified are done: one question a
## row, and the answer Node v22.22.3 gives it. `--node` asks Node too.
verify-done-rows: $(TARGET)
	@python3 tools/conformance/verify_done_rows.py --binary $(TARGET)

## The test262 runner's own reading of a file: line terminators, and the
## `includes:` block of a test written with CR alone. No engine, no suite.
.PHONY: test262-runner-self-test
test262-runner-self-test:
	@python3 tools/conformance/test_run_test262_reader.py

## Compare the bytecode VM's answer with the tree-walker's, case by case.
.PHONY: verify-bytecode
verify-bytecode: $(BUILD_DIR)/bytecode_probe $(BUILD_DIR)/bytecode_super_test
	@$(BUILD_DIR)/bytecode_super_test
	@python3 tools/conformance/test_bytecode_probe.py $(BUILD_DIR)/bytecode_probe
	@python3 tools/conformance/verify_bytecode_agreement.py $(BUILD_DIR)/bytecode_probe

$(BUILD_DIR)/bytecode_probe: $(OBJS) tools/conformance/bytecode_probe.cpp
	$(CXX) $(CXXFLAGS) $(OBJS) tools/conformance/bytecode_probe.cpp -o $@

$(BUILD_DIR)/bytecode_super_test: $(OBJS) tools/conformance/bytecode_super_test.cpp
	$(CXX) $(CXXFLAGS) $(OBJS) tools/conformance/bytecode_super_test.cpp -o $@

## The original offline driver, for rechecking exposed holdout-02 tasks.
$(BUILD_DIR)/holdout_02_driver: $(OBJS) tools/real_pages/holdout-02/drive.cpp
	$(CXX) $(CXXFLAGS) $(OBJS) tools/real_pages/holdout-02/drive.cpp -o $@

## Check untrusted shell labels without writing attack bytes to a terminal.
.PHONY: verify-terminal-shell-safety
verify-terminal-shell-safety: $(TARGET)
	@python3 tools/conformance/verify_terminal_shell_safety.py --binary $(TARGET)

## Check unhandled worker diagnostics without printing attack bytes.
.PHONY: verify-worker-terminal-safety
verify-worker-terminal-safety: $(TARGET)
	@python3 tools/security/verify_worker_error_terminal.py --binary $(TARGET)

## Check uncaught JS diagnostics without printing attack bytes.
.PHONY: verify-js-error-terminal-safety
verify-js-error-terminal-safety: $(TARGET)
	@python3 tools/security/verify_js_error_terminal.py --binary $(TARGET)

## Check CLI file and navigation error output without displaying attack bytes.
.PHONY: verify-cli-error-terminal-safety
verify-cli-error-terminal-safety: $(TARGET)
	@python3 tools/security/verify_cli_error_terminal.py --binary $(TARGET)

## Check XML parser and decoding diagnostics without displaying attack bytes.
.PHONY: verify-xml-diagnostic-terminal-safety
verify-xml-diagnostic-terminal-safety: $(TARGET)
	@python3 tools/security/verify_xml_diagnostic_terminal.py --binary $(TARGET)

## Check that a page's own text cannot command the terminal through a dump.
.PHONY: verify-page-text-terminal-safety
verify-page-text-terminal-safety: $(TARGET)
	@python3 tools/security/verify_page_text_terminal.py --binary $(TARGET)

## Check CSS/paint dumps and the shared UTF-8 terminal boundary.
.PHONY: verify-css-paint-terminal-safety
verify-css-paint-terminal-safety: $(TARGET) $(BUILD_DIR)/terminal_text_probe
	@python3 tools/security/verify_css_paint_terminal.py --binary $(TARGET) --probe $(BUILD_DIR)/terminal_text_probe

## Capture console attacks without displaying them on a terminal.
.PHONY: verify-console-terminal-safety
verify-console-terminal-safety: $(TARGET)
	@python3 tools/security/verify_console_terminal.py --binary $(TARGET)

## Capture bytecode dump and compiler-diagnostic attacks safely.
.PHONY: verify-bytecode-terminal-safety
verify-bytecode-terminal-safety: $(TARGET)
	@python3 tools/security/verify_bytecode_terminal.py --binary $(TARGET)

## Capture REPL results and CLI echo attacks safely.
.PHONY: verify-cli-echo-terminal-safety
verify-cli-echo-terminal-safety: $(TARGET)
	@python3 tools/security/verify_cli_echo_terminal.py --binary $(TARGET)

## Capture page-controlled layout dump attacks without displaying them.
.PHONY: verify-layout-terminal-safety
verify-layout-terminal-safety: $(TARGET)
	@python3 tools/security/verify_layout_terminal.py --binary $(TARGET)

$(BUILD_DIR)/terminal_text_probe: tools/security/terminal_text_probe.cpp $(BUILD_DIR)/common/TerminalText.o
	$(CXX) $(CXXFLAGS) $^ -o $@

$(BUILD_DIR)/%.o: src/%.cpp
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) -c $< -o $@

$(TARGET): $(OBJS) $(BUILD_DIR)/main.o
	@mkdir -p $(BUILD_DIR)
	$(CXX) $(CXXFLAGS) $^ -o $@
	@echo "\033[1;32mBuild complete: $(TARGET)\033[0m"

$(BUILD_DIR)/main.o: src/main.cpp
	@mkdir -p $(BUILD_DIR)
	$(CXX) $(CXXFLAGS) -c $< -o $@

-include $(OBJS:.o=.d) $(BUILD_DIR)/main.d

## The suites that are files of their own (tests/suites/README.md). A new suite
## is one new file there and no line anywhere else, so that no two pull requests
## change the same place for it. tests/test_suite.cpp reads them through a list
## that is written here from the names of the files: for each a namespace named
## after the file, and inside it the file. The list is written at every build
## and replaced only when it would say something else, so a build with nothing
## new compiles nothing, and a file that was added, removed or renamed is seen.
SUITE_FILES := $(sort $(wildcard tests/suites/*.cpp))
SUITE_LIST := $(BUILD_DIR)/suite_files.inc

.PHONY: FORCE
FORCE:

$(SUITE_LIST): FORCE
	@mkdir -p $(BUILD_DIR)
	@{ echo '// Written by the Makefile from the names in tests/suites/. Not kept in git.'; \
	   for f in $(SUITE_FILES); do \
	     n=$$(basename "$$f" .cpp | tr -c 'A-Za-z0-9\n' '_'); \
	     printf 'namespace suite_%s {\n#include "%s"\n}\n' "$$n" "$$f"; \
	   done; } > $@.new
	@cmp -s $@.new $@ && rm -f $@.new || mv $@.new $@

## The suites are one translation unit: tests/test_suite.cpp and, through
## the list above, every file of tests/suites/, 43,000 lines in all. One
## compiler took 64 seconds for it here at -O2 and takes 147 in the
## sanitizer build in CI, which is most of `make test` after any change.
## It is compiled to an object of its own and linked afterwards. Until 24
## November 2026 one command did both with the engine's objects on its
## line, so it could only begin when the last of them was there; now
## `make -j` compiles it beside the engine (`make -j2 test` from nothing is
## the longer of the two, not their sum). ccache is told to leave this one
## alone: nearly every change adds a suite or touches a header it includes,
## so the object would be kept and almost never asked for again, in a cache
## that is full of the engine's.
##
## In the plain build the suites are compiled without optimisation
## ($(TEST_OPT)): 21 seconds here on 25 November 2026 where -O2 had taken 64
## the day before, and the 462 suites then ran for 51 seconds where they had
## run for 44, because what a suite spends its time in is the engine, whose
## objects are compiled as they always were. That is half a minute less of
## every `make test` here, and in CI the step went from 86 to 106 seconds
## to 65 (run 45544470867), which made "Build & unit tests" 2.1 minutes
## where it had been 2.6 to 3.0. A build with a sanitizer keeps the
## optimisation its own flags name: its suites are several times slower
## already, and some fifty places in them measure time.
##
## With a sanitizer this one compiler is not started on a machine with less
## than 8 GB (tools/ci/enough_memory.sh), unless TEST_OPT names `-g0`. It
## reads every suite there is, 3.4 MB of them. Measured on 30 November 2026
## in a sandbox (3.9 GB, no swap), 634 suites, nothing beside it, under a
## limit of 3 GB:
##   with CI's flags (`-O1 -g -fsanitize=address,undefined`) it held 2.8 GB
##   after 116 seconds when it reached the limit, and was not done;
##   with `TEST_OPT='-O0 -g0'` after them it was done in 71 seconds and had
##   held 1.8 GB.
## The second is what `make asan-suite` gives it (see `suite`); #606's agent
## had found it that night. Two sandboxes have stopped answering for good
## after checks that begin with the first. Every way to the unit suites of
## a sanitizer build leads through here, whatever the target is called, so
## this is where it is asked.
TEST_OPT ?= $(if $(findstring -fsanitize,$(CXXFLAGS)),,-O0)
TEST_OBJ := $(BUILD_DIR)/test_suite.o
# (No comma in these words: they are an argument of $(if) below.)
SUITES_BINARY_WANTS = with these flags the one compiler of the unit suites held 2.8 GB of a sandbox's 3.9 when it reached its limit and it was not done.
$(TEST_OBJ): tests/test_suite.cpp tests/js_string_stress.hpp $(SUITE_FILES) $(SUITE_LIST)
	@mkdir -p $(BUILD_DIR)
	@$(if $(and $(findstring -fsanitize,$(CXXFLAGS)),$(if $(findstring -g0,$(TEST_OPT)),,big)),sh tools/ci/enough_memory.sh $@ "$(SUITES_BINARY_WANTS)",true)
	CCACHE_DISABLE=1 $(CXX) $(CXXFLAGS) $(TEST_OPT) -iquote . -iquote $(BUILD_DIR) -c tests/test_suite.cpp -o $@

-include $(TEST_OBJ:.o=.d)

$(TEST_TARGET): $(OBJS) $(TEST_OBJ)
	@mkdir -p $(BUILD_DIR)
	$(CXX) $(CXXFLAGS) $(OBJS) $(TEST_OBJ) -o $@

$(CROSS_ORIGIN_TARGET): $(OBJS) tests/cross_origin_windows.cpp
	@mkdir -p $(BUILD_DIR)
	$(CXX) $(CXXFLAGS) $(OBJS) tests/cross_origin_windows.cpp -o $@

$(MEDIA_CHECK_TARGET): $(OBJS) tools/media_check.cpp
	@mkdir -p $(BUILD_DIR)
	$(CXX) $(CXXFLAGS) $(OBJS) tools/media_check.cpp -o $@

$(COLOR_CHECK_TARGET): $(BUILD_DIR)/common/Color.o tools/color_check.cpp
	@mkdir -p $(BUILD_DIR)
	$(CXX) $(CXXFLAGS) $(BUILD_DIR)/common/Color.o tools/color_check.cpp -o $@

## The Unicode Bidirectional Algorithm's conformance suites (tests/bidi), run
## against the two generated tables and the algorithm alone.
$(BIDI_CHECK_TARGET): $(BUILD_DIR)/text/Bidi.o $(BUILD_DIR)/text/BidiTables.o tools/conformance/bidi_check.cpp
	@mkdir -p $(BUILD_DIR)
	$(CXX) $(CXXFLAGS) $(BUILD_DIR)/text/Bidi.o $(BUILD_DIR)/text/BidiTables.o tools/conformance/bidi_check.cpp -o $@

## UAX #29's sentence boundaries (tests/sentence), against Unicode's own cases.
$(SENTENCE_CHECK_TARGET): $(BUILD_DIR)/render/SentenceBounds.o tools/conformance/sentence_check.cpp
	@mkdir -p $(BUILD_DIR)
	$(CXX) $(CXXFLAGS) $(BUILD_DIR)/render/SentenceBounds.o tools/conformance/sentence_check.cpp -o $@

$(BROTLI_CHECK_TARGET): $(BUILD_DIR)/net/Brotli.o $(BUILD_DIR)/net/BrotliTables.o tools/brotli_check.cpp
	@mkdir -p $(BUILD_DIR)
	$(CXX) $(CXXFLAGS) $(BUILD_DIR)/net/Brotli.o $(BUILD_DIR)/net/BrotliTables.o tools/brotli_check.cpp -o $@

test: $(TEST_TARGET) $(CROSS_ORIGIN_TARGET)
	@./$(TEST_TARGET)
	@./$(CROSS_ORIGIN_TARGET)

## `make test` with the suites as $(STRETCHES) processes side by side: every
## suite is run once, by one of them (tools/ci/run_stretches.py). STRETCHES
## is a number of equal stretches, or `balanced`: the stretches that begin
## at the start of the order and at the suites UNIT_SUITE_CUTS names.
## Equal stretches are equal in suites, not in time: in the sanitizer
## build of 24 November 2026 three of them took 22, 322 and 24 seconds,
## because the suites that nest pages 200,000 deep stand together in the
## middle of the order (79, 37 and 30 seconds of the 322). The cuts put the
## first of those and the next two into stretches of their own, and those
## two stretches (UNIT_SUITE_LATE) are started when the others have ended:
## some fifty places in the suites measure time, and one of them failed in
## its sixth second beside a process that was turning over 5 GB. When a run
## says the stretches have drifted apart (its last lines, and in CI a notice
## on the job, give the time of each and name the slowest suites), move a
## cut: a name here must be a suite of tests/test_suite.cpp's own list, in
## the order of that list, or every stretch fails.
##
## The five names make six stretches. The second and the fourth cut out the
## deep suites (stretches 2 and 3, the late ones); the first and the last
## halve what stands before and after them, at the suites a run named as
## the middle of each ("half of it over when ... began", run 45471158220):
## four stretches side by side on the four cores of CI's machines, then the
## two deep ones. In the sanitizer build that was 117 seconds (run
## 45473629683): 61, 56, 64 and 55 for the four, then 53 beside 35. As four
## stretches, two and then two, it had been 140: 77 beside 85, then 55
## beside 36. Twice the processes were not twice as fast: the four took 236
## seconds between them for what the two had done in 162, so a seventh
## stretch would buy little, and the deep ones are now the larger part.
## The machine counts for as much as the cuts: in the next run (45475379777)
## the same six took 89, 79, 69 and 75, then 87 beside 63, and one of the
## four failed a bound of five seconds beside the others and passed when it
## was run again by itself (run_stretches.py does that): 245 seconds.
##
## UNIT_SUITE_ONLY=early runs the stretches that are not late, and
## UNIT_SUITE_ONLY=late the late ones and nothing else: two calls for two
## machines, which is what CI's two jobs for the unit suites make since 25
## November 2026. There the deep ones had been 72 to 87 seconds that began
## when the other four had taken 102 to 127, in the longest job of a run
## (5.8 to 6.2 minutes where the next was 4.2 to 4.8); the binary takes
## 90 to 147 seconds to compile in each job, which the second one spends
## while the first does. The cross-origin test binary is the first call's.
## Without UNIT_SUITE_ONLY everything is run, as before.
STRETCHES ?= 3
UNIT_SUITE_CUTS ?= inner_html_of_an_xml_document_is_xml,deep_nesting_never_exhausts_the_native_stack,dom_trees_of_any_depth_can_be_walked_and_released,html_parser_void_element_with_a_slash_closes_nothing_else,svg_real_world_paths_arcs_gradients_use_clip_and_guards
UNIT_SUITE_LATE ?= 2,3
UNIT_SUITE_ONLY ?=
ifneq ($(filter-out early late,$(UNIT_SUITE_ONLY)),)
$(error UNIT_SUITE_ONLY is "$(UNIT_SUITE_ONLY)": it is early, late, or nothing)
endif
test-in-stretches: $(TEST_TARGET) $(if $(filter late,$(UNIT_SUITE_ONLY)),,$(CROSS_ORIGIN_TARGET))
	@$(if $(UNIT_SUITE_ONLY),$(if $(filter balanced,$(STRETCHES)),true,echo 'UNIT_SUITE_ONLY=$(UNIT_SUITE_ONLY) means something only with STRETCHES=balanced: with STRETCHES=$(STRETCHES) no stretch is late' >&2; exit 2),true)
	@python3 tools/ci/run_stretches.py ./$(TEST_TARGET) $(if $(filter balanced,$(STRETCHES)),$(UNIT_SUITE_CUTS) $(UNIT_SUITE_LATE) $(UNIT_SUITE_ONLY),$(STRETCHES))
	@$(if $(filter late,$(UNIT_SUITE_ONLY)),true,./$(CROSS_ORIGIN_TARGET))

## One suite of the unit tests, alone, and nothing after it:
##
##   make suite SUITE=name_of_the_suite          the word in TEST(...)
##   make suite SUITE=tests/suites/N-yours.cpp   every suite of that file
##   make -j2 asan-suite SUITE=...               the same, in the sanitizer build
##
## The binary runs every suite or a stretch of them, and a stretch of one
## needed the name of the suite after it (LITEBIRD_SUITE_CUTS=NAME,NEXT).
## tools/ci/one_suite.py begins the run at NAME and ends it when the next
## suite is named: NAME has passed by then, since a run stops at a failure.
##
## `asan-suite` is what an agent runs of the sanitizer build: the engine
## (`asan-build`, with the -j you give it), then the suites' binary there
## with `TEST_OPT='-O0 -g0'`, the compile a sandbox has the memory for
## (TEST_OBJ; nothing is compiled beside it, the engine being built), then
## the one suite. The engine is the sanitizer build's as CI has it; only the
## file of the suites is compiled otherwise, so a finding in the suite's own
## lines comes without their numbers. `asan-unit`, which runs every suite,
## is CI's. (The object stays in build-asan/ as it was compiled: on a
## machine that is allowed `asan-unit`, `rm build-asan/test_suite.o` first.)
SUITE ?=
.PHONY: suite asan-suite a-suite-is-named
a-suite-is-named:
	@test -n "$(strip $(SUITE))" || { echo 'Which suite? make $(or $(SUITE_ASKED_AS),suite) SUITE=NAME (the word in TEST(...)), or SUITE=tests/suites/N-yours.cpp'; exit 2; }
suite: a-suite-is-named $(TEST_TARGET)
	@python3 tools/ci/one_suite.py ./$(TEST_TARGET) $(SUITE)
asan-suite: SUITE_ASKED_AS = asan-suite
asan-suite: a-suite-is-named
	$(MAKE) asan-build
	ASAN_OPTIONS=detect_leaks=0 $(MAKE) BUILD_DIR=build-asan CXXFLAGS="$(ASAN_FLAGS)" TEST_OPT="-O0 -g0" suite SUITE="$(SUITE)"

## The numbers the documents publish: every "A / B (P%)" must divide, the two
## corpus totals must equal the cases on disk, and every figure a document marks
## with `<!--metrics:key/shape-->` must equal docs/metrics.json or the tree.
## The suite count ("214 suites") is reported when README.md is behind and fails
## nothing: no pull request edits it (AGENTS.md, "Working together").
## See tools/ci/check_numbers.py.
check-numbers:
	@python3 tools/ci/check_numbers.py

## How the suites in tests/test_suite.cpp begin. A suite that writes the six-line
## page prologue itself merges badly with another new one: git sees the shared
## lines as context between two differences and produces two conflict regions
## with the prologue outside both, so either side of "ours"/"theirs" yields a
## function carrying the other branch's body. Through `TestPage` the same merge
## is one conflict enclosing the whole function. The count of suites still
## writing it themselves is reported, not failed on. See tools/ci/check_suites.py.
check-suites:
	@python3 tools/ci/check_suites.py

## Every source under src/ is built, and built once. The engine's sources are named
## by a hand-maintained `SRCS` block above, and until now nothing compared it with
## the directory: a file added to `src/` and forgotten in the list, or six lines lost
## to a merge that took one side of this Makefile whole, passed every check here and
## died in the linker, where the undefined symbols name no file and point at nothing
## near the list (CI lot 52141293196). `NOT BUILT`, `NOT ON DISK`, `LISTED TWICE`; a
## source with a rule of its own (`src/main.cpp`) is built, and a comment is not a
## rule. See tools/ci/check_srcs.py.
check-srcs:
	@python3 tools/ci/check_srcs.py

## Refresh every marked figure from docs/metrics.json and the tree, and raise the
## `--min-pass` floors in ci.yml to the scores the tree reaches. This is what to
## run when a pull request has moved a score or a corpus.
## It never lowers a floor: that is a regression, and it is reported instead.
## It leaves the suite count of README.md as it is written: see `metrics-suites`.
metrics:
	@python3 tools/ci/check_numbers.py --write

## The same, and the suite count of README.md with it. For the landing session,
## as the last act of a watch (AGENTS.md, "Working together"): a pull request
## that rewrote the count would be in conflict with every other one that did.
metrics-suites:
	@python3 tools/ci/check_numbers.py --write --suites

## Float-index speed guard: the old sweep needs >5 s for 10k packed floats
## and >12 s for mixed sides; the new index needs ~0.1 s per page locally.
bench-floats: $(TARGET)
	@python3 tools/bench/bench_sized_floats.py $(TARGET) --out $(BUILD_DIR)/bench-floats --sizes 1000 10000 --max-seconds 4

## Completed Map/Set iterators must not make a later equal batch slower. The
## runner has its own checksums and makes both batches in one process, without gc().
bench-collections: $(TARGET)
	@python3 tools/bench/bench_collection_iterators.py $(TARGET) --rounds 8192 --reps 3 --max-growth 2.25 --slack-ms 40

## The tree-walker's own speed: a top-level global-var loop plus six local
## scripts (a loop, a property loop, a call, recursion, an array, a method),
## against Node.js on the same box. Medians of interleaved runs, so a busy
## machine does not decide the answer. `BENCH_JS_MAX_RATIO` gates every case;
## leave it empty to only report. Row 7 of ROADMAP.md's Tier 2 is this number.
BENCH_JS_MAX_RATIO ?=
bench-js-core: $(TARGET)
	@python3 tools/bench/bench_js_core.py $(TARGET) $(if $(BENCH_JS_MAX_RATIO),--max-ratio $(BENCH_JS_MAX_RATIO),) \
		$(if $(BENCH_JS_BASELINE),--baseline $(BENCH_JS_BASELINE),)

## Whole pages, from bytes to a painted PNG, beside Chromium on the same
## bytes: six of the real pages tools/real_pages/ freezes (a PEP article, a
## Git manual, a text tool, 2048, Hextris, Punycode), served to both engines
## from one local tree. Medians of interleaved cold runs; Chromium is also
## timed warm, for context. `BENCH_PAGES_MAX_RATIO` gates every page and fails
## closed (a missing sample, a stopped page, no reference or an empty table is a
## failure); leave it empty to only report, which may be partial and says so. Captures the pages into build/real-pages the first
## time, from codeload.github.com; installs Chromium into build/reference.
BENCH_PAGES_MAX_RATIO ?=
BENCH_PAGES_RUNS ?= 3
bench-pages: $(TARGET)
	@python3 tools/bench/bench_pages.py $(TARGET) --runs $(BENCH_PAGES_RUNS) \
		$(if $(BENCH_PAGES_MAX_RATIO),--max-ratio $(BENCH_PAGES_MAX_RATIO),)

## Explicit font required; install tools/shaping/requirements.txt in a venv.
SHAPING_PYTHON ?= python3
SHAPING_FONT ?=
.PHONY: shaping-oracle shaping-oracle-self-test
$(BUILD_DIR)/shaping-probe: tools/shaping/probe.cpp src/render/FontRenderer.cpp src/render/WoffDecoder.cpp src/render/Woff2Decoder.cpp src/net/Brotli.cpp src/net/BrotliTables.cpp src/net/Deflate.cpp src/js/StringUnicodeTables.cpp include/litebird/render/FontRenderer.hpp include/litebird/render/WoffDecoder.hpp include/litebird/render/Woff2Decoder.hpp include/litebird/net/Brotli.hpp include/litebird/net/Deflate.hpp include/litebird/js/StringUnicodeTables.hpp
	@mkdir -p $(BUILD_DIR)
	$(CXX) $(CXXFLAGS) tools/shaping/probe.cpp src/render/FontRenderer.cpp src/render/WoffDecoder.cpp src/render/Woff2Decoder.cpp src/net/Brotli.cpp src/net/BrotliTables.cpp src/net/Deflate.cpp src/js/StringUnicodeTables.cpp -o $@

shaping-oracle: $(BUILD_DIR)/shaping-probe
	$(SHAPING_PYTHON) tools/shaping/compare.py --probe $(BUILD_DIR)/shaping-probe --font "$(SHAPING_FONT)" --output $(BUILD_DIR)/shaping-report.json

shaping-oracle-self-test:
	python3 tools/shaping/compare.py --self-test

## CSS `font-variant-caps` against HarfBuzz, on one fixture whose substituted
## glyphs have advances of their own: each value's features are asked of the
## same bytes by both implementations and the glyph arrays must agree exactly.
## Needs tools/shaping/requirements.txt in a venv, like `shaping-oracle`.
.PHONY: verify-caps-features verify-caps-features-self-test
verify-caps-features: $(BUILD_DIR)/shaping-probe
	$(SHAPING_PYTHON) tools/shaping/verify_caps_features.py --probe $(BUILD_DIR)/shaping-probe \
		--output $(BUILD_DIR)/caps-report.json

verify-caps-features-self-test:
	python3 tools/shaping/verify_caps_features.py --self-test

## The synthesis a face without `smcp` gets: CSS Fonts 4 §6.2 names the
## features and says nothing about the face that has none, so a browser builds
## the small capitals itself. Phase 1395 draws them the way Chromium 158 does
## (the uppercase glyph at `round(0.7 * size)` whole pixels, everything scaled
## under an `all-` value, nothing under `titling-caps`), and this is where that
## rule is read back from the reference engine on the fixture the suite uses.
## --self-test holds the model against the numbers Chromium gave, with controls
## that a wrong scale or a kept lowercase glyph is caught; it needs no browser.
## See tools/shaping/caps_synthesis.py.
.PHONY: verify-caps-synthesis verify-caps-synthesis-self-test
verify-caps-synthesis:
	python3 tools/shaping/caps_synthesis.py

verify-caps-synthesis-self-test:
	python3 tools/shaping/caps_synthesis.py --self-test

## GC oracle: the collector's answer through the CLI, the way a page meets it.
## Cycles must be reclaimed, repeating churn must not grow the live set, what
## a global names must stay intact, and collected_cells must end above zero.
gc-oracle: $(TARGET)
	@python3 tools/bench/gc_oracle.py $(TARGET)

## Style-heavy inline pages share deduplicated ComputedStyle instances across
## boxes and inline fragments; 100k `word <b>bold</b>` took ~1,382 MiB before.
bench-styles: $(TARGET)
	@python3 tools/bench/bench_shared_style.py $(TARGET) --max-rss-mb 500 --max-seconds 10

run: $(TARGET)
	@./$(TARGET) examples/hello.html

## Compare full RGBA screenshots from two builds (strict equality by default).
## Example: make diff-render BEFORE=/tmp/old/litebird AFTER=build/litebird
## Pass DIFF_RENDER_ARGS="--suite tests/render/body-origin.json" for another corpus.
.PHONY: diff-render diff-render-self-test
diff-render:
	@python3 tools/conformance/diff_render.py --before "$(BEFORE)" --after "$(AFTER)" $(DIFF_RENDER_ARGS)

diff-render-self-test:
	@python3 tools/conformance/test_diff_render.py

## Conformance scoreboard (html5lib / WPT tree-construction corpus).
conformance: $(TARGET)
	@$(CONFORMANCE)

## JavaScript scoreboard (tests/js-conformance; expectations taken from Node.js).
js-conformance: $(TARGET)
	@$(JS_CONFORMANCE)

## The four Promise combinators must resolve each yielded element before next().
## The hostile iterators in async.dat never end normally; old code skipped
## resolve(), overran the iterator or timed out. All 34 cases must pass.
verify-promise-iterators: $(TARGET)
	@$(JS_CONFORMANCE) --filter async --quiet --timeout 3 --min-pass 34

## Map/Set compaction, clear, insertion order, and done-latching are recorded
## against Node. The two other cases in this file require absent Uint8Array and Proxy.
verify-collection-iterators: $(TARGET)
	@$(JS_CONFORMANCE) --filter collections-iterators --quiet --min-pass 32

## DOM scoreboard (tests/dom-conformance; expectations recorded from jsdom).
## Running it needs nothing but the binary. Checking or recording the
## expectations (--reference, --record) needs Node.js and, the first time, npm
## and the network: jsdom is installed into build/jsdom.
dom-conformance: $(TARGET)
	@$(DOM_CONFORMANCE)

## What the page actually looks like. `ROADMAP.md` Tier 1 row 8 said nothing
## measured a pixel; this reads the PNG back with its own decoder and compares
## it with what each reftest asserts.
render-conformance: $(TARGET)
	@python3 tools/conformance/render_check.py --binary $(TARGET)
	@python3 tools/conformance/render_check.py --binary $(TARGET) --suite tests/render/body-origin.json --no-self-test
	@python3 tools/conformance/canvas_to_data_url.py --binary $(TARGET)

## The same question, asked with pages nobody here wrote. A reftest states no
## expectation: a page and its reference must paint the same pixels
## (`<link rel="match">`), or must not (`rel="mismatch"`), and this binary paints
## both halves. So the check is two renderings of one engine against each other —
## no reference implementation to install, no font to have in common, and no
## number for this repository to have guessed. 537 pairs of the
## web-platform-tests `css/css-color` and `css/css-backgrounds` directories are
## vendored in tests/wpt-reftests at one upstream commit; the run begins by
## hashing every page against the blob ids `MANIFEST.txt` lists, in both
## directions, so a test cannot be edited into passing and a page added by hand
## is refused too (`tools/reference/diff_reference.py` cannot say this of its own
## corpus, which is written here). `tests/wpt-reftests/README.md` says what was
## left out and why. `ledger.txt` is the debt — the list of pairs it paints
## apart — and it is checked as a list and not as a number, so fixing one pair and
## breaking another cannot pass, and a pair that has stopped failing cannot keep
## its line. Six controls, `--self-test`, prove the
## comparison sees a difference of one step in one channel and that a pair with no
## reference to compare is not counted as agreement; the run does not start until
## they pass, and `--self-test` runs them alone.
## `make reftests-write` refreshes tests/wpt-reftests/ledger.txt, the list of
## pairs this engine paints apart, from a run — which is the only way a line
## enters or leaves it, as `make reference-diff-write` is for the layout ledger.
## Every run also says how old this copy is (its pin's date is in
## MANIFEST.txt's head) and `make reftests` fails past REFTTESTS_PIN_AGE days.
.PHONY: reftests reftests-write
reftests: $(TARGET)
	@python3 tools/reftests/run_reftests.py --binary $(TARGET) --max-pin-age $(REFTTESTS_PIN_AGE)

reftests-write: $(TARGET)
	@python3 tools/reftests/run_reftests.py --binary $(TARGET) --write

## The same shape of oracle, asked of the selector engine. `querySelectorAll`,
## `matches`, `closest` and the cascade are the most-used DOM calls in this
## repository's own harnesses and nothing graded them: the trees are generated
## from a grammar (`tools/selectors/gen_cases.py`, whose seed and count are the
## whole corpus), the same program runs in Litebird, in jsdom's nwsapi and in
## Blink, and a selector is graded only where the two references agree with each
## other. So no expectation is recorded and none can be re-recorded to suit a
## change: the ledger in `tests/selectors/ledger.txt` lists the answers this
## engine gives that both references do not, and it may only fall. The cascade is
## asked by marking what a rule matches and reading the mark back, because this
## engine has two selector implementations — one for scripts, one in the style
## resolver — and its two answers are also compared with each other, which needs
## no reference and so holds even on a selector the references cannot agree about.
## Eighteen controls (`--self-test`) prove the comparison sees a wrong answer and
## does not count a silence as agreement; they run before the grading and gate it.
## A fifth question is asked of a *pair*: two rules on one property, the first at
## `7px` and the second at `3px`, both built from one element of the tree, so an
## element they both select has to read one of the two marks and which one is
## specificity and declaration order. The two marks are different lengths and
## neither is the base value, so a rule that lost is as visible as one that
## applied: the report says whether a pair disagreement is about *what applied* or
## about *which rule won*, and decides that against this engine's own `matches`,
## so the pair question has a witness that needs no reference as well.
## `--mutation` proves the rest of the path on real engines: the engine is shown
## a page with one class renamed *and* the two rules of one tie pair exchanged, so
## that the union of marked elements does not move and only the winner does; the
## references get the page as written, and every difference must reach the failure
## list — the exchanged-pair ones in the pair column only, named as a wrong winner,
## and *not* named by the reference-free check, which is what shows the two
## witnesses are not copies of each other. The two references are
## installed into `build/jsdom` and `build/reference`, the same pinned jsdom and
## `@sparticuz/chromium` the DOM and layout lanes use, so the first run needs
## npm and the network once and measures what those lanes measure.
.PHONY: diff-selectors diff-selectors-write
diff-selectors: $(TARGET)
	@python3 tools/selectors/diff_selectors.py --binary $(TARGET)

diff-selectors-write: $(TARGET)
	@python3 tools/selectors/diff_selectors.py --binary $(TARGET) --write

## computed style — the same declarations read back by three implementations:
## one page of elements, each carrying one declaration, read with
## `getComputedStyle` by this engine and by jsdom's cssstyle and Blink, and
## graded only where those two agree with each other. It asks what a value
## *computes to*, which no other oracle here asks; the selector differential
## reads computed style only for the one marker property a rule carries.
## Two hundred cases, a pinned seed, and a ledger of what stands
## (`tests/computed/ledger.txt`) that may only fall. `--mutation` is the
## control: one declaration moves on the page the engine sees, and the lane has
## to name exactly the answers that moved.
.PHONY: diff-computed diff-computed-write diff-computed-mutation computed-selftest
diff-computed: $(TARGET)
	@python3 tools/computed/diff_computed.py --binary $(TARGET)

diff-computed-write: $(TARGET)
	@python3 tools/computed/diff_computed.py --binary $(TARGET) --write

diff-computed-mutation: $(TARGET)
	@python3 tools/computed/diff_computed.py --binary $(TARGET) --mutation

computed-selftest:
	@python3 tools/computed/diff_computed.py --self-test
	@python3 tools/computed/corpus.py --vocabulary

## declaration API — the `CSSStyleDeclaration` a script writes with, asked of
## three implementations: `setProperty` and its `priority` argument,
## `removeProperty`, `cssText` both ways, `length`, `item()`, the camelCase
## accessors, what an invalid value does to them, and whether any of it reaches
## `getComputedStyle`. The other half of CSSOM from `diff-computed`, which asks
## what a declaration *in a page* computes to; graded the same way, only where
## jsdom and Chromium agree, with a ledger (`tests/computed/style-ledger.txt`)
## that may only fall. `--mutation` moves one written value on the script the
## engine runs and requires the lane to name exactly the answers that moved.
.PHONY: diff-style-api diff-style-api-write diff-style-api-mutation style-api-selftest
diff-style-api: $(TARGET)
	@python3 tools/computed/diff_style_api.py --binary $(TARGET)

diff-style-api-write: $(TARGET)
	@python3 tools/computed/diff_style_api.py --binary $(TARGET) --write

diff-style-api-mutation: $(TARGET)
	@python3 tools/computed/diff_style_api.py --binary $(TARGET) --mutation

style-api-selftest:
	@python3 tools/computed/diff_style_api.py --self-test
	@python3 tools/computed/style_api.py --vocabulary

## declaration lists — the text a `style` attribute holds, parsed and serialised
## by three implementations: the serialisation (`style.cssText`), the count
## (`style.length`), the attribute the page wrote, the declaration's own value
## and the computed value (the third object the CSS differentials ask about: 806
## asks what a declaration computes to, the declaration API lane asks what a
## script's writes do, and this asks what the parser made of the text). Graded
## the same way, only where jsdom and Chromium agree, with a ledger
## (`tests/computed/declaration-ledger.txt`) that may only fall. `--mutation`
## moves one element's declaration list on the page the engine alone reads.
.PHONY: diff-declarations diff-declarations-write diff-declarations-mutation declarations-selftest
diff-declarations: $(TARGET)
	@python3 tools/computed/diff_declarations.py --binary $(TARGET)

diff-declarations-write: $(TARGET)
	@python3 tools/computed/diff_declarations.py --binary $(TARGET) --write

diff-declarations-mutation: $(TARGET)
	@python3 tools/computed/diff_declarations.py --binary $(TARGET) --mutation

declarations-selftest:
	@python3 tools/computed/diff_declarations.py --self-test
	@python3 tools/computed/declarations.py --vocabulary

## a stylesheet's rule list — the fourth object model: `document.styleSheets`, a
## sheet's live `cssRules`, each rule's `cssText`/`selectorText`/`style`, what
## `insertRule` returns and where, what `deleteRule` leaves, and which rules a
## sheet refuses and with what error. The declaration lanes ask one element's
## block; this asks the sheet a script rewrites while the cascade reads it.
## Graded the same way, only where jsdom and Chromium agree, with a ledger
## (`tests/computed/rules-ledger.txt`) that may only fall. `--mutation` swaps the
## sheet on the page the engine alone reads for another of the same shape.
.PHONY: diff-rules diff-rules-write diff-rules-mutation rules-selftest
diff-rules: $(TARGET)
	@python3 tools/computed/diff_rules.py --binary $(TARGET)

diff-rules-write: $(TARGET)
	@python3 tools/computed/diff_rules.py --binary $(TARGET) --write

diff-rules-mutation: $(TARGET)
	@python3 tools/computed/diff_rules.py --binary $(TARGET) --mutation

rules-selftest:
	@python3 tools/computed/diff_rules.py --self-test
	@python3 tools/computed/rules.py --vocabulary

## a `Range` — two boundary points on a tree, and every operation defined on them:
## `setStart`/`setEnd` and their normalisation, `collapsed`, the common ancestor,
## `cloneContents`, `extractContents`, `deleteContents`, `insertNode`,
## `surroundContents` and its partial-containment refusal, `compareBoundaryPoints`,
## `comparePoint`, `isPointInRange`, `intersectsNode`, `createContextualFragment`,
## `cloneRange`, and the errors each throws. The first lane in this family that asks
## a DOM object rather than a CSSOM one. Graded only where jsdom and Chromium agree,
## with a ledger (`tests/computed/ranges-ledger.txt`) that may only fall.
## `--mutation` changes one text node on the page the engine alone reads.
.PHONY: diff-ranges diff-ranges-write diff-ranges-mutation ranges-selftest
diff-ranges: $(TARGET)
	@python3 tools/computed/diff_ranges.py --binary $(TARGET)

diff-ranges-write: $(TARGET)
	@python3 tools/computed/diff_ranges.py --binary $(TARGET) --write

diff-ranges-mutation: $(TARGET)
	@python3 tools/computed/diff_ranges.py --binary $(TARGET) --mutation

ranges-selftest:
	@python3 tools/computed/diff_ranges.py --self-test
	@python3 tools/computed/ranges.py --vocabulary

## a walk of a tree — `TreeWalker` and `NodeIterator`: a `whatToShow` bitmask, a
## filter that accepts, skips or rejects, a cursor, every navigation each defines,
## and the three answers a filter has (which differ between the two objects: a
## reject prunes a TreeWalker's subtree and does not prune a NodeIterator's). Graded
## only where jsdom and Chromium agree, with a ledger
## (`tests/computed/walkers-ledger.txt`) that may only fall — this lane found nothing
## to put in it. `--mutation` changes one text node on the page the engine alone reads.
.PHONY: diff-walkers diff-walkers-write diff-walkers-mutation walkers-selftest
diff-walkers: $(TARGET)
	@python3 tools/computed/diff_walkers.py --binary $(TARGET)

diff-walkers-write: $(TARGET)
	@python3 tools/computed/diff_walkers.py --binary $(TARGET) --write

diff-walkers-mutation: $(TARGET)
	@python3 tools/computed/diff_walkers.py --binary $(TARGET) --mutation

walkers-selftest:
	@python3 tools/computed/diff_walkers.py --self-test
	@python3 tools/computed/walkers.py --vocabulary

## a selection — `window.getSelection()`: its anchor and its focus (which need not
## be in document order), the ranges it holds, `collapse`, `setBaseAndExtent`,
## `extend`, `selectAllChildren`, `addRange`/`removeRange`, `isCollapsed`, `type`,
## and what `deleteFromDocument` leaves. Graded only where jsdom and Chromium agree,
## with a ledger (`tests/computed/selection-ledger.txt`) that may only fall. Three
## shapes are excluded because the references disagree: a selection's `toString()`
## across a block boundary, `direction`, and `containsNode(node, true)`.
## `--mutation` changes one text node on the page the engine alone reads.
.PHONY: diff-selection diff-selection-write diff-selection-mutation selection-selftest
diff-selection: $(TARGET)
	@python3 tools/computed/diff_selection.py --binary $(TARGET)

diff-selection-write: $(TARGET)
	@python3 tools/computed/diff_selection.py --binary $(TARGET) --write

diff-selection-mutation: $(TARGET)
	@python3 tools/computed/diff_selection.py --binary $(TARGET) --mutation

selection-selftest:
	@python3 tools/computed/diff_selection.py --self-test
	@python3 tools/computed/selection.py --vocabulary

## the objects a tree hands out — `classList` and `relList` (`DOMTokenList`), the
## `attributes` map (`NamedNodeMap`), `dataset` (`DOMStringMap`), and the live
## collections (`children`, `getElementsByClassName`, `childNodes`) against the
## static one `querySelectorAll` returns. Graded only where jsdom and Chromium
## agree, with a ledger (`tests/computed/collections-ledger.txt`) that may only
## fall — this lane found nothing to put in it. `--mutation` renames a token on the
## page the engine alone reads.
.PHONY: diff-collections diff-collections-write diff-collections-mutation collections-selftest
diff-collections: $(TARGET)
	@python3 tools/computed/diff_collections.py --binary $(TARGET)

diff-collections-write: $(TARGET)
	@python3 tools/computed/diff_collections.py --binary $(TARGET) --write

diff-collections-mutation: $(TARGET)
	@python3 tools/computed/diff_collections.py --binary $(TARGET) --mutation

collections-selftest:
	@python3 tools/computed/diff_collections.py --self-test
	@python3 tools/computed/collection_objects.py --vocabulary

## a dispatch — the three phases, listeners in order, `stopPropagation` against
## `stopImmediatePropagation`, `once`, a listener added or removed mid-dispatch,
## `preventDefault` and the return value, `composedPath`, an event dispatched from
## inside its own dispatch, the `AbortSignal` option and the three throws. Graded
## only where jsdom and Chromium agree. Every listener is wrapped: a listener that
## throws does not propagate out of `dispatchEvent`, so an unwrapped one would
## answer `''` and agree with itself in all three implementations.
.PHONY: diff-events diff-events-write diff-events-mutation events-selftest
diff-events: $(TARGET)
	@python3 tools/computed/diff_events.py --binary $(TARGET)

diff-events-write: $(TARGET)
	@python3 tools/computed/diff_events.py --binary $(TARGET) --write

diff-events-mutation: $(TARGET)
	@python3 tools/computed/diff_events.py --binary $(TARGET) --mutation

events-selftest:
	@python3 tools/computed/diff_events.py --self-test
	@python3 tools/computed/events_corpus.py --vocabulary

## a form's state — `value` against `defaultValue` and the dirty flag, `type` changed
## under a live control, the validity flags (`valueMissing`, `typeMismatch`,
## `badInput`, `stepMismatch`, `rangeOverflow`, `customError`), `checkValidity` on a
## control and on its form, `willValidate` and a disabled `fieldset`, `<select>`
## single and multiple, radio groups, `label.control`, `<output>`, `stepUp`,
## `setSelectionRange`, the live `elements` list, `requestSubmit` and the submit
## event, and `FormData`. Every question builds its own form from one template, so
## nothing one question does is visible to another. Graded only where jsdom and
## Chromium agree.
.PHONY: diff-forms diff-forms-write diff-forms-mutation forms-selftest
diff-forms: $(TARGET)
	@python3 tools/computed/diff_forms.py --binary $(TARGET)

diff-forms-write: $(TARGET)
	@python3 tools/computed/diff_forms.py --binary $(TARGET) --write

diff-forms-mutation: $(TARGET)
	@python3 tools/computed/diff_forms.py --binary $(TARGET) --mutation

forms-selftest:
	@python3 tools/computed/diff_forms.py --self-test
	@python3 tools/computed/forms_corpus.py --vocabulary

## a refusal — what a DOM call throws and with what: the `DOMException` name
## (`NotFoundError`, `HierarchyRequestError`, `SyntaxError`, `InvalidCharacterError`,
## `NamespaceError`, `NotSupportedError`, `InUseAttributeError`, `IndexSizeError`),
## whether it is a `DOMException` at all (a `TypeError` is not), and its legacy
## code — plus the calls that are silent where a neighbour throws. Ten lanes found
## their defects in exactly this strictness. Graded only where jsdom and Chromium
## agree, and the one string the mutation control rewrites is refused by every
## question that uses it.
.PHONY: diff-refusals diff-refusals-write diff-refusals-mutation refusals-selftest
diff-refusals: $(TARGET)
	@python3 tools/computed/diff_refusals.py --binary $(TARGET)

diff-refusals-write: $(TARGET)
	@python3 tools/computed/diff_refusals.py --binary $(TARGET) --write

diff-refusals-mutation: $(TARGET)
	@python3 tools/computed/diff_refusals.py --binary $(TARGET) --mutation

refusals-selftest:
	@python3 tools/computed/diff_refusals.py --self-test
	@python3 tools/computed/refusals_corpus.py --vocabulary

## the values a declaration gives back — `getPropertyValue` after `setProperty`,
## after `cssText`, after the `style` attribute and after `insertRule`, plus
## `getComputedStyle`, `length`/`item`, the priority and a `cssText` fixed point.
## Shorthands that must be reordered (`columns`), split (`grid-area`, `overflow`),
## normalised (`0` to `0px`, `RED` to `rgb()`) or promoted (`flex: 1` to `1 1 0%`),
## and two-axis `border-radius`. Graded only where jsdom and Chromium agree; the
## ledger holds 200 answers in one cause and may only fall (the `columns` shorthand
## was closed by Phase 983, the two-axis `border-radius` by Phase 996).
## the custom properties a `var()` reads — `getPropertyValue` of the reference
## and the computed value of what it was written into: on the same element, on a
## two-property page, through `setProperty` and through a rule, inherited twice,
## overridden by a child, in an attribute, in a shorthand, in `font`, in `calc()`,
## removed again, case-sensitively, empty, undefined with and without a fallback,
## in a cycle, and unsettled by `!important`. Substitution happens while the value
## is computed and *before* a shorthand is taken apart, and a substitution that
## cannot be made is invalid at computed-value time — `unset`. Graded only where
## jsdom and Chromium agree; the ledger is empty and may only fall.
.PHONY: diff-vars diff-vars-write diff-vars-mutation vars-selftest
diff-vars: $(TARGET)
	@python3 tools/computed/diff_vars.py --binary $(TARGET)

diff-vars-write: $(TARGET)
	@python3 tools/computed/diff_vars.py --binary $(TARGET) --write

diff-vars-mutation: $(TARGET)
	@python3 tools/computed/diff_vars.py --binary $(TARGET) --mutation

vars-selftest:
	@python3 tools/computed/diff_vars.py --self-test
	@python3 tools/computed/vars_corpus.py --vocabulary

.PHONY: diff-values diff-values-write diff-values-mutation values-selftest
diff-values: $(TARGET)
	@python3 tools/computed/diff_values.py --binary $(TARGET)

diff-values-write: $(TARGET)
	@python3 tools/computed/diff_values.py --binary $(TARGET) --write

diff-values-mutation: $(TARGET)
	@python3 tools/computed/diff_values.py --binary $(TARGET) --mutation

values-selftest:
	@python3 tools/computed/diff_values.py --self-test
	@python3 tools/computed/values_corpus.py --vocabulary

## Twenty-one directories of test262, the suite of the language's standard:
## what a change to functions, classes, prototypes or property definition
## can move. Downloaded the first time into build/test262, at a pinned
## commit; needs the network once. It is not a scoreboard and has no floor
## (about four fifths pass). It is for the difference between two builds,
##   python3 tools/conformance/run_test262.py --binary before=PATH --binary now=build/litebird
## which lists every test that passes in the first and not in the second,
## and fails if there is one. About three minutes for two builds.
test262: $(TARGET)
	@python3 tools/conformance/run_test262.py

## URL scoreboard: the web-platform-tests URL data (tests/url), run through
## `new URL()` and the setters of the object. Needs nothing but the binary.
url-conformance: $(TARGET)
	@python3 tools/conformance/run_url_conformance.py --min-pass $(URL_FLOOR)

## XML scoreboard: the W3C XML Conformance Test Suite through the XML parser
## alone (litebird --xml-canonical): what must be accepted, what must be
## refused, and the canonical form of 261 documents. The suite is not in the
## repository (tests/xml/README.md says why): the first run downloads it
## into build/xml-conformance and uses it only if its SHA-256 is the pinned
## one. With no network and no file the target fails; it never passes with
## the suite not run.
xml-conformance: $(TARGET)
	@$(XML_CONFORMANCE) --min-pass $(XML_FLOOR)

## The Unicode Bidirectional Algorithm against Unicode's own conformance
## suites: BidiTest.txt (sequences of Bidi_Class values, 770,241 cases over
## the paragraph directions each line allows) and BidiCharacterTest.txt (code
## points, so bracket pairs and mirroring too, 91,707 cases). Both are
## vendored gzipped in tests/bidi, byte for byte as the Unicode Consortium
## publishes them; tests/bidi/README.md records where from. This target needs
## the algorithm and the two generated tables, not the engine.
.PHONY: bidi-conformance
bidi-conformance: $(BIDI_CHECK_TARGET)
	@mkdir -p $(BUILD_DIR)/bidi
	@gzip -dc tests/bidi/BidiTest.txt.gz > $(BUILD_DIR)/bidi/BidiTest.txt
	@gzip -dc tests/bidi/BidiCharacterTest.txt.gz > $(BUILD_DIR)/bidi/BidiCharacterTest.txt
	@$(BIDI_CHECK_TARGET) $(BUILD_DIR)/bidi/BidiTest.txt $(BUILD_DIR)/bidi/BidiCharacterTest.txt

## UAX #29's sentence boundaries against Unicode's own conformance suite: the
## cases in tests/sentence/SentenceBreakTest.txt, vendored gzipped as published
## (tests/sentence/README.md records where from). Needs the rules and the
## generated class table, not the engine.
.PHONY: sentence-conformance
sentence-conformance: $(SENTENCE_CHECK_TARGET)
	@mkdir -p $(BUILD_DIR)/sentence
	@gzip -dc tests/sentence/SentenceBreakTest.txt > $(BUILD_DIR)/sentence/SentenceBreakTest.txt
	@$(SENTENCE_CHECK_TARGET) $(BUILD_DIR)/sentence/SentenceBreakTest.txt

## The web-platform-tests in tests/wpt (the DOM suites, and the CSS Grid and
## Flexbox parsing suites), the tests browsers are tested with, run with their
## own testharness.js. Needs nothing but the binary. Fails when fewer than
## the floor pass, when a subtest fails that tests/wpt/expected-failures.txt
## does not list, when a listed one passes, and when a file differs from
## tests/wpt/MANIFEST.txt.
wpt: $(TARGET)
	@$(WPT) --min-pass $(WPT_FLOOR) --max-pin-age $(WPT_PIN_AGE)

## WebAssembly: the specification's own test scripts (tests/wasm-spec, which is
## 2.0's 87 and the tail-call proposal's two since Phase 1606) and the
## web-platform-tests of its JavaScript and Web interfaces (tests/wpt-wasm).
## Fails on any failure that is not listed, and on a listed one that passes.
.PHONY: wasm-conformance
wasm-conformance: $(TARGET)
	@python3 tools/conformance/run_wasm_spec.py --engine $(TARGET)
	@$(WPT) --suite tests/wpt-wasm --binary $(TARGET)

## Documents nobody wrote, half of them damaged, read by Litebird, by Expat
## and by libxml2: no document the two read alike may be read otherwise.
## Then trees with colliding prefixes and declarations, written by
## XMLSerializer and read back by Litebird and by Expat: every one must come
## back the same tree. Needs lxml for libxml2 (pip install lxml).
diff-xml: $(TARGET)
	@python3 tools/fuzz/diff_xml.py --binary $(TARGET) --count $(XML_DIFF_COUNT)
	@python3 tools/fuzz/xml_roundtrip.py --binary $(TARGET) --count $(XML_ROUNDTRIP_COUNT)

## A page, laid out twice: once by the engine and once by Chromium, with every
## named element's content box compared number for number. This is the witness
## `make render-conformance` cannot be, because the assertions it grades were
## written in this repository: a box wrong in the page and in the expectation
## passes there and fails here. 26 pages and 116 boxes today, of which 19
## disagree (see tests/reference/ledger.json, which may only fall);
## `make reference-diff-write` refreshes it from a run, as `make metrics` does.
## The harness is made to fail before it is trusted: six controls run first, and
## tests/suites/704-*.cpp holds the dump format it parses to its shape.
## Needs Node.js, npm, and the network the first time: @sparticuz/chromium 158
## is installed into build/reference, with the three NSS libraries that package
## ships itself, so no system package is needed. tools/reference/README.md says
## what it cannot see.
.PHONY: reference-diff reference-diff-write
reference-diff: $(TARGET)
	@python3 tools/reference/diff_reference.py --binary $(TARGET)

reference-diff-write: $(TARGET)
	@python3 tools/reference/diff_reference.py --binary $(TARGET) --write

## A grid of string expressions (subjects x methods, operators and regular
## expressions) evaluated by Litebird and by Node.js, results compared.
## Needs Node.js; there are no expectations to maintain.
diff-strings: $(TARGET)
	@python3 tools/conformance/diff_strings.py --show 5 --max-differ $(STRING_DIFF_CEILING)

## Every decoder held to the index table it reads: 27 single-byte tables both
## ways, all 23,940 euc-kr / 19,782 big5 / 11,280 shift_jis pointers, and every
## gb18030 range. Then the same tables against Node's TextDecoder, which is a
## second implementation and is wrong on three encodings this tool names. Needs
## Node.js for the cross-check (`--no-node` skips it).
verify-encoding-tables: $(TARGET)
	@python3 tools/conformance/verify_encoding_tables.py --build

## Every table held to the standard that publishes it, not to this engine.
## The tool above asks each decoder whether it agrees with the table it reads,
## and a decoder and its table can be wrong together. This one fetches
## `whatwg/encoding`'s own index files at a pinned digest and compares all
## 91,441 positions with `src/net/TextEncodingTables.cpp`. Needs the network
## unless `build/whatwg-encoding-index/` is already populated (`--offline`).
verify-encoding-index: $(TARGET)
	@python3 tools/conformance/verify_encoding_index.py

## Differential + seeded fuzz verification of RegExp Unicode 17.0 properties,
## v (unicodeSets) set operations, d (hasIndices), and ES2025 modifiers,
## duplicate named capturing groups, and RegExp.escape().
verify-regexp: $(TARGET)
	@python3 tools/conformance/verify_regexp.py --binary $(TARGET)

## Exhaustive all-1,114,112 code-point sweep + curated/seeded differential fuzz
## verification of Unicode 17.0 String normalize(), full/locale case mapping,
## and CLDR 48 root UCA localeCompare() against Node.js.
verify-string-unicode: $(TARGET)
	@python3 tools/conformance/verify_string_unicode.py --binary $(TARGET)

## Random pages, a few dozen misnested tags each, parsed by Litebird and by
## parse5 (an independent HTML parser), trees compared: 1,500 pages of each of
## four kinds (plain; with <br/>, type=hidden, CDATA, U+0000 and the like; those
## as fragments; those with scripting disabled). The comparison is with a copy
## of parse5 in which the nine rules where it is not the standard are
## corrected (tools/conformance/diff_trees.py lists them), so no page may
## differ; each line also says how many pages equal parse5 as published. Needs
## Node.js and, the first time, npm and the network: parse5 is installed into
## build/parse5.
DIFF_TREES = python3 tools/conformance/diff_trees.py --binary $(TARGET) --corrected --show 0 --reduce --max-differ 0
diff-trees: $(TARGET)
	@$(DIFF_TREES)
	@$(DIFF_TREES) --extras
	@$(DIFF_TREES) --extras --fragments
	@$(DIFF_TREES) --extras --fragments --no-scripting

## Parser, layout, bitmap-renderer, image-header, colour, Brotli and mock-server
## network mutation fuzzing, and the same for XML: documents of the W3C suite
## (when `make xml-conformance` has downloaded it) with bytes changed, cut
## short and pasted over, read as bytes and through XMLHttpRequest, DOMParser
## and XMLSerializer.
##
## Seven parts that share nothing but the binaries they are given: each makes
## its inputs from a seed of its own and keeps what it writes in a directory
## of its own. `make fuzz` runs them one after another, in this order, as it
## always has. `make -j4 fuzz` runs four at a time: until 25 November 2026
## the first six were six lines of one recipe, so CI's job for them, which
## has four cores, used one of them for 193 to 266 seconds, and was the second
## longest job of a run.
FUZZ_PARTS := fuzz-pages fuzz-pipeline fuzz-xml fuzz-media fuzz-color fuzz-brotli fuzz-network
.PHONY: fuzz $(FUZZ_PARTS)
fuzz: $(FUZZ_PARTS)

fuzz-pages:
	@python3 tools/fuzz/fuzz_parser.py

fuzz-pipeline:
	@python3 tools/fuzz/fuzz_pipeline.py

fuzz-xml:
	@python3 tools/fuzz/fuzz_xml.py

## Pages that are hostile by size, not by content: one construct nested
## 200,000 levels (markup of every kind, trees built by script, CSS values),
## bitmaps of absurd dimensions, and 100,000 tokens after 200,000 elements
## left open. The mutation fuzzers above start from small pages and never get
## near any of this. Each run is a child process with an 8 MB stack, 2 GB of
## memory and 60 seconds; it fails on a signal, on a limit, or when the text
## after the deep part is missing from the tree, the layout or the paint list.
## Then random pages that keep the parser at its nesting limit. About ten
## minutes on two cores.
##
## CI runs it as three jobs side by side, `make deep DEEP_KINDS="--runs
## dumps"`, `"--runs terminal"` and `"--not-runs dumps,terminal"`: every
## page is given to the engine three ways (dumps, terminal, html5lib), each
## a run of its own, and the dumps were 530 of 1,270 seconds of work on 24
## November 2026, when the one job was the third longest of a run. As two
## jobs, the dumps and the rest, the rest was the longest job of a run the
## next day whenever no slower machine made another one longer: 244 to 247
## seconds of pages on four cores, 448 seconds of work for the terminal
## and 526 for html5lib, beside 137 to 169 for the dumps. "Every kind but
## those two" and not the third name, so that a kind added to
## tools/fuzz/deep_pages.py is run.
##
## Not on a machine with less than 8 GB, which is told so before anything is
## built (tools/ci/enough_memory.sh says why, and what to run instead): the
## runs are as many at a time as there are cores, four at most, and one is
## ended when it holds 2 GB, so two of them are all that an agent's sandbox
## has (3.9 GB, no swap). CI runs it, on machines with 16 GB.
DEEP_KINDS ?=
.PHONY: enough-memory-for-deep
enough-memory-for-deep:
	@sh tools/ci/enough_memory.sh deep "its runs, as many at a time as there are cores, may hold 2 GB each."
deep: enough-memory-for-deep $(TARGET)
	@python3 tools/fuzz/deep_pages.py --binary $(TARGET) --quiet --random $(DEEP_RANDOM) $(DEEP_KINDS)

## Address + UB sanitizer build, then the test suite, the JavaScript, DOM and
## URL corpora, the XML suite, the web-platform-tests, generated XML, a fuzz
## smoke run (asan-core) and the deep pages (asan-deep).
## LeakSanitizer is disabled: the JS engine has known pre-existing leaks that
## are tracked as a separate cleanup item (see ARCHITECTURE.md, "Known gaps").
##
## Not on a machine with less than 8 GB: `asan-unit` wants more than an
## agent's sandbox has, to compile and to run (see it, and TEST_OBJ), and
## this says so before the build and not after it
## (tools/ci/enough_memory.sh). CI runs every part.
.PHONY: enough-memory-for-asan
enough-memory-for-asan:
	@sh tools/ci/enough_memory.sh asan "its unit suites want more than 4 GB to run, and 2.8 GB and more to compile."
asan: enough-memory-for-asan asan-core
	$(MAKE) asan-deep

## What the sanitizer build is put through, as parts. `make asan-core` runs
## them one after another in this order, which is what it did when all of it
## was one recipe: `make -n asan-core` prints the commands it printed then.
##
## The parts are here for CI. As one step this took 19 to 24 minutes of a run
## of 24 to 31, and every other job was done in six. CI now gives the parts
## to jobs that run side by side (.github/workflows/ci.yml, the jobs named
## "Sanitizers: ..."), each of which makes its own `asan-build` first. Locally
## a part can be run alone the same way: `make asan-build asan-js`.
##
## A new check goes into the part it belongs with, and then CI runs it. A new
## part goes into this recipe and into a job: tools/ci/check_ci_parts.py,
## which CI runs before anything is built, fails for a part that no job runs.
##
## (The parts are declared here and not on the long .PHONY line above, which
## every pull request that adds a target changes, and which two of them then
## change at once.)
.PHONY: asan-build asan-unit asan-verify asan-js asan-dom asan-xml asan-wpt asan-xml-generated asan-fuzz
asan-core:
	$(MAKE) asan-build
	$(MAKE) asan-unit
	$(MAKE) asan-verify
	$(MAKE) asan-js
	$(MAKE) asan-dom
	$(MAKE) asan-xml
	$(MAKE) asan-wpt
	$(MAKE) asan-xml-generated
	$(MAKE) asan-fuzz

## The sanitizer build itself: build-asan/litebird, which every other part and
## asan-deep run.
##
## ASAN_BUILD_ALSO names more to build in the same `make`, beside the engine:
## CI's job for the unit suites gives it build-asan/test_suite, so that the
## one compiler the suites need (147 seconds) works while the others build
## the engine, where it used to start when they had finished. (Not in the
## run that only keeps the objects: ccache is not given that one, see
## TEST_OBJ.)
ASAN_BUILD_ALSO ?=
asan-build:
	ASAN_OPTIONS=detect_leaks=0 $(MAKE) BUILD_DIR=build-asan CXXFLAGS="$(ASAN_FLAGS)" all $(ASAN_BUILD_ALSO)

## The unit suites, built and run with the sanitizers. ASAN_UNIT_STRETCHES=3
## runs them as three processes side by side (tests/test_suite.cpp,
## tools/ci/run_stretches.py), and ASAN_UNIT_STRETCHES=balanced as the six
## of `test-in-stretches` above, which is what CI does: one process took 8
## min 52 s there on 24 November 2026, on a machine with four cores and 16
## GB, and that was the length of a whole CI run. Here it is one process
## unless you say otherwise: several of them in the sanitizer build want more
## memory than a machine with 4 GB has (one stretch alone held 5 GB).
##
## Not on a machine with less than 8 GB, for that reason, and it is told so
## before anything is built (tools/ci/enough_memory.sh): an agent's sandbox
## has 3.9 GB and no swap, the one process had 3.8 GB by the last of the
## large suites and was killed there (tests/test_suite.cpp, at
## give_memory_back), and on 30 November 2026 a run had reached 3.8 GB again,
## in the suite of the chain nested deep, when its agent stopped it (#601).
## Two sandboxes have stopped answering for good after this and `make deep`
## had run in them. One suite of your own in this build is another thing:
## `make asan-suite SUITE=tests/suites/N-yours.cpp` (see `suite`).
ASAN_UNIT_STRETCHES ?= 1
asan-unit:
	@sh tools/ci/enough_memory.sh $@ "the unit suites in the sanitizer build want more than 4 GB."
	ASAN_OPTIONS=detect_leaks=0 $(MAKE) BUILD_DIR=build-asan CXXFLAGS="$(ASAN_FLAGS)" $(if $(filter 1,$(ASAN_UNIT_STRETCHES)),test,test-in-stretches STRETCHES=$(ASAN_UNIT_STRETCHES))

## The checks that have a verifier of their own: media, colour, Brotli, regular
## expressions, string operations, and the three security ones (HTTPS, worker
## policy, WebSocket).
asan-verify:
	ASAN_OPTIONS=detect_leaks=0 $(MAKE) BUILD_DIR=build-asan CXXFLAGS="$(ASAN_FLAGS)" verify-media
	ASAN_OPTIONS=detect_leaks=0 $(MAKE) BUILD_DIR=build-asan CXXFLAGS="$(ASAN_FLAGS)" verify-avif
	ASAN_OPTIONS=detect_leaks=0 $(MAKE) BUILD_DIR=build-asan CXXFLAGS="$(ASAN_FLAGS)" verify-gif-animation
	ASAN_OPTIONS=detect_leaks=0 python3 tools/conformance/verify_media_webgl_codecs.py --binary build-asan/litebird
	ASAN_OPTIONS=detect_leaks=0 $(MAKE) BUILD_DIR=build-asan CXXFLAGS="$(ASAN_FLAGS)" verify-color
	ASAN_OPTIONS=detect_leaks=0 $(MAKE) BUILD_DIR=build-asan CXXFLAGS="$(ASAN_FLAGS)" verify-brotli BROTLI_VERIFY_FLAGS=--skip-node
	ASAN_OPTIONS=detect_leaks=0 python3 tools/conformance/verify_regexp.py --binary build-asan/litebird --fuzz-count 200 --skip-node
	ASAN_OPTIONS=detect_leaks=0 python3 tools/conformance/verify_string_unicode.py --binary build-asan/litebird --fuzz 400 --skip-node --skip-full-sweep
	ASAN_OPTIONS=detect_leaks=0 $(MAKE) BUILD_DIR=build-asan CXXFLAGS="$(ASAN_FLAGS)" bidi-conformance
	ASAN_OPTIONS=detect_leaks=0 python3 tools/security/verify_https.py --binary build-asan/litebird
	ASAN_OPTIONS=detect_leaks=0 python3 tools/security/verify_worker_policy.py --binary build-asan/litebird --stress-runs 20
	ASAN_OPTIONS=detect_leaks=0 python3 tools/security/verify_websocket.py --binary build-asan/litebird --stress-runs 20

## The corpus is run for what the sanitizers see while the scripts execute, not
## for its score: a sanitizer report makes a case fail, and --min-pass turns a
## batch of those into a failed build.
asan-js:
	ASAN_OPTIONS=detect_leaks=0 $(JS_CONFORMANCE) --binary build-asan/litebird --quiet --timeout 60 --min-pass $(JS_ASAN_FLOOR)

## The script DOM corpus and the URL cases, for the same reason.
asan-dom:
	ASAN_OPTIONS=detect_leaks=0 $(DOM_CONFORMANCE) --binary build-asan/litebird --quiet --timeout 60 --min-pass $(DOM_ASAN_FLOOR)
	ASAN_OPTIONS=detect_leaks=0 python3 tools/conformance/run_url_conformance.py --binary build-asan/litebird --timeout 600 --min-pass $(URL_FLOOR)

## The W3C XML suite.
asan-xml:
	ASAN_OPTIONS=detect_leaks=0 $(XML_CONFORMANCE) --binary build-asan/litebird --quiet --timeout 120 --min-pass $(XML_FLOOR)

## The web-platform-tests.
asan-wpt:
	ASAN_OPTIONS=detect_leaks=0 $(WPT) --binary build-asan/litebird --quiet --timeout 600 --min-pass $(WPT_ASAN_FLOOR) --max-absent-listing $(WPT_ASAN_ABSENT) --max-pin-age $(WPT_PIN_AGE)

## Generated XML against Expat, and the serializer's round trip.
asan-xml-generated:
	ASAN_OPTIONS=detect_leaks=0 python3 tools/fuzz/diff_xml.py --binary build-asan/litebird --count $(XML_ASAN_DIFF_COUNT) --timeout 120 --expat-only
	ASAN_OPTIONS=detect_leaks=0 python3 tools/fuzz/xml_roundtrip.py --binary build-asan/litebird --count $(XML_ASAN_ROUNDTRIP_COUNT) --timeout 900

## The fuzz smoke run: mutated pages, XML documents, media, colours, Brotli
## streams and the wire. With `make -j` its seven parts run side by side (see
## `fuzz`), so what each prints is kept together and shown when it ends
## (--output-sync), and one that fails does not stop the others
## (--keep-going): the step then names every part that failed, not the
## first.
asan-fuzz:
	ASAN_OPTIONS=detect_leaks=0 $(MAKE) --output-sync=target --keep-going BUILD_DIR=build-asan CXXFLAGS="$(ASAN_FLAGS)" fuzz BROTLI_VERIFY_FLAGS=--skip-node

## The deep pages in the sanitizer build made by asan-core. This run is for
## memory errors on those pages, not for recursion: that is found at full
## depth by `make deep`, and by a unit test that walks a chain of a million
## nodes. So the pages are a twentieth as deep here, which keeps a build that
## is several times slower to a few minutes. The stack is a quarter of the
## usual one, because what a sanitizer build can still get wrong is a walk
## with a fixed limit: its frames are ten times the size. For the same reason
## layout is not required to reach the bottom of a nest: it stops when the
## stack is nearly used up.
asan-deep:
	ASAN_OPTIONS=detect_leaks=0 python3 tools/fuzz/deep_pages.py --binary build-asan/litebird --quiet \
		--depth $(DEEP_ASAN_DEPTH) --stack-mb 2 --no-layout-check --timeout 300 --random $(DEEP_ASAN_RANDOM)

## The JavaScript string type under ThreadSanitizer, then under AddressSanitizer
## with leak checking on. Strings are shared between threads without locks
## (suspended async functions and workers run on their own threads), and that
## is a claim only ThreadSanitizer can check. Takes about a minute.
tsan:
	@mkdir -p build-tsan
	$(CXX) $(STRING_STRESS_FLAGS) -fsanitize=thread $(STRING_STRESS_SRCS) -o build-tsan/js_string_tsan
	./build-tsan/js_string_tsan
	$(CXX) $(STRING_STRESS_FLAGS) -fsanitize=address,undefined -fno-sanitize-recover=undefined $(STRING_STRESS_SRCS) -o build-tsan/js_string_asan
	./build-tsan/js_string_asan

## Times string-heavy scripts against Node.js when it is installed. Fails if a
## case takes seconds: each one does work that grows in step with its input.
bench: $(TARGET)
	@python3 tools/bench/bench_strings.py --max-ms 3000

## CSS whitespace runs through the page pipeline. Each padded page must paint
## like its compact form; the 300,000-space cases used to take seconds.
bench-css: $(TARGET)
	@python3 tools/bench/bench_css_whitespace.py --sizes 30000,300000 --reps 3 --max-ms 3000

## Attribute-list end removals through the DOM. Each case must print the
## expected checksum and stay under the limit; the old vector front erase
## shifted both tails and took seconds at 50,000 attributes.
bench-attributes: $(TARGET)
	@python3 tools/bench/bench_attributes.py --reps 3 --max-ms 3000

## The HTML tokenizer's repeated attribute names. Seven page shapes at 50,000
## attribute occurrences each; every tree dump must equal the tree the markup
## means, and no case may take a second. Comparing each name with every
## accepted attribute took 3.5 s on the wide cases.
bench-tokenizer-attributes: $(TARGET)
	@python3 tools/bench/bench_tokenizer_attributes.py --reps 3 --max-ms 1000

## A string built half a surrogate pair at a time across six cases (including
## reading, indexOf, and slicing from substring between halves). Under the
## old UTF-8 storage, writing a surrogate half settled or left a 3-byte UTF-8
## tail inside the block so every pair copied (5.6 s / 23 s at 20k/40k in
## Phase 41; 893 ms at 20k when read between halves). Phase 53 stores non-ASCII
## text in UTF-16 so all six cases complete in place well within the one-second
## guard. Results face Node.js.
bench-surrogates: $(TARGET)
	@python3 tools/bench/bench_strings.py --only surrogate --reps 3 --max-ms 1000

## Page fetch() must not read arbitrary local files. Generates a marker file
## and checks web, file:-base-smuggled, and local file: documents.
security-fetch: $(TARGET)
	@python3 tools/security/check_fetch_origin.py

## Certificate trust and DNS/IP identity over real local TLS connections.
security-https: $(TARGET)
	@python3 tools/security/verify_https.py --binary $(TARGET)

## Worker script MIME/static-module policy, EventTarget error/message dispatch,
## classic importScripts boundary checks, and 60x concurrent startup/exit stress runs.
security-worker: $(TARGET)
	@python3 tools/security/verify_worker_policy.py --binary $(TARGET) --stress-runs 60

## WebSocket wss:// TLS (X.509/SAN/IP/CA), Fetch Origin/mixed-content policy,
## relative URL resolution, WHATWG validation/close semantics, and 60x exit stress.
security-websocket: $(TARGET)
	@python3 tools/security/verify_websocket.py --binary $(TARGET) --stress-runs 60

## Verifies JPEG (baseline, subsampled, progressive, grayscale, CMYK, restart
## markers) and GIF (87a/89a, transparent, interlaced, multi-frame disposal)
## decoding pixel-by-pixel against ImageMagick/libjpeg when available, plus
## real-world SVG path/arc/transform/gradient rendering.
verify-media: $(MEDIA_CHECK_TARGET)
	@python3 tools/conformance/verify_media_render.py --binary $(MEDIA_CHECK_TARGET)

## Verifies AVIF container parsing, AV1 OBU payload extraction, hostile/malformed
## refusals, deterministic mutation fuzzing, and libheif-backed AV1 picture pixel
## comparison (known unimplemented until an AV1 intra-frame decoder lands).
verify-avif: $(MEDIA_CHECK_TARGET)
	@python3 tools/conformance/verify_avif.py --binary $(MEDIA_CHECK_TARGET)

## Verifies animated-GIF playback: an <img> of an animated GIF shows the frame
## the moment asks for. tools/conformance/verify_gif_animation.py re-decodes
## every fixture of tests/media/gif/corpus.json with its own pure-Python GIF89a
## + LZW decoder, must agree with the corpus's composited references before
## comparing anything, then renders the engine at frozen instants
## (LITEBIRD_ANIMATION_CLOCK_MS) and compares the painted rectangle exactly:
## infinite wrap, finite loop counts, one-play streams that hold their last
## frame, the <= 20 ms -> 100 ms delay normalization, partial-frame compositing,
## restore-to-background, a file-loaded image, and two <img> of one source in
## phase. Negative controls run by default (phase 653).
verify-gif-animation: $(TARGET)
	@python3 tools/conformance/verify_gif_animation.py --binary $(TARGET)

## Spec-backed conformance oracle for HTMLMediaElement (<audio>/<video>),
## MediaSource/Web Audio, WebCodecs, and WebGL 1/2 (25 cases with KNOWN/FIXED
## gating and 5 built-in negative controls).
.PHONY: verify-media-webgl-codecs
verify-media-webgl-codecs: $(TARGET)
	@python3 tools/conformance/verify_media_webgl_codecs.py --binary $(TARGET)

## Mutation fuzzing of the JPEG, GIF, and SVG decoders/renderer.
fuzz-media: $(MEDIA_CHECK_TARGET)
	@python3 tools/fuzz/fuzz_media.py --binary $(MEDIA_CHECK_TARGET)

## Verifies CSS Color 4/5 space conversions (all 15 spaces against an
## independent exact-rational Python oracle), §13.2 OKLCH gamut mapping,
## and upstream WPT CSS Color 4/5 valid/invalid computed vectors.
verify-color: $(COLOR_CHECK_TARGET)
	@python3 tools/verify_color.py --binary $(COLOR_CHECK_TARGET)

## SVG getCTM()/getScreenCTM() against pinned headless Chromium. jsdom has no
## getCTM, so Chromium is the only reference; the script measures the quarter
## turns, the preserveAspectRatio modes, the nesting order and the screen
## offset, and every mismatch is nonzero.
verify-svg-ctm: $(TARGET)
	@python3 tools/conformance/verify_svg_ctm.py --binary $(BUILD_DIR)/litebird

## Adversarial grammar + mutation fuzzing of the CSS Color 4/5 parser, math
## evaluator, color-mix(), relative colors, and space conversions.
fuzz-color: $(COLOR_CHECK_TARGET)
	@python3 tools/verify_color.py --binary $(COLOR_CHECK_TARGET) --fuzz 5000

## Verifies pure C++20 RFC 7932 Brotli decoding across RFC edge vectors,
## bomb/cap boundaries, and Node.js zlib.brotliCompressSync differential streams.
verify-brotli: $(BROTLI_CHECK_TARGET)
	@python3 tools/conformance/verify_brotli.py --binary $(BROTLI_CHECK_TARGET) --fuzz 0 $(BROTLI_VERIFY_FLAGS)

## Collection stress: every case must print what it prints when nothing is
## collected. The negative control runs first (a harness that cannot fail is
## not evidence), then the corpus written for this check, then the DOM corpus,
## where a binding that holds a raw node pointer across a collection shows up.
verify-gc-stress: $(BINARY)
	@python3 tools/conformance/verify_gc_stress.py --self-test
	@python3 tools/conformance/verify_gc_stress.py --seeds 1,2,3
	@python3 tools/conformance/verify_gc_stress.py --dom --interval 2 --seeds 1,2 --jobs 4

## The same at interval 1, over the whole JavaScript corpus and the DOM corpus.
## Slow (a collection is O(heap)) and not in CI; run it when the collector or
## the bindings change.
verify-gc-stress-full: $(BINARY)
	@python3 tools/conformance/verify_gc_stress.py --self-test
	@python3 tools/conformance/verify_gc_stress.py --full --interval 1 --seeds 1 --jobs 4
	@python3 tools/conformance/verify_gc_stress.py --dom --interval 1 --seeds 1 --jobs 4

## Seeded truncation, bit-flip, random-byte, and bomb-cap fuzzing of Brotli.
fuzz-brotli: $(BROTLI_CHECK_TARGET)
	@python3 tools/conformance/verify_brotli.py --binary $(BROTLI_CHECK_TARGET) --fuzz 2000 $(BROTLI_VERIFY_FLAGS)

## Mock-server fuzzing of what a hostile HTTP server sends back: status lines,
## headers, framing, encodings, redirects and drips, served by a loopback
## server to the real CLI and graded on the exit code, the stated reason, the
## rendered body and every request the engine sends (tools/fuzz/fuzz_network.py,
## Phase 688). The iterations, seed and timeout are the fuzzer's own unless
## FUZZ_NETWORK_FLAGS carries them, the way BROTLI_VERIFY_FLAGS does for
## fuzz-brotli. Against a sanitizer build this is where a parse bug in a hostile
## response is caught, which is why it is a part of `make fuzz` and of
## `make asan-fuzz` and not only a step of CI.
fuzz-network: $(TARGET)
	@python3 tools/fuzz/fuzz_network.py --binary $(TARGET) $(FUZZ_NETWORK_FLAGS)

clean:
	rm -rf build build-asan build-tsan

help:
	@echo "Promise iterator check: make verify-promise-iterators (34 async cases, 3-second limit)"
	@echo "Targets: all (default), test, run, bench-floats, bench-collections, bench-styles, conformance, js-conformance, test262, dom-conformance, url-conformance, xml-conformance, wpt, diff-strings, verify-regexp, diff-trees, diff-xml, fuzz, fuzz-media, verify-media, verify-avif, fuzz-color, verify-color, verify-brotli, fuzz-brotli, fuzz-network, verify-gc-stress (verify-gc-stress-full), gc-oracle, deep, asan (asan-core, asan-deep), tsan, bench, bench-css, bench-attributes, bench-tokenizer-attributes, bench-surrogates, bench-js-core, bench-pages, verify-promise-iterators, verify-collection-iterators, security-fetch, security-https, security-worker, security-websocket, check-numbers, check-suites, check-srcs, clean"
	@echo "One suite alone: make suite SUITE=NAME (the word in TEST), or SUITE=tests/suites/N-yours.cpp; make asan-suite SUITE=... in the sanitizer build"
	@echo "Not on a machine with less than 8 GB, a sandbox: asan, asan-unit, deep, and the suites' binary of a sanitizer build with CI's flags. CI runs them before every merge (tools/ci/enough_memory.sh)"
	@echo "Parts of asan-core, which CI runs as jobs side by side: asan-build, asan-unit, asan-verify, asan-js, asan-dom, asan-xml, asan-wpt, asan-xml-generated, asan-fuzz"
