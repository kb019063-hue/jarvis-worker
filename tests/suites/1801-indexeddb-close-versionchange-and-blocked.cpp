// Phase 1801, finding 1801: the last three things IndexedDB's step 3 named as
// not modelled — a `close()` that closes, `versionchange` and `blocked`.
//
// A version change is a promise made to the page: the database is about to be
// something this connection cannot use, so the connection is told (with both
// versions, or with `null` for a delete) and is asked to go; while it refuses,
// the request that wants the change says so with `blocked`; and the change runs
// when the last connection has closed. The suite asserts the whole log, because
// order is the whole of it: `versionchange` before `blocked`, `blocked` before
// the `upgradeneeded` it held up, no `blocked` for a page that closes in the
// handler, no upgrade inside the handler that closed, and a closed connection
// that makes no transaction at all.
TEST(indexeddb_close_versionchange_and_blocked) {
    TestPage page;
    auto& js = page.js;
    js.eval(R"JS(
        var log = [];
        function note(what) { log.push(what); }
        var held = null;
        var live2 = null;

        // 1. `close()` is real: no more transactions, twice is harmless, and
        //    the database can be opened again at once.
        var first = indexedDB.open('close', 1);
        first.onupgradeneeded = function () { first.result.createObjectStore('s'); };
        first.onsuccess = function () {
            var db = first.result;
            db.close();
            try { db.transaction('s'); note('closed:ok'); }
            catch (err) { note('closed:' + err.name); }
            db.close();
            note('twice:ok');
            held = indexedDB.open('close', 1);
            held.onsuccess = function () { note('reopen:' + held.result.version); upgrade(); };
        };

        // 2. A higher version while the page still holds the database open:
        //    `versionchange` on that connection with both versions, `blocked`
        //    on this request, and the upgrade once the connection has gone.
        function upgrade() {
            held.result.onversionchange = function (e) {
                note('vc:' + e.oldVersion + '>' + e.newVersion + ':' + (e.target === held.result));
                setTimeout(function () { note('closing'); held.result.close(); }, 0);
            };
            var second = indexedDB.open('close', 2);
            second.onblocked = function () { note('blocked'); };
            second.onupgradeneeded = function (e) {
                note('upgrade:' + e.oldVersion + '>' + e.newVersion);
                e.target.result.createObjectStore('t');
            };
            second.onsuccess = function () {
                note('second:' + second.result.version);
                live2 = second.result;
                closing_upgrade(live2);
            };
        }

        // 3. A page that does what it is told — close in the handler — holds
        //    nobody up: no `blocked`, and the upgrade runs after the handler
        //    rather than inside it.
        function closing_upgrade(db) {
            db.onversionchange = function (e) {
                note('vc2:' + e.oldVersion + '>' + e.newVersion);
                note('ordering:before-close');
                db.close();
                note('ordering:after-close');
            };
            var third = indexedDB.open('close', 3);
            third.onblocked = function () { note('blocked2'); };
            third.onupgradeneeded = function (e) { note('upgrade:' + e.oldVersion + '>' + e.newVersion); };
            third.onsuccess = function () {
                note('third:' + third.result.version);
                erasing(third.result);
            };
        }

        // 4. `deleteDatabase()` asks the same way, with no new version at all.
        function erasing(db) {
            db.onversionchange = function (e) {
                note('vc-del:' + e.oldVersion + ':' + (e.newVersion === null));
                setTimeout(function () { db.close(); }, 0);
            };
            var del = indexedDB.deleteDatabase('close');
            del.onblocked = function () { note('blocked-del'); };
            del.onsuccess = function () {
                note('deleted:' + (del.result === undefined));
                again();
            };
        }

        // 5. A database nobody holds is deleted in the task that was asked, and
        //    what comes back afterwards is a database that was never made.
        function again() {
            var reopened = indexedDB.open('close', 1);
            reopened.onblocked = function () { note('blocked3'); };
            reopened.onupgradeneeded = function (e) { note('again-upgrade:' + e.oldVersion + '>' + e.newVersion); };
            reopened.onsuccess = function () {
                note('again:' + reopened.result.version);
                note('stores:' + (reopened.result.objectStoreNames.length === 0 ? 'none' : 'some'));
                reopened.result.close();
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
        "closed:InvalidStateError"
        "|twice:ok"
        "|reopen:1"
        "|vc:1>2:true"
        "|blocked"
        "|closing"
        "|upgrade:1>2"
        "|second:2"
        "|vc2:2>3"
        "|ordering:before-close"
        "|ordering:after-close"
        "|upgrade:2>3"
        "|third:3"
        "|vc-del:3:true"
        "|blocked-del"
        "|deleted:true"
        "|again-upgrade:0>1"
        "|again:1"
        "|stores:none"
        "|done";
    assert(log == expected);
}
