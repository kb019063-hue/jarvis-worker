function OUT(s) { console.log(s); }
function run(probe){
var e=document.createElement('div');document.body.appendChild(e);
function report(q){OUT(probe+' '+q+' => '+getComputedStyle(e).zIndex);}
e.style.zIndex='calc(1234567)';var text=e.getAttribute('style');report('CSSOM initial');
e.setAttribute('style',text);report('same style');
e.setAttribute('style',text+' ');report('changed style');
e.style.zIndex='calc(1234567)';e.removeAttribute('style');report('removed style');
e.setAttribute('style',text);report('restored public text');
e.style.zIndex='calc(1234567)';if(probe==='read')report('CSSOM restore before ARIA');
e.setAttribute('aria-controls','c');report('ordinary ARIA attribute write');
}
run('read');run('no-read');
