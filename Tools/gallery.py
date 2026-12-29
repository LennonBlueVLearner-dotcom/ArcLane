"""Build a file://-compatible data bundle from the archived UE samples."""
import csv
import json
from pathlib import Path
root = Path(__file__).resolve().parent.parent / "Results"

def read(name):
    with (root / "Tests" / (name+".csv")).open(encoding="utf-8-sig",newline="") as file:
        yield from csv.DictReader(file)

samples = {}
for row in read("camera"):
    key = row["trial"]+"-"+row["hz"]
    data = samples.setdefault(key,[[],[],[],[]])
    for i,k in enumerate(["native_cm","sight_cm","native_step","sight_step"]):
        data[i].append(round(float(row[k]),2))
assert len(samples)==28
blades = {}
for r in read("edge-summary"):
    blades.setdefault(r["hz"],{})[r["method"]]=[int(r[k]) for k in ("tp","fn","fp","tn")]
assert all(len(items)==3 for items in blades.values())
radial = {}
radii=[36,80,142,181,205]
for row in read("edge"):
    r=radial.setdefault(row["hz"],{method:[None]*605 for method in ("pose","chords","arc")})
    index=(int(row["angle"])+60)*5+radii.index(int(row["range"]))
    for method in r:
        # Code is expected * 2 + measured, in increasing angle / radius order.
        r[method][index]=int(row["expected"])*2+int(row[method])
for hz,methods in radial.items():
    for method,arr in methods.items():
        assert [arr.count(i) for i in (3,2,1,0)]==blades[hz][method]
        methods[method]="".join(map(str,arr))
assert set(radial)==set(blades)
with (root/"Studies"/"field-summary.csv").open(encoding="utf-8-sig",newline="") as f:
    stats=[[float(row[k]) for k in ("scene","moving_gate","stalls_enabled","frames","stalls","native_max_cm","sight_max_cm","native_p95_cm","sight_p95_cm","native_over_50","sight_over_50","cuts")] for row in csv.DictReader(f)]
assert [int(x[0]) for x in stats]==list(range(24))
timings={}
with (root/"Timing"/"p95.csv").open(encoding="utf-8-sig",newline="") as f:
    for row in csv.DictReader(f):
        data=[float(v) for k,v in row.items() if k.startswith("run_")]
        assert len(data)==7 and min(data)==float(row["min"]) and max(data)==float(row["max"])
        assert sorted(data)[3]==float(row["median"]) and all(0<v<1e8 for v in data)
        timings[row["method"]+row["route_or_bodies"]]=data
assert len(timings)==17
(root/"measurements.js").write_text("const samples="+json.dumps(samples,separators=(",",":"))+";\nconst blades="+json.dumps(blades,separators=(",",":"))+";\nconst radial="+json.dumps(radial,separators=(",",":"))+";\nconst fieldStats="+json.dumps(stats,separators=(",",":"))+";\nconst timings="+json.dumps(timings,separators=(",",":"))+";\n",encoding="ascii")
