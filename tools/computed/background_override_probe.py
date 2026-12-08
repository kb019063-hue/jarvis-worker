"""Measure computed background shorthand and longhands in three engines.

Run from the repository root after make diff-computed installs references.
"""
from pathlib import Path
import sys, tempfile
sys.path.insert(0,'tools/selectors')
import diff_selectors as ref
styles=['background:url(x.png) red;background-color:blue','background:url(x.png) red;background-color:red','background:url(x.png) red','background:no-repeat url(x.png);background-color:red','background:url(x.png) no-repeat 10px 20px / 30px 40px red;background-color:blue','background:linear-gradient(red, blue) yellow;background-color:green','background:url(x.png),url(y.png) red;background-color:blue','background-color:blue','background:red;background-color:blue','background: url(x.png) transparent;background-color: transparent','background: no-repeat center url(x.png) red;background-color:blue !important','background: url(x.png) red!important;background-color:blue','background: url(x.png) red;background-color:currentcolor;color:green','background-image:url(x.png); background-repeat:no-repeat; background-color:blue','background: url(x.png) red; background-color:blue; background-image:none']
cases=[]
for i,style in enumerate(styles):
 html='<html><head><style>#x {'+style+'}</style></head><body><div id="x">t</div></body></html>'
 code="function OUT(s) { console.log(s); }\nvar c=getComputedStyle(document.getElementById('x')); ['background','background-color','background-image','background-position','background-repeat','background-size','background-attachment','background-origin','background-clip'].forEach(function(p){ OUT(p+' | hits='+c.getPropertyValue(p)); });"
 cases.append({'name':str(i),'html':html,'code':code})
a=ref.run_jsdom(cases,Path('build/jsdom'),2,40); b=ref.run_chromium(cases,'build/reference',40)
with tempfile.TemporaryDirectory() as tmp:
 for i,item in enumerate(cases):
  e=ref.run_engine('build/litebird',item,Path(tmp),40)
  print('\n',i,styles[i]);print('J',a[str(i)].answers, a[str(i)].error);print('C',b[str(i)].answers,b[str(i)].error);print('E',e.answers,e.error)
