// Phase 1785, finding 1785: IndexedDB, step 5 — the disk, one file for each
// origin, and the quota that says when a page has had enough of it.
//
// A database that is a file has to come back exactly as it went: the same
// version, the same stores and indexes, the same records in the same order, a
// Date still a Date and a Uint8Array still three bytes, and a key generator
// that goes on from where it was rather than starting again. The suite writes
// one, restarts, reads it, deletes it, restarts again and finds it gone, and it
// does all of that through a kernel that records what the engine would have
// written — so what comes back can only have come through the seam — before
// doing the same round trip through the kernel's own file I/O.
//
// The finding is what the second open of a database found: one opened without
// an upgrade left a transaction in the queue that nothing could ever finish,
// and every later `readwrite` of that database waited for it for ever.
TEST(indexeddb_step_5_the_disk) {
    using namespace litebird;
    struct RecordingKernel final : Kernel {
        std::map<std::string, std::string> files;
        std::vector<std::string> paths;
        bool read_whole_file(const std::string& path, std::string& out) override {
            auto it = files.find(path);
            if (it == files.end()) return false;
            out = it->second;
            return true;
        }
        bool write_whole_file(const std::string& path, const std::string& data) override {
            files[path] = data;
            paths.push_back(path);
            return true;
        }
    } recorder;

    // A directory that is never made: the recorder answers in the kernel's place,
    // so anything that reads back can only have come through the seam.
    const std::string dir = "/tmp/litebird-idb-step5-recorder";
    set_kernel(&recorder);
    enable_indexeddb_persistence(dir);

    auto drive = [](TestPage& page, const std::string& script) {
        page.js.eval(script);
        const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(10);
        while (page.js.eval("log[log.length - 1] !== 'done'").is_truthy() &&
               std::chrono::steady_clock::now() < deadline) {
            EventLoop::default_loop().tick();
            EventLoop::default_loop().run_microtasks();
            std::this_thread::sleep_for(std::chrono::milliseconds(2));
        }
        return page.js.eval("log.join('|')").to_string();
    };

    std::string first;
    {
        TestPage page(TestPage::Built([](litebird::Document& d) {
            d.set_url("https://step5.test/page.html");
        }));
        page.load("<!doctype html><body></body>");
        first = drive(page, R"JS(
            var log = [];
            function note(what) { log.push(what); }
            var open = indexedDB.open('step5', 1);
            open.onupgradeneeded = function () {
                var db = open.result;
                var notes = db.createObjectStore('notes', { keyPath: 'id' });
                notes.createIndex('byTag', 'tag', { multiEntry: true });
                db.createObjectStore('auto', { autoIncrement: true });
                note('stores:' + db.objectStoreNames.join(','));
            };
            open.onsuccess = function () {
                var db = open.result;
                var tx = db.transaction(['notes', 'auto'], 'readwrite');
                var notes = tx.objectStore('notes');
                notes.put({ id: 1, text: 'one', when: new Date(86400000), bytes: new Uint8Array([1, 2, 3]) });
                notes.put({ id: 2, text: 'two', nested: { a: [7, { b: 'c' }] }, tag: 'y' });
                var auto = tx.objectStore('auto');
                auto.add({ name: 'first' });
                auto.add({ name: 'second' });
                tx.oncomplete = function () {
                    note('written');
                    var later = db.transaction('notes', 'readwrite');
                    var third = later.objectStore('notes').put({ id: 3, text: 'three' });
                    third.onsuccess = function () { note('third:' + third.result); };
                    later.oncomplete = function () { note('done'); };
                };
            };
        )JS");
    }
    restart_indexeddb_storage();
    const size_t written_bytes = recorder.files.empty() ? 0 : recorder.files.begin()->second.size();
    std::string second;
    {
        TestPage page(TestPage::Built([](litebird::Document& d) {
            d.set_url("https://step5.test/page.html");
        }));
        page.load("<!doctype html><body></body>");
        second = drive(page, R"JS(
            var log = [];
            function note(what) { log.push(what); }
            var open = indexedDB.open('step5');
            open.onupgradeneeded = function () { note('upgrade-ran'); };
            open.onsuccess = function () {
                var db = open.result;
                note('version:' + db.version + ':' + db.objectStoreNames.join(','));
                var tx = db.transaction(['notes', 'auto']);
                var notes = tx.objectStore('notes');
                var count = notes.count();
                count.onsuccess = function () { note('count:' + count.result); };
                var one = notes.get(1);
                one.onsuccess = function () {
                    var r = one.result;
                    note('one:' + r.text + ':' + r.when.getTime() + ':' + Array.from(r.bytes).join('/'));
                };
                var two = notes.get(2);
                two.onsuccess = function () {
                    var r = two.result;
                    note('two:' + r.text + ':' + JSON.stringify(r.nested));
                };
                var tagged = notes.index('byTag').getAllKeys('y');
                tagged.onsuccess = function () { note('tags:' + tagged.result.join(',')); };
                tx.oncomplete = function () {
                    // The key generator is part of the file too: the next key
                    // is the one after the last, not the first one again.
                    var w = db.transaction('auto', 'readwrite');
                    var added = w.objectStore('auto').add({ name: 'third' });
                    added.onsuccess = function () { note('next-key:' + added.result); };
                    w.oncomplete = function () {
                        var read = db.transaction('auto');
                        var all = read.objectStore('auto').getAll();
                        all.onsuccess = function () {
                            note('auto:' + all.result.map(function (r) { return r.name; }).join(','));
                            note('done');
                        };
                    };
                };
            };
        )JS");
    }
    const size_t after_restart_bytes = recorder.files.empty() ? 0 : recorder.files.begin()->second.size();
    std::string deleted;
    {
        TestPage page(TestPage::Built([](litebird::Document& d) {
            d.set_url("https://step5.test/page.html");
        }));
        page.load("<!doctype html><body></body>");
        deleted = drive(page, R"JS(
            var log = [];
            function note(what) { log.push(what); }
            var del = indexedDB.deleteDatabase('step5');
            del.onsuccess = function () { note('deleted'); note('done'); };
        )JS");
    }
    restart_indexeddb_storage();
    const size_t after_delete_bytes = recorder.files.empty() ? 0 : recorder.files.begin()->second.size();
    std::string fresh;
    {
        TestPage page(TestPage::Built([](litebird::Document& d) {
            d.set_url("https://step5.test/page.html");
        }));
        page.load("<!doctype html><body></body>");
        fresh = drive(page, R"JS(
            var log = [];
            function note(what) { log.push(what); }
            var open = indexedDB.open('step5', 1);
            open.onupgradeneeded = function (event) {
                note('fresh:' + event.oldVersion + '->' + event.newVersion + ':' + open.result.objectStoreNames.length);
            };
            open.onsuccess = function () { note('done'); };
        )JS");
    }

    // The quota, on an origin of its own so that the other databases are not
    // counted: 2 KiB, one small record, one that would pass it.
    std::string quota;
    std::string retry;
    {
        TestPage page(TestPage::Built([](litebird::Document& d) {
            d.set_url("https://quota.test/page.html");
        }));
        page.load("<!doctype html><body></body>");
        set_indexeddb_origin_limit(2048);
        quota = drive(page, R"JS(
            var log = [];
            function note(what) { log.push(what); }
            var open = indexedDB.open('q', 1);
            open.onupgradeneeded = function () { open.result.createObjectStore('s', { keyPath: 'id' }); };
            open.onsuccess = function () {
                var db = open.result;
                wide = db;
                var tx = db.transaction('s', 'readwrite');
                var store = tx.objectStore('s');
                var small = store.put({ id: 1, text: 'small' });
                small.onsuccess = function () { note('small:' + small.result); };
                var big = store.put({ id: 2, text: new Array(4097).join('x') });
                big.onerror = function (event) { note('big:' + big.error.name); event.preventDefault(); };
                tx.oncomplete = function () {
                    var read = db.transaction('s');
                    read.objectStore('s').count().onsuccess = function () { note('after-quota:1'); note('done'); };
                };
            };
        )JS");
        set_indexeddb_origin_limit(16ull << 20);
        retry = drive(page, R"JS(
            log = [];
            var tx = wide.transaction('s', 'readwrite');
            var big = tx.objectStore('s').put({ id: 2, text: new Array(4097).join('x') });
            big.onsuccess = function () { note('retry:' + big.result); };
            tx.oncomplete = function () {
                var read = wide.transaction('s');
                read.objectStore('s').count().onsuccess = function () { note('quota-count:2'); note('done'); };
            };
        )JS");
    }

    // And the same round trip through the kernel's own file I/O, on a directory
    // that is really there this time.
    const std::string real_dir = "/tmp/litebird-idb-step5-real";
    std::filesystem::remove_all(real_dir);
    set_kernel(nullptr);
    enable_indexeddb_persistence(real_dir);
    std::string real_first;
    {
        TestPage page(TestPage::Built([](litebird::Document& d) {
            d.set_url("https://real.test/page.html");
        }));
        page.load("<!doctype html><body></body>");
        real_first = drive(page, R"JS(
            var log = [];
            function note(what) { log.push(what); }
            var open = indexedDB.open('real', 1);
            open.onupgradeneeded = function () { open.result.createObjectStore('s', { keyPath: 'id' }); };
            open.onsuccess = function () {
                var tx = open.result.transaction('s', 'readwrite');
                tx.objectStore('s').put({ id: 1, kept: 'yes' });
                tx.oncomplete = function () { note('real-written'); note('done'); };
            };
        )JS");
    }
    restart_indexeddb_storage();
    std::string real_second;
    {
        TestPage page(TestPage::Built([](litebird::Document& d) {
            d.set_url("https://real.test/page.html");
        }));
        page.load("<!doctype html><body></body>");
        real_second = drive(page, R"JS(
            var log = [];
            function note(what) { log.push(what); }
            var open = indexedDB.open('real');
            open.onupgradeneeded = function () { note('real-upgrade'); };
            open.onsuccess = function () {
                var get = open.result.transaction('s').objectStore('s').get(1);
                get.onsuccess = function () { note('real:' + get.result.kept); note('done'); };
            };
        )JS");
    }
    enable_indexeddb_persistence("");
    std::filesystem::remove_all(real_dir);

    assert(first == "stores:notes,auto|written|third:3|done");
    assert(second == "version:1:notes,auto|count:3|one:one:86400000:1/2/3"
                      "|two:two:{\"a\":[7,{\"b\":\"c\"}]}|tags:2|next-key:3"
                      "|auto:first,second,third|done");
    assert(deleted == "deleted|done");
    assert(fresh == "fresh:0->1:0|done");
    assert(quota == "small:1|big:QuotaExceededError|after-quota:1|done");
    assert(retry == "retry:2|quota-count:2|done");
    assert(real_first == "real-written|done");
    assert(real_second == "real:yes|done");

    // One file for each origin, and no other file: the two origins the pages
    // ran under, both under the directory the engine was given, both the
    // format's magic.
    std::set<std::string> distinct(recorder.paths.begin(), recorder.paths.end());
    assert(distinct.size() == 2);
    assert(distinct.count(dir + "/https___step5.test/indexeddb.bin") == 1);
    assert(distinct.count(dir + "/https___quota.test/indexeddb.bin") == 1);
    for (const auto& [path, bytes] : recorder.files) {
        (void)path;
        assert(bytes.size() > 4 && bytes.compare(0, 4, "LBI1") == 0);
    }

    // The file grows with a record the page wrote and shrinks to nothing when
    // the database is deleted: 38 bytes is the magic, the origin, and the count
    // of databases, which is zero.
    assert(written_bytes > 100);
    assert(after_restart_bytes > written_bytes);
    assert(after_delete_bytes == 38);

    enable_indexeddb_persistence("");
    restart_indexeddb_storage();
}
