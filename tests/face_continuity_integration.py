"""Real FFmpeg synthetic test (no face images or actual AI/Windows capture)."""
import os,pathlib,subprocess,tempfile,array,math
r=pathlib.Path(__file__).resolve().parent
def run(args,**kw):return subprocess.run(args,check=True,timeout=120,**kw)
with tempfile.TemporaryDirectory(prefix="geo_continuity_") as td:
    d=pathlib.Path(td);exe=d/("bridge.exe" if os.name=="nt" else "bridge")
    run([os.environ.get("CXX","g++"),"-std=c++20","-O2",str(r/"face_continuity_fixture.cpp"),"-o",str(exe)])
    def bridge(mode,**kw):return run([str(exe),mode,td],**kw)
    def args(mode):return [os.fsdecode(x) for x in bridge(mode,capture_output=True).stdout.split(b"\0") if x]
    def probe(file,mode):
        meta=run(["ffprobe","-v","error","-show_entries","stream=codec_name,codec_type,width,height,avg_frame_rate,pix_fmt,nb_frames,duration:format=duration","-of","compact=p=1:nk=0",str(file)],capture_output=True).stdout
        bridge(mode,input=meta)
    def pcm(file):
        b=run(["ffmpeg","-v","error","-xerror","-i",str(file),"-map","0:a:0","-f","s16le","-ac","1","-ar","48000","-"],capture_output=True).stdout
        return array.array("h",b)
    def power(s,hz,start,end):
        clip=s[int(start*48000):int(end*48000)]
        return abs(sum(v*complex(math.cos(2*math.pi*hz*i/48000),math.sin(2*math.pi*hz*i/48000)) for i,v in enumerate(clip)))
    def verify_sound(file):
        s=pcm(file)
        assert abs(len(s)/48000-5)<.08
        # Missing-face slot 20..34: system tone and microphone tone must remain.
        assert power(s,1000,1.5,2.1)>5*power(s,440,1.5,2.1)
        assert power(s,1500,1.5,2.1)>5*power(s,440,1.5,2.1)
        # Target-present interval resumes without moving target audio in time.
        assert power(s,440,2.5,3.5)>5*power(s,1000,2.5,3.5)
    bridge("wav")
    for mode in ("black","freeze","compact"):
        raw=bridge(mode,capture_output=True).stdout
        frames=40 if mode=="compact" else 75
        assert len(raw)==frames*96*64*4
        run(["ffmpeg",*args("encode")],input=raw,capture_output=True)
        run(["ffmpeg",*args("muxcompact" if mode=="compact" else "muxfull")],capture_output=True)
        file=d/"out.mp4";probe(file,"validate_compact" if mode=="compact" else "validate_full")
        rgb=run(["ffmpeg","-v","error","-xerror","-i",str(file),"-map","0:v:0","-f","rawvideo","-pix_fmt","rgb24","-"],capture_output=True).stdout
        assert len(rgb)==frames*96*64*3
        def center(i):
            off=(i*96*64+32*96+48)*3
            return tuple(rgb[off:off+3])
        if mode=="compact":
            assert center(0)[1]>220 and center(16)[2]>220
            s=pcm(file);assert abs(len(s)/48000-40/15)<.08
            assert power(s,440,.2,1.2)>10*power(s,1000,.2,1.2)
        else:
            assert max(center(0))<15 and center(10)[1]>220 and center(40)[2]>220
            if mode=="black":assert max(center(25))<15 and max(center(65))<15
            else:assert center(25)[1]>220 and center(65)[2]>220
            verify_sound(file)
        print("PASS",mode,"output; exact frame count, decoded colors and audio timing")
    run(["ffmpeg",*args("audio")],capture_output=True)
    file=d/"continuous.m4a";probe(file,"validate_audio");verify_sound(file)
    print("PASS separate full M4A; system + microphone retained during missing face")
