function OUT(s) { console.log(s); }
var samples=[
 '@media screen and (min-width: 1px) {#probe{color:red}}',
 '@media screen and (min-width: 1px {#probe{color:red}}',
 '@media screen and (min-width: 1px {#probe{color:red}} #probe{color:blue}',
 '@media (width {#probe{color:red}}',
 '@media ((width) {#probe{color:red}}',
 '@media (width: calc(1px + 2px) {#probe{color:red}}',
 '@media (width: calc(1px + 2px)) {#probe{color:red}}',
 '@media (width: 1px) {#probe{color:red}} #probe{color:blue}',
 '@media screen {#probe{color:red}} #probe{color:blue}',
 '@media screen and (foo: {x:y}) {#probe{color:red}}',
 '@media screen and (foo: "{") {#probe{color:red}}',
 '@media screen and (foo: "}") {#probe{color:red}}',
 '@media screen and (foo: "(") {#probe{color:red}}',
 '@media screen and (foo: /*( {*/ 1) {#probe{color:red}}',
 '@media (width: [1px]) {#probe{color:red}}',
 '@media (width: [1px) {#probe{color:red}}',
 '@media screen and (width: 1px; #probe{color:red}}',
 '@media screen and (width: 1px) /* comment */ {#probe{color:red}}',
 '@media (unknown: foo(bar)) {#probe{color:red}}',
 '@media (unknown: foo(bar) {#probe{color:red}}',
 '@media (unknown: foo(bar) {#probe{color:red}}) {#probe{color:blue}}',
 '@media (unknown: {foo:bar}) {#probe{color:red}}',
 '@media (unknown: {foo:bar} {#probe{color:red}}',
 '@media screen and (min-width: 1px {#probe{color:red}})',
 '@media screen and (min-width: 1px',
 '@media screen and (min-width: 1px)',
 '@media screen and (min-width: 1px); #probe{color:red}',
 '@media screen and (min-width: 1px; #probe{color:red}',
 '@media screen and (min-width: 1px) {}',
 '@media (foo: "{"){} #probe{color:blue}',
 '@media screen and (min-width: 1px {#probe{color:red}}); #probe{color:blue}',
 '@media screen and (min-width: 1px {#probe{color:red}}){} #probe{color:blue}',
 '@supports (display:block) {@media (width {#probe{color:red}}} #probe{color:blue}',
 '@media screen { @media (width {#probe{color:red}} } #probe{color:blue}',
 '@media screen and (min-width:1px {#probe{color:red}} ) {#probe{color:blue}}',
 '/*lead*/ @media screen and (min-width: 1px {#probe{color:red}}',
 '@MEDIA screen and (min-width: 1px {#probe{color:red}}',
 '@media screen and (foo: \\( {#probe{color:red}}',
 '@media screen and (foo: \\{) {#probe{color:red}}',
 '@media screen and (min-width: 1px) {#probe{color:red}'
];
for(var i=0;i<samples.length;i++){
 var s=document.createElement('style'); s.textContent=samples[i]; document.head.appendChild(s);
 var sheet=s.sheet;
 try {OUT('sheet/'+i+'/length => '+sheet.cssRules.length);
      OUT('sheet/'+i+'/first => '+(sheet.cssRules.length?JSON.stringify(sheet.cssRules[0].cssText):'<none>'));
      OUT('sheet/'+i+'/color => '+getComputedStyle(document.getElementById('probe')).color);
 } catch(e){OUT('sheet/'+i+'/error => '+e.name);}
 s.remove();
}
for(var i=0;i<samples.length;i++){
 var s=document.createElement('style'); document.head.appendChild(s);
 try { var n=s.sheet.insertRule(samples[i],0); OUT('insert/'+i+'/result => '+n); }
 catch(e){ OUT('insert/'+i+'/result => '+e.name); }
 OUT('insert/'+i+'/length => '+s.sheet.cssRules.length);
 s.remove();
}
