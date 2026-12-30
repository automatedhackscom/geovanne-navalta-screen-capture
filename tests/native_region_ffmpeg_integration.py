"""Synthetic (not live desktop) regression for the actual native-region output args."""
import json, os, pathlib, subprocess, tempfile
ROOT=pathlib.Path(__file__).resolve().parent
def run(args, **kwargs):
    return subprocess.run(args,check=True,timeout=180,**kwargs)
with tempfile.TemporaryDirectory(prefix="geo_region_") as tmp:
    d=pathlib.Path(tmp)
    bridge=d/("bridge.exe" if os.name=="nt" else "bridge")
    run([os.environ.get("CXX","g++"),"-std=c++20","-O2",str(ROOT/"native_region_ffmpeg_args.cpp"),"-o",str(bridge)])
    raw=d/"masked frames.bgra";mp4=d/"test video.mp4";webm=d/"transparent.webm"
    run([str(bridge),"frames",str(raw),str(mp4),str(webm)])
    assert raw.stat().st_size==102*100*4*30
    def arguments(mode):
        res=run([str(bridge),mode,str(raw),str(mp4),str(webm)],capture_output=True).stdout
        return [os.fsdecode(v) for v in res.split(b"\0") if v]
    run(["ffmpeg",*arguments("mp4")],capture_output=True)
    def metadata(path):
        return json.loads(run(["ffprobe","-v","error","-show_streams","-show_format","-of","json",str(path)],capture_output=True).stdout)
    m=metadata(mp4);v=m["streams"][0]
    assert (v["width"],v["height"],v["codec_name"],int(v["nb_frames"]))==(102,100,"h264",30)
    assert abs(float(m["format"]["duration"])-2)<0.05
    pix=run(["ffmpeg","-v","error","-i",str(mp4),"-frames:v","1","-f","rawvideo","-pix_fmt","rgb24","-"],capture_output=True).stdout
    def pixel(x,y):return tuple(pix[(y*102+x)*3:(y*102+x)*3+3])
    assert pixel(10,10)[1]>240
    assert max(pixel(10,80))<12
    # Exterior sentinel could not leak even though it was bright red.
    # Raw BGRA is the security boundary; lossy chroma subsampling can ring at edges.
    assert max(raw.read_bytes()[2::4])==0
    assert pixel(15,75)[0]<12 and pixel(15,85)[0]<12
    print("PASS actual H.264 encoder, odd-size padding, 30 frames, exact duration, masked exterior sentinel")
    run(["ffmpeg",*arguments("alpha")],capture_output=True)
    m=metadata(webm);v=m["streams"][0]
    assert (v["width"],v["height"],v["codec_name"])==(102,100,"vp9")
    assert v.get("tags",{}).get("alpha_mode")=="1"
    alpha=run(["ffmpeg","-v","error","-c:v","libvpx-vp9","-i",str(webm),"-vf","alphaextract","-frames:v","1","-f","rawvideo","-pix_fmt","gray","-"],capture_output=True).stdout
    assert len(alpha)==102*100 and alpha[10*102+10]>245 and alpha[80*102+10]<5
    assert alpha[99*102+101]<5
    print("PASS actual VP9 WebM transparency, decoded interior/exterior and odd padding alpha")
