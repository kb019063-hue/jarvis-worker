// Phase 1020, finding 1020: a datalist has its options, and an input's `list`
// is its datalist. The probes are the ones the forms lane
// (tools/computed/forms_corpus.py, "datalist-options" … "input-list-readonly")
// now asks of jsdom 31.0.0 and Chromium 158; these strings are what those two
// agree on and what the engine answers. What they pin: `options` is a live
// HTMLCollection of the datalist's descendant `option` elements at any depth
// and in document order; `input.list` is the first element of the document
// with the `list` attribute's id when that element is a `datalist`, and null
// otherwise; and writing `list` is a no-op — the IDL attribute is readonly, so
// a sloppy assignment is swallowed and the property still answers the element.
// Each question owns its own ids: two questions sharing an id make the second
// one read the first one's datalist (get_element_by_id answers tree order).
TEST(a_datalist_has_its_options) {
    using namespace litebird;
    TestPage page;
    page.load("<!doctype html><html><body><div id='pile'></div></body></html>");
    auto ask = [&](const std::string& body) {
        return page.js.eval("(function () { " + body + " })()").to_string();
    };

    {
        // Two options and their values; the second is disabled; the collection
        // is an HTMLCollection (60 graded answers agree).
        const std::string body =
            "var d = document.createElement('datalist');"
            " d.innerHTML = '<option value=a><option value=b disabled>';"
            " var o = d.options;"
            " return o.length + ' ' + o[0].value + ' ' + o[1].value + ' '"
            " + String(o[1].disabled) + ' ' + String(o instanceof HTMLCollection);";
        assert(ask(body) == "2 a b true true");
    }
    {
        // The collection is live: it grows with the datalist and shrinks with
        // it, and an option made without attributes has an empty value
        // (60 graded answers agree).
        const std::string body =
            "var d = document.createElement('datalist');"
            " d.innerHTML = '<option value=a>';"
            " var o = d.options; var before = o.length;"
            " d.appendChild(document.createElement('option'));"
            " var added = before + '->' + o.length;"
            " d.removeChild(d.firstElementChild);"
            " return added + ' ' + o.length + ' [' + o[0].value + ']';";
        assert(ask(body) == "1->2 1 []");
    }
    {
        // An option under a span is still a descendant option and is in the
        // collection, in document order after the direct one (57 agree).
        const std::string body =
            "var d = document.createElement('datalist');"
            " d.innerHTML = '<option value=direct><span><option value=deep></span>';"
            " var o = d.options; var out = [o.length];"
            " for (var i = 0; i < o.length; i++) out.push(o[i].value);"
            " return out.join(' ');";
        assert(ask(body) == "2 direct deep");
    }
    {
        // The option fields a datalist's suggestions read: label, value, text,
        // disabled; a bare option has no label and no value (55 agree).
        const std::string body =
            "var d = document.createElement('datalist');"
            " d.innerHTML = '<option label=L value=v>x</option><option>';"
            " var o = d.options;"
            " return o[0].label + ' ' + o[0].value + ' ' + o[0].text + ' '"
            " + String(o[0].disabled) + ' [' + o[1].label + '] [' + o[1].value + ']';";
        assert(ask(body) == "L v x false [] []");
    }
    {
        // An input's `list` is the datalist its `list` attribute names (44
        // graded answers agree).
        const std::string body =
            "var w = document.createElement('div');"
            " w.innerHTML = '<input list=dlR><datalist id=dlR><option value=a></datalist>';"
            " document.getElementById('pile').appendChild(w);"
            " var i = w.querySelector('input'); var d = w.querySelector('datalist');"
            " return String(i.list === d) + ' ' + i.list.id + ' '"
            " + String(i.list instanceof HTMLDataListElement);";
        assert(ask(body) == "true dlR true");
    }
    {
        // A missing id, an id that names something that is not a datalist and
        // no attribute at all all answer null (44 graded answers agree).
        const std::string body =
            "var w = document.createElement('div');"
            " w.innerHTML = '<input list=nope><input list=elE><input>';"
            " var e = document.createElement('div'); e.id = 'elE'; w.appendChild(e);"
            " document.getElementById('pile').appendChild(w);"
            " var all = w.querySelectorAll('input');"
            " return String(all[0].list) + ' ' + String(all[1].list) + ' '"
            " + String(all[2].list);";
        assert(ask(body) == "null null null");
    }
    {
        // The IDL attribute is readonly: a sloppy assignment of 5 is swallowed
        // and `list` still answers the datalist (48 graded answers agree).
        const std::string body =
            "var w = document.createElement('div');"
            " w.innerHTML = '<input list=dlW><datalist id=dlW></datalist>';"
            " document.getElementById('pile').appendChild(w);"
            " var i = w.querySelector('input'); var d = w.querySelector('datalist');"
            " i.list = 5;"
            " return String(i.list === d) + ' ' + String(i.list);";
        assert(ask(body) == "true [object HTMLDataListElement]");
    }
}
