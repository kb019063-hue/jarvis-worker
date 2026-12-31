function OUT(s) { console.log(s); }
class CostInternals1605 extends HTMLElement{}
customElements.define('cost-internals-1605',CostInternals1605);
var host1605=new CostInternals1605();document.body.appendChild(host1605);
var defaults1605=typeof host1605.attachInternals==='function'?host1605.attachInternals():{};
for(var batch1605=0;batch1605<3;++batch1605){
 var t1605=performance.now();
 for(var i1605=0;i1605<2000;++i1605){defaults1605.ariaLabel='value';defaults1605.ariaLabel;defaults1605.role='button';defaults1605.role;}
 OUT('internals two strings '+batch1605+' => '+(performance.now()-t1605));
 t1605=performance.now();for(var j1605=0;j1605<2000;++j1605){host1605.ariaLabel='value';host1605.ariaLabel;}
 OUT('host string control '+batch1605+' => '+(performance.now()-t1605));
 t1605=performance.now();for(var k1605=0;k1605<2000;++k1605){host1605.ariaControlsElements=[host1605];host1605.ariaControlsElements;}
 OUT('host array control '+batch1605+' => '+(performance.now()-t1605));
 if(typeof gc==='function')gc();
}
