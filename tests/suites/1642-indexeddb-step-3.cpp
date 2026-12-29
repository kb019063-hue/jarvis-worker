// Phase 1642, finding 1642: IndexedDB, step 3 — a transaction's own life. What
// `abort()` puts back, a transaction that dies with a request that fails unless
// the page cancels the event, `transaction.error`, and the requests still in it
// when it goes.
//
// The four pages here are the four things a page can do to a transaction: drop
// it before its requests have run, let a request fail under it, cancel that
// failure, and keep it. The assertion is the whole log, order included — a
// request answering after its transaction is gone is the fault this step is
// written against, and only the order shows it.
TEST(indexeddb_step_3_abort_and_what_it_puts_back) {
    TestPage page;
    auto& js = page.js;
    js.eval(R"JS(
        var log = [];
        function note(what) { log.push(what); }

        var open = indexedDB.open('tx', 1);
        open.onupgradeneeded = function () { open.result.createObjectStore('s'); };
        open.onsuccess = function () {
            var db = open.result;
            var seed = db.transaction('s', 'readwrite');
            seed.objectStore('s').put('one', 1);
            seed.oncomplete = function () { first(db); };
        };

        // 1. `abort()` before the requests have run: nothing is written, and the
        //    requests still inside it are failed with AbortError.
        function first(db) {
            var write = db.transaction('s', 'readwrite');
            var store = write.objectStore('s');
            note('error-before:' + write.error);
            var put = store.put('two', 2);
            var later = store.put('three', 3);
            put.onsuccess = function () { note('put-after-abort'); };
            put.onerror = function () { note('put-error:' + put.error.name); };
            later.onerror = function () { note('later-error:' + later.error.name); };
            write.oncomplete = function () { note('write-complete'); };
            write.onabort = function () {
                note('abort:' + write.error.name);
                second(db);
            };
            write.abort();
        }

        // 2. a request that fails without being cancelled takes the transaction:
        //    the duplicate `add` is the case a page hits by accident.
        function second(db) {
            var write = db.transaction('s', 'readwrite');
            var store = write.objectStore('s');
            var put = store.put('deux', 2);
            put.onsuccess = function () {
                var dup = store.add('DEUX AGAIN', 2);
                dup.onerror = function () { note('dup:' + dup.error.name); };
                var after = store.get(1);
                after.onerror = function () { note('after-error:' + after.error.name); };
                after.onsuccess = function () { note('after-success:' + after.result); };
            };
            write.oncomplete = function () { note('second-complete'); };
            write.onabort = function () {
                note('second-abort:' + write.error.name);
                third(db);
            };
        }

        // 3. the same, cancelled: the page keeps its transaction and its work.
        function third(db) {
            var write = db.transaction('s', 'readwrite');
            var store = write.objectStore('s');
            var put = store.put('trois', 3);
            put.onsuccess = function () {
                var dup = store.add('TROIS AGAIN', 3);
                dup.onerror = function (event) { event.preventDefault(); note('cancelled:' + dup.error.name); };
                var after = store.get(3);
                after.onsuccess = function () { note('kept-success:' + after.result); };
            };
            write.oncomplete = function () {
                note('third-complete');
                fourth(db);
            };
            write.onabort = function () { note('third-abort'); };
        }

        // 4. what is in the store at the end: 1 from the seed, 2 from the
        //    transaction that went through, 3 from the one that was cancelled —
        //    and nothing from the two that were aborted.
        function fourth(db) {
            var read = db.transaction('s');
            var store = read.objectStore('s');
            var count = store.count();
            count.onsuccess = function () { note('count:' + count.result); };
            var three = store.get(3);
            three.onsuccess = function () { note('three:' + three.result); };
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
        "error-before:undefined"
        "|put-error:AbortError"
        "|later-error:AbortError"
        "|abort:AbortError"
        "|dup:ConstraintError"
        "|after-error:AbortError"
        "|second-abort:AbortError"
        "|cancelled:ConstraintError"
        "|kept-success:trois"
        "|third-complete"
        "|count:2"
        "|three:trois"
        "|done";
    assert(log == expected);
}
