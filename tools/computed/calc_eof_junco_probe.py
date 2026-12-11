#!/usr/bin/env python3
"""Junco #998: run in an output directory, then try calc with tools/watch/try.sh."""
import json,html,sys
from pathlib import Path
vals=['calc(1px','calc(1px + 2px','calc(100% - 1px','calc((1px + 2px','calc(1px + min(2px,3px','calc(1px * 2','calc(1px / 2','calc(1px + var(--x, 3px','calc(1px + var(--missing, 4px','calc(1px + /*comment*/ 2px','calc(1px + 2px !important','calc(1px + 2px/**/','calc(1px + 2px; color:red','calc(1px + 2px)/**/','calc(1px + 2px))','calc(1px + {2px','calc(1px + [2px','calc(1px + "2px','calc(1px + \\32 px','c\\61 lc(1px + 2px','CALC(2px + 3px','min(1px, calc(2px + 3px','calc(1px + max(2px, 3px','calc(1px + 2px)garbage','calc(1px + 2px !important; color:red','calc(1px + 2px /*:*/','calc(var(--empty,1px) + 2px','calc( + 1px','calc(1px + -2px','calc(1px + 2px) !important']
if '--signs' in sys.argv:
    # Separated and adjacent signs at every operand boundary, with exponents,
    # nested functions, grouping, products and binary plus/minus controls.
    vals = [
        'calc(' + sign + gap + number
        for sign in ('+', '-') for gap in ('', ' ', '\t', '\n')
        for number in ('1px', '.5px', '1e+1px', '1e-1px', '(1px)', '+1px', '-1px')
    ]
    vals += [
        prefix + sign + gap + number
        for prefix in ('calc(1px + ', 'calc(3px - ', 'calc(1px * ',
                       'calc(( ', 'calc(calc( ', 'calc(min(2px, ')
        for sign in ('+', '-') for gap in ('', ' ')
        for number in ('1px', '.5px', '2', '(1px)')
    ]
    vals += ['calc(1px + 2px', 'calc(1px - 2px', 'calc(1px+2px',
             'calc(1px - -2px', 'calc(1px + +2px', 'calc(1px * -2',
             'calc(1e+1px + 1px', 'calc(1e-1px + 1px']
props=['width','margin-left','opacity','font-size','padding-left'];cases=[dict(v=v,prop=x) for x in props for v in vals];p=Path('.');h=['<!doctype html><html><head><style>body{--x:5px;--empty:;font-size:16px}</style>']
for i,c in enumerate(cases):h.append('<style id="s%d">#e%d{%s:%s</style>'%(i,i,c['prop'],html.escape(c['v'])))
h.append('</head><body>')
for i in range(len(cases)):h.append('<div id="e%d" style="color:rgb(10,20,30)"></div>'%i)
h.append('</body></html>');(p/'calc.html').write_text(''.join(h));(p/'cases.json').write_text(json.dumps(cases,indent=2));js='''function OUT(s) { console.log(s); }
var C=@@CASES@@;function ask(q,f){try{var x=f();OUT(q+' => '+typeof x+' '+String(x));}catch(e){OUT(q+' => threw '+e.name)}}
for(var i=0;i<C.length;i++)(function(k){var c=C[k],el=document.getElementById('e'+k),sheet=document.getElementById('s'+k).sheet,rule=sheet.cssRules[0];
 ask('case '+k+' sheet rules',function(){return sheet.cssRules.length});ask('case '+k+' rule cssText',function(){return rule.cssText});ask('case '+k+' rule value',function(){return rule.style.getPropertyValue(c.prop)});ask('case '+k+' rule priority',function(){return rule.style.getPropertyPriority(c.prop)});ask('case '+k+' sheet computed',function(){return getComputedStyle(el).getPropertyValue(c.prop)});ask('case '+k+' color',function(){return getComputedStyle(el).color});
 var e=document.createElement('div');document.body.appendChild(e);e.style.cssText=c.prop+':'+c.v;ask('case '+k+' cssText',function(){return e.style.cssText});ask('case '+k+' cssText value',function(){return e.style.getPropertyValue(c.prop)});ask('case '+k+' cssText computed',function(){return getComputedStyle(e).getPropertyValue(c.prop)});
 var f=document.createElement('div');document.body.appendChild(f);f.style.setProperty(c.prop,c.v);ask('case '+k+' set value',function(){return f.style.getPropertyValue(c.prop)});ask('case '+k+' set priority',function(){return f.style.getPropertyPriority(c.prop)});ask('case '+k+' set computed',function(){return getComputedStyle(f).getPropertyValue(c.prop)});
})(i);
'''.replace('@@CASES@@',json.dumps(cases));(p/'calc.js').write_text(js);print(len(cases),'cases',len(cases)*12,'lines')
