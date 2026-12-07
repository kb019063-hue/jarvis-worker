"""Print group cssText from the two pinned rule-list references.

Run from the repository root after make diff-rules installs the references.
"""
import sys
from pathlib import Path
ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / 'tools/selectors'))
import diff_selectors as ref
samples=['@media print {}','@media print {p {color:red}}','@media print {p {color:red} div {color:blue}}','@media print {@media screen {p {color:red}}}','@keyframes spin {}','@keyframes spin {from {opacity:0} to {opacity:1}}','@container (min-width: 10px) {}','@container (min-width: 10px) {p {color:red}}','@supports (display: grid) {p {color:red}}','@layer a {p {color:red}}']
cases=[]
for i,text in enumerate(samples):
 html='<html><head><style>'+text+'</style></head><body><p>x</p></body></html>'
 code='function OUT(s) { console.log(s); }\nvar s=document.styleSheets[0];OUT("TEST | hits="+JSON.stringify(s.cssRules[0] && s.cssRules[0].cssText));'
 cases.append({'name':str(i),'html':html,'code':code})
a=ref.run_jsdom(cases,ROOT / 'build/jsdom',2,40); b=ref.run_chromium(cases,str(ROOT / 'build/reference'),40)
for i,src in enumerate(samples):
 print(src,'\n JSDOM',a[str(i)].answers,a[str(i)].error,'\n CHROME',b[str(i)].answers,b[str(i)].error)
