"""Verify local hyperlinks, sample dependencies, engine version, and optional delivery archives."""
from pathlib import Path
from zipfile import ZipFile
from urllib.parse import unquote
import hashlib
import json
import re
import struct
import sys
from bundle import contents

base=Path(__file__).resolve().parent.parent
def read_json(path):
    return json.loads(path.read_text(encoding="utf-8-sig"))

def digest(path):
    sha=hashlib.sha256()
    with path.open("rb") as handle:
        for block in iter(lambda:handle.read(2**20),b""):
            sha.update(block)
    return sha.hexdigest()

def local_links():
    links=0
    pages=[base/"README.md",*(base/"Docs").rglob("*.md")]
    for page in pages:
        for raw in re.findall(r"\[[^\]]*\]\(([^)]+)\)",page.read_text(encoding="utf-8-sig")):
            if raw.startswith(("https://","http://","#")):
                continue
            target=(page.parent/unquote(raw.split("#")[0])).resolve()
            assert target.is_relative_to(base) and target.exists(),(page.name,raw)
            links+=1
    assert links>20
    print("OK",links,"local Markdown links,",len(pages),"documents")
    for p in (base/"Results"/"Frames").glob("*.png"):
        with p.open("rb") as f:
            assert f.read(8)==b"\x89PNG\r\n\x1a\n"
            f.seek(16)
            assert struct.unpack(">II",f.read(8))==(1440,810)
    video=base/"Results"/"Comparison.mp4"
    with video.open("rb") as f:
        assert f.read(8)[4:]==b"ftyp" and video.stat().st_size>1000000
    proj=read_json(base/"ArcLane.uproject")
    assert proj["EngineAssociation"]=="5.9"
    for name,asset in (("ArcSight","BP_ArcSightCharacter"),("ArcEdge","BP_ArcBlade")):
        plug=read_json(base/"Plugins"/name/(name+".uplugin"))
        assert plug["Modules"][0]["Type"]=="Runtime" and plug.get("EnabledByDefault") is False
        data=(base/"Content"/"ArcLaneExamples"/(asset+".uasset")).read_bytes()
        refs=set(re.findall(rb"/Script/Arc[A-Za-z]+",data))
        assert refs=={("/Script/"+name).encode()},refs
    print("OK media and two independent example assets")

def archives():
    joined=base/"ArcLane-UE59-Blueprints-Win64.zip"
    archives=[base/"ArcLane-UE59-Source.zip",joined]
    for mod in ("ArcSight","ArcEdge"):
        archives.extend([base/f"{mod}-1.0-Source.zip",base/f"{mod}-1.0-UE5.9-Win64.zip"])
    records=[]
    for p in archives:
        with ZipFile(p) as z:
            assert z.testzip() is None
            names=z.namelist()
            assert all(n and not n.startswith(("/","\\")) and ".." not in Path(n).parts for n in names)
            assert not any(n.lower().endswith((".pdb",".exe")) for n in names)
            if "Source" in p.name:
                assert not any(n.endswith((".dll",".lib",".obj")) for n in names)
            if p==joined:
                expected=dict(contents(base))
                assert len(names)==len(expected) and set(names)==set(expected)
                assert all(z.read(name)==data for name,data in expected.items())
            elif "Win64" in p.name:
                mod=p.name.split("-")[0]
                dll=f"{mod}/Binaries/Win64/UnrealEditor-{mod}.dll"
                assert dll in names and sum(n.endswith(".precompiled") for n in names)==2
                assert json.loads(z.read(mod+"/"+mod+".uplugin")).get("EnabledByDefault") is False
                for member in names:
                    if member.startswith(mod+"/Source/"):
                        assert z.read(member)==(base/"Plugins"/member).read_bytes(),member
            if p.name=="ArcLane-UE59-Source.zip":
                for file in ["ArcLane.uproject","Tools/ArcKit/ArcKit.uproject","README.md","Results/Comparison.mp4",
                             "Content/ArcLaneExamples/BP_ArcSightCharacter.uasset","Content/ArcLaneExamples/BP_ArcBlade.uasset"]:
                    assert "ArcLane/"+file in names,file
        records.append(digest(p)+"  "+p.name)
    packaged=sorted(p for p in (base/"Win64").rglob("*") if p.is_file()
                    and not set(p.relative_to(base).parts)&{"Saved","Intermediate"})
    assert all(base/p in packaged for p in ("Win64/ArcLane.exe","Win64/ArcLane/Binaries/Win64/ArcLane.exe"))
    assert all(any(p.suffix==ext for p in packaged) for ext in (".pak",".utoc",".ucas"))
    for path in [base/"Results"/"Comparison.mp4",*packaged]:
        records.append(digest(path)+"  "+path.relative_to(base).as_posix())
    (base/"SHA256SUMS.txt").write_text("\n".join(records)+"\n",encoding="utf-8",newline="\n")
    print("OK",len(archives),"archives and checksums")

local_links()
if "--archives" in sys.argv:
    archives()
