// Phase 1539, finding 1539: assigning to `url.search` refreshes the live
// URLSearchParams list from the query the URL parser made of the argument, not
// from the argument. Answers measured in Chromium and in
// url/url-setters-stripping.any.js (which the WPT run now passes 320 of 320).
TEST(url_search_params_follow_the_query) {
    using namespace litebird;
    TestPage page;
    page.load("<!doctype html><div id='x'></div>");
    // The character is built in JavaScript, so the rule is visible in the script
    // rather than hidden in an escape of this file.
    page.js.eval("var TAB=String.fromCharCode(9), CR=String.fromCharCode(13), LF=String.fromCharCode(10), "
                 "NUL=String.fromCharCode(0), SEP=String.fromCharCode(31); "
                 "function K(u){return JSON.stringify(Array.from(u.searchParams.keys()));} "
                 "function V(u){return JSON.stringify(Array.from(u.searchParams.values()));} "
                 "function base(){return new URL('https://a:b@c:8000/path?query#fragment');}");
    auto check = [&](const char* script, const char* expected) {
        const std::string got = page.js.eval(script).to_string();
        if (got != expected) std::cerr << "url.search rule: " << script << "\n  expected " << expected << "\n  got      " << got << "\n";
        assert(got == expected);
    };
    // What the test's 36 rows asked: tab, CR and LF are removed by the query
    // state, and the list must hold what is left.
    check("(function(){var u=base(); u.search=TAB+'test'; return u.search+'|'+K(u)+'|'+V(u);})()", "?test|[\"test\"]|[\"\"]");
    check("(function(){var u=base(); u.search='te'+TAB+'st'; return u.search+'|'+K(u);})()", "?test|[\"test\"]");
    check("(function(){var u=base(); u.search='test'+TAB; return u.search+'|'+K(u);})()", "?test|[\"test\"]");
    check("(function(){var u=base(); u.search=CR+'t'+TAB+LF; return u.search+'|'+K(u);})()", "?t|[\"t\"]");
    // A C0 control that is not tab or newline is percent-encoded by the query
    // state and read back decoded: the list is not simply the argument, in
    // either direction.
    check("(function(){var u=base(); u.search=NUL+'test'; return u.search+'|'+K(u);})()", "?%00test|[\"\\u0000test\"]");
    check("(function(){var u=base(); u.search=SEP+'x'; return u.search+'|'+K(u);})()", "?%1Fx|[\"\\u001fx\"]");
    check("(function(){var u=base(); u.search='a=b c'; return u.search+'|'+K(u)+'|'+V(u);})()", "?a=b%20c|[\"a\"]|[\"b c\"]");
    check("(function(){var u=base(); u.search='a=%21'; return u.search+'|'+V(u);})()", "?a=%21|[\"!\"]");
    // The empty cases, where the query goes away and the list must go with it.
    check("(function(){var u=base(); u.search=''; return u.search+'|'+u.searchParams.size+'|'+u.href;})()", "|0|https://a:b@c:8000/path#fragment");
    check("(function(){var u=base(); u.search='?'; return u.search+'|'+u.searchParams.size;})()", "|0");
    // The object is live in both directions, and was obtained before the set.
    check("(function(){var u=base(); var sp=u.searchParams; u.search='?z=2'; return K(u)+'|'+JSON.stringify(Array.from(sp.keys()));})()",
          "[\"z\"]|[\"z\"]");
    // A pair with no value serialises as `name=`, which is why the query that
    // `?query` leaves behind grows an `=` here.
    check("(function(){var u=base(); u.searchParams.set('w','9'); return u.search+'|'+u.href;})()",
          "?query=&w=9|https://a:b@c:8000/path?query=&w=9#fragment");
    // `href` assigned as a whole already read the list from the URL; the setter
    // now agrees with it, which is the point of the fix.
    check("(function(){var u=base(); u.href='https://h/p?'+TAB+'q'; return u.search+'|'+K(u);})()", "?q|[\"q\"]");
    // A URLSearchParams made on its own has no URL behind it: this engine's
    // `update_list` dereferences one, so it must not be reached by such an
    // object, and its pairs stay exactly what it was given.
    check("(function(){var p=new URLSearchParams('a=b&a=c'); var before=p.toString(); p.delete('a'); "
          "return before+'|'+p.toString()+'|'+new URLSearchParams('').toString();})()", "a=b&a=c||");
    // Percent-encoded on the way out, and a bare tab is a name, not whitespace to
    // drop: URLSearchParams parses the string it is given, which is a different
    // operation from what a URL's query state does to it.
    check("(function(){var p=new URLSearchParams(TAB+'x=1'); "
          "return p.toString()+'|'+JSON.stringify(Array.from(p.keys()))+'|'+new URLSearchParams('='+TAB).toString();})()",
          "%09x=1|[\"\\tx\"]|=%09");
    // An anchor's `search` reaches the same query through its href, and already
    // answered right; held here so the two paths cannot drift apart again.
    check("(function(){var a=document.createElement('a'); a.href='https://a/x?old'; a.search=TAB+'new'; "
          "return a.search+'|'+a.href;})()", "?new|https://a/x?new");
}
