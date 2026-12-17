function OUT(s) { console.log(s); }
var one=document.getElementById('first'),two=document.getElementById('later'),s=one.sheet;
var a=document.querySelector('.a'),b=document.querySelector('.b');
function w(k,x){OUT(k+' offset => '+x.offsetWidth);OUT(k+' computed => '+getComputedStyle(x).width);}
function h(k,x){OUT(k+' offset => '+x.offsetHeight);}
w('a initial',a);w('b later wins',b);h('media initial',a);
s.cssRules[1].style.setProperty('width','55px','important');w('important wins later',b);w('a important',a);
s.cssRules[1].style.removeProperty('width');w('removed falls back',a);w('b later survives',b);
s.media.mediaText='print';w('print excludes',a);w('print later survives',b);
s.media.mediaText='screen';w('screen restores',b);
s.cssRules[3].media.mediaText='print';h('nested print',a);
s.cssRules[3].media.mediaText='screen';h('nested screen',a);
var snapshot=one.textContent;OUT('source intact => '+(snapshot.indexOf('width:10px')>=0));
s.insertRule('.a{width:66px}',s.cssRules.length);w('insert at end',a);
one.setAttribute('href','unrelated');w('unrelated attribute',a);
var removed=s.cssRules[s.cssRules.length-1];s.deleteRule(s.cssRules.length-1);w('delete end',a);
removed.style.width='77px';w('removed rule write',a);
one.textContent='#host{width:300px}.a{width:81px;display:block}.b{width:82px;display:block}';w('source rewritten',a);w('later still wins',b);
var old=one.sheet;one.remove();w('owner removed',a);document.head.insertBefore(one,two);OUT('reattached sheet same => '+(one.sheet===old));w('owner reinserted',a);
old.insertRule('.a{width:99px}',old.cssRules.length);w('old sheet write',a);
var constructed=new CSSStyleSheet();constructed.replaceSync('.a{width:91px;display:block}');document.adoptedStyleSheets=[constructed];w('adopted set',a);
constructed.cssRules[0].style.width='92px';w('adopted changed',a);
constructed.deleteRule(0);w('adopted deleted',a);document.adoptedStyleSheets=[];w('adopted removed',a);
OUT('end => reached');
