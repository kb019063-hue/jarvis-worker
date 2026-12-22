from pathlib import Path
import random
rng=random.Random(1164)
words='alpha beta gamma delta epsilon zeta eta theta iota kappa lambda mu nu xi omicron pi rho sigma tau upsilon phi chi psi omega hyphen-ated e-mail 2026-12-16 supercalifragilistic'.split()
def w(n): return ' '.join(rng.choice(words) for _ in range(n))
p=Path('.')
p.joinpath('lander-time.html').write_text('<!doctype html><style>body{font:16px/20px monospace}table{border-spacing:2px} .f{float:left}</style><table id="tb"><tbody>'+''.join('<tr>'+''.join('<td>'+w(n)+'</td>' for n in (6,3,9))+'</tr>' for _ in range(1500))+'</tbody></table>'+''.join('<div class="f">'+w(4)+'</div>' for _ in range(1500))+'<div id="big" style="float:left;width:min-content">'+w(12000)+'</div>')
p.joinpath('lander-time.js').write_text('''function OUT(s) { console.log(s); }
function row(label, f) { var t0 = Date.now(); var a = f(); OUT('t ' + label + ' => ' + a + ' in ' + (Date.now() - t0) + ' ms'); }
row('initial', function () { var r = document.getElementById('tb').getBoundingClientRect(); return Math.round(r.width) + ' ' + Math.round(r.height); });
row('font', function () { document.getElementById('tb').style.fontSize = '15px'; var r = document.getElementById('tb').getBoundingClientRect(); return Math.round(r.width) + ' ' + Math.round(r.height); });
row('append', function () { var tb = document.getElementById('tb').tBodies[0], n = 0; for (var i = 0; i < 200; i++) { var tr = tb.rows[i].cloneNode(true); tb.appendChild(tr); if (i % 10 == 9) n += Math.round(document.getElementById('tb').getBoundingClientRect().height); } return n; });
row('width', function () { document.body.style.width = '600px'; var r = document.getElementById('big').getBoundingClientRect(); return Math.round(r.width) + ' ' + Math.round(document.getElementById('tb').getBoundingClientRect().height); });''')
