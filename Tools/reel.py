"""Combine two UE fixed-step recordings. ffmpeg must include libass and libx264."""
import argparse
from pathlib import Path
import subprocess
import tempfile

root=Path(__file__).resolve().parent.parent
cli=argparse.ArgumentParser()
cli.add_argument("captures",type=Path,help="Path to Saved/ArcLane with Reel and ReelNative")
cli.add_argument("--ffmpeg",default="ffmpeg")
cli.add_argument("--output",type=Path,default=root/"Results"/"Comparison.mp4")
args=cli.parse_args()
paths=[args.captures.resolve()/k for k in ("ReelNative","Reel")]
for directory in paths:
    for i in range(390):
        p=directory/f"f{i:04d}.png"
        with p.open("rb") as f:
            data=f.read(24)
            assert data[1:4]==b"PNG" and int.from_bytes(data[16:20],"big")==1440 and int.from_bytes(data[20:24],"big")==810,p

subs="""[Script Info]
ScriptType: v4.00+
PlayResX: 1920
PlayResY: 1080
ScaledBorderAndShadow: yes

[V4+ Styles]
Format: Name, Fontname, Fontsize, PrimaryColour, SecondaryColour, OutlineColour, BackColour, Bold, Italic, Underline, StrikeOut, ScaleX, ScaleY, Spacing, Angle, BorderStyle, Outline, Shadow, Alignment, MarginL, MarginR, MarginV, Encoding
Style: Old,Microsoft YaHei,51,&H009FC1FF,&H0000FFFF,&H00100000,&H00000000,-1,0,0,0,100,100,0,0,1,0,0,5,10,10,10,1
Style: New,Microsoft YaHei,51,&H00CBEF7A,&H0000FFFF,&H00100000,&H00000000,-1,0,0,0,100,100,0,0,1,0,0,5,10,10,10,1
Style: Note,Microsoft YaHei,39,&H00DCF1F8,&H0000FFFF,&H00100000,&H00000000,0,0,0,0,100,100,0,0,1,0,0,5,10,10,10,1
Style: Title,Microsoft YaHei,60,&H00EBF8FF,&H0000FFFF,&H00100000,&H00000000,-1,0,0,0,100,100,4,0,1,0,0,5,10,10,10,1

[Events]
Format: Layer, Start, End, Style, Name, MarginL, MarginR, MarginV, Effect, Text
"""
def stamp(f):
    t=round(f/30*100)
    return f"0:00:{t//100:02d}.{t%100:02d}"
def add(a,b,style,x,y,text):
    global subs
    subs+=f"Dialogue: 0,{stamp(a)},{stamp(b)},{style},,0,0,0,,{{\\pos({x},{y})}}{text}\n"
add(0,61,"Title",960,69,"朱廊试剑    /    ARC LANE")
add(0,61,"Note",960,1011,"UE 5.9   ·   第三人称镜头与连续近战判定    /    固定时间步实拍")
for a,b,old,new,note in [
    (61,201,"原生弹簧臂","ArcSight  避障","01    立柱折返     /     观察人物在画面里的大小变化"),
    (201,300,"逐帧刀段检测","ArcEdge  短弧检测","02    采样 15 Hz    ·    五倍慢放     /     观察脚下的命中标记"),
    (300,390,"原生弹簧臂","ArcSight  避障","03    移动门     /     角色静止，门板横穿相机臂")]:
    add(a,b,"Old",480,66,old)
    add(a,b,"New",1440,66,new)
    if a!=201:
        add(a,b,"Note",960,1010,note)
    else:
        add(a,242,"Note",960,1010,note)
        add(242,b,"Note",960,1010,"同一刀    /    左侧命中 1 人，右侧命中 3 人")
vf=("[0:v]crop=952:810:244:0,pad=960:810:0:0:color=0x13232b[L];"
    "[1:v]split=2[full][half];[half]crop=952:810:244:0,pad=960:810:8:0:color=0x13232b[R];"
    "[L][R]hstack=inputs=2[duo];[full]crop=1440:608:0:101,scale=1920:810[hero];"
    "[duo][hero]overlay=enable='lt(n,62)',pad=1920:1080:0:135:color=0x13232b,ass=lane.ass,format=yuv420p[out]")
cmd=[args.ffmpeg,"-v","warning","-y"]
for folder in paths:
    cmd+=["-framerate","30","-i",str(folder/"f%04d.png")]
out=args.output.resolve()
out.parent.mkdir(parents=True,exist_ok=True)
with tempfile.TemporaryDirectory() as d:
    (Path(d)/"lane.ass").write_text(subs,encoding="utf-8-sig")
    subprocess.run(cmd+["-filter_complex",vf,"-map","[out]","-an","-frames:v","390","-c:v","libx264","-threads","4","-preset","fast","-crf","17","-movflags","+faststart",str(out)],cwd=d,check=True)
print(out,out.stat().st_size)
