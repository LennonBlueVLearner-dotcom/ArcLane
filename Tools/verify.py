"""Check correctness independent of the processing speed of the machine."""
import csv
from decimal import Decimal
from pathlib import Path
import sys
from collections import Counter

def read(base,name):
    with (base/(name+".csv")).open(encoding="utf-8-sig",newline="") as f:
        yield from csv.DictReader(f)

def verify(base):
    curves=list(read(base,"camera"))
    assert len(curves)==sum(6*f+1 for f in (15,30,60,120))*7
    assert {(int(r["trial"]),int(r["hz"]),int(r["frame"])) for r in curves} == {
        (trial,hz,i) for trial in (2,4,5,6,7,8,9) for hz in (15,30,60,120) for i in range(6*hz+1)}
    assert all(int(r["cut"])==(r["frame"]=="0") for r in curves)
    assert not any(int(r[k]) for r in curves for k in ("blocked","overlap","unsafe"))
    assert all(abs(float(r["native_cm"])-float(r["sight_cm"]))<.05 for r in curves if r["trial"]=="9")
    for key in ["2","4","5","6","7"]:
        rows=[r for r in curves if r["trial"]==key and r["hz"]=="60"]
        peak=lambda name:max(float(r[name]) for r in rows)
        assert peak("sight_step")<50 and peak("sight_step")<peak("native_step"),key
    edges=list(read(base,"edge"))
    assert len(edges)==3025
    assert {(int(r["hz"]),int(r["angle"]),int(r["range"])) for r in edges} == {
        (hz,angle,radius) for hz in (10,15,30,60,120) for angle in range(-60,61) for radius in (36,80,142,181,205)}
    assert all(int(r["expected"])==(int(r["range"]) in (80,142,181)) for r in edges)
    assert all(r["expected"]==r["arc"] and r["unresolved"]=="0" for r in edges)
    assert all(int(r["checks"])>0 for r in edges)
    assert sum(int(r["expected"]) for r in edges)==5*363
    motion=list(read(base,"moving"))
    assert len(motion)==1440 and {r["status"] for r in motion}=={"0","1"}
    assert [int(r["case"]) for r in motion]==list(range(1440))
    assert sum(int(r["status"]) for r in motion)==581
    assert all(0<int(r["checks"])<=256 for r in motion)
    assert all((float(x["ref_t"])>=0)==(x["status"]=="1") for x in motion)
    assert all(abs(float(x["ref_t"])-float(x["arc_t"]))<=.005 for x in motion)
    stats=list(read(base,"cost"))
    assert Counter(int(r["bodies"]) for r in stats)=={8:512,32:512,128:512}
    assert all(float(r["window_us"])>0 and int(r["unresolved"])==0 for r in stats)
    print("PASS",len(curves),"camera poses,",len(edges),"fan cases,",len(motion),"moving targets,",len(stats),"timing windows")
    # Skip the hardware timing columns in comparisons between runs.
    def strip(rows,skip):
        return [{k:v for k,v in row.items() if k not in skip} for row in rows]
    return {"camera":strip(curves,{"native_us","sight_us"}),"edge":edges,"moving":motion,"cost":strip(stats,{"window_us"})}

if __name__=="__main__":
    folders=[Path(s) for s in sys.argv[1:]] or [Path(__file__).resolve().parent.parent/"Results"/"Tests"]
    first=verify(folders[0])
    for other in folders[1:]:
        values=verify(other)
        for name in first:
            mismatches=sum(a!=b for a,b in zip(first[name],values[name]))
            print(name,"different rows (excluding timings)",mismatches)
            # The two distance fields are printed to 5 and 6 decimals. Allow one
            # unit of the coarser distance output across build configurations.
            # Identifiers, decisions, contact times, camera results and costs
            # (except actual wall-clock measurements) still have to agree exactly.
            maxima={}
            for i,(a,b) in enumerate(zip(first[name],values[name])):
                if a==b:
                    continue
                assert a.keys()==b.keys()
                for key in a:
                    if a[key]==b[key]:
                        continue
                    assert name=="moving" and key in {"ref_min_cm","arc_gap_cm"},(name,i,key,a[key],b[key])
                    delta=abs(Decimal(a[key])-Decimal(b[key]))
                    maxima[key]=max(maxima.get(key,Decimal("0")),delta)
                    assert delta<=Decimal("0.00001"),(name,i,key,delta)
            for k,v in maxima.items():
                print("  max absolute difference",k,v,"cm")
