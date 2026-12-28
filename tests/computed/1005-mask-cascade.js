function OUT(s) { console.log(s); }
var p=document.getElementById('p'),c=document.getElementById('c');
for(var i=1;i<=8;i++){var d=document.getElementById('s'+i);OUT('sheet '+i+' => '+JSON.stringify(getComputedStyle(d).getPropertyValue('mask-repeat')));}
var images=['','none','none,none','none,none,none','none,none,none,none'];
for(var i=0;i<images.length;i++) for(var j=0;j<4;j++){
 c.style.cssText=''; if(images[i])c.style.setProperty('mask-image',images[i]);
 if(j===0)c.style.setProperty('mask-repeat','inherit');
 if(j===1)c.style.setProperty('mask-repeat','repeat, space, round');
 if(j===2)c.style.setProperty('mask-repeat','unset');
 if(j===3)c.style.setProperty('all','inherit');
 OUT('inherit '+i+' '+j+' => '+JSON.stringify(getComputedStyle(c).getPropertyValue('mask-repeat')));
}
var old=['repeat','space','round','repeat, round'];var invalid=['banana','none','repeat-x repeat','repeat round space','repeat,','repeat, initial','space,,round','revert layer','1','inherit space'];
for(var i=0;i<old.length;i++)for(var j=0;j<invalid.length;j++){
 c.style.cssText='';c.style.setProperty('mask-repeat',old[i]);c.style.setProperty('mask-repeat',invalid[j]);
 OUT('invalid '+i+' '+j+' => '+JSON.stringify(c.style.getPropertyValue('mask-repeat')));
}
