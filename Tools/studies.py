"""Validate the extra authored-motion / variable-framerate experiments from Tools/ArcKit."""
from pathlib import Path
from collections import defaultdict
import csv
import math
import sys

base=Path(sys.argv[1]) if len(sys.argv)>1 else Path(__file__).resolve().parent.parent/"Results"/"Studies"

def read(name):
    with (base/(name+".csv")).open(encoding="utf-8-sig",newline="") as f:
        return list(csv.DictReader(f))

paths=read("trajectory")
assert len(paths)==29
for row in paths:
    truth,tp,fn,fp,tn,bad,cap,n,steps=[int(row[k]) for k in ("expected","tp","fn","fp","tn","invalid","unresolved","targets","segments")]
    assert n==1260 and tp+fn+fp+tn+bad+cap==n
    assert cap==0 and int(row["max_checks"])<=256
    if bad:
        assert row["motion"]=="spin" and steps==2 and bad==n
    else:
        assert tp+fn==truth and tn+fp==n-truth
    if (row["motion"]=="fan" and row["model"]=="pivot") or row["schedule"]=="turn_key" or (row["motion"]=="spin" and steps>=3):
        assert tp==truth and fp==0 and fn==0
    if row["motion"] in ("spin","reverse") and steps==1:
        assert fn>0
print("PASS",len(paths),"schedules,",sum(int(r["targets"]) for r in paths),"sector queries")

groups=defaultdict(list)
for x in read("camera-variable"):
    groups[(x["scenario"],x["clock"])].append(x)
assert len(groups)==9
out=[]
for (scenario,clock),rows in groups.items():
    assert [int(x["frame"]) for x in rows]==list(range(len(rows)))
    assert rows[0]["cut"]=="1" and float(rows[-1]["time_s"])==10
    assert all(float(x["dt_s"])>0 for x in rows[1:])
    assert not any(int(x[k]) for x in rows for k in ["unsafe","blocked","overlap","path_blocked"])
    def values(k):
        return [float(x[k]) for x in rows[1:]]
    def pct95(k):
        a=sorted(values(k))
        return round(a[math.ceil(.95*len(a))-1],3)
    def peak(k):
        return round(max(values(k)),3)
    def jumps(k):
        return sum(z>50 for z in values(k))
    out.append([scenario,clock,len(rows),peak("dt_s"),peak("native_step"),peak("sight_step"),
                pct95("native_step"),pct95("sight_step"),jumps("native_step"),jumps("sight_step"),
                int(sum(values("cut"))),int(peak("queries"))])
header=["scenario","clock","n","max_dt_s","native_max_cm","sight_max_cm","native_p95_cm","sight_p95_cm",
        "native_over_50","sight_over_50","extra_cuts","max_queries"]
print("PASS",len(groups),"paths,",sum(len(v) for v in groups.values()),"poses")
if (base/"early-camera.csv").exists():
    early=read("early-camera")
    current=read("camera-variable")
    assert len(early)==len(current)
    common=["scenario","clock","frame","time_s","dt_s","native_cm","native_step"]
    assert all(a[k]==b[k] for a,b in zip(early,current) for k in common)
    def cuts(rows):
        return sum(int(r["cut"]) for r in rows if r["frame"]!="0")
    print("PASS identical native boom samples. Non-initial cut flags",cuts(early),"->",cuts(current))
with (base/"camera-variable-summary.csv").open("w",newline="",encoding="utf-8") as f:
    csv.writer(f,lineterminator="\n").writerows([header,*out])
for row in [header,*out]:
    print(",".join(map(str,row)))

if (base/"field.csv").is_file():
    scenes=defaultdict(list)
    for x in read("field"):
        scenes[int(x["scene"])].append(x)
    assert set(scenes)==set(range(24))
    fields=["scene","moving_gate","stalls_enabled","frames","stalls","native_max_cm","sight_max_cm","native_p95_cm","sight_p95_cm",
            "native_over_50","sight_over_50","cuts","unsafe","overlap","blocked","path_blocked","max_queries"]
    summary=[]
    for i,rs in sorted(scenes.items()):
        assert [int(x["frame"]) for x in rs]==list(range(len(rs))) and float(rs[-1]["time_s"])==8
        assert int(rs[0]["cut"])==1
        assert all(math.isfinite(float(x[k])) for x in rs for k in x.keys())
        def series(key):
            return [float(r[key]) for r in rs[1:]]
        def perc95(key):
            a=sorted(series(key))
            return a[math.ceil(len(a)*.95)-1]
        problems=[sum(int(x[k]) for x in rs) for k in ("unsafe","overlap","blocked","path_blocked")]
        assert not any(problems),(i,problems)
        stalls=sum(dt>.05 for dt in series("dt_s"))
        assert (not stalls) or i%4>=2
        summary.append([i,i%2,int(i%4>=2),len(rs),stalls,max(series("native_step")),max(series("sight_step")),
                        perc95("native_step"),perc95("sight_step"),sum(t>50 for t in series("native_step")),
                        sum(t>50 for t in series("sight_step")),int(sum(series("cut"))),*problems,int(max(series("queries")))])
    with (base/"field-summary.csv").open("w",newline="",encoding="utf-8") as f:
        csv.writer(f,lineterminator="\n").writerows([fields,*summary])
    print("Field samples",sum(x[3] for x in summary),"long frames",sum(x[4] for x in summary))
    print("Lower peaks",sum(x[5]>x[6] for x in summary),"ties",sum(x[5]==x[6] for x in summary))
    print("Lower P95",sum(x[7]>x[8] for x in summary),"ties",sum(x[7]==x[8] for x in summary))
    print("Steps >50 cm",sum(x[9] for x in summary),sum(x[10] for x in summary),"extra cuts",sum(x[11] for x in summary))
    print("Largest peaks",max(x[5] for x in summary),max(x[6] for x in summary))
    print("Cuts by gate and stalls",[(a,b,sum(x[11] for x in summary if x[1]==a and x[2]==b)) for a in (0,1) for b in (0,1)])

