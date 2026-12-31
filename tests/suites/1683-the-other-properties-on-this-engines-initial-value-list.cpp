#include "litebird/dom/TestPage.hpp"
#include <cassert>

TEST(initial_value_properties_get_their_grammars) {
    using namespace litebird;
    TestPage page;
    page.load("<!doctype html><html><body><div id='pile'></div></body></html>");
    auto ask = [&](const std::string& body) {
        return page.js.eval("(function () { " + body + " })()").to_string();
    };

    const std::string decl =
        "function at(prop, v) { var e = document.createElement('div');"
        " document.body.appendChild(e); e.setAttribute('style', prop + ': ' + v);"
        " return JSON.stringify(e.style.getPropertyValue(prop)); }";

    {
        // counter-increment and counter-reset reject invalid values, keep valid ones.
        assert(ask(decl + "return [at('counter-increment', 'nonsense'), at('counter-increment', 'c 1'), at('counter-reset', '1c 2')].join('|');") ==
               "\"nonsense\"|\"c 1\"|\"\"");
    }
    {
        // contain
        assert(ask(decl + "return [at('contain', 'size inline-size'), at('contain', 'size'), at('contain', 'nonsense')].join('|');") ==
               "\"\"|\"size\"|\"\"");
    }
    {
        // will-change
        assert(ask(decl + "return [at('will-change', 'all'), at('will-change', 'transform'), at('will-change', '2px')].join('|');") ==
               "\"all\"|\"transform\"|\"\"");
    }
    {
        // quotes
        assert(ask(decl + "return [at('quotes', 'nonsense'), at('quotes', '\"a\" \"b\"'), at('quotes', 'auto')].join('|');") ==
               "\"\"|\"\\\"a\\\" \\\"b\\\"\"|\"auto\"");
    }
    {
        // text-underline-position
        assert(ask(decl + "return [at('text-underline-position', 'under left'), at('text-underline-position', 'under right right')].join('|');") ==
               "\"under left\"|\"\"");
    }
    {
        // font-variant-*
        assert(ask(decl + "return [at('font-variant-caps', 'small-caps'), at('font-variant-caps', 'nonsense'), at('font-variant-alternates', 'historical-forms'), at('font-variant-alternates', 'nonsense')].join('|');") ==
               "\"small-caps\"|\"\"|\"historical-forms\"|\"\"");
    }
}
