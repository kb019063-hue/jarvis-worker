// Phase 1772, finding 1772: IndexedDB, step 4 — cursors, and a `readonly`
// transaction that was not read-only.
//
// A cursor is one request answered again: `openCursor` answers with the first
// record of its query, `continue` with the next, and `null` when there is none
// left. So what the log below has to show, in order, is the order a cursor
// walks in (by primary key, by index key then primary key, reversed for `prev`,
// one record per key for the two `unique` directions), the moves (`continue`,
// `continue(key)`, `advance`, `continuePrimaryKey`), what `update` and `delete`
// do to the record the cursor is on — and the refusals: a direction the
// standard does not name, a move that does not move, a cursor that has ended,
// a transaction that has completed, and a write through a cursor of a
// `readonly` transaction.
TEST(indexeddb_step_4_cursors) {
    TestPage page;
    auto& js = page.js;
    js.eval(R"JS(
        var log = [];
        function note(what) { log.push(what); }
        function guard(what, fn) {
            try { fn(); } catch (e) { note(what + ':' + e.name); }
        }

        var open = indexedDB.open('cur4', 1);
        open.onupgradeneeded = function () {
            var store = open.result.createObjectStore('s', { keyPath: 'id' });
            store.createIndex('byName', 'name');
            store.createIndex('byGroup', 'group');
            store.add({ id: 3, name: 'C', group: 'x' });
            store.add({ id: 1, name: 'A', group: 'y' });
            store.add({ id: 2, name: 'B', group: 'x' });
            store.add({ id: 4, name: 'D', group: 'x' });
        };
        open.onsuccess = function () { walk(open.result); };

        // 1. The store's own cursor: by primary key, ascending; every answer is
        //    the cursor itself, through the request that opened it, with a
        //    `null` when there is nothing left.
        function walk(db) {
            var tx = db.transaction('s');
            var store = tx.objectStore('s');
            var req = store.openCursor();
            note('same-request:' + (req.source === store));
            var seen = [];
            var each = [];
            req.onsuccess = function () {
                var cursor = req.result;
                if (!cursor) {
                    note('store-next:' + seen.join(','));
                    note('each:' + each.join(','));
                    prev(db, cursor);
                    return;
                }
                each.push(cursor.key === cursor.primaryKey && cursor.request === req);
                seen.push(cursor.primaryKey + ':' + cursor.value.name + ':' + cursor.direction);
                cursor.continue();
            };
        }

        // 2. `prev` walks the same records the other way.
        function prev(db, ended) {
            note('ended-null:' + (ended === null));
            var tx = db.transaction('s');
            var req = tx.objectStore('s').openCursor(null, 'prev');
            var seen = [];
            req.onsuccess = function () {
                var cursor = req.result;
                if (!cursor) { note('store-prev:' + seen.join(',')); ranges(db); return; }
                seen.push(cursor.primaryKey);
                cursor.continue();
            };
        }

        // 3. A query is a range, and a key is the range of that one key.
        function ranges(db) {
            var tx = db.transaction('s');
            var req = tx.objectStore('s').openCursor(IDBKeyRange.bound(2, 3));
            var seen = [];
            req.onsuccess = function () {
                var cursor = req.result;
                if (!cursor) { note('bounded:' + seen.join(',')); one(db); return; }
                seen.push(cursor.primaryKey);
                cursor.continue();
            };
        }

        function one(db) {
            var tx = db.transaction('s');
            var req = tx.objectStore('s').openCursor(2);
            var seen = [];
            req.onsuccess = function () {
                var cursor = req.result;
                if (!cursor) { note('one:' + seen.join(',')); jumping(db); return; }
                seen.push(cursor.primaryKey);
                cursor.continue();
            };
        }

        // 4. `continue(key)` lands on that key, `advance(n)` counts records.
        function jumping(db) {
            var tx = db.transaction('s');
            var req = tx.objectStore('s').openCursor();
            var seen = [];
            var steps = 0;
            req.onsuccess = function () {
                var cursor = req.result;
                if (!cursor) { note('jumps:' + seen.join(',')); indexWalk(db); return; }
                seen.push(cursor.primaryKey);
                steps++;
                if (steps === 1) cursor.continue(3);
                else cursor.advance(1);
            };
        }

        // 5. An index's cursor: ordered by the index's key, then by primary key.
        function indexWalk(db) {
            var tx = db.transaction('s');
            var req = tx.objectStore('s').index('byName').openCursor();
            var seen = [];
            req.onsuccess = function () {
                var cursor = req.result;
                if (!cursor) { note('index-next:' + seen.join(',')); indexRange(db); return; }
                seen.push(cursor.key + '/' + cursor.primaryKey + '/' + cursor.source.name);
                cursor.continue();
            };
        }

        function indexRange(db) {
            var tx = db.transaction('s');
            var req = tx.objectStore('s').index('byName').openCursor(IDBKeyRange.bound('B', 'C'), 'prev');
            var seen = [];
            req.onsuccess = function () {
                var cursor = req.result;
                if (!cursor) { note('index-prev:' + seen.join(',')); unique(db); return; }
                seen.push(cursor.key + '/' + cursor.primaryKey);
                cursor.continue();
            };
        }

        // 6. `nextunique` and `prevunique` answer one record for each key, even
        //    where the index holds several.
        function unique(db) {
            var tx = db.transaction('s');
            var req = tx.objectStore('s').index('byGroup').openCursor(null, 'nextunique');
            var seen = [];
            req.onsuccess = function () {
                var cursor = req.result;
                if (!cursor) { note('unique:' + seen.join(',')); back(db); return; }
                seen.push(cursor.key + '/' + cursor.primaryKey);
                cursor.continue();
            };
        }

        function back(db) {
            var tx = db.transaction('s');
            var req = tx.objectStore('s').index('byGroup').openCursor(null, 'prevunique');
            var seen = [];
            req.onsuccess = function () {
                var cursor = req.result;
                if (!cursor) { note('back:' + seen.join(',')); pairs(db); return; }
                seen.push(cursor.key + '/' + cursor.primaryKey);
                cursor.continue();
            };
        }

        // 7. `continuePrimaryKey` says both halves of the position, which is how
        //    a cursor over a key that repeats walks the records behind it.
        function pairs(db) {
            var tx = db.transaction('s');
            var req = tx.objectStore('s').index('byGroup').openCursor('x');
            var seen = [];
            var steps = 0;
            req.onsuccess = function () {
                var cursor = req.result;
                if (!cursor) { note('pairs:' + seen.join(',')); pairsAgain(db); return; }
                seen.push(cursor.key + '/' + cursor.primaryKey);
                steps++;
                if (steps === 1) {
                    guard('pair-back', function () { cursor.continuePrimaryKey('x', 1); });
                    cursor.continuePrimaryKey('x', 3);
                } else cursor.continue();
            };
        }

        function pairsAgain(db) {
            var tx = db.transaction('s');
            var req = tx.objectStore('s').index('byGroup').openCursor('x');
            req.onsuccess = function () {
                var cursor = req.result;
                if (!cursor) { keysOnly(db); return; }
                note('group-x:' + cursor.key + '/' + cursor.primaryKey);
                cursor.continue();
            };
        }

        // 8. A key cursor has no value, and cannot be updated or deleted.
        function keysOnly(db) {
            var tx = db.transaction('s');
            var req = tx.objectStore('s').openKeyCursor(null, 'prev');
            var seen = [];
            var last;
            req.onsuccess = function () {
                var cursor = req.result;
                if (!cursor) { note('key-prev:' + seen.join(',')); keyRefusals(db, last); return; }
                last = cursor;
                seen.push(cursor.key + '/' + cursor.primaryKey + '/' + typeof cursor.value);
                cursor.continue();
            };
        }

        function keyRefusals(db, cursor) {
            guard('key-update', function () { cursor.update({ id: 4 }); });
            guard('key-delete', function () { cursor.delete(); });
            writing(db);
        }

        // 9. `update` writes over the record the cursor is on and `delete`
        //    removes it, each through a request of its own; a value whose in-line
        //    key is not the cursor's is refused with a DataError.
        function writing(db) {
            var tx = db.transaction('s', 'readwrite');
            var store = tx.objectStore('s');
            var req = store.openCursor(2);
            req.onsuccess = function () {
                var cursor = req.result;
                var put = cursor.update({ id: 2, name: 'Bee', group: 'z' });
                put.onsuccess = function () { note('updated:' + put.result); };
                guard('bad-update', function () { cursor.update({ id: 9, name: 'nope' }); });
                var gone = cursor.delete();
                gone.onsuccess = function () { note('deleted:' + gone.result); };
                var again = store.get(2);
                again.onsuccess = function () { note('after-delete:' + again.result); };
                var one = store.get(1);
                one.onsuccess = function () { note('kept:' + one.result.name); };
            };
            tx.oncomplete = function () { readOnly(db); };
        }

        // 10. A read-only transaction is read-only: a write through the store or
        //     through a cursor is a ReadOnlyError.
        function readOnly(db) {
            var tx = db.transaction('s');
            var store = tx.objectStore('s');
            guard('readonly-put', function () { store.put({ id: 5, name: 'E', group: 'x' }); });
            guard('readonly-delete', function () { store.delete(3); });
            guard('readonly-clear', function () { store.clear(); });
            var req = store.openCursor(3);
            req.onsuccess = function () {
                var cursor = req.result;
                if (!cursor) { refusals(db); return; }
                note('readonly-on:' + cursor.primaryKey);
                guard('readonly-update', function () { cursor.update({ id: 3, name: 'cee', group: 'x' }); });
                guard('readonly-cursor-delete', function () { cursor.delete(); });
                cursor.continue();
            };
        }

        // 11. What the standard refuses: a direction it does not name, a move
        //     that does not move, and a count of nothing.
        function refusals(db) {
            var tx = db.transaction('s');
            var store = tx.objectStore('s');
            guard('direction', function () { store.openCursor(null, 'sideways'); });
            var up = store.openCursor();
            var steps = 0;
            up.onsuccess = function () {
                var cursor = up.result;
                if (!cursor) { down(db); return; }
                steps++;
                if (steps === 1) {
                    guard('backwards', function () { cursor.continue(1); });
                    guard('zero', function () { cursor.advance(0); });
                }
                cursor.continue();
            };
        }

        function down(db) {
            var tx = db.transaction('s');
            var req = tx.objectStore('s').openCursor(null, 'prev');
            var steps = 0;
            req.onsuccess = function () {
                var cursor = req.result;
                if (!cursor) { ended(db); return; }
                steps++;
                if (steps === 1) guard('forwards', function () { cursor.continue(4); });
                cursor.continue();
            };
        }

        // 11. A cursor that has answered `null` is not on a record any more, and
        //     says so.
        function ended(db) {
            var tx = db.transaction('s');
            var req = tx.objectStore('s').openCursor(IDBKeyRange.only(1));
            var last;
            req.onsuccess = function () {
                var cursor = req.result;
                if (!cursor) {
                    note('only-ended:' + (last !== null && last !== undefined));
                    guard('after-end', function () { last.continue(); });
                    guard('ended-update', function () { last.update({ id: 1 }); });
                    guard('nothing', function () { last.advance(1); });
                    inactive(db, last);
                    return;
                }
                last = cursor;
                note('only:' + cursor.primaryKey);
                cursor.continue();
            };
        }

        // 12. And a transaction that has completed has no cursor left to move.
        function inactive(db, cursor) {
            var tx = db.transaction('s');
            tx.objectStore('s').count().onsuccess = function () { note('count:3'); };
            tx.oncomplete = function () {
                guard('later', function () { cursor.continue(); });
                note('done');
            };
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
        "same-request:true"
        "|store-next:1:A:next,2:B:next,3:C:next,4:D:next"
        "|each:true,true,true,true"
        "|ended-null:true"
        "|store-prev:4,3,2,1"
        "|bounded:2,3"
        "|one:2"
        "|jumps:1,3,4"
        "|index-next:A/1/byName,B/2/byName,C/3/byName,D/4/byName"
        "|index-prev:C/3,B/2"
        "|unique:x/2,y/1"
        "|back:y/1,x/4"
        "|pair-back:DataError"
        "|pairs:x/2,x/4"
        "|group-x:x/2"
        "|group-x:x/3"
        "|group-x:x/4"
        "|key-prev:4/4/undefined,3/3/undefined,2/2/undefined,1/1/undefined"
        "|key-update:InvalidStateError"
        "|key-delete:InvalidStateError"
        "|bad-update:DataError"
        "|updated:2"
        "|deleted:undefined"
        "|after-delete:undefined"
        "|kept:A"
        "|readonly-put:ReadOnlyError"
        "|readonly-delete:ReadOnlyError"
        "|readonly-clear:ReadOnlyError"
        "|readonly-on:3"
        "|readonly-update:ReadOnlyError"
        "|readonly-cursor-delete:ReadOnlyError"
        "|direction:TypeError"
        "|backwards:DataError"
        "|zero:TypeError"
        "|forwards:DataError"
        "|only:1"
        "|only-ended:true"
        "|after-end:InvalidStateError"
        "|ended-update:InvalidStateError"
        "|nothing:InvalidStateError"
        "|count:3"
        "|later:TransactionInactiveError"
        "|done";
    assert(log == expected);
}
