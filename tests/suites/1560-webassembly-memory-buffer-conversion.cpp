// Phase 1560, finding 1560: WebAssembly.Memory's two buffer conversion
// methods keep the memory and its cached ArrayBuffer in step.

TEST(webassembly_memory_buffer_conversion) {
    TestPage page;
    JsInterpreter& js = page.js;
    const auto says = [&](const std::string& source, const std::string& expected) {
        const std::string actual = js.eval(source).to_string();
        if (actual != expected) std::cerr << source << "\n  expected " << expected << "\n  got      " << actual << "\n";
        assert(actual == expected);
    };
    const auto kind = "function kind(run) { try { return 'answered ' + run(); } catch (e) { return e.name; } }";
    js.eval(std::string("var memory = new WebAssembly.Memory({initial: 0, maximum: 4}); ") + kind);

    says("typeof WebAssembly.Memory.prototype.toResizableBuffer", "function");
    says("typeof WebAssembly.Memory.prototype.toFixedLengthBuffer", "function");
    says("WebAssembly.Memory.prototype.toResizableBuffer.length", "0");
    says("WebAssembly.Memory.prototype.toFixedLengthBuffer.length", "0");
    says("kind(function () { WebAssembly.Memory.prototype.toResizableBuffer.call({}); })", "TypeError");
    says("kind(function () { WebAssembly.Memory.prototype.toFixedLengthBuffer.call({}); })", "TypeError");

    js.eval("var fixed = memory.buffer;");
    says("[fixed.resizable, fixed.detached, memory.toFixedLengthBuffer() === fixed].join()", "false,false,true");
    js.eval("var resized = memory.toResizableBuffer();");
    says("[resized !== fixed, fixed.detached, resized.resizable, memory.buffer === resized, memory.toResizableBuffer() === resized].join()",
         "true,true,true,true,true");
    says("resized.maxByteLength", "262144");
    says("resized.byteLength", "0");
    js.eval("var unlimited = new WebAssembly.Memory({initial: 0});"
            "var unlimitedBuffer = unlimited.toResizableBuffer();");
    says("unlimitedBuffer.maxByteLength", "4294967296");

    js.eval("resized.resize(2 * 65536);");
    says("[resized.byteLength, memory.buffer.byteLength].join()", "131072,131072");
    says("kind(function () { resized.resize(3 * 65536 - 1); })", "RangeError");
    says("kind(function () { resized.resize(65536); })", "RangeError");
    says("kind(function () { resized.transfer(); })", "TypeError");
    says("kind(function () { resized.transferToFixedLength(); })", "TypeError");
    says("kind(function () { resized.transferToImmutable(); })", "TypeError");

    // Growing the Wasm memory grows a resizable buffer in place. A zero-page
    // grow is still a successful grow for the fixed-buffer control below.
    js.eval("var beforeGrow = memory.buffer;");
    says("[memory.grow(1), memory.buffer === beforeGrow, beforeGrow.byteLength].join()", "2,true,196608");
    says("[memory.grow(0), memory.buffer === beforeGrow, beforeGrow.byteLength].join()", "3,true,196608");

    js.eval("var fixedAgain = memory.toFixedLengthBuffer();");
    says("[fixedAgain !== resized, resized.detached, fixedAgain.resizable, memory.buffer === fixedAgain, memory.toFixedLengthBuffer() === fixedAgain].join()",
         "true,true,false,true,true");
    js.eval("var fixedBeforeGrow = memory.buffer;");
    says("[memory.grow(1), fixedBeforeGrow.detached, memory.buffer === fixedBeforeGrow, memory.buffer.byteLength].join()",
         "3,true,false,262144");

    // Conversion preserves the bytes, and a buffer keeps its memory alive even
    // when the page drops its only Memory wrapper.
    js.eval("var other = new WebAssembly.Memory({initial: 1, maximum: 2});"
            "var otherFixed = other.buffer; new Uint8Array(otherFixed)[0] = 42;"
            "var otherResizable = other.toResizableBuffer();");
    says("[otherResizable.byteLength, new Uint8Array(otherResizable)[0], otherFixed.detached].join()", "65536,42,true");
    js.eval("var keptBuffer = other.toResizableBuffer(); other = null;");
    Heap::default_heap().collect_garbage();
    says("keptBuffer.resize(2 * 65536); keptBuffer.byteLength", "131072");
}
