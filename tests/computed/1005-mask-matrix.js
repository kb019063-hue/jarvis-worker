function OUT(s) { console.log(s); }
var d=document.getElementById('x'),a=['repeat','no-repeat','space','round','repeat-x','repeat-y','bogus'], ws=[' ','  ','\t'];
for(var i=0;i<a.length;i++)for(var j=0;j<a.length;j++)for(var k=0;k<ws.length;k++){
 d.style.cssText='';d.style.setProperty('mask-repeat',a[i]+ws[k]+a[j]);
 OUT('pair '+i+' '+j+' '+k+' declared => '+JSON.stringify(d.style.getPropertyValue('mask-repeat')));
 OUT('pair '+i+' '+j+' '+k+' computed => '+JSON.stringify(getComputedStyle(d).getPropertyValue('mask-repeat')));
}
for(var i=0;i<a.length;i++)for(var j=0;j<a.length;j++){
 d.style.cssText='';d.style.setProperty('mask-image','none,none');d.style.setProperty('mask-repeat',a[i]+','+a[j]);
 OUT('list '+i+' '+j+' declared => '+JSON.stringify(d.style.getPropertyValue('mask-repeat')));
 OUT('list '+i+' '+j+' computed => '+JSON.stringify(getComputedStyle(d).getPropertyValue('mask-repeat')));
}
