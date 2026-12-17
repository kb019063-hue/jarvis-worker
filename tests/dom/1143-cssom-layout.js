function OUT(s) { console.log(s); }
function measure(k,e){var c=getComputedStyle(e);OUT(k+' width => '+c.width);OUT(k+' offset => '+e.offsetWidth);OUT(k+' display => '+c.display);OUT(k+' color => '+c.color);}
var st=document.getElementById('base'), sheet=st.sheet, wrap=document.getElementById('wrap');
var a=document.querySelector('.a'),b=document.querySelector('.b'),c=document.querySelector('.c'),d=document.querySelector('.d'),e=document.querySelector('.e'),m=document.querySelector('.m');
var original=st.textContent;
measure('a before',a);measure('b before',b);measure('c before',c);measure('d before',d);measure('e before',e);measure('m before',m);
sheet.deleteRule(1);measure('a deleted',a);
sheet.insertRule('.e {width: 70px; color: rgb(7, 8, 9); display: inline-block}',0);measure('e inserted',e);
sheet.cssRules[3].style.width='33px';measure('c style changed',c);
sheet.cssRules[4].selectorText='.z';measure('d selector changed',d);
sheet.cssRules[5].cssRules[0].style.width='55px';measure('m media rule changed',m);
OUT('text preserved => '+(st.textContent===original));
sheet.disabled=true;measure('b disabled',b);measure('e disabled',e);measure('m disabled',m);
sheet.disabled=false;measure('b enabled',b);measure('e enabled',e);measure('m enabled',m);
var q=document.createElement('style');q.textContent='.new {width: 17px; display:inline-block}';document.head.appendChild(q);
var n=document.createElement('div');n.className='new';wrap.appendChild(n);
q.sheet.cssRules[0].style.width='19px';measure('changed before geometry',n);
q.textContent='.new {width: 23px; display:inline-block}';measure('style text replaced',n);
var detached=document.createElement('style');detached.textContent='.late {width: 21px; display:inline-block}';document.head.appendChild(detached);
var late=document.createElement('div');late.className='late';wrap.appendChild(late);measure('late before detach',late);
var saved=detached.sheet;detached.remove();measure('late style detached',late);
saved.cssRules[0].style.width='22px';measure('late while detached changed',late);
document.head.appendChild(detached);measure('late reattached',late);
OUT('end => reached');
