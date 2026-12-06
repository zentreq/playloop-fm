#!/usr/bin/env python3
from pathlib import Path
import subprocess,sys,tempfile
root=Path(sys.argv[1]).resolve()
script="""wait 3600
bt 1
tap GLO
wait 100
tap GLO
wait 200
turn K2 5
wait 300
wgstatus
wgconnect 1
tap HOME
wait 300
wgpacket 153 48 127
wait 100
fxlive
wgpacket 169 48 32
wait 100
wgconnect 0
wait 100
fxlive
wgpacket 153 48 127
wait 100
fxlive
wgconnect 1
wgpacket 153 48 127
wait 100
fxlive
wgpacket 137 48 64
wait 100
fxlive
wgpacket 153 36 100
wgpacket 153 39 100
wait 50
wgpacket 137 39 0
wgpacket 137 36 0
wait 100
wgstatus
wgpacket 153 46 120
wait 100
cur
wgpacket 137 46 0
wgconnect 0
wait 100
"""
with tempfile.TemporaryDirectory() as d:
    p=Path(d)/"wireless.txt";p.write_text(script)
    out=subprocess.check_output([str(root/"host/sim"),str(p),d],cwd=d,text=True)
    print(out)
    assert "wgstatus 5 0 0" in out,"BT GRID leaves USB host disabled and sync off"
    assert "wgstatus 6 0 0" in out,"corner gesture chooses BT DRUM"
    states=[l.strip() for l in out.splitlines() if l.startswith("fxlive")]
    assert states==["fxlive 1","fxlive","fxlive","fxlive 1","fxlive"],states
    assert "cur track 1" in out,"central snare pad plays correct track"
