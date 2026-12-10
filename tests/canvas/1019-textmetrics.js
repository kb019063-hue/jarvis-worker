function OUT(s) { console.log(s); }
function ask(key, f) {var result;try{result=String(f());}catch(e){result='throws '+e.name;}OUT(key+' => '+result);}
var metricNames=['width','actualBoundingBoxLeft','actualBoundingBoxRight','actualBoundingBoxAscent','actualBoundingBoxDescent','fontBoundingBoxAscent','fontBoundingBoxDescent','hangingBaseline','alphabeticBaseline','ideographicBaseline'];
for(var kind=0;kind<2;kind++) {
    var label=kind?'offscreen':'html';
    var owner=kind?new OffscreenCanvas(8,8):document.createElement('canvas');
    var context=owner.getContext('2d'), m=context.measureText('Hello AV');
    ask(label+' global type',function(){return typeof TextMetrics;});
    ask(label+' constructor name',function(){return TextMetrics.name;});
    ask(label+' constructor length',function(){return TextMetrics.length;});
    ask(label+' construct',function(){return new TextMetrics();});
    ask(label+' call',function(){return TextMetrics();});
    ask(label+' instance',function(){return m instanceof TextMetrics;});
    ask(label+' prototype',function(){return Object.getPrototypeOf(m)===TextMetrics.prototype;});
    ask(label+' parent',function(){return Object.getPrototypeOf(TextMetrics.prototype)===Object.prototype;});
    ask(label+' prototype own names',function(){return Object.getOwnPropertyNames(TextMetrics.prototype).sort().join(',');});
    ask(label+' tag',function(){return Object.prototype.toString.call(m);});
    ask(label+' own keys',function(){return Object.keys(m).join(',');});
    ask(label+' own names',function(){return Object.getOwnPropertyNames(m).join(',');});
    ask(label+' json',function(){return JSON.stringify(m);});
    ask(label+' distinct',function(){return context.measureText('Hello AV')!==m;});
    for(var index=0;index<metricNames.length;index++) {
        var name=metricNames[index], prefix=label+' '+name+' / ';
        ask(prefix+'finite',function(){return typeof m[name]==='number' && isFinite(m[name]);});
        ask(prefix+'own',function(){return Object.prototype.hasOwnProperty.call(m,name);});
        ask(prefix+'descriptor',function(){var d=Object.getOwnPropertyDescriptor(TextMetrics.prototype,name);return [typeof d.get,typeof d.set,d.enumerable,d.configurable].join(',');});
        ask(prefix+'getter name',function(){return Object.getOwnPropertyDescriptor(TextMetrics.prototype,name).get.name;});
        ask(prefix+'getter length',function(){return Object.getOwnPropertyDescriptor(TextMetrics.prototype,name).get.length;});
        ask(prefix+'borrow',function(){return Object.getOwnPropertyDescriptor(TextMetrics.prototype,name).get.call(m)===m[name];});
        ask(prefix+'plain receiver',function(){return Object.getOwnPropertyDescriptor(TextMetrics.prototype,name).get.call({});});
        ask(prefix+'inherited receiver',function(){return Object.getOwnPropertyDescriptor(TextMetrics.prototype,name).get.call(Object.create(m));});
        ask(prefix+'prototype receiver',function(){return Object.getOwnPropertyDescriptor(TextMetrics.prototype,name).get.call(TextMetrics.prototype);});
        ask(prefix+'sloppy assignment',function(){var fresh=context.measureText('Hello AV'),value=fresh[name];fresh[name]=123456;return fresh[name]===value;});
        ask(prefix+'strict assignment',function(){'use strict';m[name]=123456;return false;});
    }
    var texts=['','a','Hello AV','a b','123','\u05d0\u05d1'];
    for(var t=0;t<texts.length;t++)for(var size=10;size<=30;size+=10) {
        context.font=size+'px sans-serif';
        var snapshot=context.measureText(texts[t]);
        for(var n=0;n<metricNames.length;n++) {
            var attribute=metricNames[n];
            ask(label+' numeric '+t+'/'+size+'/'+attribute,function(){return Math.round(snapshot[attribute]*1000)/1000;});
        }
    }
    ask(label+' snapshot stable',function(){var a=context.measureText('stable'),saved=a.width;context.font='72px serif';owner.width=9;return a.width===saved;});
}
