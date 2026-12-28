// Phase 992, finding 992: the value sanitisers of a date, time and color
// input. The probes are the ones the forms lane (tools/computed/forms_corpus.py,
// "date-value-sanitised" … "type-switch-sanitised") now asks of jsdom 31.0.0 and
// Chromium 158; these strings are what those two agree on and what the engine
// answers. The two `color` blocks pin the engine's *current* rule — a simple
// color, lowercased, anything else `#000000`, which is jsdom's answer — because
// the references split there (Chromium parses a CSS color and canonicalises it:
// `red` becomes `#ff0000`, `#abc` becomes `#aabbcc`) and no lane can grade it.
// A phase that picks the other rule changes these two blocks on purpose.
TEST(date_time_and_color_value_sanitisers) {
    using namespace litebird;
    TestPage page;
    page.load("<!doctype html><html><body><div id='pile'></div></body></html>");
    auto ask = [&](const std::string& body) {
        return page.js.eval("(function () { " + body + " })()").to_string();
    };

    {
        // date: a valid date string is kept; a February 30th, a one-digit month,
        // a date with a time, the empty string and a February 29th of a common
        // year are not date strings and become empty (63 graded answers agree).
        const std::string body =
            "var i = document.createElement('input'); i.type = 'date';"
            " function v(s) { i.value = s; return '[' + i.value + ']'; }"
            " return v('2026-02-28') + ' ' + v('2026-02-30') + ' ' + v('2026-2-8')"
            " + ' ' + v('2026-02-28T00:00') + ' ' + v('') + ' ' + v('2026-02-29');";
        assert(ask(body) == "[2026-02-28] [] [] [] [] []");
    }
    {
        // The `value` attribute is sanitised on read, while `defaultValue` and
        // `getAttribute('value')` answer the attribute as it was written, even
        // when it is not a date string (52 graded answers agree).
        const std::string body =
            "var d = document.createElement('div');"
            " d.innerHTML = '<input type=\"date\" value=\"2026-02-30\">';"
            " var i = d.firstChild;"
            " var out = ['[' + i.value + ']', '[' + i.defaultValue + ']',"
            " '[' + i.getAttribute('value') + ']'];"
            " i.setAttribute('value', '2026-03-05');"
            " out.push('[' + i.value + ']', '[' + i.defaultValue + ']');"
            " i.setAttribute('value', '2026-03-99');"
            " out.push('[' + i.value + ']', '[' + i.defaultValue + ']');"
            " return out.join(' ');";
        assert(ask(body) == "[] [2026-02-30] [2026-02-30] [2026-03-05] [2026-03-05] [] [2026-03-99]");
    }
    {
        // time: a bare hour and minute, with or without seconds, is kept; an
        // hour of 25, a minute of 60 and a one-digit minute are not (63 agree).
        const std::string body =
            "var i = document.createElement('input'); i.type = 'time';"
            " function v(s) { i.value = s; return '[' + i.value + ']'; }"
            " return v('12:34') + ' ' + v('12:34:56') + ' ' + v('25:00')"
            " + ' ' + v('12:60') + ' ' + v('12:3') + ' ' + v('');";
        assert(ask(body) == "[12:34] [12:34:56] [] [] [] []");
    }
    {
        // The edges the two references also answer alike: no 24:00:00 and no
        // leap second, but a fractional second of one or three digits is a time
        // (55 graded answers agree).
        const std::string body =
            "var i = document.createElement('input'); i.type = 'time';"
            " function v(s) { i.value = s; return '[' + i.value + ']'; }"
            " return v('24:00:00') + ' ' + v('23:59:60') + ' ' + v('12:34:56.789')"
            " + ' ' + v('12:34:56.7');";
        assert(ask(body) == "[] [] [12:34:56.789] [12:34:56.7]");
    }
    {
        // datetime-local: the space between date and time is written back as a
        // `T`; a missing minute and a month of 13 are not local date and times
        // (64 graded answers agree).
        const std::string body =
            "var i = document.createElement('input'); i.type = 'datetime-local';"
            " function v(s) { i.value = s; return '[' + i.value + ']'; }"
            " return v('2026-01-01T12:00') + ' ' + v('2026-01-01 12:00')"
            " + ' ' + v('2026-01-01T12') + ' ' + v('2026-13-01T12:00');";
        assert(ask(body) == "[2026-01-01T12:00] [2026-01-01T12:00] [] []");
    }
    {
        // month and week: a month of 13, a one-digit month, a bare year and the
        // empty string are refused; a week of W00 and a one-digit week likewise
        // (70 + 55 graded answers agree).
        const std::string month =
            "var i = document.createElement('input'); i.type = 'month';"
            " function v(s) { i.value = s; return '[' + i.value + ']'; }"
            " return v('2026-07') + ' ' + v('2026-13') + ' ' + v('2026-7')"
            " + ' ' + v('2026') + ' ' + v('');";
        assert(ask(month) == "[2026-07] [] [] [] []");
        const std::string week =
            "var i = document.createElement('input'); i.type = 'week';"
            " function v(s) { i.value = s; return '[' + i.value + ']'; }"
            " return v('2026-W01') + ' ' + v('2026-W00') + ' ' + v('2026-W1')"
            " + ' ' + v('');";
        assert(ask(week) == "[2026-W01] [] [] []");
    }
    {
        // 2026 has 53 ISO weeks, and both weeks are kept (65 graded answers).
        const std::string body =
            "var i = document.createElement('input'); i.type = 'week';"
            " function v(s) { i.value = s; return '[' + i.value + ']'; }"
            " return v('2026-W52') + ' ' + v('2026-W53');";
        assert(ask(body) == "[2026-W52] [2026-W53]");
    }
    {
        // color: NOT graded — the references split. jsdom 31.0.0 takes a simple
        // color only; Chromium 158 parses a CSS color (`red` -> `#ff0000`). The
        // engine keeps jsdom's answers here; see finding 992.
        const std::string body =
            "var i = document.createElement('input'); i.type = 'color';"
            " function v(s) { i.value = s; return '[' + i.value + ']'; }"
            " return v('#aabbcc') + ' ' + v('#AABBCC') + ' ' + v('red')"
            " + ' ' + v('') + ' ' + v('rgb(0,0,0)');";
        assert(ask(body) == "[#aabbcc] [#aabbcc] [#000000] [#000000] [#000000]");
        const std::string short_colors =
            "var i = document.createElement('input'); i.type = 'color';"
            " function v(s) { i.value = s; return '[' + i.value + ']'; }"
            " return v('#abc') + ' ' + v('#abcdef0') + ' ' + v('#12345g')"
            " + ' ' + v(' #aabbcc');";
        assert(ask(short_colors) == "[#000000] [#000000] [#000000] [#000000]");
    }
    {
        // Switching the type under a live control runs the new type's sanitiser
        // on what the control holds, and switching again keeps what survives:
        // `x` is not a date, `2026-01-01` is a text value as much as a date one,
        // and not a color (47 graded answers agree).
        const std::string body =
            "var i = document.createElement('input'); i.setAttribute('value', 'x');"
            " var out = [];"
            " i.type = 'date'; out.push('[' + i.value + ']');"
            " i.value = '2026-01-01'; out.push('[' + i.value + ']');"
            " i.type = 'text'; out.push('[' + i.value + ']');"
            " i.type = 'color'; out.push('[' + i.value + ']');"
            " return out.join(' ');";
        assert(ask(body) == "[] [2026-01-01] [2026-01-01] [#000000]");
    }
}
