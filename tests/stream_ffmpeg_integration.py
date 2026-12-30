"""Actual FFmpeg pipe encoding: no temporary raw video. Synthetic, not Windows GPU."""
import json, os, pathlib, subprocess, tempfile
R=pathlib.Path(__file__).resolve().parent
def run(args,**kw):
    return subprocess.run(args,check=True,timeout=120,**kw)
with tempfile.TemporaryDirectory(prefix="geo_stream_") as tmp:
    p=pathlib.Path(tmp); exe=p/("bridge.exe" if os.name=="nt" else "bridge")
    run([os.environ.get("CXX","g++"),"-std=c++20","-O2",str(R/"stream_ffmpeg_args.cpp"),"-o",str(exe)])
    mp4=p/"stream.mp4"; mask=p/"mask.pgm"
    args=lambda *v:[os.fsdecode(x) for x in run([str(exe),*map(str,v)],capture_output=True).stdout.split(b"\0") if x]
    w,h=102,100
    matte=bytearray(w*h)
    frame=bytearray(w*h*4)
    # Concave shape + transparent right and bottom pad. Exterior sentinel is never sent.
    for y in range(h-1):
        for x in range(w-1):
            if x<70 and y<55 or x<40 and y<75:
                i=y*w+x;matte[i]=255;frame[4*i:4*i+4]=bytes((0,255,0,255))
    ff=subprocess.Popen(["ffmpeg",*args("stream",mp4,"unused")],stdin=subprocess.PIPE,stdout=subprocess.DEVNULL,stderr=subprocess.PIPE)
    try:
        for i in range(30):ff.stdin.write(frame)
        ff.stdin.close()
        assert ff.wait(timeout=30)==0,ff.stderr.read().decode()
    finally:
        if ff.poll() is None:ff.kill();ff.wait()
        ff.stderr.close()
    meta=lambda path:json.loads(run(["ffprobe","-v","error","-show_streams","-show_format","-of","json",str(path)],capture_output=True).stdout)
    m=meta(mp4);v=m["streams"][0]
    assert (v["codec_name"],v["width"],v["height"],int(v["nb_frames"]))==("h264",w,h,30)
    assert abs(float(m["format"]["duration"])-2)<0.05
    video=run(["ffmpeg","-v","error","-i",str(mp4),"-frames:v","1","-pix_fmt","rgb24","-f","rawvideo","-"],capture_output=True).stdout
    px=lambda x,y:tuple(video[3*(y*w+x):3*(y*w+x)+3])
    assert px(10,10)[1]>240 and max(px(90,90))<10
    mask.write_bytes(f"P5\n{w} {h}\n255\n".encode()+matte)
    run(["ffmpeg",*args("alpha",mask,mp4)],capture_output=True)
    webm=pathlib.Path(str(mp4)+".webm")
    av=meta(webm)["streams"][0]
    assert av["codec_name"]=="vp9" and av["tags"]["alpha_mode"]=="1"
    opacity=run(["ffmpeg","-v","error","-c:v","libvpx-vp9","-i",str(webm),"-vf","alphaextract","-frames:v","1","-pix_fmt","gray","-f","rawvideo","-"],capture_output=True).stdout
    assert opacity[10*w+10]>245 and opacity[90*w+90]<10 and opacity[-1]<10
    assert not list(p.glob("*.bgra"))
    print("PASS direct pipe MP4, 30 frames, exact duration, exterior pixels, static-mask alpha WebM, zero raw files")

    ten=p/"ten seconds.mp4"
    pixels=bytes((0,140,220,255))*(800*600)
    ff=subprocess.Popen(["ffmpeg",*args("ten",ten,"unused")],stdin=subprocess.PIPE,stdout=subprocess.DEVNULL,stderr=subprocess.PIPE)
    try:
        for i in range(300):ff.stdin.write(pixels)
        ff.stdin.close();assert ff.wait(timeout=60)==0,ff.stderr.read().decode()
    finally:
        if ff.poll() is None:ff.kill();ff.wait()
        ff.stderr.close()
    m=meta(ten);v=m["streams"][0]
    assert (v["codec_name"],v["width"],v["height"],int(v["nb_frames"]))==("h264",800,600,300)
    assert abs(float(m["format"]["duration"])-10)<0.05
    assert not list(p.glob("*.bgra"))
    print(f"PASS 800x600, 30 FPS, 10-second live pipe simulation: 300 frames, compressed MP4 {ten.stat().st_size} bytes, zero raw disk spool")

    # Encode an actual production brush-model fixture with open disconnected
    # strokes, eraser, and transparent even padding. No raw file is written.
    fixture=p/("brush.exe" if os.name=="nt" else "brush")
    run([os.environ.get("CXX","g++"),"-std=c++20","-O2",str(R/"brush_ffmpeg_fixture.cpp"),"-o",str(fixture)])
    data=run([str(fixture)],capture_output=True).stdout
    assert len(data)==w*h*5
    matte,frame=data[:w*h],data[w*h:]
    assert matte[10*w+10]==255 and matte[90*w+90]==255
    assert matte[15*w+25]==0 and matte[50*w+50]==0 and matte[-1]==0
    brush=p/"brush.mp4"
    ff=subprocess.Popen(["ffmpeg",*args("stream",brush,"unused")],stdin=subprocess.PIPE,stdout=subprocess.DEVNULL,stderr=subprocess.PIPE)
    try:
        for _ in range(30):ff.stdin.write(frame)
        ff.stdin.close();assert ff.wait(timeout=30)==0,ff.stderr.read().decode()
    finally:
        if ff.poll() is None:ff.kill();ff.wait()
        ff.stderr.close()
    assert int(meta(brush)["streams"][0]["nb_frames"])==30
    video=run(["ffmpeg","-v","error","-i",str(brush),"-frames:v","1","-pix_fmt","rgb24","-f","rawvideo","-"],capture_output=True).stdout
    pixel=lambda x,y:tuple(video[3*(y*w+x):3*(y*w+x)+3])
    assert pixel(10,10)[1]>230 and pixel(90,90)[1]>230
    assert max(pixel(50,50))<12 and max(pixel(25,15))<20
    mask.write_bytes(f"P5\n{w} {h}\n255\n".encode()+matte)
    run(["ffmpeg",*args("alpha",mask,brush)],capture_output=True)
    alpha=run(["ffmpeg","-v","error","-c:v","libvpx-vp9","-i",str(brush)+".webm","-vf","alphaextract","-frames:v","1","-pix_fmt","gray","-f","rawvideo","-"],capture_output=True).stdout
    assert alpha[10*w+10]>245 and alpha[90*w+90]>245
    assert alpha[15*w+25]<10 and alpha[50*w+50]<10 and alpha[-1]<10
    assert not list(p.glob("*.bgra"))
    print("PASS actual C++ Smart Brush mask -> H.264 MP4 + VP9 alpha, disconnected strokes, erased hole, outside sentinel removed, zero raw spool")

    # v1.4.0 regression for the user's two circular selections: generate
    # the actual auto-filled brush mask, encode the normal MP4, then run
    # the unchanged production quality-enhancement argument chain.
    filled=p/("interior.exe" if os.name=="nt" else "interior")
    run([os.environ.get("CXX","g++"),"-std=c++20","-O2",str(R/"interior_ffmpeg_fixture.cpp"),"-o",str(filled)])
    data=run([str(filled)],capture_output=True).stdout
    cw,ch=298,118
    assert len(data)==cw*ch*5
    matte,frame=data[:cw*ch],data[cw*ch:]
    for x,y in [(58,58),(238,58),(58,30),(238,85)]:
        assert matte[y*cw+x]==255
    for x,y in [(148,58),(0,0),(100,0),(297,117)]:
        assert matte[y*cw+x]==0
    circles=p/"circles.mp4"
    ff=subprocess.Popen(["ffmpeg",*args("circles",circles,"unused")],stdin=subprocess.PIPE,stdout=subprocess.DEVNULL,stderr=subprocess.PIPE)
    try:
        for _ in range(30):ff.stdin.write(frame)
        ff.stdin.close();assert ff.wait(timeout=30)==0,ff.stderr.read().decode()
    finally:
        if ff.poll() is None:ff.kill();ff.wait()
        ff.stderr.close()
    enhanced=p/"circles.enhanced.mp4"
    run(["ffmpeg",*args("circles-enhance",circles,enhanced)],capture_output=True)
    for path in (circles,enhanced):
        v=meta(path)["streams"][0];assert (v["codec_name"],v["width"],v["height"],int(v["nb_frames"]))==("h264",cw,ch,30)
        video=run(["ffmpeg","-v","error","-i",str(path),"-frames:v","1","-pix_fmt","rgb24","-f","rawvideo","-"],capture_output=True).stdout
        def color(x,y):return tuple(video[3*(y*cw+x):3*(y*cw+x)+3])
        for x,y in [(58,58),(58,30)]:assert color(x,y)[1]>220 and color(x,y)[0]<30
        for x,y in [(238,58),(238,85)]:assert color(x,y)[1]>220 and color(x,y)[2]>220
        for x,y in [(148,58),(0,0),(100,0),(297,117)]:assert max(color(x,y))<15
    assert not list(p.glob("*.bgra"))
    print("PASS two filled circular interiors in actual H.264 MP4 and enhanced MP4; black gap/exterior, original colors, exactly 30 frames, zero raw spool")
