function OUT(s) { console.log(s); }
var p=document.getElementById('parent'), d=document.getElementById('child');
var vals=['repeat','space','round','no-repeat','repeat-x','repeat-y','repeat repeat','space space','round round','no-repeat no-repeat','repeat no-repeat','no-repeat repeat','space repeat','repeat space','round no-repeat','no-repeat round','space round','round space','REPEAT','  repeat   no-repeat  ','repeat\tspace','repeat, space','repeat-x, round no-repeat, repeat','none','auto','initial','inherit','unset','revert','revert-layer','repeat-x no-repeat','round round round','repeat,',' , repeat','repeat,,space','1px','url(x)','', 'var(--r)'];
for(var i=0;i<vals.length;i++) for(var mode=0;mode<3;mode++) {
 d.style.cssText=''; d.className='child';
 if(mode===0)d.style.maskRepeat=vals[i];
 if(mode===1)d.style.setProperty('mask-repeat',vals[i]);
 if(mode===2)d.style.cssText='mask-repeat: '+vals[i];
 OUT('value '+i+' '+mode+' declared => '+JSON.stringify(d.style.getPropertyValue('mask-repeat')));
 OUT('value '+i+' '+mode+' camel => '+JSON.stringify(d.style.maskRepeat));
 OUT('value '+i+' '+mode+' css => '+JSON.stringify(d.style.cssText));
 OUT('value '+i+' '+mode+' computed => '+JSON.stringify(getComputedStyle(d).getPropertyValue('mask-repeat')));
}
var images=['none','none, none','none, none, none','linear-gradient(red, blue), linear-gradient(black, white)'];
var repeats=['repeat, space, round','repeat','repeat-x, no-repeat'];
for(var i=0;i<images.length;i++)for(var j=0;j<repeats.length;j++){
 d.style.cssText='';d.style.setProperty('mask-image',images[i]); d.style.setProperty('mask-repeat',repeats[j]);
 OUT('layers '+i+' '+j+' image => '+JSON.stringify(getComputedStyle(d).getPropertyValue('mask-image')));
 OUT('layers '+i+' '+j+' repeat => '+JSON.stringify(getComputedStyle(d).getPropertyValue('mask-repeat')));
}
for(var i=0;i<5;i++){
 d.style.cssText='';d.className=i===0?'sheet':'child';
 if(i===1)d.style.setProperty('mask-repeat','inherit');
 if(i===2)d.style.setProperty('mask-repeat','unset');
 if(i===3)d.style.setProperty('mask-repeat','initial');
 if(i===4)d.style.setProperty('all','inherit');
 OUT('cascade '+i+' => '+JSON.stringify(getComputedStyle(d).getPropertyValue('mask-repeat')));
}
