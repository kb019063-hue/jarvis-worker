// Phase 1796, finding 1796: `isTrusted` is an own accessor of every event, and
// the getter it holds is one per interface per realm — not one per event.
//
// The 19 lines below are Chromium 158's, line for line: the same script printed
// them through `tools/watch/chrome.sh` and through `build/litebird`, and the two
// outputs were identical before this suite was written — the descriptor's flags,
// the getter's own `name` and `length`, two `Event`s answering the same function
// where an `Event` and a `MouseEvent` do not, a subclass sharing its base
// interface's, `Reflect.construct(Event, ..., MouseEvent)` keeping `Event`'s, a
// frame's realm having its own, and the prototype and own name lists.
//
// WPT asks exactly one of these, in `dom/events/Event-isTrusted.any.js`:
// `desc1.get === desc2.get` for two events of the same interface.

TEST(an_events_is_trusted_getter_is_one_function_per_interface) {
    using namespace litebird;
    TestPage page(TestPage::WithUrl{});
    page.load(R"HTML(<!DOCTYPE html><html><body><p>x</p></body></html>)HTML");
    page.js.eval("window.__r = { lines: [] };");
    page.js.eval(R"JS(
function OUT(s) { window.__r.lines.push(s); }
function g(e) { var d = Object.getOwnPropertyDescriptor(e, "isTrusted"); return d === undefined ? "none" : d.get; }
function same(a, b) { return g(a) === g(b); }
var d1 = Object.getOwnPropertyDescriptor(new Event("x"), "isTrusted");
OUT("own accessor: get=" + typeof d1.get + " set=" + d1.set + " enumerable=" + d1.enumerable + " configurable=" + d1.configurable);
OUT("getter meta: name=" + d1.get.name + " length=" + d1.get.length);
OUT("Event vs Event: " + same(new Event("a"), new Event("b")));
OUT("Mouse vs Mouse: " + same(new MouseEvent("a"), new MouseEvent("b")));
OUT("Event vs Mouse: " + same(new Event("a"), new MouseEvent("b")));
OUT("Focus vs Focus: " + same(new FocusEvent("a"), new FocusEvent("b")));
OUT("Custom vs Custom: " + same(new CustomEvent("a"), new CustomEvent("b")));
OUT("Custom vs Event: " + same(new CustomEvent("a"), new Event("b")));
OUT("createEvent vs new Event: " + same(document.createEvent("Event"), new Event("b")));
OUT("createEvent MouseEvent vs new: " + same(document.createEvent("MouseEvent"), new MouseEvent("b")));
class E extends Event {}
class M extends MouseEvent {}
OUT("subclass vs Event: " + same(new E("a"), new Event("b")));
OUT("subclass Mouse vs Mouse: " + same(new M("a"), new MouseEvent("b")));
OUT("reflect.construct: " + same(Reflect.construct(Event, ["a"], MouseEvent), new MouseEvent("b")));
var f = document.createElement("iframe");
f.srcdoc = "<p>x</p>";
document.body.appendChild(f);
var w = f.contentWindow;
OUT("frame vs page: " + same(new w.Event("a"), new Event("b")));
OUT("frame vs frame: " + same(new w.Event("a"), new w.Event("b")));
OUT("reads: " + new Event("a").isTrusted + " " + new w.Event("a").isTrusted);
OUT("delete: " + (delete new Event("a").isTrusted));
OUT("proto names: " + Object.getOwnPropertyNames(Event.prototype).length + " own names: " + Object.getOwnPropertyNames(new FocusEvent("f")).join("|"));
)JS");
    const std::string expected =
        "own accessor: get=function set=undefined enumerable=true configurable=false\n"
        "getter meta: name=get isTrusted length=0\n"
        "Event vs Event: true\n"
        "Mouse vs Mouse: true\n"
        "Event vs Mouse: false\n"
        "Focus vs Focus: true\n"
        "Custom vs Custom: true\n"
        "Custom vs Event: false\n"
        "createEvent vs new Event: true\n"
        "createEvent MouseEvent vs new: true\n"
        "subclass vs Event: true\n"
        "subclass Mouse vs Mouse: true\n"
        "reflect.construct: false\n"
        "frame vs page: false\n"
        "frame vs frame: true\n"
        "reads: false false\n"
        "delete: false\n"
        "proto names: 22 own names: isTrusted";
    assert(page.js.eval("window.__r.lines.join(String.fromCharCode(10))").to_string() == expected);
}
