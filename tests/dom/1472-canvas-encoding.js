function OUT(s) { console.log(s); }
var canvas = document.createElement('canvas');
canvas.width = 3; canvas.height = 2;
var ctx = canvas.getContext('2d');
ctx.fillStyle = '#12ab34'; ctx.fillRect(0, 0, 2, 1);
var reference = canvas.toDataURL('image/png');
var types = ['image/png', 'IMAGE/PNG', 'image/png;foo=bar', ' image/png ', '', 'image/gif', 'image/x-not-real', 'not a mime type', 'null'];
types.forEach(function(type) {
  var url = canvas.toDataURL(type);
  OUT('type ' + JSON.stringify(type) + ' is PNG => ' + (url.indexOf('data:image/png;base64,') === 0));
  OUT('type ' + JSON.stringify(type) + ' same pixels => ' + (url === reference));
});
OUT('omitted same pixels => ' + (canvas.toDataURL() === reference));
OUT('null same pixels => ' + (canvas.toDataURL(null) === reference));
OUT('undefined same pixels => ' + (canvas.toDataURL(undefined) === reference));
OUT('quality ignored for fallback => ' + (canvas.toDataURL('image/gif', 0.1) === reference));
var zero = document.createElement('canvas'); zero.width = 0; zero.height = 2;
OUT('zero dimensions => ' + zero.toDataURL('image/gif'));
