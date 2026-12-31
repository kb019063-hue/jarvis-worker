// Phase 1618, finding 1618: IndexedDB, step 2 — the order of keys the standard
// gives them (number, date, string, binary, array), `IDBKeyRange` with `only`,
// `lowerBound`, `upperBound`, `bound` and `contains`, and `IDBFactory.cmp`.
//
// Step 1 held keys as numbers, strings and arrays of those, and a `Date` or a
// buffer was a DataError. The order matters to a page even in memory: a range
// over a store is answered by comparing keys, so `count(IDBKeyRange.lowerBound(2))`
// counts the dates too — a date sorts above every number.
TEST(indexeddb_step_2_key_order_and_ranges) {
    TestPage page;
    auto& js = page.js;
    js.eval(R"JS(
        var log = [];
        function note(what) { log.push(what); }

        note('cmp:' + indexedDB.cmp(1, 2) + ',' + indexedDB.cmp(2, 2) + ',' + indexedDB.cmp(3, 2));
        note('date-above-number:' + indexedDB.cmp(new Date(0), 0));
        note('string-above-date:' + indexedDB.cmp('a', new Date(0)));
        note('binary-above-string:' + indexedDB.cmp(new Uint8Array([1]), 'zzz'));
        note('binary-order:' + indexedDB.cmp(new Uint8Array([1]), new Uint8Array([1, 0])));
        note('array-above-binary:' + indexedDB.cmp([1], new Uint8Array([9])));
        try { indexedDB.cmp({}, 1); } catch (e) { note('not-a-key:' + e.name); }
        try { new IDBKeyRange(); } catch (e) { note('illegal:' + e.name); }

        var bound = IDBKeyRange.bound(1, 5);
        note('bound:' + bound.lower + ',' + bound.upper + ',' + bound.lowerOpen + ',' +
             bound.upperOpen + ',' + bound.contains(3) + ',' + bound.contains(6));
        var lower = IDBKeyRange.lowerBound(2, true);
        note('lower-bound:' + lower.lower + ',' + lower.upper + ',' + lower.lowerOpen + ',' +
             lower.contains(2) + ',' + lower.contains(3));
        var only = IDBKeyRange.only('k');
        note('only:' + only.lower + ',' + only.upper + ',' + only.contains('k') + ',' + only.contains('j'));
        try { IDBKeyRange.bound(5, 1); } catch (e) { note('bound-order:' + e.name); }
        try { IDBKeyRange.bound(2, 2, true, false); } catch (e) { note('bound-open-equal:' + e.name); }

        var open = indexedDB.open('ranges', 1);
        open.onupgradeneeded = function () { open.result.createObjectStore('k'); };
        open.onsuccess = function () {
            var db = open.result;
            var write = db.transaction('k', 'readwrite');
            var store = write.objectStore('k');
            [1, 2, 3, 7].forEach(function (n) { store.put('v' + n, n); });
            store.put('dated', new Date(1000));
            write.oncomplete = function () {
                var read = db.transaction('k');
                var again = read.objectStore('k');
                var counts = again.count(IDBKeyRange.lowerBound(2));
                counts.onsuccess = function () { note('count-lower:' + counts.result); };
                var first = again.get(IDBKeyRange.bound(2, 7));
                first.onsuccess = function () { note('get-first-in-range:' + first.result); };
                var byDate = again.get(new Date(1000));
                byDate.onsuccess = function () { note('date-key:' + byDate.result); };
                read.oncomplete = function () {
                    var cutting = db.transaction('k', 'readwrite');
                    var cut = cutting.objectStore('k');
                    var removed = cut.delete(IDBKeyRange.upperBound(2));
                    removed.onsuccess = function () { note('deleted:' + removed.result); };
                    var left = cut.count();
                    left.onsuccess = function () { note('left:' + left.result); };
                    cutting.oncomplete = function () {
                        note('done');
                        console.log(log.join('\n'));
                    };
                };
            };
        };
    )JS");
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(10);
    while (js.eval("log[log.length - 1] !== 'done'").is_truthy() && std::chrono::steady_clock::now() < deadline) {
        EventLoop::default_loop().tick();
        EventLoop::default_loop().run_microtasks();
        std::this_thread::sleep_for(std::chrono::milliseconds(2));
    }
    const std::string log = js.eval("log.join('|')").to_string();
    const std::string expected =
        "cmp:-1,0,1"
        "|date-above-number:1"
        "|string-above-date:1"
        "|binary-above-string:1"
        "|binary-order:-1"
        "|array-above-binary:1"
        "|not-a-key:DataError"
        "|illegal:TypeError"
        "|bound:1,5,false,false,true,false"
        "|lower-bound:2,undefined,true,false,true"
        "|only:k,k,true,false"
        "|bound-order:DataError"
        "|bound-open-equal:DataError"
        "|count-lower:4"
        "|get-first-in-range:v2"
        "|date-key:dated"
        "|deleted:undefined"
        "|left:3"
        "|done";
    assert(log == expected);
}
