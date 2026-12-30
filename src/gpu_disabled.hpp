#pragma once
#include "freehand.hpp"
#include "core.hpp"
#include <windows.h>
#include <filesystem>
// Optional build recovery for older/missing D3D11/MF SDK headers. The regular
// build uses gpu_region.hpp + gpu_mf.hpp; this is explicitly CPU pixel capture
// with FFmpeg hardware encoding still available (no false GPU surface claim).
namespace geo::region {
class GpuRegion {
public:
    GpuRegion(){throw std::runtime_error("GPU surface support disabled by safe streaming build; using GDI + FFmpeg.");}
    bool supports(Rect)const{return false;}
    void configure(Rect,const std::vector<uint8_t>&,uint32_t,LARGE_INTEGER,bool){throw std::runtime_error("GPU surface disabled.");}
    void bootstrap(const std::vector<uint32_t>&){throw std::runtime_error("GPU surface disabled.");}
    bool acquire(){return false;}
    void read(std::vector<uint32_t>&){throw std::runtime_error("GPU surface disabled.");}
};
class MfSurfaceWriter {
public:
    MfSurfaceWriter(GpuRegion&,const CaptureConfig&,const std::filesystem::path&){throw std::runtime_error("Native GPU writer disabled.");}
    void write(int){throw std::runtime_error("Native GPU writer disabled.");}
    void finish(){}
};
}
