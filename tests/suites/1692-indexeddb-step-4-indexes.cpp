// Phase 1692, finding 1692: IndexedDB, step 4 — indexes, and the two `getAll`s.
//
// An index in this store is not a second copy of anything: a query walks the
// records and asks each one for the keys its key path names. So what an index
// answers, and the order it answers in, are the whole of it — and the log
// below is asserted in order, because an index that answers in record order
// rather than index order answers the same values and is still wrong.
TEST(indexeddb_step_4_indexes) {
    TestPage page;
    auto& js = page.js;
    js.eval(R"JS(
        var log = [];
        function note(what) { log.push(what); }

        var open = indexedDB.open('ix4', 1);
        open.onupgradeneeded = function () {
            var store = open.result.createObjectStore('s', { keyPath: 'id' });
            store.createIndex('byName', 'name');
            var byCity = store.createIndex('byCity', 'addr.city');
            var uniq = store.createIndex('byEmail', 'email', { unique: true });
            var tags = store.createIndex('byTag', 'tags', { multiEntry: true });
            note('indexNames:' + store.indexNames.join(','));
            note('keyPath:' + byCity.keyPath);
            note('flags:' + uniq.unique + ',' + uniq.multiEntry + ','
                 + store.index('byTag').multiEntry);
            note('same-store:' + (byCity.objectStore === store));
            store.add({ id: 1, name: 'Ada', addr: { city: 'London' }, email: 'a@x', tags: ['x', 'y'] });
            store.add({ id: 2, name: 'Alan', addr: { city: 'London' }, email: 'b@x', tags: ['y'] });
            store.add({ id: 3, name: 'Grace', addr: { city: 'NY' }, email: 'c@x', tags: [] });
        };
        open.onsuccess = function () { reading(open.result); };

        // 1. What an index answers: `get`, `getKey`, `count`, `getAll`,
        //    `getAllKeys`, a key path into an object, a range, a multiEntry
        //    index (one entry per element of the array), and a record whose key
        //    path names nothing being in no index at all.
        function reading(db) {
            var tx = db.transaction('s');
            var store = tx.objectStore('s');
            var city = store.index('byCity');
            var count = city.count(IDBKeyRange.only('London'));
            count.onsuccess = function () { note('london:' + count.result); };
            var names = city.getAll('London');
            names.onsuccess = function () { note('in-london:' + names.result.map(function (r) { return r.name; }).join(',')); };
            var cityKeys = city.getAllKeys();
            cityKeys.onsuccess = function () { note('index-order:' + cityKeys.result.join(',')); };
            var tagged = store.index('byTag').getAllKeys('y');
            tagged.onsuccess = function () { note('tagged-y:' + tagged.result.join(',')); };
            var one = store.index('byEmail').get('b@x');
            one.onsuccess = function () { note('by-email:' + one.result.name); };
            var nobody = store.index('byName').getKey('Nobody');
            nobody.onsuccess = function () { note('missing:' + nobody.result); };
            var all = store.getAll();
            all.onsuccess = function () { note('all:' + all.result.length + ',' + all.result[0].name); };
            var some = store.getAllKeys(null, 2);
            some.onsuccess = function () { note('two-keys:' + some.result.join(',')); };
            tx.oncomplete = function () { duplicates(db); };
        }

        // 2. A unique index is a constraint on the store: a second record with
        //    the same key is a ConstraintError, and the page that cancels the
        //    event keeps its transaction and its store.
        function duplicates(db) {
            var tx = db.transaction('s', 'readwrite');
            var store = tx.objectStore('s');
            var dup = store.add({ id: 4, name: 'Dup', email: 'a@x' });
            dup.onerror = function (event) { note('duplicate:' + dup.error.name); event.preventDefault(); };
            tx.oncomplete = function () {
                var read = db.transaction('s');
                read.objectStore('s').count().onsuccess = function (event) {
                    note('after-duplicate:' + event.target.result);
                    refusals(db);
                };
            };
            tx.onabort = function () { note('duplicate-aborted'); };
        }

        // 3. `createIndex` and `deleteIndex` belong to the version change
        //    transaction, and an index that is not there is a NotFoundError.
        function refusals(db) {
            var tx = db.transaction('s');
            var store = tx.objectStore('s');
            try { store.createIndex('late', 'name'); note('createIndex:ok'); }
            catch (err) { note('createIndex:' + err.name); }
            try { store.deleteIndex('byName'); note('deleteIndex:ok'); }
            catch (err) { note('deleteIndex:' + err.name); }
            try { store.index('nope'); note('index:ok'); }
            catch (err) { note('index:' + err.name); }
            tx.oncomplete = function () { upgrade(); };
        }

        // 4. An index over records that already clash could not be satisfied, so
        //    it is refused; one over records that do not is made, and deleted
        //    again, and `indexNames` says so.
        function upgrade() {
            var first = indexedDB.open('ix4b', 1);
            first.onupgradeneeded = function () {
                var store = first.result.createObjectStore('s', { keyPath: 'id' });
                store.add({ id: 1, name: 'same', group: 'a' });
                store.add({ id: 2, name: 'same', group: 'b' });
            };
            first.onsuccess = function () {
                first.result.close();
                var second = indexedDB.open('ix4b', 2);
                second.onupgradeneeded = function () {
                    var store = second.transaction.objectStore('s');
                    try { store.createIndex('byName', 'name', { unique: true }); note('clashing:ok'); }
                    catch (err) { note('clashing:' + err.name); }
                    store.createIndex('byGroup', 'group', { unique: true });
                    note('made:' + store.indexNames.join(','));
                    store.deleteIndex('byGroup');
                    note('deleted:' + store.indexNames.join(','));
                    store.createIndex('byName', 'name');
                };
                second.onsuccess = function () { sameTransaction(second.result); };
            };
        }

        // 5. An index reads what its transaction has already written, before
        //    that transaction commits — a `put` and a `get` through an index of
        //    it, in one transaction, in that order.
        function sameTransaction(db) {
            var tx = db.transaction('s', 'readwrite');
            var store = tx.objectStore('s');
            store.put({ id: 3, name: 'third', group: 'c' });
            var found = store.index('byName').get('third');
            found.onsuccess = function () { note('uncommitted:' + found.result.id); };
            var ranged = store.index('byName').getAll(IDBKeyRange.bound('t', 'u'));
            ranged.onsuccess = function () { note('ranged:' + ranged.result.map(function (r) { return r.id; }).join(',')); };
            tx.oncomplete = function () { note('done'); console.log(log.join('\n')); };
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
        "indexNames:byName,byCity,byEmail,byTag"
        "|keyPath:addr.city"
        "|flags:true,false,true"
        "|same-store:true"
        "|london:2"
        "|in-london:Ada,Alan"
        "|index-order:1,2,3"
        "|tagged-y:1,2"
        "|by-email:Alan"
        "|missing:undefined"
        "|all:3,Ada"
        "|two-keys:1,2"
        "|duplicate:ConstraintError"
        "|after-duplicate:3"
        "|createIndex:InvalidStateError"
        "|deleteIndex:InvalidStateError"
        "|index:NotFoundError"
        "|clashing:ConstraintError"
        "|made:byGroup"
        "|deleted:"
        "|uncommitted:3"
        "|ranged:3"
        "|done";
    assert(log == expected);
}
