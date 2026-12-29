"""Combine the two validated Win64 archives and two examples without project settings."""
from pathlib import Path
from zipfile import ZipFile, ZIP_DEFLATED
import hashlib
import json
import re


def contents(root):
    for name, bp in (("ArcSight", "BP_ArcSightCharacter"), ("ArcEdge", "BP_ArcBlade")):
        path = root / "Content" / "ArcLaneExamples" / (bp + ".uasset")
        data = path.read_bytes()
        assert set(re.findall(rb"/Script/Arc[A-Za-z]+", data)) == {("/Script/" + name).encode()}
        yield path.relative_to(root).as_posix(), data
        with ZipFile(root / (name + "-1.0-UE5.9-Win64.zip")) as z:
            assert z.testzip() is None
            expected = {p.relative_to(root/"Plugins").as_posix(): p.read_bytes()
                        for p in (root/"Plugins"/name/"Source").rglob("*") if p.is_file()}
            assert expected and {k:z.read(k) for k in z.namelist() if k.startswith(name+"/Source/")} == expected
            assert json.loads(z.read(name + "/" + name + ".uplugin")).get("EnabledByDefault") is False
            assert name + "/Binaries/Win64/UnrealEditor-" + name + ".dll" in z.namelist()
            for k in sorted(z.namelist()):
                assert k.startswith(name+"/") and ".." not in k and "\\" not in k
                assert not k.endswith((".exe",".pdb"))
                yield "Plugins/" + k, z.read(k)


def write_bundle(root):
    out = root/"ArcLane-UE59-Blueprints-Win64.zip"
    entries = dict(contents(root))
    with ZipFile(out, "w", compression=ZIP_DEFLATED, compresslevel=6) as z:
        for k, data in entries.items():
            z.writestr(k, data)
    with ZipFile(out) as z:
        assert z.testzip() is None
        assert {k:z.read(k) for k in z.namelist()} == entries
    print(out.name, len(entries), out.stat().st_size, hashlib.sha256(out.read_bytes()).hexdigest())


if __name__ == "__main__":
    write_bundle(Path(__file__).resolve().parent.parent)
