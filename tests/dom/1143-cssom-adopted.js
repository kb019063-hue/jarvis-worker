function OUT(s) { console.log(s); }
var x=document.querySelector('.x'),s=new CSSStyleSheet();s.replaceSync('.x{width:21px;display:block}');
OUT('before adopt => '+x.offsetWidth);document.adoptedStyleSheets=[s];OUT('adopted => '+x.offsetWidth);
s.disabled=true;OUT('disabled => '+x.offsetWidth);s.disabled=false;OUT('enabled => '+x.offsetWidth);
s.media.mediaText='print';OUT('print => '+x.offsetWidth);s.media.mediaText='screen';OUT('screen => '+x.offsetWidth);
document.adoptedStyleSheets=[];OUT('removed => '+x.offsetWidth);OUT('end => reached');
