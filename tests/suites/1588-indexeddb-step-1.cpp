// Phase 1588, finding 1588: IndexedDB, step 1 — `indexedDB.open` and
// `deleteDatabase`, versions with `upgradeneeded`, object stores with a key path
// and a key generator, and `put`/`add`/`get`/`delete`/`clear`/`count` through a
// transaction, in memory.
//
// The page here is the ordinary one: open a database for the first time, create
// a store inside `upgradeneeded`, write three records through one transaction
// and read them back in another. Each answer is pushed onto `log` in the order
// the standard says the tasks arrive, and the suite drains the loop until the
// page says it is done.
TEST(indexeddb_step_1_store_and_requests) {
    TestPage page;
    auto& js = page.js;
    js.eval(R"JS(
        var log = [], done = false;
        function note(what) { log.push(what); }
        note('typeof:' + typeof indexedDB);
        note('illegal:' + (function () { try { new IDBFactory(); return 'no'; } catch (e) { return e.name; } })());

        var open = indexedDB.open('shop', 1);
        note('pending:' + open.readyState);
        open.onupgradeneeded = function (e) {
            note('upgrade:' + e.oldVersion + '->' + e.newVersion + ':' + open.readyState);
            var db = open.result;
            var items = db.createObjectStore('items', { keyPath: 'id' });
            note('store:' + items.name + ':' + items.keyPath + ':' + items.autoIncrement);
            db.createObjectStore('codes', { autoIncrement: true });
        };
        open.onerror = function () { note('open-error:' + open.error.name); };
        open.onsuccess = function () {
            var db = open.result;
            note('opened:' + db.name + ':v' + db.version + ':' + db.objectStoreNames.join(','));

            var write = db.transaction(['items'], 'readwrite');
            var items = write.objectStore('items');
            var put1 = items.put({ id: 1, name: 'one' });
            var put2 = items.put({ id: 2, name: 'two' });
            var dup = items.add({ id: 1, name: 'again' });
            dup.onerror = function (event) {
                // A failed request aborts its transaction unless the page cancels
                // the event (Phase 1642). This one means to go on.
                event.preventDefault();
                note('add-dup:' + dup.error.name);
            };
            put1.onsuccess = function () { note('put1:' + put1.result); };
            put2.onsuccess = function () { note('put2:' + put2.result); };
            var count = items.count();
            count.onsuccess = function () { note('count1:' + count.result); };
            write.oncomplete = function () {
                note('write-complete');
                var read = db.transaction('items');
                var store = read.objectStore('items');
                var got = store.get(2);
                got.onsuccess = function () { note('get:' + got.result.name); };
                var missing = store.get(99);
                missing.onsuccess = function () { note('missing:' + missing.result); };
                read.oncomplete = function () {
                    note('read-complete');
                    var clearTx = db.transaction('items', 'readwrite');
                    var clearStore = clearTx.objectStore('items');
                    var cleared = clearStore.clear();
                    cleared.onsuccess = function () { note('cleared:' + cleared.result); };
                    var after = clearStore.count();
                    after.onsuccess = function () { note('count2:' + after.result); };
                    clearTx.oncomplete = function () {
                        note('clear-complete');
                        // A higher version asks the connections that are open
                        // to close first (Phase 1801: `versionchange`, then
                        // `blocked` on this request), which a page does by
                        // closing them — so this one does, as a browser's must.
                        db.close();
                        var second = indexedDB.open('shop', 1);
                        second.onupgradeneeded = function () { note('unexpected-upgrade'); };
                        second.onsuccess = function () {
                            note('again:v' + second.result.version);
                            second.result.close();
                        };
                        var lower = indexedDB.open('shop', 1);
                        lower.onsuccess = function () { lower.result.close(); };
                        var old = indexedDB.open('shop', 3);
                        old.onupgradeneeded = function () { note('raise'); };
                        old.onsuccess = function () {
                            var down = indexedDB.open('shop', 2);
                            down.onerror = function () { note('version-error:' + down.error.name); };
                            down.onsuccess = function () { note('unexpected-lower'); done = true; };
                        };
                    };
                };
            };
        };
        var codes = null;
    )JS");
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(10);
    while (!js.eval("done").is_truthy() && std::chrono::steady_clock::now() < deadline) {
        EventLoop::default_loop().tick();
        EventLoop::default_loop().run_microtasks();
        std::this_thread::sleep_for(std::chrono::milliseconds(2));
    }
    const std::string log = js.eval("log.join('|')").to_string();
    const std::string expected =
        "typeof:object"
        "|illegal:TypeError"
        "|pending:pending"
        "|upgrade:0->1:pending"
        "|store:items:id:false"
        "|opened:shop:v1:items,codes"
        "|put1:1"
        "|put2:2"
        "|add-dup:ConstraintError"
        "|count1:2"
        "|write-complete"
        "|get:two"
        "|missing:undefined"
        "|read-complete"
        "|cleared:undefined"
        "|count2:0"
        "|clear-complete"
        "|again:v1"
        "|raise"
        "|version-error:VersionError";
    assert(log == expected);
}
