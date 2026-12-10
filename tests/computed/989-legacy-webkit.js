function OUT(s) { console.log(s); }
var parent=document.getElementById('parent'),child=document.getElementById('child');
var props=['-webkit-text-fill-color','-webkit-box-orient'];
var pv=[['','red','currentcolor','transparent','rgba(10,20,30,.5)','initial'],['','vertical','horizontal','inline-axis','block-axis','initial']];
var cv=['','inherit','initial','unset','revert'];
for(var p=0;p<props.length;p++)for(var i=0;i<pv[p].length;i++)for(var j=0;j<cv.length;j++){
 parent.className='';child.className='';parent.style.cssText='color: rgb(11,22,33)'; child.style.cssText='color: rgb(44,55,66)';
 if(pv[p][i])parent.style.setProperty(props[p],pv[p][i]);if(cv[j])child.style.setProperty(props[p],cv[j]);
 var c=getComputedStyle(child);
 OUT('case '+p+' '+i+' '+j+' value => '+JSON.stringify(c.getPropertyValue(props[p])));
 OUT('case '+p+' '+i+' '+j+' color => '+JSON.stringify(c.getPropertyValue('color')));
 OUT('case '+p+' '+i+' '+j+' declared => '+JSON.stringify(child.style.getPropertyValue(props[p])));
}
for(var p=0;p<props.length;p++)for(var m=0;m<3;m++){
 parent.style.cssText='';child.style.cssText='';parent.className='styled';child.className='child';
 if(m===1)child.style.setProperty('all','initial'); if(m===2)child.style.setProperty('all','inherit');
 OUT('sheet '+p+' '+m+' => '+JSON.stringify(getComputedStyle(child).getPropertyValue(props[p])));
}
