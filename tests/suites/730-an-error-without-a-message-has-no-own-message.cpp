// An Error made without a message has no own `message` property.
//
// §19.5.1.1 (and §19.5.6.1.1 for the six native kinds) step 4 reads
//
//     If message is not undefined, then
//       a. Let msg be ToString(message).
//       c. ... DefinePropertyOrThrow(O, "message", msgDesc).
//
// so the property exists **only** when the script passed one. `new Error()`,
// `Error()` and `new Error(undefined)` therefore have no own `message`:
// `hasOwnProperty('message')` is false, and `.message` answers whatever the
// prototype chain gives — the empty string for a plain error, but a subclass's
// own value when its prototype carries one.
//
// This engine's constructor always called `js_make_error(kind, "")`, which
// always defined the property, so every error had an own `message`:
//
//     new Error().hasOwnProperty('message')             // Node false, engine true
//     class M extends Error {}; M.prototype.message = 'PM'; new M().message
//                                                       // Node "PM",  engine ""
//
// — the second is the one that changes what a program prints, and it is why
// eight test262 cases across `Error` and the six `NativeError` subclasses
// failed on the same line.
//
// What must NOT change: an error made *with* a message still carries it
// (writable, non-enumerable, configurable), `Error(undefined)` behaves as no
// argument at all, an error the **engine** throws keeps its own message
// because it has text and no script-visible argument, and `cause`, `stack`,
// `name` and `toString` are untouched.
//
// Every expected value is Node v22.22.3's, by running the same statement there.
TEST(an_error_made_without_a_message_has_no_own_message_property) {
    using namespace litebird;

    TestPage page;
    JsInterpreter& js = page.js;
    const auto run = [&](const char* source) { return js.eval(source).to_string(); };

    // ---- no argument, no property ----------------------------------------
    // The finding, first: these are the two lines that fail on the engine as
    // it was.
    assert(run("new Error().hasOwnProperty('message')") == "false");
    assert(run("Error().hasOwnProperty('message')") == "false");
    assert(run("new Error(undefined).hasOwnProperty('message')") == "false");
    // And what it reads instead: the prototype's, so the two are one value.
    assert(run("new Error().message === Error.prototype.message") == "true");
    assert(run("new Error().message === ''") == "true");
    assert(run("Object.keys(new Error()).length") == "0");
    assert(run("Object.getOwnPropertyNames(new Error()).indexOf('message')") == "-1");

    // ---- the six native kinds are the same ---------------------------------
    // §19.5.6.1.1 repeats §19.5.1.1 word for word. The `name` is still the
    // kind's, from the prototype; only `message` is absent.
    assert(run("[new TypeError().hasOwnProperty('message'),"
               " new RangeError().hasOwnProperty('message'),"
               " new SyntaxError().hasOwnProperty('message'),"
               " new ReferenceError().hasOwnProperty('message'),"
               " new EvalError().hasOwnProperty('message'),"
               " new URIError().hasOwnProperty('message')].join()")
           == "false,false,false,false,false,false");
    assert(run("[new TypeError().name, new RangeError().name, new URIError().name].join()")
           == "TypeError,RangeError,URIError");

    // ---- a message that is given is still an own property ------------------
    // The descriptor is §19.5.1.1's: writable, non-enumerable, configurable.
    assert(run("var e1 = new Error('m'); "
               "[e1.hasOwnProperty('message'), e1.message].join()")
           == "true,m");
    assert(run("var d1 = Object.getOwnPropertyDescriptor(new Error('m'), 'message'); "
               "[d1.value, d1.writable, d1.enumerable, d1.configurable].join()")
           == "m,true,false,true");
    // Not `undefined`, not `null`, not `''`: each of those *was* passed, so
    // each is a message (`ToLastString(null)` is "null").
    assert(run("[new Error(null).message, new Error(0).message,"
               " new Error('').hasOwnProperty('message'), new Error('').message]"
               ".join('|')")
           == "null|0|true|");
    // ToString runs on a value that is not a string, once.
    assert(run("var calls = 0; var v = { toString: function () { calls++; return 'S'; } }; "
               "[new Error(v).message, calls].join()")
           == "S,1");

    // ---- a subclass whose prototype carries `message` ----------------------
    // The half that changes a program's output: with no argument the
    // prototype's value stands, and with one the own property shadows it.
    assert(run("class M1 extends Error {} M1.prototype.message = 'PM'; "
               "[new M1().message, new M1().hasOwnProperty('message')].join()")
           == "PM,false");
    assert(run("class M2 extends Error {} M2.prototype.message = 'PM'; "
               "[new M2('own').message, new M2('own').hasOwnProperty('message')].join()")
           == "own,true");
    // The test262 shape, which is why the six `NativeError` cases failed: a
    // value put on the prototype before the constructor runs.
    assert(run("class M3 extends RangeError {} M3.prototype.message = 'custom-range-error'; "
               "[new M3().message, new M3('foo 42').message].join('|')")
           == "custom-range-error|foo 42");

    // ---- `cause` is separate, and still defined when given -----------------
    assert(run("var e2 = new Error('m', { cause: 7 }); "
               "[e2.hasOwnProperty('cause'), e2.cause, e2.hasOwnProperty('message')].join()")
           == "true,7,true");
    assert(run("new Error('m').hasOwnProperty('cause')") == "false");
    // A `cause` with no message leaves the error with a cause and no own
    // message, which is the combination that would have looked alike before.
    assert(run("var e3 = new Error(undefined, { cause: 1 }); "
               "[e3.hasOwnProperty('message'), e3.hasOwnProperty('cause'), e3.cause].join()")
           == "false,true,1");

    // ---- the engine's own errors keep their text --------------------------
    // A throw has a message and no script-visible argument, so this is the one
    // path that must still define the property. The text differs between
    // engines; what is asked here is only that there is one.
    assert(run("try { null.x; } catch (e) { "
               "[e.hasOwnProperty('message'), e.message.length > 0, e.name].join() }")
           == "true,true,TypeError");
    assert(run("try { (void 0)(); } catch (e) { [e.hasOwnProperty('message'), e.name].join() }")
           == "true,TypeError");
    assert(run("try { new Array(-1); } catch (e) { [e.hasOwnProperty('message'), e.name].join() }")
           == "true,RangeError");

    // ---- and what an error prints ----------------------------------------
    assert(run("new Error().toString()") == "Error");
    assert(run("new TypeError('bad').toString()") == "TypeError: bad");
    assert(run("try { throw new TypeError('boom'); } catch (e) { e.toString() }")
           == "TypeError: boom");
    // `stack` starts with the `toString` text either way.
    assert(run("new Error('s').stack.indexOf('Error: s')") == "0");
    assert(run("new Error().stack.indexOf('Error')") == "0");

    // ---- a subclass of a subclass, and an explicit prototype --------------
    assert(run("class A extends Error {} class B extends A {} "
               "[new B('b').message, new B().hasOwnProperty('message'), new B() instanceof Error]"
               ".join()")
           == "b,false,true");
    // §19.5.1.1 step 3's `GetPrototypeFromConstructor`, reached through
    // `Reflect.construct`: the object is an Error with no own message, and it
    // inherits the prototype it was given.
    assert(run("function P() {} P.prototype = Object.create(Error.prototype); "
               "var e4 = Reflect.construct(Error, [], P); "
               "[e4.hasOwnProperty('message'), e4 instanceof Error, Object.getPrototypeOf(e4) === P.prototype]"
               ".join()")
           == "false,true,true");

    // ---- an AggregateError is an error too -------------------------------
    // §20.5.7.1 defines `errors` and forwards to §19.5.1.1 for `message` and
    // `cause`, so an empty one has no own message either.
    assert(run("new AggregateError([]).hasOwnProperty('message')") == "false");
    assert(run("var a1 = new AggregateError([1, 2], 'agg'); [a1.name, a1.message, a1.errors.length].join()")
           == "AggregateError,agg,2");
}
