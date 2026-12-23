"""The forms differential's cases: a form's state, its validity and its data.

A form is a state machine. A control has a *value* and a *default value*, a
*dirty* flag that decides which one wins after a reset, a `type` that can be
changed underneath it, a validity made of many independent flags, and a form that
collects the controls through `elements`, `FormData` and submission. This lane asks
about that machine: `elements` and `namedItem`, `value` against `defaultValue`,
`valueAsNumber` and the four validity flags a number can raise, `required`,
`setCustomValidity`, `checkValidity` on a control and on its form, `<select>` single
and multiple with `options` and `selectedOptions`, radio groups, `reset` and the
dirty flag, `willValidate` and a disabled `fieldset`, `label.control`, `<output>`,
`type` switched under a live control, `stepUp`, the selection range, and `FormData`
(`append`/`set`/`delete`/`getAll`, and one built from a form). Phase 992 asks the
value sanitisers of a `date`, `time`, `datetime-local`, `month`, `week` and
`color` input on their own detached controls. Phase 1020 asks a `datalist`: its
`options` collection and an input's `list`. Every question owns its own ids, as
well as its own controls — two questions sharing an id would read each other's
element, since `get_element_by_id` answers in tree order.

**Every question makes its own form** — a fresh one, from the template `FORM`,
appended to the page — so no question can see another's dirty flag, a `reset`
another ran, or a `fieldset` another disabled. Lists in a form (`elements`, `options`,
`selectedOptions`) are live, and that is asked with a control added after the list
was taken.
"""

from __future__ import annotations

import argparse
import json
import random

CANARY = (("canary", "cssText", "margin-top: 7px;"),
          ("canary-off", "cssText", ""),
          ("canary-off", "length", "0"))

CANARY_HTML = '<div id="canary" style="margin-top: 7px"></div><div id="canary-off"></div>'

CANARY_CODE = (
    "OUT('canary:cssText | hits=' + document.getElementById('canary').style.cssText);",
    "OUT('canary-off:cssText | hits=' + document.getElementById('canary-off').style.cssText);",
    "OUT('canary-off:length | hits=' + document.getElementById('canary-off').style.length);",
)

#: The template every question builds its form from: a text control, a number with
#: a range and a step, an email, a checkbox, two radios, a single and a multiple
#: `<select>`, a textarea, a required control, a `fieldset`, a submit button, an
#: output, and a label that wraps its control.
FORM = ("<form><input name='a' value='x'>"
        "<input type='number' name='n' value='5' min='1' max='10' step='2'>"
        "<input type='email' name='e' value='bad'>"
        "<input type='checkbox' name='c' checked>"
        "<input type='radio' name='r' value='1'><input type='radio' name='r' value='2'>"
        "<select name='s'><option value='p'>P</option><option value='q' selected>Q</option></select>"
        "<select name='m' multiple><option>a</option><option selected>b</option>"
        "<option selected>c</option></select>"
        "<textarea name='t'>hi</textarea>"
        "<input name='req' required>"
        "<fieldset><input name='fd' value='x'></fieldset>"
        "<input type='submit' value='go'>"
        "<output name='o'>z</output>"
        "<label>W<input name='lc'></label></form>")

HELPERS = (
    "var FORM = " + repr(FORM).replace("\\'", "'") + ";",
    "var FID = 0;",
    "function form() { var d = document.createElement('div');"
    " d.innerHTML = FORM; var f = d.firstElementChild; f.id = 'f' + (++FID);"
    " document.getElementById('pile').appendChild(f); return f; }",
    "function q(f, n) { return f.querySelector('[name=\"' + n + '\"]'); }",
    "function safe(f) { try { var v = f(); return v === undefined ? 'undefined'"
    " : String(v); } catch (x) { return '!' + x.name; } }",
    "function el(i) { return document.getElementById(i); }",
)

READS: list[tuple[str, str]] = [
    # -- the form's list of controls
    ("elements-length", "var f = form();"
                        " return f.elements.length + ' ' + f.elements[0].name + ' '"
                        " + String(f.elements['a'] === q(f, 'a'));"),
    ("elements-named", "var f = form();"
                       " return f.elements.namedItem('n').type + ' '"
                       " + String(f.elements.namedItem('nope')) + ' '"
                       " + f.elements['r'].length;"),
    ("elements-live", "var f = form(); var e = f.elements; var before = e.length;"
                      " var i = document.createElement('input'); i.name = 'new';"
                      " f.appendChild(i); return before + '->' + e.length;"),
    ("form-attribute", "var f = form();"
                       " var i = document.createElement('input');"
                       " i.setAttribute('form', f.id);"
                       " document.getElementById('pile').appendChild(i);"
                       " return String(i.form === f) + ' ' + String(i.form.id === f.id);"),
    # -- a value and the default it falls back to
    ("text-value", "var f = form(); var a = q(f, 'a');"
                   " return a.value + ' ' + a.defaultValue + ' ' + String(a.dirty);"),
    ("value-mode", "var f = form(); var a = q(f, 'a');"
                   " a.value = 'new'; a.setAttribute('value', 'attr');"
                   " return a.value + ' ' + a.defaultValue + ' '"
                   " + a.getAttribute('value');"),
    ("reset", "var f = form(); var a = q(f, 'a'); var c = q(f, 'c');"
              " a.value = 'changed'; c.checked = false; f.reset();"
              " return a.value + ' ' + String(c.checked) + ' '"
              " + String(c.defaultChecked);"),
    ("type-switch", "var f = form(); var a = q(f, 'a');"
                    " a.type = 'checkbox'; var mid = a.value + ' ' + String(a.checked);"
                    " a.type = 'text'; return mid + ' ' + a.value;"),
    # -- a number, its value and its validity
    ("number-value", "var f = form(); var n = q(f, 'n');"
                     " return n.value + ' ' + String(n.valueAsNumber) + ' '"
                     " + String(n.validity.valid) + ' ' + String(n.validity.stepMismatch)"),
    ("number-bad", "var f = form(); var n = q(f, 'n'); n.value = 'abc';"
                   " return '[' + n.value + '] ' + String(n.valueAsNumber) + ' '"
                   " + String(n.validity.badInput) + ' ' + String(n.validity.valid)"),
    ("number-range", "var f = form(); var n = q(f, 'n'); n.value = '99';"
                     " return String(n.validity.rangeOverflow) + ' '"
                     " + String(n.validity.rangeUnderflow) + ' '"
                     " + String(n.validity.valid)"),
    ("number-empty", "var f = form(); var n = q(f, 'n'); n.value = '';"
                     " return '[' + n.value + '] ' + String(n.valueAsNumber) + ' '"
                     " + String(n.validity.valid)"),
    ("step-up", "var f = form(); var n = q(f, 'n'); n.stepUp(); var a = n.value;"
                " n.stepUp(2); return a + ' ' + n.value;"),
    ("email", "var f = form(); var e = q(f, 'e');"
              " return String(e.validity.typeMismatch) + ' '"
              " + String(e.validity.valid) + ' ' + String(e.checkValidity())"),
    # -- validity as a whole
    ("required", "var f = form(); var r = q(f, 'req');"
                 " return String(r.validity.valueMissing) + ' '"
                 " + String(r.willValidate) + ' ' + String(f.checkValidity())"),
    ("custom-validity", "var f = form(); var a = q(f, 'a');"
                        " a.setCustomValidity('boom');"
                        " var said = String(a.validity.customError) + ' '"
                        " + a.validationMessage; a.setCustomValidity('');"
                        " return said + ' ' + String(a.validity.customError)"),
    ("novalidate", "var f = form(); var r = q(f, 'req'); f.noValidate = true;"
                   " return String(f.checkValidity()) + ' ' + String(f.noValidate) + ' '"
                   " + String(r.validity.valid)"),
    ("fieldset-disabled", "var f = form(); var fs = f.querySelector('fieldset');"
                          " fs.disabled = true; var fd = q(f, 'fd');"
                          " return String(fd.willValidate) + ' '"
                          " + String(fd.matches(':disabled')) + ' '"
                          " + String(f.checkValidity())"),
    ("will-validate", "var f = form();"
                      " return String(q(f, 'c').willValidate) + ' '"
                      " + String(q(f, 'r').willValidate) + ' '"
                      " + String(f.querySelector('[type=submit]').willValidate) + ' '"
                      " + String(f.querySelector('output').willValidate)"),
    # -- a select
    ("select-value", "var f = form(); var s = q(f, 's');"
                     " return s.value + ' ' + s.selectedIndex + ' ' + s.options.length"
                     " + ' ' + s.options[0].value + ' ' + s.options[1].selected"),
    ("select-set", "var f = form(); var s = q(f, 's'); s.value = 'p';"
                   " return s.selectedIndex + ' ' + String(s.options[1].selected) + ' '"
                   " + String(s.value)"),
    ("select-multiple", "var f = form(); var s = q(f, 'm');"
                        " return s.value + ' ' + s.selectedIndex + ' '"
                        " + s.selectedOptions.length + ' '"
                        " + Array.from(s.selectedOptions).map(function (o) {"
                        " return o.text; }).join('')"),
    ("select-options-live", "var f = form(); var s = q(f, 'm'); var o = s.options;"
                            " var before = o.length;"
                            " s.appendChild(document.createElement('option'));"
                            " return before + '->' + o.length + ' ' + s.options.length"),
    # -- radios and checkboxes
    ("radio", "var f = form(); var a = q(f, 'r'); a.checked = true;"
              " return String(a.checked) + ' '"
              " + String(f.querySelectorAll('[name=r]')[1].checked) + ' '"
              " + f.elements['r'].length"),
    ("checkbox", "var f = form(); var c = q(f, 'c');"
                 " return String(c.checked) + ' ' + c.value + ' '"
                 " + String(c.defaultChecked)"),
    # -- the rest of the form
    ("textarea", "var f = form(); var t = q(f, 't');"
                 " return t.value + ' ' + t.defaultValue + ' ' + String(t.textContent)"),
    ("label", "var f = form(); var l = f.querySelector('label');"
              " return String(l.control === q(f, 'lc')) + ' ' + l.control.name"),
    ("output", "var f = form(); var o = f.querySelector('output');"
               " return o.value + ' ' + o.type + ' ' + String(o.willValidate) + ' '"
               " + String(o.htmlFor.length)"),
    ("selection-range", "var f = form(); var a = q(f, 'a'); a.value = 'abcdef';"
                        " a.setSelectionRange(2, 4);"
                        " return a.selectionStart + ' ' + a.selectionEnd"),
    ("submit-event", "var f = form(); var seen = [];"
                     " f.addEventListener('submit', function (e) {"
                     " e.preventDefault(); seen.push('s'); });"
                     " var r = 'none'; try {"
                     " f.requestSubmit(f.querySelector('[type=submit]')); r = 'ok'; }"
                     " catch (x) { r = '!' + x.name; } return r + ' ' + seen.join(',');"),

    # -- the value sanitisers of a date, time and color input (row 16's open
    #    list; Phase 992). Each question owns its control: a detached input that
    #    no form and no other question can see. The odd edges (a 24:00:00, a
    #    three-digit color) are questions of their own, so a place where the two
    #    references answer differently excludes one probe and not a family.
    ("date-value-sanitised",
     "var i = document.createElement('input'); i.type = 'date';"
     " function v(s) { i.value = s; return '[' + i.value + ']'; }"
     " return v('2026-02-28') + ' ' + v('2026-02-30') + ' ' + v('2026-2-8')"
     " + ' ' + v('2026-02-28T00:00') + ' ' + v('') + ' ' + v('2026-02-29');"),
    ("date-attribute-sanitised",
     "var d = document.createElement('div');"
     " d.innerHTML = '<input type=\"date\" value=\"2026-02-30\">';"
     " var i = d.firstChild;"
     " var out = ['[' + i.value + ']', '[' + i.defaultValue + ']',"
     " '[' + i.getAttribute('value') + ']'];"
     " i.setAttribute('value', '2026-03-05');"
     " out.push('[' + i.value + ']', '[' + i.defaultValue + ']');"
     " i.setAttribute('value', '2026-03-99');"
     " out.push('[' + i.value + ']', '[' + i.defaultValue + ']');"
     " return out.join(' ');"),
    ("time-value-sanitised",
     "var i = document.createElement('input'); i.type = 'time';"
     " function v(s) { i.value = s; return '[' + i.value + ']'; }"
     " return v('12:34') + ' ' + v('12:34:56') + ' ' + v('25:00')"
     " + ' ' + v('12:60') + ' ' + v('12:3') + ' ' + v('');"),
    ("time-edge-sanitised",
     "var i = document.createElement('input'); i.type = 'time';"
     " function v(s) { i.value = s; return '[' + i.value + ']'; }"
     " return v('24:00:00') + ' ' + v('23:59:60') + ' ' + v('12:34:56.789')"
     " + ' ' + v('12:34:56.7');"),
    ("datetime-value-sanitised",
     "var i = document.createElement('input'); i.type = 'datetime-local';"
     " function v(s) { i.value = s; return '[' + i.value + ']'; }"
     " return v('2026-01-01T12:00') + ' ' + v('2026-01-01 12:00')"
     " + ' ' + v('2026-01-01T12') + ' ' + v('2026-13-01T12:00');"),
    ("month-value-sanitised",
     "var i = document.createElement('input'); i.type = 'month';"
     " function v(s) { i.value = s; return '[' + i.value + ']'; }"
     " return v('2026-07') + ' ' + v('2026-13') + ' ' + v('2026-7')"
     " + ' ' + v('2026') + ' ' + v('');"),
    ("week-value-sanitised",
     "var i = document.createElement('input'); i.type = 'week';"
     " function v(s) { i.value = s; return '[' + i.value + ']'; }"
     " return v('2026-W01') + ' ' + v('2026-W00') + ' ' + v('2026-W1')"
     " + ' ' + v('');"),
    ("week-edge-sanitised",
     "var i = document.createElement('input'); i.type = 'week';"
     " function v(s) { i.value = s; return '[' + i.value + ']'; }"
     " return v('2026-W52') + ' ' + v('2026-W53');"),
    ("color-value-sanitised",
     "var i = document.createElement('input'); i.type = 'color';"
     " function v(s) { i.value = s; return '[' + i.value + ']'; }"
     " return v('#aabbcc') + ' ' + v('#AABBCC') + ' ' + v('red')"
     " + ' ' + v('') + ' ' + v('rgb(0,0,0)');"),
    ("color-short-sanitised",
     "var i = document.createElement('input'); i.type = 'color';"
     " function v(s) { i.value = s; return '[' + i.value + ']'; }"
     " return v('#abc') + ' ' + v('#abcdef0') + ' ' + v('#12345g')"
     " + ' ' + v(' #aabbcc');"),
    ("type-switch-sanitised",
     "var f = form(); var a = q(f, 'a'); var out = [];"
     " a.type = 'date'; out.push('[' + a.value + ']');"
     " a.value = '2026-01-01'; out.push('[' + a.value + ']');"
     " a.type = 'text'; out.push('[' + a.value + ']');"
     " a.type = 'color'; out.push('[' + a.value + ']');"
     " return out.join(' ');"),

    # -- a datalist and its options, and an input's `list` (row 15's open list;
    #    Phase 1020). The options questions own a detached datalist; the `list`
    #    questions own a container appended to the page, because an id is only
    #    found in the document's tree. The narrow edges (an option under a
    #    span, a `list` written over) are questions of their own, so a place
    #    where the two references answer differently excludes one probe.
    ("datalist-options",
     "var d = document.createElement('datalist');"
     " d.innerHTML = '<option value=a><option value=b disabled>';"
     " var o = d.options;"
     " return o.length + ' ' + o[0].value + ' ' + o[1].value + ' '"
     " + String(o[1].disabled) + ' ' + String(o instanceof HTMLCollection);"),
    ("datalist-options-live",
     "var d = document.createElement('datalist');"
     " d.innerHTML = '<option value=a>';"
     " var o = d.options; var before = o.length;"
     " d.appendChild(document.createElement('option'));"
     " var added = before + '->' + o.length;"
     " d.removeChild(d.firstElementChild);"
     " return added + ' ' + o.length + ' [' + o[0].value + ']';"),
    ("datalist-options-nested",
     "var d = document.createElement('datalist');"
     " d.innerHTML = '<option value=direct><span><option value=deep></span>';"
     " var o = d.options; var out = [o.length];"
     " for (var i = 0; i < o.length; i++) out.push(o[i].value);"
     " return out.join(' ');"),
    ("datalist-option-fields",
     "var d = document.createElement('datalist');"
     " d.innerHTML = '<option label=L value=v>x</option><option>';"
     " var o = d.options;"
     " return o[0].label + ' ' + o[0].value + ' ' + o[0].text + ' '"
     " + String(o[0].disabled) + ' [' + o[1].label + '] [' + o[1].value + ']';"),
    ("input-list-datalist",
     "var w = document.createElement('div');"
     " w.innerHTML = '<input list=dlR><datalist id=dlR><option value=a></datalist>';"
     " document.getElementById('pile').appendChild(w);"
     " var i = w.querySelector('input'); var d = w.querySelector('datalist');"
     " return String(i.list === d) + ' ' + i.list.id + ' '"
     " + String(i.list instanceof HTMLDataListElement);"),
    ("input-list-missing",
     "var w = document.createElement('div');"
     " w.innerHTML = '<input list=nope><input list=elE><input>';"
     " var e = document.createElement('div'); e.id = 'elE'; w.appendChild(e);"
     " document.getElementById('pile').appendChild(w);"
     " var all = w.querySelectorAll('input');"
     " return String(all[0].list) + ' ' + String(all[1].list) + ' '"
     " + String(all[2].list);"),
    ("input-list-readonly",
     "var w = document.createElement('div');"
     " w.innerHTML = '<input list=dlW><datalist id=dlW></datalist>';"
     " document.getElementById('pile').appendChild(w);"
     " var i = w.querySelector('input'); var d = w.querySelector('datalist');"
     " i.list = 5;"
     " return String(i.list === d) + ' ' + String(i.list);"),

    # -- a file input: its value, its flags and its data (row 15's open list;
    #    Phase 1336). Each question owns a detached input or its own form, like
    #    the sanitiser questions above; no picker is involved, so every answer
    #    is the empty list a browser starts a file control with. Each edge is a
    #    question of its own, so a place where the two references answer
    #    differently excludes one probe and not a family.
    ("file-value-set",
     "var i = document.createElement('input'); i.type = 'file';"
     " var out = ['[' + i.value + ']'];"
     " i.setAttribute('value', 'attr');"
     " out.push('[' + i.value + ']', '[' + i.defaultValue + ']',"
     "          '[' + i.getAttribute('value') + ']');"
     " i.removeAttribute('value');"
     " out.push('[' + i.value + ']', '[' + i.defaultValue + ']');"
     " i.value = '';"
     " out.push('[' + i.value + ']');"
     " return out.join(' ');"),
    ("file-required",
     "var i = document.createElement('input'); i.type = 'file'; i.required = true;"
     " return String(i.validity.valueMissing) + ' ' + String(i.willValidate) + ' '"
     " + String(i.checkValidity()) + ' ' + String(i.validity.valid);"),
    ("file-not-required",
     "var i = document.createElement('input'); i.type = 'file';"
     " return String(i.validity.valueMissing) + ' ' + String(i.willValidate) + ' '"
     " + String(i.validity.valid) + ' ' + String(i.validity.badInput);"),
    ("file-attributes",
     "var i = document.createElement('input'); i.type = 'file';"
     " i.accept = '.png'; i.multiple = true;"
     " return i.accept + ' ' + String(i.multiple) + ' '"
     " + String(i.files instanceof FileList) + ' ' + i.files.length + ' '"
     " + String(i.files[0]) + ' ' + String(i.files.item(0)) + ' '"
     " + String(i.files === i.files);"),
    ("file-formdata",
     "var f = form(); var i = document.createElement('input');"
     " i.type = 'file'; i.name = 'fu'; f.appendChild(i);"
     " var fd = new FormData(f);"
     " return String(fd.has('fu')) + ' ' + fd.getAll('fu').length + ' '"
     " + String(fd.get('fu')) + ' ' + String(fd.get('fu') === null);"),
    ("file-clone",
     "var i = document.createElement('input'); i.type = 'file';"
     " i.accept = '.png'; i.multiple = true; i.required = true; i.name = 'fn';"
     " var c = i.cloneNode(true);"
     " return c.type + ' ' + c.accept + ' ' + String(c.multiple) + ' '"
     " + String(c.required) + ' ' + c.name + ' ' + c.files.length + ' '"
     " + String(c === i);"),
    ("file-default-value",
     "var i = document.createElement('input'); i.type = 'file';"
     " var out = ['[' + i.value + ']', '[' + i.defaultValue + ']'];"
     " i.setAttribute('value', 'z');"
     " out.push('[' + i.value + ']', '[' + i.defaultValue + ']');"
     " i.removeAttribute('value');"
     " out.push('[' + i.value + ']', '[' + i.defaultValue + ']');"
     " return out.join(' ');"),
    ("file-type-switch",
     "var i = document.createElement('input'); i.value = 'x';"
     " var before = i.value; i.type = 'file';"
     " var asfile = i.value + ' ' + String(i.files.length);"
     " i.type = 'text';"
     " return before + ' -> ' + asfile + ' -> ' + i.value;"),

    # -- the `formdata` event (row 15's open list; Phase 1336). jsdom fires
    #    `submit` and never `formdata`, so every question here is excluded by
    #    the reference split and records what Chromium does for the day it
    #    catches up; the submission is always cancelled by the submit listener
    #    before `requestSubmit` returns, so no question can navigate the page.
    ("formdata-fires",
     "var f = form(); var seen = [];"
     " f.addEventListener('submit', function (e) { e.preventDefault(); seen.push('s'); });"
     " f.addEventListener('formdata', function (e) { seen.push('d'); });"
     " f.requestSubmit();"
     " return seen.join(',') + ' ' + seen.length;"),
    ("formdata-invalid",
     "var f = form(); var seen = [];"
     " f.addEventListener('invalid', function () { seen.push('invalid'); }, true);"
     " f.addEventListener('submit', function (e) { e.preventDefault(); seen.push('submit'); });"
     " f.addEventListener('formdata', function () { seen.push('formdata'); });"
     " try { f.requestSubmit(); } catch (x) { seen.push('!' + x.name); }"
     " return seen.join(',');"),
    ("formdata-novalidate",
     "var f = form(); f.noValidate = true; var seen = [];"
     " f.addEventListener('invalid', function () { seen.push('invalid'); }, true);"
     " f.addEventListener('submit', function (e) { e.preventDefault(); seen.push('submit'); });"
     " f.addEventListener('formdata', function () { seen.push('formdata'); });"
     " f.requestSubmit();"
     " return seen.join(',');"),
    ("vm-empty",
     "var f = form(); var a = q(f, 'a');"
     " return '[' + a.validationMessage + '] ' + String(a.validity.valid);"),
    ("vm-not-candidate",
     "var i = document.createElement('input'); i.required = true; i.disabled = true;"
     " return '[' + i.validationMessage + '] ' + String(i.validity.valueMissing) + ' '"
     " + String(i.willValidate);"),
    ("vm-flags-required",
     "var f = form(); var r = q(f, 'req');"
     " return String(r.validity.valueMissing) + ' ' + String(r.validity.valid) + ' '"
     " + String(r.validationMessage.length > 0);"),
    ("vm-message-required",
     "var f = form(); var r = q(f, 'req');"
     " return '[' + r.validationMessage + ']';"),
    ("vm-flags-email",
     "var f = form(); var e = q(f, 'e');"
     " return String(e.validity.typeMismatch) + ' ' + String(e.validity.valid) + ' '"
     " + String(e.validationMessage.length > 0);"),
    ("vm-message-email",
     "var f = form(); var e = q(f, 'e');"
     " return '[' + e.validationMessage + ']';"),
    ("vm-flags-pattern",
     "var i = document.createElement('input'); i.pattern = '\\\\d+'; i.value = 'ab';"
     " return String(i.validity.patternMismatch) + ' ' + String(i.validity.valid) + ' '"
     " + String(i.willValidate);"),
    ("vm-message-pattern",
     "var i = document.createElement('input'); i.pattern = '\\\\d+'; i.value = 'ab';"
     " return '[' + i.validationMessage + ']';"),
    ("vm-flags-maxlength",
     "var i = document.createElement('input'); i.maxlength = 2; i.value = 'xyz';"
     " return String(i.validity.tooLong) + ' ' + String(i.validity.valid) + ' '"
     " + i.value.length;"),
    ("vm-message-maxlength",
     "var i = document.createElement('input'); i.maxlength = 2; i.value = 'xyz';"
     " return '[' + i.validationMessage + ']';"),
    ("vm-novalue-flags",
     "var f = form(); var r = q(f, 'req'); f.noValidate = true;"
     " return String(r.validity.valueMissing) + ' '"
     " + String(r.validationMessage.length > 0);"),
    ("vm-custom-message",
     "var f = form(); var a = q(f, 'a');"
     " a.setCustomValidity('page words');"
     " var said = '[' + a.validationMessage + ']';"
     " a.setCustomValidity('');"
     " return said + ' [' + a.validationMessage + ']';"),
]

MUTATIONS: list[tuple[str, str]] = [
    ("formdata-from-form", "var f = form(); var fd = new FormData(f); var out = [];"
                           " fd.forEach(function (v, k) { out.push(k + '=' + v); });"
                           " return out.join('|')"),
    ("formdata-own", "var fd = new FormData(); fd.append('k', '1');"
                     " fd.append('k', '2'); fd.set('k', '9');"
                     " return fd.getAll('k').join(',') + ' ' + fd.get('k') + ' '"
                     " + String(fd.has('zz'))"),
]

ERRORS: list[tuple[str, str]] = [
    ("formdata-not-a-form", "new FormData(document.createElement('div')); return 'ok';"),
    ("selection-range-on-number", "var f = form();"
                                  " q(f, 'n').setSelectionRange(0, 1); return 'ok';"),
    ("step-up-on-text", "var f = form(); q(f, 'a').stepUp(); return 'ok';"),
    ("value-as-number-not-a-number", "var f = form(); var n = q(f, 'n');"
                                     " n.valueAsNumber = NaN;"
                                     " return String(n.valueAsNumber) + ' '"
                                     " + JSON.stringify(n.value);"),
    ("formdata-no-argument", "var fd = new FormData();"
                             " return String(fd.has('x')) + ' ' + String(fd);"),
    ("named-item-missing", "var f = form();"
                           " return String(f.elements.namedItem('nope'));"),
    ("file-selection-range",
     "var i = document.createElement('input'); i.type = 'file';"
     " i.setSelectionRange(0, 1); return 'ok';"),
    ("file-step-up",
     "var i = document.createElement('input'); i.type = 'file';"
     " i.stepUp(); return 'ok';"),
    ("file-value-set-nonempty",
     "var i = document.createElement('input'); i.type = 'file';"
     " i.value = 'name.txt'; return 'ok';"),
]


def vocabulary() -> list[dict]:
    entries: list[dict] = []
    for name, _ in READS:
        entries.append({"group": "read", "kind": "read", "text": name})
    for name, _ in MUTATIONS:
        entries.append({"group": "mutation", "kind": "mutation", "text": name})
    for name, _ in ERRORS:
        entries.append({"group": "error", "kind": "error", "text": name})
    return entries


def make_case(seed: int, index: int, size: int = 0) -> dict:
    rng = random.Random(f"forms:{seed}:{index}")
    wanted = size or rng.randint(10, 14)
    chosen = rng.sample(READS, min(wanted, len(READS)))
    mutation = rng.choice(MUTATIONS)

    lines = ["function OUT(s) { console.log(s); }", *HELPERS]
    asks: list[list[str]] = []
    decl: dict[str, str] = {}
    for name, body in chosen:
        lines.append(f"OUT('fm:read:{name} | hits=' + safe(function () {{ {body} }}));")
        asks.append(["fm", f"read:{name}"])
        decl[f"fm:read:{name}"] = name
    name, body = mutation
    lines.append(f"OUT('fm:mut:{name} | hits=' + safe(function () {{ {body} }}));")
    asks.append(["fm", f"mut:{name}"])
    decl[f"fm:mut:{name}"] = name
    for name, body in ERRORS:
        lines.append(f"OUT('fm:err:{name} | hits=' + safe(function () {{ {body} }}));")
        asks.append(["fm", f"err:{name}"])
        decl[f"fm:err:{name}"] = name

    for element, suffix, _ in CANARY:
        asks.append([element, suffix])
        decl[f"{element}:{suffix}"] = "the canary"
    lines.extend(CANARY_CODE)

    html = ("<!DOCTYPE html><html><head><title>forms case</title></head><body>"
            '<div id="pile"></div>' + CANARY_HTML + "</body></html>")
    code = "\n".join(lines) + "\n"

    # The mutation control's move: the number control's value in the template, which
    # is on the page once — every question that reads it sees 4 where it saw 5.
    perturb = None
    old, new = "name='n' value='5'", "name='n' value='4'"
    if code.count(old) == 1:
        perturb = {"field": "code", "old": old, "new": new,
                   "asks": [[element, key] for element, key in asks
                            if element == "fm"]}

    return {"name": f"case-{index:04d}", "html": html, "code": code,
            "asks": asks, "decl": decl, "perturb": perturb}


def make_cases(count: int, seed: int = 1, size: int = 0) -> list[dict]:
    return [make_case(seed, number, size) for number in range(1, count + 1)]


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description="the forms differential's cases")
    parser.add_argument("--count", type=int, default=200)
    parser.add_argument("--seed", type=int, default=1)
    parser.add_argument("--size", type=int, default=0, help="read questions per case")
    parser.add_argument("--case", type=int, default=0)
    parser.add_argument("--vocabulary", action="store_true")
    args = parser.parse_args(argv)
    if args.vocabulary:
        entries = vocabulary()
        groups: dict[str, int] = {}
        for entry in entries:
            groups[entry["group"]] = groups.get(entry["group"], 0) + 1
        print(f"{len(entries)} entries: " + ", ".join(f"{n} {c}" for n, c in groups.items()))
        for entry in entries:
            print(f"  {entry['kind']:8s} {entry['group']:14s} {entry['text']!r}")
        return 0
    cases = make_cases(args.count, args.seed, args.size)
    if args.case:
        case = cases[args.case - 1]
        print(case["html"])
        print(case["code"])
        print(f"{len(case['asks'])} answers")
        return 0
    print(f"{len(cases)} cases, {sum(len(c['asks']) for c in cases)} answers")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
