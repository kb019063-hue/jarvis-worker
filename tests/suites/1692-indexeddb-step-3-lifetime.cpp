// Phase 1692, finding 1692: IndexedDB, step 3 — how long a transaction lives,
// and what two transactions that touch one store do to each other.
//
// The standard says a transaction is *active* only in the task that made it and
// in the tasks its own requests are answered in, and that an overlapping write
// waits for the one before it. Both are order, and only a whole log shows
// order, so the assertion is the log: a `put` from a timer, from a task after
// `complete`, is a `TransactionInactiveError`; a `put` from a promise, from its
// own request's handler, is not; the second `readwrite` answers only after the
// first is complete and it reads what the first wrote; and a transaction that
// is asked for nothing still commits, before the timer that was set beside it.
TEST(indexeddb_step_3_lifetime) {
    TestPage page;
    auto& js = page.js;
    js.eval(R"JS(
        var log = [];
        function note(what) { log.push(what); }

        var open = indexedDB.open('life', 1);
        open.onupgradeneeded = function () { open.result.createObjectStore('s'); };
        open.onsuccess = function () { lifetime(open.result); };

        // 1. The task that made the transaction, a microtask of it, and a task
        //    that answers one of its requests: all three may use it. The
        //    answer's event names the request it answers, which is how a page
        //    reaches `result`.
        function lifetime(db) {
            var tx = db.transaction('s', 'readwrite');
            var store = tx.objectStore('s');
            store.put('a', 1);
            note('creating:ok');
            Promise.resolve().then(function () {
                store.put('b', 2);
                note('microtask:ok');
            });
            var read = store.get(1);
            read.onsuccess = function (event) {
                note('target:' + (event.target === read));
                note('read:' + read.result);
                store.put('c', 3);
                note('answer:ok');
            };
            tx.oncomplete = function () {
                note('complete');
                setTimeout(function () { afterwards(db, tx, store); }, 0);
            };
        }

        // 2. A task after `complete` may not use it — not the store it handed
        //    out, and not one asked of the transaction again.
        function afterwards(db, tx, store) {
            try { store.put('d', 4); note('later:ok'); }
            catch (err) { note('later:' + err.name); }
            try { tx.objectStore('s').get(1); note('again:ok'); }
            catch (err) { note('again:' + err.name); }
            together(db);
        }

        // 3. Two write scopes on one store, made in one task: the second's
        //    answer comes after the first's `complete`, and reads what it wrote.
        function together(db) {
            var first = db.transaction('s', 'readwrite');
            first.objectStore('s').put('one', 10);
            first.oncomplete = function () { note('first-complete'); };
            var second = db.transaction('s', 'readwrite');
            second.objectStore('s').put('two', 20);
            var read = second.objectStore('s').get(10);
            read.onsuccess = function () { note('second-read:' + read.result); };
            second.oncomplete = function () {
                note('second-complete');
                empty(db);
            };
            note('second-made');
        }

        // 4. A transaction that is asked for nothing commits all the same, and
        //    before the timer set beside it.
        function empty(db) {
            var none = db.transaction('s');
            none.oncomplete = function () { note('empty-complete'); };
            setTimeout(function () { readback(db); }, 0);
        }

        // 5. What the store holds: a, b, c, one and two — and nothing of the
        //    write that was refused.
        function readback(db) {
            var read = db.transaction('s');
            var store = read.objectStore('s');
            var count = store.count();
            count.onsuccess = function () { note('count:' + count.result); };
            var four = store.get(4);
            four.onsuccess = function () { note('four:' + four.result); };
            var ten = store.get(10);
            ten.onsuccess = function () { note('ten:' + ten.result); };
            read.oncomplete = function () { note('done'); console.log(log.join('\n')); };
        }
    )JS");
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(10);
    while (js.eval("log[log.length - 1] !== 'done'").is_truthy() && std::chrono::steady_clock::now() < deadline) {
        EventLoop::default_loop().tick();
        EventLoop::default_loop().run_microtasks();
        std::this_thread::sleep_for(std::chrono::milliseconds(2));
    }
    const std::string log = js.eval("log.join('|')").to_string();
    const std::string expected =
        "creating:ok"
        "|microtask:ok"
        "|target:true"
        "|read:a"
        "|answer:ok"
        "|complete"
        "|later:TransactionInactiveError"
        "|again:TransactionInactiveError"
        "|second-made"
        "|first-complete"
        "|second-read:one"
        "|second-complete"
        "|empty-complete"
        "|count:5"
        "|four:undefined"
        "|ten:one"
        "|done";
    assert(log == expected);
}
