"""Recompute the published summary from the four CSVs written by -LaneTest."""
import csv
from collections import defaultdict
import math
from pathlib import Path
import sys

NAMES = {2:"立柱折返", 4:"移动门", 5:"横穿立柱", 6:"矮墙", 7:"原地转向", 8:"连续墙面", 9:"空场"}
ROOT = Path(__file__).resolve().parent.parent
base = Path(sys.argv[1]) if len(sys.argv)>1 else ROOT/"Saved"/"ArcLane"/"Test"

def rows(name):
    with (base/(name+".csv")).open(encoding="utf-8-sig", newline="") as f:
        for r in csv.DictReader(f):
            row = {k:float(v) for k,v in r.items()}
            assert all(math.isfinite(v) for v in row.values())
            yield row

def pct(xs, p):
    values = sorted(xs)
    return values[math.ceil(p*len(values))-1]

def group(seq, *keys):
    dst=defaultdict(list)
    for r in seq:
        dst[tuple(int(r[k]) for k in keys)].append(r)
    return dst

def camera():
    data = group(rows("camera"), "hz","trial")
    assert len(data)==28
    out=["hz,trial,n,native_min_cm,sight_min_cm,native_max_step,sight_max_step,native_jumps,sight_jumps,native_travel,sight_travel,offset_max_step,side_changes,cuts,unsafe,max_queries,native_us_p95,sight_us_p50,sight_us_p95"]
    for (hz,trial),seq in sorted(data.items()):
        assert len(seq)==hz*6+1 and all(x["frame"]==i for i,x in enumerate(seq))
        assert max(r["sight_cm"] for r in seq)<430.01
        assert max(r["queries"] for r in seq)<=54
        def col(k):return [r[k] for r in seq[1:]]
        def peak(k):return max(col(k))
        def path(k):return sum(col(k))
        def angular(a,b):return math.hypot(a["yaw_offset"]-b["yaw_offset"],a["pitch_offset"]-b["pitch_offset"])
        directions=[math.copysign(1,x) for x in col("yaw_offset") if abs(x)>1.]
        flips=sum(x!=y for x,y in zip(directions,directions[1:]))
        unsafe=sum(sum(r[k] for k in ("overlap","blocked","unsafe")) for r in seq)
        line=[hz,trial,len(seq),min(col("native_cm")),min(col("sight_cm")),peak("native_step"),peak("sight_step"),
            sum(x>50 for x in col("native_step")),sum(x>50 for x in col("sight_step")),path("native_step"),path("sight_step"),
            max(angular(a,b) for a,b in zip(seq,seq[1:])),flips,int(path("cut")),int(unsafe),int(peak("queries")),
            pct(col("native_us"),.95),pct(col("sight_us"),.5),pct(col("sight_us"),.95)]
        out.append(",".join(str(round(v,3)) for v in line))
    return out

def edge():
    data=group(rows("edge"),"hz")
    assert len(data)==5
    out=["hz,method,tp,fn,fp,tn,unresolved"]
    for (hz,),seq in sorted(data.items()):
        assert len(seq)==605 and len(set((r["angle"],r["range"]) for r in seq))==605
        for k in ("pose","chords","arc"):
            counts=[0]*4
            for r in seq:
                expected=60-9<=r["range"]<=182+9
                assert bool(r["expected"])==expected
                counts[(0 if expected else 2)+(0 if r[k] else 1)]+=1
            out.append(",".join(map(str,[hz,k,*counts,int(sum(r["unresolved"] for r in seq)) if k=="arc" else 0])))
    return out

def moving():
    seq=list(rows("moving"))
    assert len(seq) in (960,1440)
    paired=[r for r in seq if r["ref_t"]>=0 and r["status"]==1]
    near=[r for r in seq if r["ref_t"]<0 and r["status"]==1]
    outside=sum(r["ref_min_cm"]>.11 for r in near)
    delta=[abs(r["ref_t"]-r["arc_t"]) for r in paired]
    unresolved=sum(r["status"]>1 for r in seq)
    misses=sum(r["ref_t"]>=0 and r["status"]!=1 for r in seq)
    return ["n,hits,misses,extra,outside_margin,unresolved,p95_fraction_error,max_fraction_error,max_checks",
        f"{len(seq)},{len(paired)},{misses},{len(near)},{outside},{unresolved},{pct(delta,.95):.6f},{max(delta):.6f},{max(r['checks'] for r in seq):g}"]

def cost():
    sets=group(rows("cost"),"bodies")
    out=["bodies,n,contacts,p50_us,p95_us,p99_us,unresolved"]
    for (n,),seq in sorted(sets.items()):
        assert len(seq)==512
        times=[r["window_us"] for r in seq]
        out.append(f"{n},{len(seq)},{seq[0]['contacts']:g},{pct(times,.5):.3f},{pct(times,.95):.3f},{pct(times,.99):.3f},{sum(r['unresolved'] for r in seq):g}")
    return out

def main():
    for part in (camera,edge,moving,cost):
        lines=part()
        print(part.__name__)
        print("\n".join(line for line in lines if part!=camera or line.startswith(("hz","60,"))))
        dst=base/(part.__name__+"-summary.csv")
        dst.write_text("\n".join(lines)+"\n",encoding="utf-8")

if __name__=="__main__":
    main()
