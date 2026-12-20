#!/usr/bin/env python3
"""Generate three intrinsic-layout timing pages in the current directory."""
from pathlib import Path
Path('perf-floats.html').write_text('<style>body{font:16px serif}.f{float:left;width:auto} section{width:40px;display:flow-root}</style>'+''.join('<section><div class=f>International words AAAA small variable</div></section>' for _ in range(1500)))
Path('perf-tables.html').write_text('<style>body{font:16px serif} table{width:100px}</style>'+''.join('<table>'+''.join('<tr><td>International</td><td>MMMM iiii</td></tr>' for _ in range(10))+'</table>' for _ in range(200)))
Path('perf-anywhere.html').write_text('<style>body{font:16px serif}table{width:50px;overflow-wrap:anywhere}</style>'+''.join('<table><tr><td>Internationalization</td></tr></table>' for _ in range(1000)))
