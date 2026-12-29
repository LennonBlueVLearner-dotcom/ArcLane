"""Zip an isolated BuildPlugin result from BinaryPlugins.ps1. Win64, local engine only."""
from pathlib import Path
from zipfile import ZipFile, ZIP_DEFLATED
import argparse
import hashlib
import json
import re

root=Path(__file__).resolve().parent.parent
parser=argparse.ArgumentParser()
parser.add_argument("batch",type=Path,nargs="+",help="One or more dated folders created by BinaryPlugins.ps1")
parser.add_argument("--build-id",default="61469031")
args=parser.parse_args()

def read(path):
    return json.loads(path.read_text(encoding="utf-8-sig"))

def release(batch):
    (setup,)=list((batch/"Host"/"Plugins").glob("*/*.uplugin"))
    plug=setup.parent
    name=setup.stem
    assert name in ("ArcSight","ArcEdge") and plug.name==name
    desc=read(setup)
    assert desc["Installed"] and desc["EngineVersion"]=="5.9.0" and desc["VersionName"]=="1.0.0"
    build=(batch/"BuildPlugin.log").read_text(encoding="utf-8-sig")
    probe=(batch/"Probe.log").read_text(encoding="utf-8-sig")
    assert "BUILD SUCCESSFUL" in build and build.count("Result: Succeeded")==3
    marker=re.search(r"ARCLANE_PLUGIN_OK "+name+r" [\d.]+",probe)
    assert marker and "Error: Traceback" not in probe
    binaries=plug/"Binaries"/"Win64"
    modules=read(binaries/"UnrealEditor.modules")
    assert modules["BuildId"]==args.build_id
    assert (binaries/modules["Modules"][name]).is_file()
    assert name+"Component" in read(binaries/"UnrealEditor.uclasses")["Modules"][name]["Classes"]
    manifest=[]
    for configuration in ("Development","Shipping"):
        p=plug/"Intermediate"/"Build"/"Win64"/"x64"/"UnrealGame"/configuration/name/(name+".precompiled")
        data=read(p)
        assert len(data["OutputFiles"]) and all((p.parent/f).is_file() for f in data["OutputFiles"])
        manifest.append(configuration+" MSVC "+data["ToolChainVersion"]+" "+str(len(data["OutputFiles"]))+" objects")
    shipped_src={p.relative_to(plug/"Source"):p.read_bytes() for p in (plug/"Source").rglob("*") if p.is_file()}
    source=root/"Plugins"/name/"Source"
    assert shipped_src=={p.relative_to(source):p.read_bytes() for p in source.rglob("*") if p.is_file()}
    # UE 5.9 BuildPlugin removes EnabledByDefault. A project plugin with this field
    # missing is also enabled in UBT's baseline, so a blank BP game can be staged
    # with an unmodified UnrealGame binary that lacks both runtime modules.
    descriptor=read(root/"Plugins"/name/(name+".uplugin"))
    assert descriptor.get("EnabledByDefault") is False
    for field,value in descriptor.items():
        if field!="EnabledByDefault":
            assert value==desc[field],field
    desc["EnabledByDefault"]=False
    metadata=(json.dumps(desc,indent=4,ensure_ascii=False)+"\n").encode("utf-8")
    def shipped(p):
        return metadata if p==setup else p.read_bytes()
    out=root/(name+"-1.0-UE5.9-Win64.zip")
    size=0
    with ZipFile(out,"w",compression=ZIP_DEFLATED,compresslevel=6) as z:
        for p in sorted(plug.rglob("*")):
            if not p.is_file() or p.suffix.lower()==".pdb":
                continue
            member=p.relative_to(plug.parent).as_posix()
            assert p.suffix.lower() in (".uplugin",".h",".cs",".cpp",".dll",".lib",".json",".precompiled",".obj",".uclasses",".modules"),member
            if p.suffix.lower() not in {".dll",".lib",".obj"}:
                assert not re.search(rb"[a-z]:[\\/]+",p.read_bytes(),re.I),member
            if p==setup:
                z.writestr(member,metadata)
            else:
                z.write(p,member)
            size+=1
    with ZipFile(out) as z:
        assert z.testzip() is None and len(z.namelist())==size
        for member in z.namelist():
            assert z.read(member)==shipped(plug.parent/member)
    report=[name+" Win64  UE "+desc["EngineVersion"]+"  BuildId "+modules["BuildId"],
            "BuildPlugin -StrictIncludes -TargetPlatforms=Win64","BUILD SUCCESSFUL",*manifest,marker.group(0),
            "Distribution descriptor restored EnabledByDefault=false"]
    (root/"Results"/"Build"/(name+"-Plugin.txt")).write_text("\n".join(report)+"\n",encoding="utf-8",newline="\n")
    print(out.name,size,out.stat().st_size,hashlib.sha256(out.read_bytes()).hexdigest())

for batch in args.batch:
    release(batch.resolve())
