function OUT(s) { console.log(s); }
function read(id) {
  const el = document.getElementById(id), c = getComputedStyle(el);
  OUT(id + ' computed => ' + JSON.stringify(c.fontStyle));
  OUT(id + ' inline => ' + JSON.stringify(el.style.fontStyle));
}
const ids = ['plain','deg','zero','max','min','over','rad','radsign','grad','gradover','turn','turnover',
             'unitless','length','two','upper','quarter','negquarter','important','first',
             'child','childnormal','childinherit','childunset','shorthand','shorthandplain','shorthandthen'];
for (const id of ids) read(id);
const sh = getComputedStyle(document.getElementById('shorthand'));
OUT('shorthand size => ' + JSON.stringify(sh.fontSize));
OUT('shorthand family => ' + JSON.stringify(sh.fontFamily));
const shp = getComputedStyle(document.getElementById('shorthandplain'));
OUT('shorthandplain size => ' + JSON.stringify(shp.fontSize));
const d = document.createElement('div');
document.body.appendChild(d);
const set = ['oblique 10deg','oblique 0deg','oblique 91deg','oblique 10','oblique 10px',
             'oblique -90deg','oblique 1rad','oblique','italic','normal','oblique 10deg 20deg',
             'oblique 0.25turn','oblique 3.14159265rad','oblique 100grad'];
for (const t of set) {
  d.style.fontStyle = '';
  d.style.fontStyle = t;
  OUT('set ' + t + ' => ' + JSON.stringify(d.style.fontStyle) + ' / ' + JSON.stringify(getComputedStyle(d).fontStyle));
}
OUT('done => reached');
