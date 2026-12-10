function OUT(s) { console.log(s); }
var d=document.getElementById('x');
var fs=['min(10px, 2em)','max(3px, 2em)','clamp(1px, 2em, 100px)','min(10px, 20px)','min(3px + 7px, 2em)','min(10%, 2em)','min(1px, 2em, 3px)','min(1em, max(2px, 3vh))'];
var forms=['calc(F * 2)','calc(2 * F)','calc(F * 1)','calc(F * 0)','calc(F * -1)','calc(F / 2)','calc(F / -2)','calc(F * 2 * 3)','calc(3 * (F * 2))','calc(F * 2 + 1px)','calc(1px - F * 2)','calc(F + F)','calc(F / 0)','calc(F * 0.0000001)','calc(F * 1000000)'];
for(var i=0;i<fs.length;i++)for(var j=0;j<forms.length;j++)for(var k=0;k<3;k++){
 var prop=['width','margin-left','padding-top'][k],val=forms[j].replace(/F/g,fs[i]);d.style.cssText='';d.style.setProperty(prop,val);
 OUT('case '+i+' '+j+' '+k+' => '+JSON.stringify(d.style.getPropertyValue(prop)));
}
var controls=['calc(1px + 2em)','calc(2em + 1px)','calc(1em * 2)','calc(2 * (1px + 2em))','calc(2px / 2)','min(1px, 2em)','calc(1px + min(2px, 2em))','calc(10px / 0)','calc(1px+2em)','var(--x)','calc(1px + )'];
for(var i=0;i<controls.length;i++){d.style.cssText='';d.style.setProperty('width',controls[i]);OUT('control '+i+' => '+JSON.stringify(d.style.getPropertyValue('width')));}
