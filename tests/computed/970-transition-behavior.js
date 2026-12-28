function OUT(s) { console.log(s); }
var e=document.getElementById('el'), p=document.getElementById('parent');
var values=['all','none','opacity','normal','allow-discrete','ease','ease-in','1s','0s','-1s','1ms','initial','inherit','unset','revert','nonsense','7px'];
for(var i=0;i<values.length;i++) for(var j=0;j<values.length;j++){
 var v=values[i]+' '+values[j];e.style.cssText='';e.style.setProperty('transition',v);
 OUT('case '+i+' '+j+' css => '+JSON.stringify(e.style.cssText));
 OUT('case '+i+' '+j+' behavior => '+JSON.stringify(e.style.getPropertyValue('transition-behavior')));
}
var shapes=['normal','allow-discrete','NORMAL','junk','allow-discrete normal','normal, allow-discrete','allow-discrete,','inherit','initial','unset','revert'];
for(var k=0;k<shapes.length;k++){
 e.style.cssText='transition-behavior: allow-discrete';e.style.setProperty('transition-behavior',shapes[k]);
 OUT('behavior '+k+' css => '+JSON.stringify(e.style.cssText));
 OUT('behavior '+k+' value => '+JSON.stringify(e.style.getPropertyValue('transition-behavior')));
 OUT('behavior '+k+' computed => '+JSON.stringify(getComputedStyle(e).getPropertyValue('transition-behavior')));
}
e.className='fromsheet';e.style.cssText='';OUT('sheet computed => '+JSON.stringify(getComputedStyle(e).getPropertyValue('transition-behavior')));e.className='fromlong';OUT('sheet direct => '+JSON.stringify(getComputedStyle(e).getPropertyValue('transition-behavior')));
p.style.setProperty('transition-behavior','allow-discrete');e.className='';e.style.setProperty('transition-behavior','inherit');OUT('inherit => '+JSON.stringify(getComputedStyle(e).getPropertyValue('transition-behavior')));
