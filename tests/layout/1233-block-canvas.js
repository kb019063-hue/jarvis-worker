function OUT(s) { console.log(s); }
function box(id){var r=document.getElementById(id).getBoundingClientRect();return [r.left,r.top,r.width,r.height].map(function(n){return Math.round(n*100)/100;}).join(',');}
var ids=['outer','block','a','b','inline','c','d','ib','e','f','mixed','g','mar','h','i','center','j'];
for(var n=0;n<ids.length;n++)OUT(ids[n]+' => '+box(ids[n]));
OUT('end => reached');
