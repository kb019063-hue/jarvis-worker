// Phase 1336, finding 1336: valueMissing only rises for an enabled,
// non-readonly Value-mode control. Chromium and jsdom both gate it on
// disabled|readonly (a fieldset-disabled control included), while
// checkbox, radio, file and select raise it regardless, a datalist
// ancestor does not gate it, and customError stays raised on a disabled
// control. Recorded from both references with the probes in the phase
// notes; this suite was red before the FormState fix.
TEST(value_missing_gates_on_disabled_and_readonly) {
    TestPage page;
    JsInterpreter& js = page.js;
    std::string got = js.eval(
        "(function () {"
        " function flags(e) { var v = e.validity;"
        "   return [v.valueMissing, v.customError, v.valid].map(String).join(','); }"
        " function text(attrs) { var e = document.createElement('input'); e.type = 'text';"
        "   for (var k in attrs) e[k] = attrs[k]; return e; }"
        " var out = [];"
        " var d = text({required: true, disabled: true});"
        " out.push('disabled-text|' + flags(d) + '|will=' + d.willValidate + '|msg=[' + d.validationMessage + ']');"
        " var r = text({required: true, readOnly: true});"
        " out.push('readonly-text|' + flags(r) + '|will=' + r.willValidate);"
        " var dt = document.createElement('textarea');"
        " dt.required = true; dt.disabled = true;"
        " out.push('disabled-textarea|' + flags(dt) + '|will=' + dt.willValidate);"
        " var rt = document.createElement('textarea');"
        " rt.required = true; rt.readOnly = true;"
        " out.push('readonly-textarea|' + flags(rt) + '|will=' + rt.willValidate);"
        " var fs = document.createElement('fieldset');"
        " var fr = text({required: true});"
        " fs.appendChild(fr); document.body.appendChild(fs); fs.disabled = true;"
        " out.push('fieldset-text|' + flags(fr) + '|will=' + fr.willValidate);"
        " var ft = document.createElement('textarea');"
        " ft.required = true; fs.appendChild(ft);"
        " out.push('fieldset-textarea|' + flags(ft) + '|will=' + ft.willValidate);"
        " var cb = document.createElement('input');"
        " cb.type = 'checkbox'; cb.required = true; cb.disabled = true;"
        " out.push('disabled-checkbox|' + flags(cb));"
        " var file = document.createElement('input');"
        " file.type = 'file'; file.required = true; file.disabled = true;"
        " out.push('disabled-file|' + flags(file));"
        " var sel = document.createElement('select');"
        " sel.required = true; sel.disabled = true;"
        " out.push('disabled-select|' + flags(sel));"
        " var dl = document.createElement('datalist');"
        " var di = text({required: true});"
        " dl.appendChild(di); document.body.appendChild(dl);"
        " out.push('datalist-text|' + flags(di) + '|will=' + di.willValidate);"
        " var cx = text({required: true, disabled: true});"
        " cx.setCustomValidity('boom');"
        " out.push('disabled-custom|' + flags(cx) + '|msg=[' + cx.validationMessage + ']');"
        " var ok = text({required: true});"
        " out.push('enabled-text|' + flags(ok) + '|will=' + ok.willValidate);"
        " return out.join(' ; ');"
        "})()").to_string();
    assert(got ==
        "disabled-text|false,false,true|will=false|msg=[] ; "
        "readonly-text|false,false,true|will=false ; "
        "disabled-textarea|false,false,true|will=false ; "
        "readonly-textarea|false,false,true|will=false ; "
        "fieldset-text|false,false,true|will=false ; "
        "fieldset-textarea|false,false,true|will=false ; "
        "disabled-checkbox|true,false,false ; "
        "disabled-file|true,false,false ; "
        "disabled-select|true,false,false ; "
        "datalist-text|true,false,false|will=false ; "
        "disabled-custom|false,true,false|msg=[] ; "
        "enabled-text|true,false,false|will=true");
}
