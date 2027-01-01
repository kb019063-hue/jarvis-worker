# Finding 1801 — a connection outlived the page that opened it

`versionchange` and `blocked` are what a version change says to the pages that
are in its way, and the whole of them is "this connection must close". So the
engine had to know which connections are open. It kept the `IDBDatabase` of each
`open()` in a table of `weak_ptr`s, keyed by the database's origin and name, so
that a connection whose page has gone would fall out of it:

```cpp
std::map<std::string, std::vector<std::weak_ptr<DatabaseState>>>& connections();
```

That much was right, and it was not enough. **A page's death frees nothing.** A
destroyed interpreter lets go of its objects and they are freed by the next
collection, whenever that is; until then the `DatabaseState` behind an
`IDBDatabase` is still there and the `weak_ptr` still locks. A `deleteDatabase()`
— or an `open()` at a higher version — therefore waited for a connection that no
page could ever close, and whether it waited or went ahead was a question about
the collector's timing rather than about the pages.

It showed as a suite that passed and then did not, in three ways in one
afternoon, with nothing changed in the lines it tests:

- `indexeddb_step_5_the_disk` opens `step5` in one page and deletes it in the
  next. Alone it passed; in the whole unit sweep it failed at
  `deleted == "deleted|done"`, and the `deleteDatabase` answered nothing in the
  suite's ten seconds;
- made the same day, `indexeddb_close_versionchange_and_blocked`'s own delete is
  the same shape;
- and the first suite of all, `indexeddb_step_1_store_and_requests`, which opens
  `shop` three times and then asks for version 3 without closing any of them.
  That one is the suite's fault as well as the engine's — a browser blocks it
  too — but it was the engine that had to be right for the suite to be told so.

Only a page can say whether its connection is still open, so the connection
remembers which page it belongs to, and the question "is it open" is asked of
the realm rather than of the collector:

```cpp
struct DatabaseState : JsExotic {
    std::uint64_t realm_id{0};   // the realm that opened it
};

bool realm_lives(std::uint64_t id) {
    Realm* realm = find_realm(id);
    return realm && realm->alive;
}

// live_connections(): a closed connection, a collected one, and one whose page
// has gone are the same thing to a version change.
return !held || held->closed || !realm_lives(held->realm_id);
```

`Realm::alive` is false from the moment `shutdown_realm` runs, which is when the
interpreter is destroyed — the moment the page is gone, collection or no
collection. A `deleteDatabase()` after a page that held the database is now
answered by the task after that page, every time, and the whole unit sweep goes
on past the suites that used to stop it.

The rest of the afternoon is worth one line, because it is the same lesson from
the other side: three suites that leave connections open behind them (step 1's,
step 5's, and this phase's own) were passing only because nothing had ever asked
them to close. Step 1's closes them now, as a page does when it is told to; step
5's relies on the page being gone, which is what a page that is destroyed is; and
this phase's suite is about closing, so it closes.
