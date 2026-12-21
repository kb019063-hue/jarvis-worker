// Phase 1296, finding 1296: the legacy word-wrap name is the same
// declaration as overflow-wrap at parse, script, removal and computed doors.
TEST(word_wrap_is_the_overflow_wrap_declaration) {
    TestPage page;
    page.load("<!doctype html><html><head></head><body></body></html>");
    auto run = [&](const std::string& body) {
        return page.js.eval(R"JS((function () {
function snapshot(s) {
  var names = [];
  for (var i = 0; i < s.length; i++) names.push(s.item(i));
  return [names.join(','), s.cssText, s.getPropertyValue('word-wrap'),
    s.getPropertyValue('overflow-wrap'), s.wordWrap, s.overflowWrap,
    s.getPropertyPriority('word-wrap'), s.getPropertyPriority('overflow-wrap')].join(' / ');
}
function computedPair(element) {
  var computed = getComputedStyle(element);
  return [computed.getPropertyValue('word-wrap'), computed.getPropertyValue('overflow-wrap'),
    computed.wordWrap, computed.overflowWrap].join(' / ');
}
)JS" + body + "})()").to_string();
    };
    const std::pair<std::string, std::string> parsed[] = {
        {"word-wrap:break-word;",
         "overflow-wrap / overflow-wrap: break-word; / break-word / break-word / break-word / break-word /  / "},
        {"overflow-wrap:anywhere;",
         "overflow-wrap / overflow-wrap: anywhere; / anywhere / anywhere / anywhere / anywhere /  / "},
        {"overflow-wrap:normal; color:red; word-wrap:break-word; height:20px;",
         "color,overflow-wrap,height / color: red; overflow-wrap: break-word; height: 20px; / break-word / break-word / break-word / break-word /  / "},
        {"word-wrap:break-word; color:red; overflow-wrap:anywhere; height:20px;",
         "color,overflow-wrap,height / color: red; overflow-wrap: anywhere; height: 20px; / anywhere / anywhere / anywhere / anywhere /  / "},
        {"word-wrap:normal; color:red; overflow-wrap:normal;",
         "color,overflow-wrap / color: red; overflow-wrap: normal; / normal / normal / normal / normal /  / "},
        {"WORD-WRAP:BREAK-WORD;",
         "overflow-wrap / overflow-wrap: break-word; / break-word / break-word / break-word / break-word /  / "},
        {"overflow-wrap:anywhere; word-wrap:banana;",
         "overflow-wrap / overflow-wrap: anywhere; / anywhere / anywhere / anywhere / anywhere /  / "},
        {"word-wrap:break-word !important; overflow-wrap:anywhere;",
         "overflow-wrap / overflow-wrap: break-word !important; / break-word / break-word / break-word / break-word / important / important"},
        {"overflow-wrap:normal; word-wrap:break-word !important;",
         "overflow-wrap / overflow-wrap: break-word !important; / break-word / break-word / break-word / break-word / important / important"},
        {"word-wrap:normal !important; overflow-wrap:anywhere !important;",
         "overflow-wrap / overflow-wrap: anywhere !important; / anywhere / anywhere / anywhere / anywhere / important / important"},
        {"word-wrap:var(--wrap);",
         "overflow-wrap / overflow-wrap: var(--wrap); / var(--wrap) / var(--wrap) / var(--wrap) / var(--wrap) /  / "},
        {"--word-wrap:one; --overflow-wrap:two; word-wrap:break-word;",
         "--word-wrap,--overflow-wrap,overflow-wrap / --word-wrap: one; --overflow-wrap: two; overflow-wrap: break-word; / break-word / break-word / break-word / break-word /  / "},
    };
    for (const auto& row : parsed) {
        for (const std::string door : {"cssText", "attribute", "rule"}) {
            assert(run("var text = '" + row.first + "', door = '" + door + "';"
                "var e = document.createElement('div'), s = e.style, host;"
                "if (door === 'cssText') s.cssText = text;"
                "else if (door === 'attribute') e.setAttribute('style', text);"
                "else { host = document.createElement('style'); host.textContent = '.x {' + text + '}';"
                "document.head.appendChild(host); s = host.sheet.cssRules[0].style; }"
                "var result = snapshot(s); if (host) host.remove(); return result;") == row.second);
        }
    }
    // Script replacements use one slot without moving it; invalid values do
    // not replace it, and an empty write removes it through either name.
    const std::pair<std::string, std::string> written[] = {
        {"s.setProperty('word-wrap', 'break-word');",
         "overflow-wrap,color / overflow-wrap: break-word; color: red; / break-word / break-word / break-word / break-word /  / "},
        {"s.setProperty('overflow-wrap', 'anywhere');",
         "overflow-wrap,color / overflow-wrap: anywhere; color: red; / anywhere / anywhere / anywhere / anywhere /  / "},
        {"s.wordWrap = 'break-word';",
         "overflow-wrap,color / overflow-wrap: break-word; color: red; / break-word / break-word / break-word / break-word /  / "},
        {"s.overflowWrap = 'anywhere';",
         "overflow-wrap,color / overflow-wrap: anywhere; color: red; / anywhere / anywhere / anywhere / anywhere /  / "},
        {"s['word-wrap'] = 'break-word';",
         "overflow-wrap,color / overflow-wrap: break-word; color: red; / break-word / break-word / break-word / break-word /  / "},
        {"s.setProperty('word-wrap', 'banana');",
         "overflow-wrap,color / overflow-wrap: normal; color: red; / normal / normal / normal / normal /  / "},
        {"s.wordWrap = 'banana';",
         "overflow-wrap,color / overflow-wrap: normal; color: red; / normal / normal / normal / normal /  / "},
        {"s.setProperty('word-wrap', 'break-word', 'important');",
         "overflow-wrap,color / overflow-wrap: break-word !important; color: red; / break-word / break-word / break-word / break-word / important / important"},
        {"s.setProperty('word-wrap', '');",
         "color / color: red; /  /  /  /  /  / "},
    };
    for (const auto& row : written) {
        for (const std::string name : {"word-wrap", "overflow-wrap"}) {
            assert(run("var s = document.createElement('div').style; s.cssText = '" + name +
                ":normal; color:red;';" + row.first + "return snapshot(s);") == row.second);
        }
    }
    for (const std::string original : {"word-wrap", "overflow-wrap"}) {
        for (const std::string removal : {"word-wrap", "overflow-wrap"}) {
            assert(run("var s = document.createElement('div').style; s.cssText = '" + original +
                ":break-word; color:red;'; var removed = s.removeProperty('" + removal +
                "'); return removed + ' / ' + snapshot(s);") ==
                "break-word / color / color: red; /  /  /  /  /  / ");
        }
    }
    assert(run("var s = document.createElement('div').style;"
        "s.cssText = 'word-break:break-all; --word-wrap:one; --Word-wrap:two; -webkit-text-fill-color:red;';"
        "return snapshot(s);") ==
        "word-break,--word-wrap,--Word-wrap,-webkit-text-fill-color / word-break: break-all; --word-wrap: one; --Word-wrap: two; -webkit-text-fill-color: red; /  /  /  /  /  / ");
    assert(run("var host = document.createElement('style');"
        "host.textContent = '.x {word-wrap:normal; color:red;}'; document.head.appendChild(host);"
        "var s = host.sheet.cssRules[0].style; s.overflowWrap = 'anywhere';"
        "var result = snapshot(s); host.remove(); return result;") ==
        "overflow-wrap,color / overflow-wrap: anywhere; color: red; / anywhere / anywhere / anywhere / anywhere /  / ");
    assert(run("var host = document.createElement('style');"
        "host.textContent = '.x {}'; document.head.appendChild(host); var s = host.sheet.cssRules[0].style;"
        "s.cssText = 'word-wrap:normal; color:red; overflow-wrap:break-word;';"
        "var result = snapshot(s); host.remove(); return result;") ==
        "color,overflow-wrap / color: red; overflow-wrap: break-word; / break-word / break-word / break-word / break-word /  / ");
    const std::pair<std::string, std::string> computed[] = {
        {"", "normal / normal / normal / normal"},
        {"word-wrap:break-word;", "break-word / break-word / break-word / break-word"},
        {"overflow-wrap:anywhere;", "anywhere / anywhere / anywhere / anywhere"},
        {"overflow-wrap:normal; word-wrap:break-word;", "break-word / break-word / break-word / break-word"},
        {"word-wrap:break-word; overflow-wrap:anywhere;", "anywhere / anywhere / anywhere / anywhere"},
        {"word-wrap:break-word !important; overflow-wrap:anywhere;", "break-word / break-word / break-word / break-word"},
        {"overflow-wrap:anywhere !important; word-wrap:break-word;", "anywhere / anywhere / anywhere / anywhere"},
    };
    for (const auto& row : computed) {
        for (const std::string door : {"inline", "rule"}) {
            assert(run("var child = document.createElement('div'), host; child.className = 'alias-target';"
                "document.body.appendChild(child); var text = '" + row.first + "';"
                "if ('" + door + "' === 'inline') child.style.cssText = text;"
                "else { host = document.createElement('style'); host.textContent = '.alias-target {' + text + '}';"
                "document.head.appendChild(host); }"
                "var result = computedPair(child); if (host) host.remove(); child.remove(); return result;") == row.second);
        }
    }
    assert(run("var parent = document.createElement('div'), child = document.createElement('span');"
        "parent.style.wordWrap = 'break-word'; parent.appendChild(child); document.body.appendChild(parent);"
        "var result = computedPair(child); child.style.overflowWrap = 'anywhere';"
        "result += ' | ' + computedPair(child); parent.remove(); return result;") ==
        "break-word / break-word / break-word / break-word | anywhere / anywhere / anywhere / anywhere");
}
