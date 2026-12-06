#!/usr/bin/env python3
"""Run the real patched PlayLoop app in its simulator, assert MIDI feedback."""
from pathlib import Path
import subprocess,sys,tempfile
src=Path(sys.argv[1]).resolve()
hello="pgcc 112 80\npgcc 113 71\npgcc 114 2\n"
script=("wait 3600\npglink 1\nwait 100\npgmark legacy\npad 48 1 100\nwait 100\npad 48 0\n"
        "pgcc 114 2\nwait 100\npgmark detected\n"+hello+
        "wait 500\npgskin 2\nwait 200\npgmark active\npad 48 1 100\nwait 150\npad 48 0\nwait 150\n"
        "pgmark expired\nwait 2600\npgmark silent\nwait 600\npgmark reconnect\npglink 0\nwait 100\npglink 1\nwait 100\n"
        "pgmark rehello\n"+hello+"wait 500\n")
with tempfile.TemporaryDirectory() as d:
    p=Path(d)/"test.txt";p.write_text(script)
    out=subprocess.check_output([str(src/"host/sim"),str(p),d],cwd=d,text=True)
    sections={}; key="before"
    for line in out.splitlines():
        if line.startswith("mark "): key=line.split()[1]
        elif line.startswith("pg "): sections.setdefault(key,[]).append(tuple(map(int,line.split()[1:])))
    print(sections)
    assert not sections.get("before") and not sections.get("legacy"), "legacy pad must receive nothing"
    assert (34,42) in sections["detected"] and (32,2) in sections["detected"]
    assert all((16+i,16) in sections["detected"] for i in range(16))
    assert (28,17) in sections["active"] and (28,16) in sections["active"], "pad 48 live/release"
    assert not sections.get("silent") and not sections.get("reconnect"), "lease and link reset"
    assert (34,42) in sections["rehello"] and (32,2) in sections["rehello"]

# Use the actual bottom-corner gesture to choose FX -> DRUM -> MIRROR.
# No new pad protocol is needed; old v2 hardware accepts the same levels.
chord="pad 36 1 100\npad 39 1 100\nwait 50\npad 39 0\npad 36 0\nwait 100\n"
script=("wait 3600\npglink 1\nwait 100\n"+hello+"wait 300\n"
        "pgfixture\npgmark drum\n"+chord+"wait 200\n"
        "pgmark mirror\n"+chord+"wait 300\n"
        "pgmark play\ntap PLAY\nwait 250\npgstate\n"+hello+"wait 550\npgstate\n"
        "pgmark stop\ntap PLAY\nwait 300\n"+hello+"wait 200\n"
        "pgmark scene\npad 48 1 100\nwait 300\npad 48 0\nwait 300\n"
        "pgmark fx\n"+chord+"wait 300\n")
with tempfile.TemporaryDirectory() as d:
    p=Path(d)/"reactive.txt";p.write_text(script)
    out=subprocess.check_output([str(src/"host/sim"),str(p),d],cwd=d,text=True)
    sections={};key="before"
    for line in out.splitlines():
        if line.startswith("mark "):key=line.split()[1]
        elif line.startswith("pg "):sections.setdefault(key,[]).append(tuple(map(int,line.split()[1:])))
    print("reactive",sections)
    def levels(key):
        return dict((cc,v) for cc,v in sections.get(key,[]) if 16<=cc<=31)
    # top-left=note48/CC28; step5=note45/CC25; bottom-right=note39/CC19.
    assert levels("mirror").get(28)==15 and levels("mirror").get(25)==15 and levels("mirror").get(19)==15
    assert levels("mirror").get(29)==3 and levels("mirror").get(16)==4
    assert any(v==0 for cc,v in sections.get("play",[]) if 16<=cc<=31), "dark playhead"
    assert any(v==0 for cc,v in sections.get("scene",[]) if 16<=cc<=31), "scene dark pixels"
    assert (28,17) in sections.get("scene",[]), "held effect marked"
    assert levels("fx").get(28)==16, "FX layout restored"
