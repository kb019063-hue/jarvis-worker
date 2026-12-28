function OUT(s) { console.log(s); }
var a=document.getElementById('a');var bg=['','repeat','space','no-repeat repeat','repeat-x','repeat,space','invalid'];var mask=['','repeat','space','round no-repeat','repeat-y','space, round','invalid'];
for(var i=0;i<bg.length;i++)for(var j=0;j<mask.length;j++){
 a.style.cssText='';if(bg[i])a.style.setProperty('background-repeat',bg[i]);if(mask[j])a.style.setProperty('mask-repeat',mask[j]);
 OUT('case '+i+' '+j+' bg-style => '+JSON.stringify(a.style.getPropertyValue('background-repeat')));
 OUT('case '+i+' '+j+' bg-computed => '+JSON.stringify(getComputedStyle(a).getPropertyValue('background-repeat')));
 OUT('case '+i+' '+j+' color => '+JSON.stringify(getComputedStyle(a).getPropertyValue('color')));
 OUT('case '+i+' '+j+' mask => '+JSON.stringify(getComputedStyle(a).getPropertyValue('mask-repeat')));
}
