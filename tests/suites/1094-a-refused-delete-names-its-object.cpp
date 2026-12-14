// A refused delete names the object it refused, and the two sentences beside it.
//
// Phase 1094: Phase 1073 taught `[[Set]]`'s five refusals to name their object.
// The refusal on the other half of the same operator, `[[Delete]]`, kept its
// own private copy of the naming rule — and that copy was older and narrower.
// Three faults came out of it, all measured against Node v22.22.3:
//
//   1. `delete 'ab'[0]` under `'use strict'` was not a refusal at all. A
//      primitive string's characters are non-configurable, so V8 throws
//      "Cannot delete property '0' of [object String]"; this engine answered
//      `true`, and the write side alone knew the characters were frozen.
//   2. `pop`, `shift` and `splice` on a sealed array said "… of object" —
//      DeletePropertyOrThrow had no rule for naming anything, so it named
//      nothing. V8 says "… of [object Array]".
//   3. `Object.defineProperty` at or past a read-only `length` said "Cannot
//      define property past a read only length". No engine says that; the
//      element is a new one the array cannot take, so V8's sentence is
//      "Cannot define property 5, object is not extensible" — the
//      non-extensible one, naming the index.
//
// Every expected string below is Node v22.22.3's, measured on the same source
// (`docs/phases/1094-a-refused-delete-names-its-object.md` has the matrix).
TEST(a_refused_delete_names_its_object) {
    using namespace litebird;

    TestPage page;
    JsInterpreter& js = page.js;
    const auto value = [&](const char* source) { return js.eval(source).to_string(); };
    const auto refusal = [&](const char* source) {
        const std::string wrapped = std::string("(function () { try { ") + source +
                                    " } catch (e) { return e.name + ': ' + e.message; }"
                                    " return 'no throw'; })()";
        return js.eval(wrapped.c_str()).to_string();
    };
    // The delete has to be written in the strict function's own body: an
    // arrow made in sloppy code is sloppy wherever it is called from.
    const auto strict_delete = [&](const char* operand) {
        return refusal((std::string("(function () { 'use strict'; delete ") + operand + "; })()").c_str());
    };

    // ---- 1. a string's characters, and its length -------------------------
    // Before this phase neither threw: both answered `true`.
    assert(strict_delete("'ab'[0]") == "TypeError: Cannot delete property '0' of [object String]");
    assert(strict_delete("'ab'.length") ==
           "TypeError: Cannot delete property 'length' of [object String]");
    // The last character is refused like the first.
    assert(strict_delete("'ab'[1]") == "TypeError: Cannot delete property '1' of [object String]");
    // A String *object* was already refused; it must keep saying the same.
    assert(refusal("var s = new String('ab'); (function () { 'use strict'; delete s[0]; })();") ==
           "TypeError: Cannot delete property '0' of [object String]");
    // Past the end there is no character, so there is nothing to refuse.
    assert(value("(function () { 'use strict'; return delete 'ab'[5]; })()") == "true");
    // Sloppy code reads the refusal as `false`, and still does.
    assert(value("var s = 'ab'; delete s[0]") == "false");
    assert(value("var s = 'ab'; delete s.length") == "false");

    // ---- 2. the object an ordinary refused delete names -------------------
    // This half already named correctly on `main` and is here so the shared
    // rule cannot regress while `delete`'s private copy is retired.
    assert(refusal("var o = {}; Object.defineProperty(o, 'x', { value: 1 });"
                   "(function () { 'use strict'; delete o.x; })();") ==
           "TypeError: Cannot delete property 'x' of #<Object>");
    assert(refusal("var a = [1]; Object.defineProperty(a, '0', { value: 1, configurable: false });"
                   "(function () { 'use strict'; delete a[0]; })();") ==
           "TypeError: Cannot delete property '0' of [object Array]");
    assert(refusal("var a = [1]; (function () { 'use strict'; delete a.length; })();") ==
           "TypeError: Cannot delete property 'length' of [object Array]");
    // An Error is named by what it says of itself, and that is read up the
    // prototype chain without running a getter — so `new TypeError('t')` is
    // "TypeError: t" (no own `name` at all), and a renamed one says the name
    // it was given. Lander's `dl` trial lost this line: `e.name = "Mine"`
    // said "Error: m" here, where the browser says "Mine: m".
    assert(refusal("var e = new Error('m'); Object.defineProperty(e, 'k', { value: 1 });"
                   "(function () { 'use strict'; delete e.k; })();") ==
           "TypeError: Cannot delete property 'k' of Error: m");
    assert(refusal("var e = new TypeError('t'); Object.defineProperty(e, 'k', { value: 1 });"
                   "(function () { 'use strict'; delete e.k; })();") ==
           "TypeError: Cannot delete property 'k' of TypeError: t");
    assert(refusal("var e = new Error('m'); e.name = 'Mine';"
                   "Object.defineProperty(e, 'k', { value: 1 });"
                   "(function () { 'use strict'; delete e.k; })();") ==
           "TypeError: Cannot delete property 'k' of Mine: m");
    // A `name` that is not a string is not converted: only a string counts.
    assert(refusal("var e = new Error('m'); e.name = 7;"
                   "Object.defineProperty(e, 'k', { value: 1 });"
                   "(function () { 'use strict'; delete e.k; })();") ==
           "TypeError: Cannot delete property 'k' of m");
    // An empty name contributes nothing, and no message says just the name.
    assert(refusal("var e = new Error('m'); e.name = '';"
                   "Object.defineProperty(e, 'k', { value: 1 });"
                   "(function () { 'use strict'; delete e.k; })();") ==
           "TypeError: Cannot delete property 'k' of m");
    assert(refusal("var e = new Error(); Object.defineProperty(e, 'k', { value: 1 });"
                   "(function () { 'use strict'; delete e.k; })();") ==
           "TypeError: Cannot delete property 'k' of Error");
    // Junco's `errors` page lost three lines here: with both `name` and
    // `message` emptied, the sentence ends after "of " and names nothing. That
    // is V8's answer, not a hole in the string — `new Error('m')` with both
    // set to '' is "of " and no more.
    for (const char* kind : {"Error", "TypeError", "RangeError"}) {
        const std::string makes = std::string("var e = new ") + kind + "('m'); e.name = '';" +
                                  " e.message = ''; Object.defineProperty(e, 'k', { value: 1 });";
        assert(refusal((makes + "(function () { 'use strict'; delete e.k; })();").c_str()) ==
               "TypeError: Cannot delete property 'k' of ");
    }
    // An accessor with no getter called is a *barrier*: V8 stops at it rather
    // than reading an inherited data property behind it, so the name is the
    // message alone. Before this, a getter was passed over as absent and the
    // name came from the prototype — `Error: m` where the browser says `m`.
    assert(refusal("var e = new Error('m');"
                   "Object.defineProperty(e, 'name', { get: function () { return 'Got'; } });"
                   "Object.defineProperty(e, 'k', { value: 1 });"
                   "(function () { 'use strict'; delete e.k; })();") ==
           "TypeError: Cannot delete property 'k' of m");
    // No getter runs while the sentence is written, which the absence of a
    // side effect proves: the getter below would throw if it were called.
    assert(value("var e = new Error('m');"
                 "Object.defineProperty(e, 'name', { get: function () { throw new Error('ran'); } });"
                 "Object.defineProperty(e, 'k', { value: 1 });"
                 "(function () { 'use strict'; try { delete e.k; } catch (x) {"
                 " return /ran/.test(x.message) ? 'getter ran' : 'getter not run'; } })()") ==
           "getter not run");
    // The child's own properties win over the error its chain reaches.
    assert(refusal("var e = Object.create(new Error('parent')); e.name = 'Mine';"
                   "Object.defineProperty(e, 'k', { value: 1 });"
                   "(function () { 'use strict'; delete e.k; })();") ==
           "TypeError: Cannot delete property 'k' of Mine: parent");
    // `Object.create(Error.prototype)` reaches the *prototype*, which this
    // engine holds as a plain object, so the intrinsic comparison is what
    // finds it; a TypeError.prototype is the same and names its own kind.
    assert(refusal("var e = Object.create(Error.prototype);"
                   "Object.defineProperty(e, 'k', { value: 1 });"
                   "(function () { 'use strict'; delete e.k; })();") ==
           "TypeError: Cannot delete property 'k' of Error");
    assert(refusal("var e = Object.create(TypeError.prototype);"
                   "Object.defineProperty(e, 'k', { value: 1 });"
                   "(function () { 'use strict'; delete e.k; })();") ==
           "TypeError: Cannot delete property 'k' of TypeError");

    // An ordinary object whose chain reaches an Error is named as one, which
    // is what its `toString` says; one that reaches no error is not.
    assert(refusal("var e = Object.create(new Error('m'));"
                   "Object.defineProperty(e, 'k', { value: 1 });"
                   "(function () { 'use strict'; delete e.k; })();") ==
           "TypeError: Cannot delete property 'k' of Error: m");
    assert(refusal("var o = { get x() { return 1; } };"
                   "(function () { 'use strict'; Object.assign(o, { x: 2 }); })();") ==
           "TypeError: Cannot set property x of #<Object> which has only a getter");
    // A Date and a RegExp print by tag too, and a class instance by name.
    assert(refusal("var d = new Date(); Object.defineProperty(d, 'x', { value: 1 });"
                   "(function () { 'use strict'; delete d.x; })();") ==
           "TypeError: Cannot delete property 'x' of [object Date]");
    assert(refusal("var r = /x/; Object.defineProperty(r, 'x', { value: 1 });"
                   "(function () { 'use strict'; delete r.x; })();") ==
           "TypeError: Cannot delete property 'x' of [object RegExp]");
    assert(refusal("class C {} var c = new C(); Object.defineProperty(c, 'x', { value: 1 });"
                   "(function () { 'use strict'; delete c.x; })();") ==
           "TypeError: Cannot delete property 'x' of #<C>");

    // ---- 3. DeletePropertyOrThrow, reached through an array method --------
    // A sealed array's elements are non-configurable, so `pop` deletes
    // nothing and the sentence names the array. It used to end "of object".
    assert(refusal("var a = Object.seal([1, 2]); a.pop();") ==
           "TypeError: Cannot delete property '1' of [object Array]");
    assert(refusal("var a = Object.seal([1, 2]); a.shift();") ==
           "TypeError: Cannot delete property '1' of [object Array]");
    assert(refusal("var a = Object.seal([1, 2, 3]); a.splice(1, 1);") ==
           "TypeError: Cannot delete property '2' of [object Array]");
    // A frozen array says the same, at the index it could not remove.
    assert(refusal("var a = Object.freeze([1, 2]); a.pop();") ==
           "TypeError: Cannot delete property '1' of [object Array]");
    // And a helper on an object that is not an array names what it is. It
    // has to be sealed, not merely non-extensible: a non-extensible object's
    // existing properties are still configurable, so `pop` deletes `0` and
    // the call returns normally — which is what V8 does too.
    assert(value("var o = { length: 1, 0: 'a' }; Object.preventExtensions(o);"
                 "[].pop.call(o)") == "a");
    assert(refusal("var o = { length: 1, 0: 'a' }; Object.seal(o); [].pop.call(o);") ==
           "TypeError: Cannot delete property '0' of #<Object>");

    // ---- 3b. a primitive refuses a write, and names itself by its text -----
    // Lander's `dl` had these wrong in both halves: the sentence was the
    // read-only one for a property that does not exist, and the primitive was
    // named by a tag. V8 creates neither; it refuses with kCreateOnPrimitive
    // and quotes the primitive's own text (Node v22.22.3).
    assert(refusal("(function () { 'use strict'; 'ab'.x = 9; })()") ==
           "TypeError: Cannot create property 'x' on string 'ab'");
    assert(refusal("(function () { 'use strict'; 'ab'[5] = 9; })()") ==
           "TypeError: Cannot create property '5' on string 'ab'");
    assert(refusal("(function () { 'use strict'; true.x = 9; })()") ==
           "TypeError: Cannot create property 'x' on boolean 'true'");
    // A character or a `length` the string already has is not created; it is
    // read-only, and the sentence is that one, naming the primitive by text.
    assert(refusal("(function () { 'use strict'; 'ab'[0] = 9; })()") ==
           "TypeError: Cannot assign to read only property '0' of string 'ab'");
    assert(refusal("(function () { 'use strict'; 'ab'.length = 9; })()") ==
           "TypeError: Cannot assign to read only property 'length' of string 'ab'");
    // The `delete` sentence beside it names the same primitive by tag, which is
    // V8 too, and the two must not be confused for one another.
    assert(strict_delete("'ab'[0]") == "TypeError: Cannot delete property '0' of [object String]");

    // ---- 4. defineProperty at or past a read-only length ------------------
    const char* ro_length = "var a = [1]; Object.defineProperty(a, 'length', { writable: false });";
    // The index is named, and the sentence is the non-extensible one.
    assert(refusal((std::string(ro_length) + "Object.defineProperty(a, '5', { value: 1 });").c_str()) ==
           "TypeError: Cannot define property 5, object is not extensible");
    // At the length is past it: `oldLen` does not move, so index 1 is new.
    assert(refusal((std::string(ro_length) + "Object.defineProperty(a, '1', { value: 1 });").c_str()) ==
           "TypeError: Cannot define property 1, object is not extensible");
    // An index *inside* the length is still definable; nothing is refused.
    assert(value("var a = [1, 2]; Object.defineProperty(a, 'length', { writable: false });"
                 "Object.defineProperty(a, '1', { value: 9 }); a[1]") == "9");
    // A frozen array takes the same road and says the same words.
    assert(refusal("var a = Object.freeze([1]); Object.defineProperty(a, '5', { value: 1 });") ==
           "TypeError: Cannot define property 5, object is not extensible");
    // As does a merely sealed one: no place to add an element.
    assert(refusal("var a = Object.seal([1]); Object.defineProperty(a, '5', { value: 1 });") ==
           "TypeError: Cannot define property 5, object is not extensible");
    // With a writable length the element is added and the length grows.
    assert(value("var a = [1]; Object.defineProperty(a, '5', { value: 9 }); a.length") == "6");
    // The refusal is a TypeError, not a silent `false`.
    assert(value("var a = [1]; Object.defineProperty(a, 'length', { writable: false });"
                 "(function () { try { Object.defineProperty(a, '3', { value: 1 });"
                 " return 'no throw'; } catch (e) { return e instanceof TypeError; } })()") == "true");

    // ---- 5. what was never a refusal still answers ------------------------
    // An inherited non-configurable property: not own, so `delete` answers true.
    assert(value("var p = {}; Object.defineProperty(p, 'x', { value: 1 });"
                 "var o = Object.create(p); (function () { 'use strict'; return delete o.x; })()") ==
           "true");
    // A class getter lives on the prototype, never own to the instance.
    assert(value("class C { get x() { return 1; } }"
                 "(function () { 'use strict'; return delete new C().x; })()") == "true");
    // A function's own `name` and an arguments object's element are configurable.
    assert(value("function f() {} (function () { 'use strict'; return delete f.name; })()") == "true");
    assert(value("(function () { 'use strict'; return delete arguments[0]; })(1)") == "true");
    // A Map's `size` is an accessor on the prototype.
    assert(value("(function () { 'use strict'; return delete new Map().size; })()") == "true");
    // Sloppy mode never throws for any of it.
    assert(value("var a = Object.seal([1]); delete a[0]; a.length") == "1");
}
