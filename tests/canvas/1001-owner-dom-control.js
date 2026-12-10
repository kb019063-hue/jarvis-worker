// jsdom has no Canvas2D backend; use it only for the surrounding DOM controls.
for (var i=0;i<16;i++) {
    var canvas=document.createElement('canvas');
    canvas.width=i; canvas.height=i+1;
    console.log('size '+i+' => '+canvas.width+','+canvas.height);
    console.log('owner '+i+' => '+(canvas.ownerDocument===document));
    document.body.appendChild(canvas);
    console.log('attached '+i+' => '+(canvas.parentNode===document.body));
    canvas.remove();
    console.log('removed '+i+' => '+(canvas.parentNode===null));
    canvas.setAttribute('width',String(i+3));
    console.log('attribute '+i+' => '+canvas.width);
}
