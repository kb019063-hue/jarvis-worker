// Phase 1686, finding 1686: a DataView's length answers zero when it is out
// of bounds.
//
// §25.3.3.4 and §25.3.3.5: `byteLength` and `byteOffset` answer +0 when
// IsViewOutOfBounds holds — the fixed view whose resizable buffer shrank
// beneath it, the tracking one whose offset reached the buffer's end, and the
// detached buffer. test262 #5137 (26 October 2026) put the tests back on this
// reading; the pinned corpus carries them. Node v22.22.3 and Chromium 158.0.0
// still throw a TypeError here — both measured — and the engine follows the
// spec, as with the 1532 fork. The element accessors keep their RangeError:
// they are doors into the bytes, the getters are questions about geometry.

TEST(a_dataviews_length_answers_zero_when_it_is_out_of_bounds) {
    TestPage page;
    JsInterpreter& js = page.js;
    auto run = [&](const std::string& source) { return js.eval(source).to_string(); };
    auto truthy = [&](const std::string& source) { return js.eval(source).is_truthy(); };

    // A fixed view of a resizable buffer: 2 bytes at offset 1. The buffer
    // shrinks beneath the view's end and the getters answer 0; it grows back
    // and the view's own numbers return (resizable-array-buffer-fixed.js).
    assert(run("var ab = new ArrayBuffer(4, {maxByteLength: 5});"
               "var dv = new DataView(ab, 1, 2);"
               "dv.byteLength + '/' + dv.byteOffset") == "2/1");
    assert(run("ab.resize(2); dv.byteLength + '/' + dv.byteOffset") == "0/0");
    assert(run("ab.resize(5); dv.byteLength + '/' + dv.byteOffset") == "2/1");

    // A tracking view answers the bytes the buffer still has past its offset,
    // through the resizes; shrunk to its offset it is the 0-length-at-end
    // case IsViewOutOfBounds's NOTE keeps in bounds, so byteLength is 0 and
    // byteOffset is still 1; shrunk past it, both are 0 — and growing back
    // restores the offset (resizable-array-buffer-auto.js).
    assert(truthy("var ab2 = new ArrayBuffer(4, {maxByteLength: 8});"
                  "var tr = new DataView(ab2, 1);"
                  "tr.byteLength === 3 && ab2.resize(6) === undefined && tr.byteLength === 5 &&"
                  "ab2.resize(3) === undefined && tr.byteLength === 2 &&"
                  "ab2.resize(1) === undefined && tr.byteLength === 0 && tr.byteOffset === 1 &&"
                  "ab2.resize(0) === undefined && tr.byteOffset === 0 &&"
                  "ab2.resize(1) === undefined && tr.byteOffset === 1"));

    // A detached buffer: 0 from both, and the buffer getter still answers the
    // (detached, zero-length) buffer object (detached-buffer.js).
    assert(truthy("var b = new ArrayBuffer(1); var d2 = new DataView(b); b.transfer();"
                  "d2.byteLength === 0 && d2.byteOffset === 0 && d2.buffer.byteLength === 0"));

    // A door into the bytes still refuses: the element accessors throw a
    // TypeError out of bounds, as the spec's RequireInternalSlot-order door
    // has always thrown here.
    assert(truthy("(function () {"
                  "  try { d2.getInt8(0); return false; }"
                  "  catch (e) { return e instanceof TypeError; }"
                  "})()"));

    // A typed array's getters already answered this way (IsTypedArrayOutOfBounds
    // -> 0): the same buffer pair, same shape, unchanged.
    assert(truthy("var ab3 = new ArrayBuffer(4, {maxByteLength: 8});"
                  "var u8 = new Uint8Array(ab3, 1, 2);"
                  "ab3.resize(2) === undefined && u8.byteLength === 0 && u8.length === 0 &&"
                  "ab3.resize(8) === undefined && u8.byteLength === 2"));
}
