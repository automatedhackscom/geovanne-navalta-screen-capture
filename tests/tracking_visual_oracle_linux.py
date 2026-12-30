"""Optional Linux-only synthetic check through installed OpenCV C runtime.
Mirrors the multi-scale matching/ambiguity calculations; not a compile or execution of face_engine.cpp.
"""
import ctypes as C
import ctypes.util
import glob
import numpy as np
from pathlib import Path

def library(name):
    paths=glob.glob(f"/usr/lib/*/libopencv_{name}.so.*")
    if not paths: raise RuntimeError("OpenCV runtime not available")
    return C.CDLL(paths[0])
core,im=library("core"),library("imgproc")
core.cvCreateMatHeader.argtypes=[C.c_int,C.c_int,C.c_int];core.cvCreateMatHeader.restype=C.c_void_p
core.cvSetData.argtypes=[C.c_void_p,C.c_void_p,C.c_int]
core.cvReleaseMat.argtypes=[C.POINTER(C.c_void_p)]
im.cvMatchTemplate.argtypes=[C.c_void_p,C.c_void_p,C.c_void_p,C.c_int]
im.cvResize.argtypes=[C.c_void_p,C.c_void_p,C.c_int]
def operation(fn,arrays,types,flag):
    # Keep contiguous array buffers alive while OpenCV holds the headers.
    mats=[]
    try:
        for a,t in zip(arrays,types):
            ptr=C.c_void_p(core.cvCreateMatHeader(a.shape[0],a.shape[1],t));mats.append(ptr)
            core.cvSetData(ptr,C.c_void_p(a.ctypes.data),a.strides[0])
        fn(*mats,flag)
    finally:
        for ptr in mats:core.cvReleaseMat(C.byref(ptr))
def resize(a,w,h):
    o=np.empty((h,w,3),np.uint8);operation(im.cvResize,[np.ascontiguousarray(a),o],[16,16],1);return o
def match(a,b):
    h,w=a.shape[:2];th,tw=b.shape[:2];o=np.empty((h-th+1,w-tw+1),np.float32)
    operation(im.cvMatchTemplate,[np.ascontiguousarray(a),np.ascontiguousarray(b),o],[16,16,5],1)
    return o
def pattern(seed):
    patch=np.empty((48,48,3),np.uint8)
    for y in range(48):
        for x in range(48):
            v=x//4+13*(y//4)+seed*997
            v=((v^(v>>16))*0x45d9f3b)&0xffffffff
            v=((v^(v>>16))*0x45d9f3b)&0xffffffff
            c=(v^(v>>16))&255
            patch[y,x]=[(c*7+seed*23)&255,(c*13+seed*61)&255,c]
    return patch
def overlap(a,b):
    return max(0,min(a[0]+a[2],b[0]+b[2])-max(a[0],b[0]))*max(0,min(a[1]+a[3],b[1]+b[3])-max(a[1],b[1]))
def search(image,patch,box,global_search):
    x,y,w,h=box
    if global_search: sx=sy=0;ex=ey=320
    else: sx=max(0,x-w);sy=max(0,y-h);ex=min(320,x+2*w);ey=min(320,y+2*h)
    roi=image[sy:ey,sx:ex];best=second=-1.;winner=None
    for factor in (.75,1,1.25):
        tw,th=max(6,int(w*factor)),max(6,int(h*factor))
        if tw>roi.shape[1] or th>roi.shape[0]:continue
        scores=match(roi,resize(patch,tw,th));py,px=np.unravel_index(np.argmin(scores),scores.shape)
        score=1-float(scores[py,px]);candidate=(px+sx,py+sy,tw,th)
        scores[max(0,py-th//2):min(scores.shape[0],py-th//2+th+1),max(0,px-tw//2):min(scores.shape[1],px-tw//2+tw+1)]=1.
        second=max(second,1-float(scores.min()))
        if score>best:
            if winner and overlap(winner,candidate)<min(winner[2]*winner[3],tw*th)/2:second=max(second,best)
            best,winner=score,candidate
        elif overlap(winner,candidate)<min(winner[2]*winner[3],tw*th)/2:second=max(second,score)
    return (best,winner) if best-second>=(.035 if global_search else .015) else (-1,None)
p1,p2=pattern(1),pattern(2)
def image(a=None,b=None):
    i=np.full((320,320,3),16,np.uint8)
    for p,loc in [(p1,a),(p2,b)]:
        if loc:x,y=loc;i[y:y+48,x:x+48]=p
    return i
for patch,initial,moved,global_pos in [(p1,(30,40),(40,48),(130,120)),(p2,(200,170),(205,180),(40,220))]:
    s,b=search(image((40,48),(205,180)),patch,(*initial,48,48),False)
    assert s>=.8 and b[:2]==moved,(s,b)
    s,b=search(image(),patch,(*moved,48,48),False)
    assert s<.8
    s,b=search(image((130,120),(40,220)),patch,(*moved,48,48),True)
    assert s>=.8 and b[:2]==global_pos,(s,b)
print("PASS actual OpenCV 4.10 C runtime: mirrored synthetic multi-scale appearance movement, loss, global reacquisition (not C++ DLL)")
