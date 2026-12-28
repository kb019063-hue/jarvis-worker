// Phase 897, finding 897: a collection inside a transfer walk keeps the
// list. A MessagePort's transfer list is walked by script — the iterator's
// `next()` runs — and a collection served at a statement inside one of those
// calls must not free what the walk holds: the iterator, `next`, the entries
// read so far, or the peer endpoint the port check is about to ask for. The
// channel object that made the pair is a temporary and collectible, so before
// this phase the peer died with it, postMessage found no endpoint and sent
// nothing — the ArrayBuffer stayed whole (row 34:35 computed-style reads on
// one document left the allocation count where the next walk served a
// collection; thirty-four did not). Every answer here is the engine's own
// after the fix: the list is honoured, the buffer detaches.
TEST(a_collection_inside_a_transfer_walk_keeps_the_list) {
    using namespace litebird;

    TestPage page;
    JsInterpreter& js = page.js;

    // The row's own page: thirty-five elements of one document, one
    // computed-style read each, so the walk below runs over an allocation
    // count the reads have just pushed up.
    std::string html = "<!DOCTYPE html><html><body>";
    for (int i = 0; i < 35; ++i) html += "<div></div>";
    html += "</body></html>";
    js.load_page(html);
    js.notify_document_loaded();
    for (int i = 0; i < 35; ++i) {
        std::string script =
            "getComputedStyle(document.querySelectorAll('div')[" + std::to_string(i) + "]).width";
        assert(!js.eval(script).to_string().empty());
    }

    // The transfer as an array: the list is read without script, and the
    // buffer leaves detached.
    const std::string as_array = js.eval(R"JS(
        (function () {
            var ab = new ArrayBuffer(8);
            var p = new MessageChannel().port1;
            var out = 'no throw';
            try { p.postMessage({}, [ab]); } catch (e) { out = e.name + ': ' + e.message; }
            return out + ' byteLength=' + ab.byteLength;
        })()
    )JS").to_string();
    if (as_array != "no throw byteLength=0") std::cerr << "array list: " << as_array << "\n";
    assert(as_array == "no throw byteLength=0");

    // The transfer as an iterator whose first step pushes the allocation
    // count past the collection threshold: a collection is served inside the
    // walk, at a statement in `next()`. The walk must come out of it with
    // its entry, and the port must still find its peer — the list is
    // honoured and the buffer leaves detached.
    const std::string as_iterator = js.eval(R"JS(
        (function () {
            var ab = new ArrayBuffer(8);
            var p = new MessageChannel().port1;
            var o = {}, n = 0;
            o[Symbol.iterator] = function () {
                var it = {};
                it.next = function () {
                    n = n + 1;
                    if (n === 1) {
                        var junk = [];
                        for (var i = 0; i < 20000; i = i + 1) junk.push({i: i});
                        return { done: false, value: ab };
                    }
                    return { done: true };
                };
                return it;
            };
            var out = 'no throw';
            try { p.postMessage({}, o); } catch (e) { out = e.name + ': ' + e.message; }
            return out + ' byteLength=' + ab.byteLength;
        })()
    )JS").to_string();
    if (as_iterator != "no throw byteLength=0") std::cerr << "iterator list: " << as_iterator << "\n";
    assert(as_iterator == "no throw byteLength=0");
}
