// Phase 1114, finding 1114: what a typed array's constructor says no with, and
// what `%TypedArray%.from` does with `null`.
//
// ECMA-262 §23.2.5.1 reads the length and the byteOffset with `? ToIndex` — a
// RangeError for a negative or too-large number — and says "throw a RangeError"
// at each of its three bounds steps (the byteOffset a multiple of the element
// size, the buffer length a multiple of it, and the view inside the buffer).
// This engine answered **TypeError** to every one of them, and §23.2.2.1's
// `%TypedArray%.from` never did its `ToObject(items)`: `from(null)` and
// `from(undefined)` made a view of no elements where the standard throws.
//
// The 39 lines below are Node v22.22.3's and Chromium 158's, line for line: the
// same script printed them through `node`, through `tools/watch/chrome.sh` and
// through `build/litebird`, and the three outputs were identical before this
// suite was written. They hold the name of every refusal (the sentence is this
// engine's own, as `Illegal invocation` is in finding 1076) and, beside them,
// the cases that must go on working: a length of 3, a window into a buffer, a
// view of another view, `from` of an array, a string and an iterable, `set` with
// an offset that is inside, `subarray(-1)`, and a `DataView` of a window.
TEST(a_typed_arrays_bounds_are_a_rangeerror) {
    TestPage page(TestPage::WithUrl{});
    JsInterpreter& js = page.js;
    js.load_page(R"html(<!DOCTYPE html><html><body>
        <script>
        window.__r = { lines: [] };
function OUT(s) { window.__r.lines.push(s); }
function n(label, f) { try { OUT(label + ' => ' + String(f())); } catch (e) { OUT(label + ' => ' + e.name); } }
n('ctor: length -1', function () { return new Uint8Array(-1).length; });
n('ctor: length -1.5', function () { return new Uint8Array(-1.5).length; });
n('ctor: length -Infinity', function () { return new Uint8Array(-Infinity).length; });
n('ctor: length a symbol', function () { return new Uint8Array(Symbol()).length; });
n('ctor: length 3', function () { return new Uint8Array(3).length; });
n('ctor: length -0', function () { return new Uint8Array(-0).length; });
n('ctor: length 1.9', function () { return new Uint8Array(1.9).length; });
n('ctor: length "3"', function () { return new Uint8Array('3').length; });
n('ctor: length too large', function () { return new Uint8Array(9007199254740991).length; });
n('ctor: buffer byteOffset -1', function () { return new Uint8Array(new ArrayBuffer(8), -1).length; });
n('ctor: buffer byteOffset -0.5', function () { return new Uint8Array(new ArrayBuffer(8), -0.5).length; });
n('ctor: buffer byteOffset past end', function () { return new Uint8Array(new ArrayBuffer(8), 9).length; });
n('ctor: buffer byteOffset a symbol', function () { return new Uint8Array(new ArrayBuffer(8), Symbol()).length; });
n('ctor: buffer length -1', function () { return new Uint8Array(new ArrayBuffer(8), 0, -1).length; });
n('ctor: buffer length past end', function () { return new Uint8Array(new ArrayBuffer(8), 0, 9).length; });
n('ctor: buffer offset and length past end', function () { return new Uint8Array(new ArrayBuffer(8), 1, 8).length; });
n('ctor: buffer offset not a multiple', function () { return new Uint16Array(new ArrayBuffer(8), 1).length; });
n('ctor: buffer length not a multiple', function () { return new Uint16Array(new ArrayBuffer(7)).length; });
n('ctor: buffer window', function () { return new Uint8Array(new ArrayBuffer(8), 2, 3).length; });
n('ctor: buffer whole', function () { return new Uint8Array(new ArrayBuffer(8)).length; });
n('ctor: a detached buffer', function () { var b = new ArrayBuffer(8); b.transfer(); return new Uint8Array(b).length; });
n('ctor: from another view', function () { return new Uint16Array(new Uint8Array([1, 2, 3])).join(','); });
n('from: null', function () { return Uint8Array.from(null).length; });
n('from: undefined', function () { return Uint8Array.from(undefined).length; });
n('from: a string', function () { return Uint8Array.from('ab').join(','); });
n('from: an array', function () { return Uint8Array.from([1, 2]).join(','); });
n('from: an iterable', function () { return Uint8Array.from(new Set([3, 4])).join(','); });
n('from: a length past the end', function () { return Uint8Array.from({ length: -1 }).length; });
n('set: an offset of -1', function () { var a = new Uint8Array(4); a.set([1], -1); return a.join(','); });
n('set: an offset a symbol', function () { var a = new Uint8Array(4); a.set([1], Symbol()); return a.join(','); });
n('set: a source too long', function () { var a = new Uint8Array(2); a.set([1, 2, 3]); return a.join(','); });
n('subarray: a begin of -1', function () { return new Uint8Array([1, 2, 3]).subarray(-1).join(','); });
n('DataView: byteOffset -1', function () { return new DataView(new ArrayBuffer(8), -1).byteLength; });
n('DataView: byteOffset past end', function () { return new DataView(new ArrayBuffer(8), 9).byteLength; });
n('DataView: byteLength -1', function () { return new DataView(new ArrayBuffer(8), 0, -1).byteLength; });
n('DataView: byteLength past end', function () { return new DataView(new ArrayBuffer(8), 0, 9).byteLength; });
n('DataView: a window', function () { return new DataView(new ArrayBuffer(8), 2, 3).byteLength; });
n('DataView: a get past the end', function () { return new DataView(new ArrayBuffer(2)).getUint32(0); });
n('the end', function () { return 'reached'; });

        </script>
        </body></html>)html");
    js.notify_document_loaded();

    // Every question, in the browser's own words, one line each.
    assert(js.eval("window.__r.lines.join('|')").to_string() ==
           "ctor: length -1 => RangeError|ctor: length -1.5 => RangeError|ctor: length -Infinity => RangeError|ctor: length a symbol => TypeError|ctor: length 3 => 3|ctor: length -0 => 0|ctor: length 1.9 => 1|ctor: length \"3\" => 3|ctor: length too large => RangeError|ctor: buffer byteOffset -1 => RangeError|ctor: buffer byteOffset -0.5 => 8|ctor: buffer byteOffset past end => RangeError|ctor: buffer byteOffset a symbol => TypeError|ctor: buffer length -1 => RangeError|ctor: buffer length past end => RangeError|ctor: buffer offset and length past end => RangeError|ctor: buffer offset not a multiple => RangeError|ctor: buffer length not a multiple => RangeError|ctor: buffer window => 3|ctor: buffer whole => 8|ctor: a detached buffer => TypeError|ctor: from another view => 1,2,3|from: null => TypeError|from: undefined => TypeError|from: a string => 0,0|from: an array => 1,2|from: an iterable => 3,4|from: a length past the end => 0|set: an offset of -1 => RangeError|set: an offset a symbol => TypeError|set: a source too long => RangeError|subarray: a begin of -1 => 3|DataView: byteOffset -1 => RangeError|DataView: byteOffset past end => RangeError|DataView: byteLength -1 => RangeError|DataView: byteLength past end => RangeError|DataView: a window => 3|DataView: a get past the end => RangeError|the end => reached");
}
