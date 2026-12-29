"""Source-only archives. Never traverses Saved, intermediate files or built executables."""
from pathlib import Path
from zipfile import ZipFile, ZIP_DEFLATED
import hashlib
import json
import re
import sys

root=Path(__file__).resolve().parent.parent
names=["ArcSight","ArcEdge"]

def tree(folder):
    return [p for p in (root/folder).rglob("*")
            if p.is_file() and not set(p.parts)&{"Saved","Binaries","Intermediate","__pycache__"}
            and (p.name=="LICENSE" or p.suffix.lower() in {".cs",".h",".cpp",".ini",".uasset",".js",".png",".mp4",
                ".uplugin",".uproject",".md",".ps1",".py",".html",".csv",".txt",".json"})]

def pack(name,entries):
    output=root/name
    with ZipFile(output,"w",compression=ZIP_DEFLATED,compresslevel=6) as file:
        for p,member in sorted(entries):
            assert p.is_file() and p.stat().st_size>0,p
            if p.suffix in {".json",".uplugin",".uproject"}:
                json.loads(p.read_text(encoding="utf-8-sig"))
            if p.suffix in {".txt",".csv",".cpp",".h",".py",".js",".ps1",".ini",".md",".html"}:
                assert not re.search(rb"[A-Za-z]:[\\/]+Users[\\/]",p.read_bytes(),re.I),p
            if p.suffix.lower()==".ini":
                assert not re.search(rb"(?im)^[ \t]*(?:SecurityToken|Password|SecretAccessKey)[ \t]*=[ \t]*\S",p.read_bytes()),p
            file.write(p,str(member).replace(chr(92),"/"))
    with ZipFile(output) as file:
        assert file.testzip() is None
        assert len(set(file.namelist()))==len(entries)
        for src,dst in entries:
            assert file.read(str(dst).replace(chr(92),"/"))==src.read_bytes()
    print(name,len(entries),output.stat().st_size,hashlib.sha256(output.read_bytes()).hexdigest())

for name in names:
    plugin=tree("Plugins/"+name)
    assert any(p.suffix==".uplugin" for p in plugin)
    pack(name+"-1.0-Source.zip",[(p,p.relative_to(root/"Plugins")) for p in plugin])
if "--plugins-only" in sys.argv:
    sys.exit(0)
paths=[root/p for p in ["README.md","LICENSE",".gitignore","ArcLane.uproject"]]
for folder in ["Config","Content","Docs","Plugins","Results","Source","Tools"]:
    paths+=tree(folder)
pack("ArcLane-UE59-Source.zip",[(p,Path("ArcLane")/p.relative_to(root)) for p in paths])
