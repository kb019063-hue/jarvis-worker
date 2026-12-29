function OUT(s) { console.log(s); }
class CostRoot1638 extends HTMLElement{}
customElements.define('cost-root-1638',CostRoot1638);
var host1638=new CostRoot1638();document.body.appendChild(host1638);
var root1638=host1638.attachShadow({mode:'closed'}),i1638=host1638.attachInternals();
for(var batch1638=0;batch1638<3;++batch1638){
 var t1638=performance.now();for(var n1638=0;n1638<2000;++n1638)i1638.shadowRoot;
 OUT('internals root read '+batch1638+' => '+(performance.now()-t1638));
 t1638=performance.now();for(var p1638=0;p1638<2000;++p1638)host1638.shadowRoot;
 OUT('host closed root control '+batch1638+' => '+(performance.now()-t1638));
 t1638=performance.now();for(var q1638=0;q1638<2000;++q1638){i1638.ariaLabel='label';i1638.ariaLabel;}
 OUT('internals string control '+batch1638+' => '+(performance.now()-t1638));
 if(typeof gc==='function')gc();
}
