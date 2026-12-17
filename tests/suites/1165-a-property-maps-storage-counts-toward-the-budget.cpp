// Phase 1165, finding 1165: property-map storage on the collector's byte
// budget — the numbers it moves, and the answers it must not.
//
// A property is not a cell. `o['k' + i] = i` a million times makes one object
// and a map of a million entries; the automatic collector counts cells, so the
// budget of Phase 1091 (which an array's places pay into) never heard of it.
// Since this phase an entry and its key are accounted when they enter the map,
// through `heap_account_spill` — a kilobyte at a time, because a property
// enters a map millions of times a run and taking the heap's mutex for each one
// cost 12 % of a loop of small objects.
//
// The first two lines are the bite: `control` is how many collections a loop
// that allocates nothing provokes (one, at a safe point, on both builds), and
// `spill` is how many the same loop provokes when each iteration adds a
// property. On `main` at the parent commit they are `control 1 spill 1`; here
// they are `control 1 spill 3`, because 300,000 entries of about sixty bytes is
// eighteen megabytes and the budget is sixteen.
//
// The other nine lines are the answers that must not move, and they are Node
// v22.22.3's and Chromium 158's, line for line: the integer-first key order,
// `defineProperty`'s hidden property, a getter counted per read, `delete`, the
// `for`-`in` walk, a spread, `JSON.stringify`, and twenty keys summed.
TEST(a_property_maps_storage_counts_toward_the_budget) {
    TestPage page(TestPage::WithUrl{});
    JsInterpreter& js = page.js;
    js.load_page(R"html(<!DOCTYPE html><html><body>
        <script>
        window.__r = { lines: [] };
        </script>
        </body></html>)html");
    js.notify_document_loaded();

    // ---- the bite: storage the collector could not see ------------------
    const auto base = std::stoll(js.eval("String(gc().collections_count)").to_string());
    js.eval("for (var i = 0; i < 300000; i++) { var n = i; }");
    const auto control = std::stoll(js.eval("String(gc().collections_count)").to_string()) - base;
    const auto before = std::stoll(js.eval("String(gc().collections_count)").to_string());
    js.eval("var big = {}; for (var i = 0; i < 300000; i++) big['k' + i] = i;");
    const auto spill = std::stoll(js.eval("String(gc().collections_count)").to_string()) - before;
    // 300,000 entries of about sixty bytes is eighteen megabytes against a
    // sixteen-megabyte budget: the map alone asks for a collection, where a
    // loop that allocates nothing asks for none.
    assert(js.eval("Object.keys(big).length").to_string() == "300000");
    assert(spill > control);

    // ---- the answers, which the accounting must not touch ----------------
    js.load_page(R"html(<!DOCTYPE html><html><body>
        <script>
        window.__r = { lines: [] };
function OUT(s) { window.__r.lines.push(s); }
// property map semantics that must not move: order, accessors, delete, defineProperty, spread
var o = {};
o.b = 1; o['2'] = 'two'; o.a = 2; o['1'] = 'one';
OUT('order ' + Object.keys(o).join(','));
Object.defineProperty(o, 'hidden', { value: 3, enumerable: false });
OUT('names ' + Object.getOwnPropertyNames(o).length + ' hidden ' + o.hidden + ' in ' + ('hidden' in o));
var getter = 0; Object.defineProperty(o, 'g', { get: function () { return ++getter; }, enumerable: true, configurable: true });
OUT('getter ' + o.g + o.g + ' keys ' + Object.keys(o).join(','));
delete o.b;
OUT('after delete ' + Object.keys(o).join(',') + ' b ' + ('b' in o));
var copy = {}; for (var k in o) copy[k] = o[k];
OUT('for-in ' + Object.keys(copy).join(','));
OUT('spread ' + JSON.stringify(Object.getOwnPropertyNames({ ...o })));
OUT('json ' + JSON.stringify({ a: 1, b: [1, 2], c: { d: 3 } }));
var twenty = {}; for (var i = 0; i < 20; i++) twenty['p' + i] = i;
OUT('twenty ' + Object.keys(twenty).length + ' sum ' + Object.keys(twenty).reduce(function (s, k) { return s + twenty[k]; }, 0));

        </script>
        </body></html>)html");
    js.notify_document_loaded();
    assert(js.eval("window.__r.lines.join('\\n')").to_string() ==
           "order 1,2,b,a\nnames 5 hidden 3 in true\ngetter 12 keys 1,2,b,a,g\nafter delete 1,2,a,g b false\nfor-in 1,2,a,g\nspread [\"1\",\"2\",\"a\",\"g\"]\njson {\"a\":1,\"b\":[1,2],\"c\":{\"d\":3}}\ntwenty 20 sum 190");
}
