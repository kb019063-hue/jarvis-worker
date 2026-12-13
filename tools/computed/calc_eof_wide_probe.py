import json,html,sys
from pathlib import Path
vals = []
for f in ('calc','CALC','c\\61 lc','min','max','clamp'):
 for a in ('1px','-1px','+1px','+ 1px','1e+1px','var(--x, 3px)'):
  for sep in (' + ',' - ',' * ',' / ','/**/+/**/',' +/**/ ',' + \\2b '):
   vals.append(f+'('+a+sep+'2px')
vals += ['calc(1px + var(--x, 2px', 'calc(1px + var(--missing, 2px', 'calc(1px + (2px', 'calc(1px + [2px', 'calc(1px + {2px', 'calc(1px + "2px', 'calc(1px + /* unterminated', 'calc(1px + 2px !important', 'calc(1px + 2px; color: red']
if '--vars' in sys.argv:
 vals = [f + '(' + operand for f in ('calc', 'CALC', r'c\61 lc') for operand in (
     'var(--x)', 'var(--missing, 2px)', '1px + var(--x)', '1px + var(--missing, 2px)',
     '1px + var(--missing, calc(2px + 3px))', '1px + var(--x) + 2px',
     r'1px + var(--x, \32 px)', '1px + var(--x, 2px', 'var(--x, /*comment*/ 2px)',
     'var(--x, [a])', 'var(--x, {a})', 'var(--x, "a")', 'var(--x, 2px) !important')]
elif '--closed' in sys.argv:
 vals = [v + ')' for v in vals]
 vals += ['calc(1px + 2px)', 'calc(+1px)', 'calc( + 1px)', 'calc(1px + -2px)',
          r'c\61 lc(1px + \2b 2px)', r'calc(1px + \2b 2px)',
          'calc(1px/**/+/**/2px)', 'calc(1px +/**/2px)',
          'calc(1px + var(--x, 2px))', 'calc((1px + 2px))']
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
with open('calc.js', 'a') as f: f.write("\nOUT('the end => reached');\n")

