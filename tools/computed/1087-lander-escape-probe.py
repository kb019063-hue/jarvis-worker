import json
# value forms: (label, css text of the value). Written with real backslashes.
B = '\\'
props = {
 'width': ['10px', '1px', '50%', 'auto', 'calc(1px + 2px)', 'min-content'],
 'margin-left': ['-1px', '2em', 'auto'],
 'color': ['red', '#ff0000', 'rgb(1, 2, 3)', 'currentcolor', 'transparent'],
 'display': ['block', 'inline-block', 'none', 'flex'],
 'animation-name': ['spin', 'a1', 'none', 'x-y'],
 'font-family': ['serif', 'Foo Bar', '"Foo"'],
 'counter-reset': ['c 1', 'none'],
 'grid-area': ['a', '1 / 2'],
 'content': ['"A"', 'none', 'attr(title)'],
 'quotes': ['"<" ">"', 'none'],
 'background-image': ['url(a.png)', 'none', 'linear-gradient(red, blue)'],
 'will-change': ['opacity', 'auto'],
 'z-index': ['1', 'auto', '-2'],
 'opacity': ['0.5', '1'],
 'transition-property': ['opacity', 'all', 'none'],
 'list-style-type': ['disc', 'none', 'foo'],
 'position': ['absolute', 'static'],
 'line-height': ['1.5', '20px', 'normal'],
 '--x': ['abc', '1px', 'a b'],
}
def forms(v):
    out = [('plain', v)]
    if not v:
        return out
    # escape each character position in three ways
    for i, ch in enumerate(v):
        if ch in ' ,()/"<>#%.+-' and ch not in '-.':
            continue
        code = '%x' % ord(ch)
        out.append(('hex@%d' % i, v[:i] + B + code + ' ' + v[i + 1:]))
        out.append(('hex6@%d' % i, v[:i] + B + code.rjust(6, '0') + v[i + 1:]))
        if not ch.isalnum() or ch in 'ghijklmnopqrstuvwxyzGHIJKLMNOPQRSTUVWXYZ':
            out.append(('char@%d' % i, v[:i] + B + ch + v[i + 1:]))
        if i > 2:
            break
    last = len(v) - 1
    if v[last].isalnum():
        code = '%x' % ord(v[last])
        out.append(('hex@last', v[:last] + B + code))
        out.append(('hexsp@last', v[:last] + B + code + ' '))
    out.append(('trailing-backslash', v + B))
    out.append(('nul', v + B + '0 '))
    out.append(('beyond', v + B + '110000 '))
    out.append(('surrogate', v + B + 'd800 '))
    out.append(('newline', v[:1] + B + '\n' + v[1:]))
    out.append(('important', v + ' !im' + B + '70 ortant'))
    out.append(('important-esc-bang', v + ' ' + B + '21 important'))
    return out
cases = []
for p, values in props.items():
    for v in values:
        for label, text in forms(v):
            cases.append([p, v, label, text])
# selectors
sels = [
 ['#' + B + '31 a', 'id', '1a'], ['#' + B + '31a', 'id', '1a'], ['.' + B + '31 a', 'class', '1a'], ['.a' + B + ':b', 'class', 'a:b'], ['.a' + B + '.b', 'class', 'a.b'],
 ['#' + B + '000031a', 'id', '1a'], ['.' + B + '61 b', 'class', 'ab'], ['.' + B + 'g', 'class', 'g'], ['[title="' + B + '41"]', 'title', 'A'], ['[title=' + B + '41]', 'title', 'A'],
 ['.a' + B, 'class', 'a'], ['.' + B + '0 x', 'class', '\ufffdx'], ['d' + B + '69 v', 'tag', 'div'], ['.' + B + '-a', 'class', '-a'], ['.-' + B + '31', 'class', '-1'],
 ['#' + B + '#x', 'id', '#x'], ['.a' + B + ' b', 'class', 'a b'], [':h' + B + '6f ver', 'none', ''], ['.' + B + '1F600 ', 'class', '\U0001F600'], ['*|' + B + '64 iv', 'tag', 'div'],
]
js = '''function OUT(s) { console.log(s); }
var CASES = @@CASES@@;
var SELS = @@SELS@@;
function q(s) { return s.split(" => ").join(" =\\u200b> ").split("\\n").join("\\\\n"); }
function show(v) { return v === undefined ? "undefined" : v === null ? "null" : JSON.stringify(String(v)); }
var host = document.getElementById("host");
for (var c = 0; c < CASES.length; c++) {
  var p = CASES[c][0], label = p + ": " + CASES[c][1] + " [" + CASES[c][2] + "] " + CASES[c][3], text = CASES[c][3];
  // the style attribute
  var el = document.createElement("div"); el.setAttribute("title", "T"); el.setAttribute("style", p + ": " + text); host.appendChild(el);
  OUT(q(label) + " | attr value => " + show(el.style.getPropertyValue(p)));
  OUT(q(label) + " | attr cssText => " + show(el.style.cssText));
  OUT(q(label) + " | attr priority => " + show(el.style.getPropertyPriority(p)));
  OUT(q(label) + " | attr computed => " + show(getComputedStyle(el).getPropertyValue(p)));
  host.removeChild(el);
  // setProperty
  var el2 = document.createElement("div"); el2.style.setProperty(p, text);
  OUT(q(label) + " | setProperty value => " + show(el2.style.getPropertyValue(p)));
  OUT(q(label) + " | setProperty cssText => " + show(el2.style.cssText));
  // a rule of a style sheet
  var st = document.createElement("style"); st.textContent = "#t" + c + " { " + p + ": " + text + " }"; document.head.appendChild(st);
  var el3 = document.createElement("div"); el3.id = "t" + c; el3.setAttribute("title", "T"); host.appendChild(el3);
  var rule = st.sheet && st.sheet.cssRules[0];
  OUT(q(label) + " | sheet value => " + (rule ? show(rule.style.getPropertyValue(p)) : "no rule"));
  OUT(q(label) + " | sheet rule text => " + (rule ? show(rule.cssText) : "no rule"));
  OUT(q(label) + " | sheet computed => " + show(getComputedStyle(el3).getPropertyValue(p)));
  host.removeChild(el3); document.head.removeChild(st);
}
for (var s = 0; s < SELS.length; s++) {
  var sel = SELS[s][0], kind = SELS[s][1], name = SELS[s][2];
  var t = document.createElement(kind === "tag" ? name : "div");
  if (kind === "id") t.id = name; if (kind === "class") t.className = name; if (kind === "title") t.setAttribute("title", name);
  host.appendChild(t);
  var m; try { m = String(t.matches(sel)); } catch (e) { m = "threw " + e.name; }
  OUT("selector " + q(sel) + " | matches => " + m);
  var found; try { found = String(host.querySelector(sel) === t); } catch (e) { found = "threw " + e.name; }
  OUT("selector " + q(sel) + " | querySelector => " + found);
  var st2 = document.createElement("style"); st2.textContent = sel + " { z-index: 7; position: relative }"; document.head.appendChild(st2);
  var r2 = st2.sheet && st2.sheet.cssRules[0];
  OUT("selector " + q(sel) + " | selectorText => " + (r2 ? show(r2.selectorText) : "no rule"));
  OUT("selector " + q(sel) + " | applies => " + show(getComputedStyle(t).zIndex));
  host.removeChild(t); document.head.removeChild(st2);
  var esc; try { esc = show(CSS.escape(name)); } catch (e) { esc = "threw " + e.name; }
  OUT("CSS.escape " + q(JSON.stringify(name)) + " " + s + " => " + esc);
}
OUT("the end => reached");
'''.replace('@@CASES@@', json.dumps(cases)).replace('@@SELS@@', json.dumps(sels))
open('esc.js', 'w').write(js)
open('esc.html', 'w').write('<!doctype html><html><head><style>@keyframes spin { to { opacity: 1 } } @keyframes a1 { to { opacity: 1 } }</style></head><body><div id="host"></div></body></html>\n')
print(len(cases), 'declarations,', len(cases) * 9 + len(sels) * 5 + 1, 'answers')
