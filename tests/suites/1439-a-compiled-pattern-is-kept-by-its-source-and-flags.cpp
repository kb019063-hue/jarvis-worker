// Phase 1439, finding 1439: a compiled pattern is kept by its source and flags,
// so a page that builds the same RegExp twice compiles it once — and every
// RegExp is still its own object, with its own lastIndex, flags, prototype and
// source. What this suite holds the engine to is the part a cache can break:
// two objects must not share anything a script can see, and the two interpreters
// must answer alike.
TEST(a_compiled_pattern_is_kept_by_its_source_and_flags) {
    auto agree = [](const char* source, const char* expected) {
        TestPage walked;
        TestPage compiled;
        const std::string w = walked.js.eval(source).to_string();
        const std::string c = compiled.js.eval_bytecode(source).to_string();
        assert(w == expected);
        assert(c == expected);
    };
    // `class R extends RegExp` is one of the statements the bytecode compiler
    // does not take yet ("Statement is not supported by the bytecode compiler"),
    // so the subclass case is answered by the tree-walker alone.
    auto walked_only = [](const char* source, const char* expected) {
        TestPage page;
        assert(page.js.eval(source).to_string() == expected);
    };

    // Two constructions of one source are two objects with their own lastIndex.
    agree("(function () { var a = new RegExp('a', 'g'), b = new RegExp('a', 'g');"
          " return [a !== b, String(a.lastIndex), String(b.lastIndex)].join(','); })()",
          "true,0,0");
    agree("(function () { var a = new RegExp('x', 'g'), b = new RegExp('x', 'g');"
          " a.lastIndex = 7; return [String(a.lastIndex), String(b.lastIndex)].join(','); })()",
          "7,0");

    // The flags are part of what is kept: the same source under different flags
    // is a different pattern, and the cached one must never answer the other's.
    agree("(function () { var s = new RegExp('a.b', 's'), plain = new RegExp('a.b');"
          " return [String(s.test('a\\nb')), String(plain.test('a\\nb'))].join(','); })()",
          "true,false");
    agree("(function () { var i = new RegExp('ABC', 'i'), c = new RegExp('ABC');"
          " return [String(i.test('abc')), String(c.test('abc')), i.flags, c.flags].join(','); })()",
          "true,false,i,");

    // A kept pattern matches exactly what a freshly compiled one does, in both
    // interpreters, with named groups and the `d` indices a match carries.
    agree("(function () { var m = new RegExp('(?<y>\\\\d{4})-(?<m>\\\\d{2})', 'd').exec('on 2026-12-25');"
          " return [m[0], m.groups.y, m.groups.m, String(m.indices[1][0]), String(m.indices[1][1])].join(','); })()",
          "2026-12,2026,12,3,7");
    agree("(function () { var m = new RegExp('(?<y>\\\\d{4})-(?<m>\\\\d{2})').exec('on 2026-12-25');"
          " return [m[0], m.groups.y, m.groups.m].join(','); })()",
          "2026-12,2026,12");

    // A sticky or global pattern keeps its position on the object, not in the
    // pattern: one that has moved must not move the next one made from it.
    agree("(function () { var a = new RegExp('a', 'y'); a.lastIndex = 1; var m = a.exec('ba');"
          " var b = new RegExp('a', 'y');"
          " return [m && m[0], String(a.lastIndex), String(b.lastIndex), String(b.exec('ba'))].join(','); })()",
          "a,2,0,null");
    agree("(function () { var r = new RegExp('z', 'g'); r.lastIndex = 3;"
          " return [String(r.exec('abc')), String(r.lastIndex)].join(','); })()",
          "null,0");
    agree("(function () { var r = new RegExp('(\\\\d+)', 'g');"
          " return [r.exec('a1b22c')[1], String(r.lastIndex), r.exec('a1b22c')[1], String(r.lastIndex)].join(','); })()",
          "1,2,22,5");

    // `new RegExp(re)` copies the source and the flags into a new object whose
    // lastIndex starts at 0, whatever the original's is.
    agree("(function () { var a = new RegExp('b+', 'gi'); a.lastIndex = 4; var b = new RegExp(a);"
          " return [String(a === b), b.source, b.flags, String(b.lastIndex), a.source].join(','); })()",
          "false,b+,gi,0,b+");
    agree("(function () { var a = new RegExp('b+', 'g'); var b = new RegExp(a, 'i');"
          " return [a.flags, b.flags, String(b.test('BBB')), String(b.global)].join(','); })()",
          "g,i,true,false");

    // Annex B's `compile` replaces one object's pattern and leaves every other
    // object that shares its source alone.
    agree("(function () { var a = new RegExp('one'), b = new RegExp('one');"
          " a.compile('two', 'i');"
          " return [a.source, a.flags, String(a.test('TWO')), b.source, String(b.test('one'))].join(','); })()",
          "two,i,true,one,true");

    // A pattern that cannot be compiled throws every time, with the same words:
    // a syntax error is not what the cache keeps.
    agree("(function () {"
          " function ask() { try { new RegExp('a', 'q'); return 'no throw'; }"
          " catch (e) { return e.name + ':' + e.message; } }"
          " var first = ask(), second = ask();"
          " return [String(first === second), first].join(','); })()",
          "true,SyntaxError:Invalid flags supplied to RegExp constructor 'q'");
    agree("(function () {"
          " function ask() { try { new RegExp('('); return 'no throw'; }"
          " catch (e) { return e.name; } }"
          " return [ask(), ask()].join(','); })()",
          "SyntaxError,SyntaxError");

    // The key is the flags and the source, and a source may hold a NUL: a
    // pattern with one is not the pattern without it.
    agree("(function () { var withNul = new RegExp('\\0a'), plain = new RegExp('a');"
          " return [String(withNul.test('\\0a')), String(withNul.test('a')),"
          " String(plain.test('\\0a')), String(withNul.source === plain.source)].join(','); })()",
          "true,false,true,false");

    // A page that builds more distinct patterns than the cache holds evicts
    // them; an object made before the eviction is unaffected by it.
    agree("(function () { var first = new RegExp('first\\\\d+', 'g'); var kept = 0;"
          " for (var i = 0; i < 300; i++) { if (new RegExp('p' + i).test('p' + i)) kept++; }"
          " first.lastIndex = 0; var m = first.exec('first42');"
          " return [String(kept), m[0], first.source].join(','); })()",
          "300,first42,first\\d+");

    // The engine makes a RegExp per call for these, so they meet the cache too.
    agree("(function () { var s = 'alpha,beta,gamma';"
          " return [s.match('beta')[0], String(s.split(',').length), s.replace('beta', 'B'),"
          " String(s.search('gamma'))].join(','); })()",
          "beta,3,alpha,B,gamma,11");
    // A regexp literal as a call argument is an expression the bytecode compiler
    // does not take yet; the constructor is the path this phase is about.
    agree("(function () { var n = 0, digits = new RegExp('\\\\d+', 'g');"
          " 'a1b22c333'.replace(digits, function (all) { n += all.length; return all; });"
          " return String(n); })()",
          "6");

    // A subclass of RegExp gets its own object and its own prototype, whichever
    // pattern it is made from.
    walked_only("(function () { class R extends RegExp {} var r = new R('a+', 'g');"
          " return [String(r instanceof R), String(r instanceof RegExp), r.source, r.flags,"
          " String(Object.getPrototypeOf(r) === R.prototype), String(r.constructor === R),"
          " String(new RegExp('a+', 'g') instanceof R)].join(','); })()",
          "true,true,a+,g,true,true,false");

    // Unicode property escapes and the `v` mode go through the same compile.
    agree("(function () { var a = new RegExp('\\\\p{L}+', 'gu'), b = new RegExp('\\\\p{L}+', 'gu');"
          " return [String(a.test('h\\u00e9llo')), String(a.lastIndex), String(b.test('123')), b.source].join(','); })()",
          "true,5,false,\\p{L}+");

    // The engine's own source text reads back as it was written, twice.
    agree("(function () { var a = new RegExp('a/b', 'gi'), b = new RegExp('a/b', 'gi');"
          " return [a.toString(), String(a.toString() === b.toString()), a.source].join(','); })()",
          "/a\\/b/gi,true,a\\/b");
}
