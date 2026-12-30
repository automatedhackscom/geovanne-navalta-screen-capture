"""Synthetic presence decisions + production timeline and FFmpeg args.
Does NOT test actual AI or Windows desktop capture."""
import json, os, pathlib, subprocess, tempfile
r=pathlib.Path(__file__).resolve().parent
def run(args,**kw):return subprocess.run(args,check=True,timeout=120,**kw)
with tempfile.TemporaryDirectory(prefix="geo_face_") as td:
    d=pathlib.Path(td); exe=d/("bridge.exe" if os.name=="nt" else "bridge")
    run([os.environ.get("CXX","g++"),"-std=c++20","-O2",str(r/"face_ffmpeg_fixture.cpp"),"-o",str(exe)])
    def args(mode):return [os.fsdecode(v) for v in run([str(exe),mode,td],capture_output=True).stdout.split(b"\0") if v]
    run([str(exe),"wav",td])
    # Source 75 slots/5s. Only slots 0..14 and 30..59 contain the target.
    # Using production stream args, do not send any absent frame.
    raw=b"".join(bytes((0,255,0,255) if i<15 else (255,0,0,255))*96*64 for i in range(45))
    run(["ffmpeg",*args("encode")],input=raw,capture_output=True)
    run(["ffmpeg",*args("mux")],capture_output=True)
    out=d/"out.mp4"
    meta=run(["ffprobe","-v","error","-show_entries","stream=codec_name,codec_type,width,height,avg_frame_rate,pix_fmt,nb_frames,duration:format=duration","-of","compact=p=1:nk=0",str(out)],capture_output=True).stdout
    run([str(exe),"validate",td],input=meta)
    run(["ffmpeg","-v","error","-xerror","-i",str(out),"-map","0:v:0","-map","0:a:0","-f","null","-"],capture_output=True)
    pcm=run(["ffmpeg","-v","error","-i",str(out),"-vn","-f","s16le","-ac","1","-ar","48000","-"],capture_output=True).stdout
    import array, math
    s=array.array("h",pcm)[4800:43200]
    def power(hz):
        return abs(sum(v*complex(math.cos(2*math.pi*hz*i/48000),math.sin(2*math.pi*hz*i/48000)) for i,v in enumerate(s)))
    assert power(440)>10*power(1000),"Unexpected absent audio tone"
    print("PASS 75 source slots -> 45 encoded frames, H.264 + AAC, 3 seconds; absent audio excluded; full decode")
