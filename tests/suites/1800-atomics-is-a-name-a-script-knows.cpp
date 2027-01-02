// Phase 1800, finding 1800: Atomics is a name a script knows. The global
// `Atomics` did not exist, so every shared-memory read-modify-write a script
// could write -- `Atomics.load`, `Atomics.add`, `Atomics.compareExchange`, and
// the rest of §25.4 -- was a ReferenceError before it ran. This installs the
// object with its thirteen methods, each over a typed array backed by a
// SharedArrayBuffer, and holds the engine to the semantics Node v22.22.3 and
// Chromium agree on: the index is ToInteger plus a range check against the
// view's own length (a fractional or non-numeric index truncates or becomes 0,
// and only a negative or too-large one is a RangeError); the integer element
// types compute in 32-bit and store through the element's conversion, so
// `Int8` `add` of 100 + 100 stores -56 and returns 100; the BigInt element
// types compute on the raw 64-bit limbs and return the old value as a BigInt;
// every modify operation returns the value the cell held before the write;
// `store` returns undefined; `isLockFree` answers by exact value; and a
// non-shared buffer, a float element type, or a non-typed-array receiver is a
// TypeError. `wait` and `waitAsync` answer "not-equal" or "timed-out" -- this
// engine keeps no agent/waiter list, so it can report the timeout but not
// block -- and `notify` wakes no one, so it returns 0.
TEST(atomics_is_a_name_a_script_knows) {
    using namespace litebird;

    TestPage page;
    JsInterpreter& js = page.js;

    // Runs `source` and asserts the stringified answer is `want`.
    const auto check = [&](const std::string& source, const std::string& want,
                           const char* what) {
        const std::string got = js.eval(source).to_string();
        if (got != want) {
            std::cerr << "atomics: " << what << ": got " << got << ", want " << want << "\n";
            assert(false);
        }
    };
    // Runs `source`, which must throw, and asserts the error's name.
    const auto throws = [&](const std::string& source, const std::string& name,
                            const char* what) {
        const std::string got = js.eval("(function(){ try { " + source +
                                        "; return 'no-throw'; } catch (e) { return e.constructor.name; } })()")
                                    .to_string();
        if (got != name) {
            std::cerr << "atomics: " << what << ": threw " << got << ", want " << name << "\n";
            assert(false);
        }
    };

    // The object exists, is a plain object, and carries its tag.
    check("typeof Atomics", "object", "Atomics is an object");
    check("Object.prototype.toString.call(Atomics)", "[object Atomics]",
          "Atomics carries @@toStringTag");
    check("Object.getPrototypeOf(Atomics) === Object.prototype", "true",
          "Atomics prototype is Object.prototype");
    check("JSON.stringify(Object.keys(Atomics))", "[]", "Atomics has no enumerable keys");
    check("(function(){ try { Reflect.construct(Atomics, []); return 'yes'; } catch (e) { return e.constructor.name; } })()",
          "TypeError", "Atomics is not a constructor");

    // The thirteen methods, with the arity the standard gives each.
    check("Atomics.load.length", "2", "load arity");
    check("Atomics.store.length", "3", "store arity");
    check("Atomics.add.length", "3", "add arity");
    check("Atomics.sub.length", "3", "sub arity");
    check("Atomics.and.length", "3", "and arity");
    check("Atomics.or.length", "3", "or arity");
    check("Atomics.xor.length", "3", "xor arity");
    check("Atomics.exchange.length", "3", "exchange arity");
    check("Atomics.compareExchange.length", "4", "compareExchange arity");
    check("Atomics.isLockFree.length", "1", "isLockFree arity");
    check("Atomics.wait.length", "4", "wait arity");
    check("Atomics.waitAsync.length", "4", "waitAsync arity");
    check("Atomics.notify.length", "3", "notify arity");

    // load and store over an Int32Array, and the modify operations' return.
    check("(function(){ var a = new Int32Array(new SharedArrayBuffer(32)); a[0] = 10;"
          " return Atomics.load(a, 0); })()", "10", "Int32 load");
    check("(function(){ var a = new Int32Array(new SharedArrayBuffer(32)); a[0] = 10;"
          " Atomics.store(a, 0, 5); return a[0]; })()", "5", "Int32 store writes");
    check("(function(){ var a = new Int32Array(new SharedArrayBuffer(32)); a[0] = 10;"
          " return String(Atomics.store(a, 0, 5)); })()", "undefined",
          "Int32 store returns undefined");
    check("(function(){ var a = new Int32Array(new SharedArrayBuffer(32)); a[0] = 10;"
          " return Atomics.add(a, 0, 20); })()", "10", "Int32 add returns the old value");
    check("(function(){ var a = new Int32Array(new SharedArrayBuffer(32)); a[0] = 10;"
          " Atomics.add(a, 0, 20); return a[0]; })()", "30", "Int32 add stores the sum");
    check("(function(){ var a = new Int32Array(new SharedArrayBuffer(32)); a[0] = 10;"
          " Atomics.sub(a, 0, 3); return a[0]; })()", "7", "Int32 sub stores the difference");
    check("(function(){ var a = new Int32Array(new SharedArrayBuffer(32)); a[0] = 0x0F0F;"
          " Atomics.and(a, 0, 0x00FF); return a[0]; })()", "15", "Int32 and");
    check("(function(){ var a = new Int32Array(new SharedArrayBuffer(32)); a[0] = 0x0101;"
          " Atomics.or(a, 0, 0x0002); return a[0]; })()", "259", "Int32 or");
    check("(function(){ var a = new Int32Array(new SharedArrayBuffer(32)); a[0] = 0x0F0F;"
          " Atomics.xor(a, 0, 0x00FF); return a[0]; })()", "4080", "Int32 xor");
    check("(function(){ var a = new Int32Array(new SharedArrayBuffer(32)); a[0] = 7;"
          " return Atomics.exchange(a, 0, 42); })()", "7", "Int32 exchange returns the old value");
    check("(function(){ var a = new Int32Array(new SharedArrayBuffer(32)); a[0] = 7;"
          " Atomics.exchange(a, 0, 42); return a[0]; })()", "42", "Int32 exchange stores");

    // A narrow element type computes in 32-bit and stores through its own
    // conversion: Int8 100 + 100 is 200, which is -56 as an Int8.
    check("(function(){ var a = new Int8Array(new SharedArrayBuffer(8)); a[0] = 100;"
          " return Atomics.add(a, 0, 100); })()", "100", "Int8 add returns the old value");
    check("(function(){ var a = new Int8Array(new SharedArrayBuffer(8)); a[0] = 100;"
          " Atomics.add(a, 0, 100); return a[0]; })()", "-56", "Int8 add stores the conversion");

    // Uint32 wraps at 32 bits: 0xFFFFFFFF + 1 is 0.
    check("(function(){ var a = new Uint32Array(new SharedArrayBuffer(16)); a[0] = 0xFFFFFFFF;"
          " return Atomics.add(a, 0, 1); })()", "4294967295",
          "Uint32 add returns the old value");
    check("(function(){ var a = new Uint32Array(new SharedArrayBuffer(16)); a[0] = 0xFFFFFFFF;"
          " Atomics.add(a, 0, 1); return a[0]; })()", "0", "Uint32 add wraps");

    // compareExchange compares in 32-bit and stores only on a match.
    check("(function(){ var a = new Int32Array(new SharedArrayBuffer(16)); a[0] = 5;"
          " return Atomics.compareExchange(a, 0, 5, 9); })()", "5",
          "compareExchange match returns the old value");
    check("(function(){ var a = new Int32Array(new SharedArrayBuffer(16)); a[0] = 5;"
          " Atomics.compareExchange(a, 0, 5, 9); return a[0]; })()", "9",
          "compareExchange match stores");
    check("(function(){ var a = new Int32Array(new SharedArrayBuffer(16)); a[0] = 5;"
          " return Atomics.compareExchange(a, 0, 99, 1); })()", "5",
          "compareExchange mismatch returns the old value");
    check("(function(){ var a = new Int32Array(new SharedArrayBuffer(16)); a[0] = 5;"
          " Atomics.compareExchange(a, 0, 99, 1); return a[0]; })()", "5",
          "compareExchange mismatch does not store");

    // The BigInt element types compute on the raw 64-bit limbs and return the
    // old value as a BigInt.
    check("(function(){ var a = new BigInt64Array(new SharedArrayBuffer(16)); a[0] = 10n;"
          " return String(Atomics.add(a, 0, 20n)); })()", "10",
          "BigInt64 add returns the old value as a BigInt");
    check("(function(){ var a = new BigInt64Array(new SharedArrayBuffer(16)); a[0] = 10n;"
          " Atomics.add(a, 0, 20n); return String(a[0]); })()", "30",
          "BigInt64 add stores the sum");
    check("(function(){ var a = new BigInt64Array(new SharedArrayBuffer(16)); a[0] = 10n;"
          " return String(Atomics.load(a, 0)); })()", "10", "BigInt64 load returns a BigInt");
    check("(function(){ var a = new BigUint64Array(new SharedArrayBuffer(16)); a[0] = 5n;"
          " Atomics.and(a, 0, 3n); return String(a[0]); })()", "1", "BigUint64 and");
    check("(function(){ var a = new BigInt64Array(new SharedArrayBuffer(16)); a[0] = 10n;"
          " return String(Atomics.exchange(a, 0, 99n)); })()", "10",
          "BigInt64 exchange returns the old value");

    // The index is ToInteger plus a range check: fractional and non-numeric
    // values truncate or become 0, and only a negative or too-large one throws.
    check("(function(){ var a = new Int32Array(new SharedArrayBuffer(32)); a[0]=111; a[1]=222; a[2]=333;"
          " return Atomics.load(a, 1.5); })()", "222", "index 1.5 truncates to 1");
    check("(function(){ var a = new Int32Array(new SharedArrayBuffer(32)); a[0]=111; a[1]=222; a[2]=333;"
          " return Atomics.load(a, 2.9); })()", "333", "index 2.9 truncates to 2");
    check("(function(){ var a = new Int32Array(new SharedArrayBuffer(32)); a[0]=111; a[1]=222; a[2]=333;"
          " return Atomics.load(a, 'x'); })()", "111", "index 'x' becomes 0");
    check("(function(){ var a = new Int32Array(new SharedArrayBuffer(32)); a[0]=111; a[1]=222; a[2]=333;"
          " return Atomics.load(a, '2'); })()", "333", "index '2' becomes 2");
    check("(function(){ var a = new Int32Array(new SharedArrayBuffer(32)); a[0]=111; a[1]=222; a[2]=333;"
          " return Atomics.load(a, true); })()", "222", "index true becomes 1");
    // The range check is against the view's own length, not the buffer's.
    throws("Atomics.load(new Int32Array(new SharedArrayBuffer(32), 0, 2), 2)", "RangeError",
           "index past the view's length");
    throws("Atomics.load(new Int32Array(new SharedArrayBuffer(32)), -1)", "RangeError",
           "negative index");

    // isLockFree answers by exact value: 1, 2, 4 and 8 are lock-free, and a
    // fractional value is not one of them.
    check("Atomics.isLockFree(1)", "true", "isLockFree(1)");
    check("Atomics.isLockFree(2)", "true", "isLockFree(2)");
    check("Atomics.isLockFree(4)", "true", "isLockFree(4)");
    check("Atomics.isLockFree(8)", "true", "isLockFree(8)");
    check("Atomics.isLockFree(3)", "false", "isLockFree(3)");
    check("Atomics.isLockFree(2.5)", "false", "isLockFree(2.5) is not truncated");
    check("Atomics.isLockFree('2')", "true", "isLockFree coerces a string");

    // wait answers "not-equal" on a mismatch and "timed-out" when it would
    // block; waitAsync answers the same through its { async, value } object;
    // notify wakes no one, so it returns 0.
    check("(function(){ var a = new Int32Array(new SharedArrayBuffer(16)); a[0] = 5;"
          " return Atomics.wait(a, 0, 9, 0); })()", "not-equal", "wait mismatch");
    check("(function(){ var a = new Int32Array(new SharedArrayBuffer(16)); a[0] = 5;"
          " return Atomics.wait(a, 0, 5, 0); })()", "timed-out", "wait would block");
    check("JSON.stringify(Atomics.waitAsync(new Int32Array(new SharedArrayBuffer(16)), 0, 9, 0))",
          "{\"async\":false,\"value\":\"not-equal\"}", "waitAsync mismatch");
    check("JSON.stringify(Atomics.waitAsync(new Int32Array(new SharedArrayBuffer(16)), 0, 0, 0))",
          "{\"async\":false,\"value\":\"timed-out\"}", "waitAsync would block");
    check("Atomics.notify(new Int32Array(new SharedArrayBuffer(16)), 0, 5)", "0",
          "notify wakes no one");

    // A non-shared buffer, a float element type, and a non-typed-array
    // receiver are TypeErrors; a BigInt store of a number is a TypeError.
    throws("Atomics.load(new Int32Array(new ArrayBuffer(16)), 0)", "TypeError",
           "load over a non-shared buffer");
    throws("Atomics.load(new Float32Array(new SharedArrayBuffer(16)), 0)", "TypeError",
           "load over a float element type");
    throws("Atomics.load(null, 0)", "TypeError", "load of a non-typed-array");
    throws("Atomics.load({}, 0)", "TypeError", "load of a plain object");
    throws("Atomics.store(new BigInt64Array(new SharedArrayBuffer(16)), 0, 5)", "TypeError",
           "BigInt store of a number");
}
