"""Summarize the recorded run-to-run variability, or test another local Win64 build."""
import argparse
import csv
import math
import statistics
import subprocess
import tempfile
from collections import defaultdict
from pathlib import Path
from verify import read, verify

root = Path(__file__).resolve().parent.parent
parser = argparse.ArgumentParser()
parser.add_argument("--capture", type=Path, help="Dedicated work directory, creates a new subfolder for each batch")
parser.add_argument("--exe", type=Path, default=root/"Win64"/"ArcLane.exe")
parser.add_argument("--runs", type=int, default=7)
parser.add_argument("--out", type=Path, help="Archive folder for timings.csv and p95.csv")
opt = parser.parse_args()

def capture():
    assert opt.runs >= 3 and opt.exe.is_file()
    opt.capture.mkdir(parents=True,exist_ok=True)
    folder = Path(tempfile.mkdtemp(prefix="Repeat-", dir=opt.capture.resolve()))
    print("Logs and measurements:",folder,flush=True)
    baseline = None
    samples = []
    for run in range(1, opt.runs+1):
        user = folder/str(run)
        user.mkdir()
        log = user/"Check.log"
        subprocess.run([str(opt.exe.resolve()), "-game","-LaneTest","-benchmark","-fps=60",
                        "-unattended","-NullRHI","-RenderOffscreen","-NoSplash","-NoSound",
                        "-NoAnalytics","-NoCrashDialog","-NoVSync",f"-UserDir={user}",f"-abslog={log}"],
                       check=True, timeout=240)
        text = log.read_text(encoding="utf-8-sig")
        assert "ARCLANE_DONE" in text and "ARCLANE_CHECKS assertions=11456 failures=0" in text
        assert "ARCLANE_INPUT failures=0" in text and ": Error:" not in text
        base = user/"Saved"/"ArcLane"/"Test"
        data = verify(base)
        if baseline is None:
            baseline = data
        assert data==baseline, "non-timing measurements changed within the batch"
        for r in read(base,"camera"):
            if r["hz"]=="60":
                for method in ("native","sight"):
                    samples.append((run, method, r["trial"], r["frame"], r[method+"_us"]))
        for r in read(base,"cost"):
            samples.append((run,"edge",r["bodies"],r["iteration"],r["window_us"]))
    dst = opt.out or folder
    dst.mkdir(parents=True,exist_ok=True)
    with (dst/"timings.csv").open("w",encoding="utf-8",newline="") as f:
        w = csv.writer(f,lineterminator="\n")
        w.writerow(["run","method","route_or_bodies","sample","us"])
        w.writerows(samples)
    return dst

def summarize(dst):
    groups = defaultdict(dict)
    for r in read(dst,"timings"):
        key = r["method"],int(r["route_or_bodies"]),int(r["run"])
        i = int(r["sample"])
        us = float(r["us"])
        assert i not in groups[key] and math.isfinite(us) and us>=0
        groups[key][i]=us
    n = max(g[2] for g in groups)
    keys = [(method,i) for i in (2,4,5,6,7,8,9) for method in ("native","sight")]
    keys.extend(("edge",size) for size in (8,32,128))
    assert n>=3 and len(groups)==len(keys)*n
    rows = []
    for method,i in keys:
        size = 512 if method=="edge" else 361
        result = []
        for run in range(1,n+1):
            sample = groups[(method,i,run)]
            assert set(sample)==set(range(size))
            result.append(sorted(sample.values())[math.ceil(size*.95)-1])
        row = [method,i,size]+[f"{x:.3f}" for x in (min(result),statistics.median(result),max(result),*result)]
        print(*row[:6])
        rows.append(row)
    with (dst/"p95.csv").open("w",encoding="utf-8",newline="") as f:
        w = csv.writer(f,lineterminator="\n")
        w.writerow(["method","route_or_bodies","per_run","min","median","max",*(f"run_{r}" for r in range(1,n+1))])
        w.writerows(rows)
    print("Runs",n,"timings",sum(len(g) for g in groups.values()))

if __name__ == "__main__":
    summarize(capture() if opt.capture else opt.out or root/"Results"/"Timing")
