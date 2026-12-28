function OUT(s) { console.log(s); }
var c=document.getElementById('c');var masks=['none','none repeat','none space','none round no-repeat','none,none','linear-gradient(red,blue) repeat','inherit','initial'];
for(var i=0;i<masks.length;i++)for(var m=0;m<2;m++){
 c.style.cssText='';if(m===1)c.style.setProperty('mask-repeat','round');c.style.setProperty('mask',masks[i]);
 OUT('mask '+i+' '+m+' declaration => '+JSON.stringify(c.style.getPropertyValue('mask-repeat')));
 OUT('mask '+i+' '+m+' computed => '+JSON.stringify(getComputedStyle(c).getPropertyValue('mask-repeat')));
}
