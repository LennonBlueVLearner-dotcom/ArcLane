"""Check the actual cooked BP actors, not just an AutomationTool success message."""
import argparse
import hashlib
from pathlib import Path
import re

cli = argparse.ArgumentParser()
cli.add_argument("batch", type=Path, help="Dated output folder of DropTest.ps1")
cli.add_argument("--before", type=Path, help="Optional failed run with unmodified BuildPlugin metadata")
a = cli.parse_args()
root = Path(__file__).resolve().parent.parent
distribution = root/"ArcLane-UE59-Blueprints-Win64.zip"
sha = hashlib.sha256(distribution.read_bytes()).hexdigest()
assert sha == (a.batch/"Drop"/".arcdrop").read_text(encoding="ascii").strip().lower()
report = ["ArcLane UE 5.9 Win64 Development  |  isolated Blueprint project", distribution.name+"  "+sha]

def log(folder, file):
    return (folder/(file+".log")).read_text(encoding="utf-8-sig")

if a.before:
    old = log(a.before, "Cook")
    error = log(a.before, "Packaged")
    assert "BUILD SUCCESSFUL" in old and "BUILD COMMAND STARTED" not in old
    assert "Plugin 'ArcEdge' failed to load because module 'ArcEdge' could not be found" in error
    report.extend(["", "Before restoring EnabledByDefault=false", "Cook and archive succeeded, no build step",
                   "Plugin 'ArcEdge' failed to load because module 'ArcEdge' could not be found."])

cook = log(a.batch,"Cook")
assert "BUILD SUCCESSFUL" in cook and "BUILD COMMAND STARTED" in cook
assert "Creating temporary .Target.cs files" in cook
assert all(n+"Component.cpp" in cook for n in ("ArcEdge","ArcSight"))
assert (a.batch/"Pack"/"Windows"/"ArcDrop"/"Binaries"/"Win64"/"ArcDrop.exe").exists()
assert not (a.batch/"Drop"/"Source").exists()
report.extend(["", "EnabledByDefault=false, both plugins enabled in ArcDrop.uproject",
               "No project Source folder. UE generated a temporary target."])
for line in cook.splitlines():
    if re.search(r"Compile \[x64\] Arc(?:Edge|Sight)Component\.cpp|Link \[x64\] ArcDrop\.exe|Cooked packages \d+ Packages Remain 0|Success - \d+ error|BUILD SUCCESSFUL",line):
        report.append(line)
for phase in ("Editor","Packaged"):
    actual = log(a.batch, phase)
    assert not re.search(r": Error:|Ensure condition failed|Failed to load /Script/Arc",actual)
    report.extend(["",phase+" -game -NullRHI"])
    calls = re.findall(r"Called '(\w+)[^']*' on 1 instance\(s\) of class '/Game/ArcLaneExamples/[^']+' \(1 succeeded\)",actual)
    assert calls==["DisconnectView","ConnectView","OpenWindow","SampleWindow","SampleWindow","CloseWindow"], calls
    report.append("Calls: "+" -> ".join(calls))
    fields = re.findall(r"PersistentLevel\.BP_Arc(?:SightCharacter|Blade)_C_\d+\.(\w+\.\w+ = [^\r\n]+)",actual)
    assert len(fields)==5,fields
    assert fields[0]=="Edge.bActive = True" and fields[3]=="Edge.bActive = False"
    assert "Tested=1,DistanceChecks=1" in fields[1] and "Tested=0,DistanceChecks=0" in fields[2]
    assert all("Unresolved=0" in x and "Occluded=0" in x and "bDiscontinuity=False" in x for x in fields[1:3])
    assert fields[-1].startswith("Sight.FollowView") and "Distance=430." in fields[-1] and "bUnsafe=False" in fields[-1]
    report.extend(fields)
    report.append("PASS")
data = "\n".join(report)+"\n"
assert not re.search(r"[a-z]:[\\/]",data,re.I)
(root/"Results"/"Build"/"Drop.txt").write_text(data, encoding="utf-8",newline="\n")
print(data)
