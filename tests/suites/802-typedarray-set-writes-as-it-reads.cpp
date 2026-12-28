// `%TypedArray%.prototype.set` writes each element as it reads it, and takes
// any source the standard allows, including a primitive.
//
// §23.2.1.6 SetTypedArrayFromArrayLike reads index k, converts it, and writes
// index k, then moves to k+1. The engine used to read the whole source into a
// list first and write only after every read had succeeded, which changes three
// things a script can see:
//
//     source getter throws at index 2 of [42, 43, ?, 44]
//       Node:   sample is [42, 43, 3, 4]    (the writes before the throw stay)
//       engine: sample is [1, 2, 3, 4]      (nothing was written)
//
//     a getter on the source reads the target
//       Node:   calls are [0,"0,0,0,0,0", 1,"0,42,0,0,0", 2,"0,42,43,0,0"]
//       engine: every call sees the target as it was before the set began
//
// §23.2.3.24 step 3 also applies ToObject to the source, so a string is a
// source. `new Int8Array([1,2,3,4,5]).set("678", 1)` is [1,6,7,8,5]; the
// engine threw "the source is not an object" instead.
//
// The typed-array source keeps its own algorithm, §23.2.1.5, which reads the
// whole source before writing, because the two views can share a buffer. The
// overlap case pins that: `a.set(a.subarray(0,3), 2)` on [1,2,3,4,5] is
// [1,2,1,2,3], and a write-as-you-read loop would give [1,2,1,2,1].
TEST(typedarray_set_writes_as_it_reads) {
    using namespace litebird;

    TestPage page;
    JsInterpreter& js = page.js;
    const auto run = [&](const char* source) { return js.eval(source).to_string(); };

    // ---- a primitive source is wrapped, and a number or boolean sets nothing
    {
        const std::string out = run(R"JS(
            (function () {
                var a = new Int8Array([1,2,3,4,5]); a.set("678", 1);
                var b = new Int8Array([1,2,3]); b.set(0);
                var c = new Int8Array([1,2,3]); c.set(true, 2);
                return [a.join(','), b.join(','), c.join(',')].join('|');
            })()
        )JS");
        assert(out == "1,6,7,8,5|1,2,3|1,2,3");
    }

    // ---- a throwing getter leaves the elements before it written ---------
    {
        const std::string out = run(R"JS(
            (function () {
                var obj = { length: 4, 0: 42, 1: 43, 3: 44 };
                Object.defineProperty(obj, "2", { get: function () { throw new Error("BOOM"); } });
                var t = new Int8Array([1,2,3,4]);
                var caught = '';
                try { t.set(obj); } catch (e) { caught = e.message; }
                return caught + '|' + t.join(',');
            })()
        )JS");
        assert(out == "BOOM|42,43,3,4");
    }

    // ---- each read sees the writes made before it ------------------------
    {
        const std::string out = run(R"JS(
            (function () {
                var sample = new Int8Array([0,0,0,0,0]);
                var calls = [];
                var obj = { length: 3 };
                [0,1,2].forEach(function (i) {
                    Object.defineProperty(obj, i, { get: function () {
                        calls.push(i); calls.push(sample.join());
                        return 42 + i;
                    } });
                });
                Object.defineProperty(obj, 3, { get: function () { throw new Error("obj[3] read"); } });
                sample.set(obj, 1);
                return sample.join(',') + '|' + calls.join(';');
            })()
        )JS");
        assert(out == "0,42,43,44,0|0;0,0,0,0,0;1;0,42,0,0,0;2;0,42,43,0,0");
    }

    // ---- an overlapping typed-array source is read before it is written --
    {
        const std::string out = run(R"JS(
            (function () {
                var a = new Int8Array([1,2,3,4,5]);
                a.set(a.subarray(0, 3), 2);
                return a.join(',');
            })()
        )JS");
        assert(out == "1,2,1,2,3");
    }

    // ---- the range checks still come before any read or write -----------
    {
        const std::string out = run(R"JS(
            (function () {
                var r = [];
                try { new Int8Array(3).set([1,2,3,4]); } catch (e) { r.push(e.name); }
                try { new Int8Array(3).set([1,2], 5); } catch (e) { r.push(e.name); }
                try { new Int8Array(3).set([1,2], -1); } catch (e) { r.push(e.name); }
                var t = new Int8Array(4); t.set({ length: -1 });
                r.push(t.join(','));
                return r.join('|');
            })()
        )JS");
        assert(out == "RangeError|RangeError|RangeError|0,0,0,0");
    }
}
