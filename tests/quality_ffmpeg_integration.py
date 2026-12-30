"""Portable optional integration test. Requires Python 3, C++20, ffmpeg and ffprobe.
No network dependencies, recorded screen data, or GPU required."""
import hashlib
import pathlib
import subprocess
import tempfile
import os

ROOT=pathlib.Path(__file__).resolve().parent
def call(args, **kw):
    return subprocess.run(args, check=True, timeout=180, **kw)

with tempfile.TemporaryDirectory(prefix="geo_quality_") as folder:
    d=pathlib.Path(folder)
    bridge=d/("quality_bridge.exe" if os.name=="nt" else "quality_bridge")
    call([os.environ.get("CXX","g++"),"-std=c++20","-O2",str(ROOT/"quality_ffmpeg_args.cpp"),"-o",str(bridge)])
    source=d/"original source.mp4"
    call(["ffmpeg","-hide_banner","-v","error","-y","-f","lavfi","-i","testsrc2=s=160x90:r=24:d=2",
          "-f","lavfi","-i","sine=frequency=440:sample_rate=48000:duration=2","-c:v","libx264","-crf","14",
          "-pix_fmt","yuv420p","-c:a","aac","-b:a","192k",str(source)])
    digest=hashlib.sha256(source.read_bytes()).hexdigest()
    def packet_hashes(path):
        return call(["ffprobe","-v","error","-select_streams","a:0","-show_packets","-show_data_hash","sha256","-show_entries","packet=data_hash","-of","csv=p=0",str(path)],capture_output=True).stdout
    audio_hashes=packet_hashes(source)
    assert audio_hashes
    encoders=call(["ffmpeg","-hide_banner","-encoders"],capture_output=True,text=True).stdout
    for codec,name,chroma in [(0,"libx264",0),(0,"libx264",1),(1,"libx265",0),(1,"libx265",1),(2,"libaom-av1",0),(2,"libaom-av1",1)]:
        if name not in encoders:
            print("SKIP unavailable:",name,flush=True);continue
        # 1080p scaling integration on H.264 only; other codecs test at native size.
        scale=1 if codec==0 and chroma==0 else 0
        w,h=(1920,1080) if scale else (160,90)
        dest=d/f"{name}_{chroma}.mp4"
        for probe in (1,0):
            raw=call([str(bridge),"encode",str(codec),str(chroma),"1",str(source),str(dest),str(scale),str(probe)],capture_output=True).stdout
            args=[a.decode() for a in raw.split(b"\0") if a]
            call(["ffmpeg",*args],stdout=subprocess.DEVNULL,stderr=subprocess.PIPE)
        metadata=call(["ffprobe","-v","error","-show_entries","stream=codec_name,codec_type,width,height,r_frame_rate,avg_frame_rate,pix_fmt,nb_frames,duration:format=duration,size","-of","compact=p=1:nk=0",str(dest)],capture_output=True).stdout
        call([str(bridge),"validate",str(codec),str(chroma),str(w),str(h),"1"],input=metadata)
        call([str(bridge),"validate",str(codec),str(chroma),str(w),str(h+2),"0"],input=metadata)
        call(["ffmpeg","-hide_banner","-v","error","-xerror","-i",str(dest),"-map","0:v:0","-map","0:a:0","-f","null","-"])
        assert packet_hashes(dest)==audio_hashes
        assert hashlib.sha256(source.read_bytes()).hexdigest()==digest
        print("PASS",name,"4:4:4" if chroma else "4:2:0",f"{w}x{h}",dest.stat().st_size,"bytes",flush=True)
    silent=d/"silent.mp4"
    call(["ffmpeg","-hide_banner","-v","error","-y","-i",str(source),"-map","0:v:0","-c:v","copy",str(silent)])
    dest=d/"enhanced_silent.mp4"
    raw=call([str(bridge),"encode","0","0","0",str(silent),str(dest),"0","0"],capture_output=True).stdout
    args=[a.decode() for a in raw.split(b"\0") if a]
    call(["ffmpeg",*args],stdout=subprocess.DEVNULL,stderr=subprocess.PIPE)
    metadata=call(["ffprobe","-v","error","-show_entries","stream=codec_name,codec_type,width,height,r_frame_rate,avg_frame_rate,pix_fmt,nb_frames,duration:format=duration,size","-of","compact=p=1:nk=0",str(dest)],capture_output=True).stdout
    call([str(bridge),"validate","0","0","160","90","1","0"],input=metadata)
    call([str(bridge),"validate","0","0","160","90","0","1"],input=metadata)
    failed= subprocess.run(["ffmpeg",*args[:-1],str(d/"missing-directory"/"invalid.mp4")],timeout=30,capture_output=True)
    assert failed.returncode!=0 and silent.exists()
    assert source.exists() and hashlib.sha256(source.read_bytes()).hexdigest()==digest
    print("PASS silent source, wrong audio expectations rejected, failed encode retains source, source SHA-256 unchanged and audio packet hashes preserved.",flush=True)


# Run production capture OUTPUT options with synthetic input in place of Windows-only
# gdigrab/DShow. This tests the command grouping and mux/filter/encoder arguments on Linux.
with tempfile.TemporaryDirectory(prefix="geo_capture_") as folder:
    d=pathlib.Path(folder)
    bridge=d/("bridge.exe" if os.name=="nt" else "bridge")
    call([os.environ.get("CXX","g++"),"-std=c++20","-O2",str(ROOT/"quality_ffmpeg_args.cpp"),"-o",str(bridge)])
    fields="stream=codec_name,codec_type,width,height,r_frame_rate,avg_frame_rate,pix_fmt,nb_frames,duration:format=duration,size"
    def probe(path):
        return call(["ffprobe","-v","error","-show_entries",fields,"-of","compact=p=1:nk=0",str(path)],capture_output=True).stdout
    for audio in (0,1):
        for hints in (0,1):
            dest=d/f"capture-{audio}-{hints}.mp4"
            raw=call([str(bridge),"capture",str(audio),str(dest),str(hints)],capture_output=True).stdout
            args=[a.decode() for a in raw.split(b"\0") if a]
            assert "-thread_queue_size" not in args
            assert args.count("-i")==1+audio
            prior=args[:args.index("-f")]
            last_i=max(i for i,t in enumerate(args) if t=="-i")
            substitute=["-f","lavfi","-i","testsrc2=s=160x90:r=24:d=2"]
            if audio:substitute += ["-f","lavfi","-i","sine=frequency=440:sample_rate=48000:duration=2"]
            call(["ffmpeg",*prior,*substitute,*args[last_i+2:]],capture_output=True)
            call([str(bridge),"validate","0","0","160","90","1",str(audio)],input=probe(dest))
            print("PASS capture output chain synthetic input",audio,hints,flush=True)
    source=d/"capture-1-1.mp4"
    for mode in range(4):
        dest=d/f"custom-{mode}.mp4"
        raw=call([str(bridge),"encode","0","0","1",str(source),str(dest),"4","0","320","240",str(mode)],capture_output=True).stdout
        args=[a.decode() for a in raw.split(b"\0") if a]
        call(["ffmpeg",*args],capture_output=True)
        h=180 if mode==0 else 240
        call([str(bridge),"validate","0","0","320",str(h),"1"],input=probe(dest))
        call(["ffmpeg","-v","error","-xerror","-i",str(dest),"-f","null","-"])
        print("PASS custom",["Fit","Fill","Stretch","Pad"][mode],f"320x{h}",flush=True)
