#pragma once
#include <cstdint>
// Stable C ABI: the recorder remains independent of the optional OpenCV DLL.
// No OpenCV objects or allocated buffers cross the DLL boundary.
struct GeoFaceBox { int x,y,w,h; };
using GeoFaceCreate=void*(*)(const char*,const char*);
using GeoFaceDestroy=void(*)(void*);
using GeoFaceDetect=int(*)(void*,const uint32_t*,int,int,GeoFaceBox*,int);
using GeoFaceSelect=int(*)(void*,int);
using GeoFaceMatch=int(*)(void*,const uint32_t*,int,int);
using GeoFaceError=const char*(*)();
// v1.5.3 extension: fixed-size C ABI, no STL ownership crosses the DLL boundary.
struct GeoTrackConfig {int confidence,similarity,minSize,objectScore,multiAngle,reacquire,adaptive,interval,occlusion,lostMs,maxSide;};
struct GeoTrackResult {GeoFaceBox bounds;int matched,total,confidence,similarity,scanMs,backend;};
using GeoTrackConfigure=int(*)(void*,const GeoTrackConfig*);
using GeoTrackSelect=int(*)(void*,const int*,int);
using GeoTrackObjects=int(*)(void*,const uint32_t*,int,int,const GeoFaceBox*,int);
using GeoTrackMatch=int(*)(void*,const uint32_t*,int,int,int,GeoTrackResult*);
using GeoTrackProfile=int(*)(void*,int,char*,int);
// v1.5.4 uses separate exports so old callers cannot overrun result structs.
struct GeoTrackPerformance {int backend,margin,fps;};
struct GeoTrackWarmup {int selected,cpuMs,openclMs,worstMs,fallbacks;};
struct GeoTrackResult154 {GeoTrackResult base;int inferenceSide,fallbacks,rival;};
using GeoTrackPerformanceConfig=int(*)(void*,const GeoTrackPerformance*);
using GeoTrackWarmupFn=int(*)(void*,GeoTrackWarmup*);
using GeoTrackMatch154=int(*)(void*,const uint32_t*,int,int,int,int64_t,GeoTrackResult154*);
