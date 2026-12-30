#pragma once
#include "gpu_region.hpp"
#include "core.hpp"
#include <d3d10.h>
#include <mfapi.h>
#include <mfidl.h>
#include <mfreadwrite.h>
#include <mftransform.h>
#include <filesystem>
namespace geo::region {
// Native D3D11 surface-to-MP4 candidate. The installed FFmpeg build is a static
// executable and cannot accept our private texture handles. Media Foundation
// is an independent, runtime-gated path; hardware support is requested, not
// claimed solely from successful MP4 creation. CRF/444 settings instead use QSV
// pipe fallback to preserve the selected recording quality.
#ifdef __IMFTrackedSample_INTERFACE_DEFINED__
class SurfaceSlotCallback final: public IMFAsyncCallback {
    LONG refs_=1;HANDLE slots_=nullptr;
public:
    SurfaceSlotCallback(){slots_=CreateSemaphoreW(nullptr,12,12,nullptr);if(!slots_)throw std::runtime_error("Cannot allocate MF surface slots.");}
    ~SurfaceSlotCallback(){if(slots_)CloseHandle(slots_);}
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID id,void** out) override{
        if(!out)return E_POINTER;*out=nullptr;
        if(IsEqualGUID(id,__uuidof(IMFAsyncCallback))||IsEqualGUID(id,IID_IUnknown)){*out=static_cast<IMFAsyncCallback*>(this);AddRef();return S_OK;}
        return E_NOINTERFACE;
    }
    ULONG STDMETHODCALLTYPE AddRef() override{return ULONG(InterlockedIncrement(&refs_));}
    ULONG STDMETHODCALLTYPE Release() override{auto n=InterlockedDecrement(&refs_);if(!n)delete this;return ULONG(n);}
    HRESULT STDMETHODCALLTYPE GetParameters(DWORD*,DWORD*) override{return E_NOTIMPL;}
    HRESULT STDMETHODCALLTYPE Invoke(IMFAsyncResult*) override{releaseSlot();return S_OK;}
    void takeSlot(){if(WaitForSingleObject(slots_,2000)!=WAIT_OBJECT_0)throw std::runtime_error("Native GPU encoder surface queue did not drain.");}
    void releaseSlot(){ReleaseSemaphore(slots_,1,nullptr);}
};
#endif
class MfSurfaceWriter {
    GpuRegion& gpu_;
    Com<IMFDXGIDeviceManager> manager_;Com<IMFSinkWriter> writer_;
    Com<ID3D11VideoDevice> vd_;Com<ID3D11VideoContext> vc_;
    Com<ID3D11VideoProcessorEnumerator> enumerator_;Com<ID3D11VideoProcessor> processor_;
    DWORD stream_=0;int w_=0,h_=0,fps_=0;bool started_=false,finalized_=false,mfStarted_=false;
    bool hardwareD3dAware_=false;
    HRESULT comHr_=E_FAIL;
#ifdef __IMFTrackedSample_INTERFACE_DEFINED__
    SurfaceSlotCallback* slots_=nullptr;
#endif
    void setup(GpuRegion& gpu,const CaptureConfig& cfg,const std::filesystem::path& path){
#ifdef __IMFTrackedSample_INTERFACE_DEFINED__
        slots_=new SurfaceSlotCallback();
#else
        throw std::runtime_error("This SDK lacks tracked MF samples; bounded native GPU encoder disabled.");
#endif
        comHr_=CoInitializeEx(nullptr,COINIT_MULTITHREADED);
        gpuCheck(comHr_,"Media Foundation COM initialization");
        gpuCheck(MFStartup(MF_VERSION,MFSTARTUP_FULL),"Media Foundation startup");mfStarted_=true;
        MFT_REGISTER_TYPE_INFO input{MFMediaType_Video,MFVideoFormat_NV12},output{MFMediaType_Video,MFVideoFormat_H264};
        IMFActivate** available=nullptr;UINT32 count=0;
        HRESULT e=MFTEnumEx(MFT_CATEGORY_VIDEO_ENCODER,MFT_ENUM_FLAG_HARDWARE|MFT_ENUM_FLAG_SORTANDFILTER,&input,&output,&available,&count);
        std::vector<GUID> hardwareIds;
        if(available){for(UINT32 i=0;i<count;++i){GUID id{};if(SUCCEEDED(available[i]->GetGUID(MFT_TRANSFORM_CLSID_Attribute,&id)))hardwareIds.push_back(id);available[i]->Release();}CoTaskMemFree(available);}
        gpuCheck(e,"Enumerate hardware H.264 encoders");if(!count)throw std::runtime_error("Native hardware H.264 MFT not available.");
        Com<ID3D10Multithread> mt;
        if(SUCCEEDED(gpu.device()->QueryInterface(__uuidof(ID3D10Multithread),reinterpret_cast<void**>(mt.put()))))mt->SetMultithreadProtected(TRUE);
        else throw std::runtime_error("D3D11 multithread protection not available.");
        gpuCheck(gpu.device()->QueryInterface(__uuidof(ID3D11VideoDevice),reinterpret_cast<void**>(vd_.put())),"D3D11 video device");
        gpuCheck(gpu.context()->QueryInterface(__uuidof(ID3D11VideoContext),reinterpret_cast<void**>(vc_.put())),"D3D11 video context");
        const auto [ow,oh]=targetSize(cfg);w_=ow;h_=oh;fps_=cfg.fps;
        D3D11_VIDEO_PROCESSOR_CONTENT_DESC vp{};vp.InputFrameFormat=D3D11_VIDEO_FRAME_FORMAT_PROGRESSIVE;
        vp.InputFrameRate.Numerator=vp.OutputFrameRate.Numerator=fps_;vp.InputFrameRate.Denominator=vp.OutputFrameRate.Denominator=1;
        vp.InputWidth=gpu.width();vp.InputHeight=gpu.height();vp.OutputWidth=w_;vp.OutputHeight=h_;vp.Usage=D3D11_VIDEO_USAGE_PLAYBACK_NORMAL;
        gpuCheck(vd_->CreateVideoProcessorEnumerator(&vp,enumerator_.put()),"D3D11 video processor capability");
        UINT flags=0;gpuCheck(enumerator_->CheckVideoProcessorFormat(DXGI_FORMAT_B8G8R8A8_UNORM,&flags),"D3D11 BGRA processor format");
        if(!(flags&D3D11_VIDEO_PROCESSOR_FORMAT_SUPPORT_INPUT))throw std::runtime_error("D3D11 processor cannot consume BGRA.");
        gpuCheck(enumerator_->CheckVideoProcessorFormat(DXGI_FORMAT_NV12,&flags),"D3D11 NV12 processor format");
        if(!(flags&D3D11_VIDEO_PROCESSOR_FORMAT_SUPPORT_OUTPUT))throw std::runtime_error("D3D11 processor cannot produce NV12.");
        gpuCheck(vd_->CreateVideoProcessor(enumerator_.get(),0,processor_.put()),"D3D11 NV12 converter");
        RECT src{0,0,gpu.width(),gpu.height()},dst{0,0,w_,h_};
        vc_->VideoProcessorSetStreamFrameFormat(processor_.get(),0,D3D11_VIDEO_FRAME_FORMAT_PROGRESSIVE);
        vc_->VideoProcessorSetStreamSourceRect(processor_.get(),0,TRUE,&src);
        vc_->VideoProcessorSetStreamDestRect(processor_.get(),0,TRUE,&dst);
        vc_->VideoProcessorSetOutputTargetRect(processor_.get(),TRUE,&dst);
        UINT token=0;gpuCheck(MFCreateDXGIDeviceManager(&token,manager_.put()),"MF DXGI device manager");
        gpuCheck(manager_->ResetDevice(gpu.device(),token),"MF bind Intel D3D11 device");
        Com<IMFAttributes> attrs;gpuCheck(MFCreateAttributes(attrs.put(),4),"MF sink attributes");
        gpuCheck(attrs->SetUINT32(MF_READWRITE_ENABLE_HARDWARE_TRANSFORMS,TRUE),"MF request hardware encoder");
        gpuCheck(attrs->SetUnknown(MF_SINK_WRITER_D3D_MANAGER,manager_.get()),"MF share D3D11 device");
        gpuCheck(attrs->SetUINT32(MF_LOW_LATENCY,TRUE),"MF low latency");
        // Keep default sink-writer throttling. Do not set disable-converters
        // alongside enable-hardware-transforms (explicitly discouraged by MS).
        gpuCheck(MFCreateSinkWriterFromURL(path.c_str(),nullptr,attrs.get(),writer_.put()),"MF MP4 sink");
        Com<IMFMediaType> out,in;
        gpuCheck(MFCreateMediaType(out.put()),"MF output media type");
        gpuCheck(out->SetGUID(MF_MT_MAJOR_TYPE,MFMediaType_Video),"MF output video");
        gpuCheck(out->SetGUID(MF_MT_SUBTYPE,MFVideoFormat_H264),"MF output H264");
        gpuCheck(out->SetUINT32(MF_MT_AVG_BITRATE,UINT32(cfg.kbps)*1000),"MF output bitrate");
        gpuCheck(out->SetUINT32(MF_MT_INTERLACE_MODE,MFVideoInterlace_Progressive),"MF output progressive");
        gpuCheck(MFSetAttributeSize(out.get(),MF_MT_FRAME_SIZE,w_,h_),"MF output dimensions");
        gpuCheck(MFSetAttributeRatio(out.get(),MF_MT_FRAME_RATE,fps_,1),"MF output FPS");
        gpuCheck(MFSetAttributeRatio(out.get(),MF_MT_PIXEL_ASPECT_RATIO,1,1),"MF output SAR");
        gpuCheck(writer_->AddStream(out.get(),&stream_),"MF H264 stream");
        gpuCheck(MFCreateMediaType(in.put()),"MF input media type");
        gpuCheck(in->SetGUID(MF_MT_MAJOR_TYPE,MFMediaType_Video),"MF input video");
        gpuCheck(in->SetGUID(MF_MT_SUBTYPE,MFVideoFormat_NV12),"MF input NV12");
        gpuCheck(in->SetUINT32(MF_MT_INTERLACE_MODE,MFVideoInterlace_Progressive),"MF input progressive");
        gpuCheck(MFSetAttributeSize(in.get(),MF_MT_FRAME_SIZE,w_,h_),"MF input dimensions");
        gpuCheck(MFSetAttributeRatio(in.get(),MF_MT_FRAME_RATE,fps_,1),"MF input FPS");
        gpuCheck(MFSetAttributeRatio(in.get(),MF_MT_PIXEL_ASPECT_RATIO,1,1),"MF input SAR");
        gpuCheck(writer_->SetInputMediaType(stream_,in.get(),nullptr),"MF select NV12 GPU input");
        gpuCheck(writer_->BeginWriting(),"MF begin MP4");
        started_=true;
        // A successful sink writer alone is not proof of hardware. Require the
        // actual encoder transform to report D3D11 awareness and to match an
        // enumerated hardware encoder registration. Otherwise fall back BEFORE
        // sending captured samples. Older runtimes may conservatively fall back.
        #ifdef __IMFSinkWriterEx_INTERFACE_DEFINED__
        Com<IMFSinkWriterEx> extended;
        if(SUCCEEDED(writer_.as(extended))){
            for(DWORD i=0;i<16;++i){
                GUID category{};Com<IMFTransform> transform;
                if(FAILED(extended->GetTransformForStream(stream_,i,&category,transform.put())))break;
                if(!IsEqualGUID(category,MFT_CATEGORY_VIDEO_ENCODER))continue;
                Com<IMFAttributes> a;UINT32 aware=0;GUID id{};
                if(SUCCEEDED(transform->GetAttributes(a.put()))&&
                    SUCCEEDED(a->GetUINT32(MF_SA_D3D11_AWARE,&aware))&&aware&&
                    SUCCEEDED(a->GetGUID(MFT_TRANSFORM_CLSID_Attribute,&id))){
                    for(const auto& hw:hardwareIds)if(IsEqualGUID(id,hw)){hardwareD3dAware_=true;break;}
                }
            }
        }
        #endif
        if(!hardwareD3dAware_)throw std::runtime_error("Native MF hardware encoder identity/D3D11 awareness unconfirmed.");
    }
    void release(){
        writer_.reset();manager_.reset();processor_.reset();enumerator_.reset();vc_.reset();vd_.reset();
#ifdef __IMFTrackedSample_INTERFACE_DEFINED__
        if(slots_){slots_->Release();slots_=nullptr;}
#endif
        if(mfStarted_){MFShutdown();mfStarted_=false;}
        if(SUCCEEDED(comHr_)){CoUninitialize();comHr_=E_FAIL;}
    }
public:
    MfSurfaceWriter(GpuRegion& gpu,const CaptureConfig& cfg,const std::filesystem::path& path):gpu_(gpu){
        try{setup(gpu,cfg,path);}catch(...){release();throw;}
    }
    ~MfSurfaceWriter(){release();}
    MfSurfaceWriter(const MfSurfaceWriter&)=delete;MfSurfaceWriter& operator=(const MfSurfaceWriter&)=delete;
    void write(int slot){
#ifdef __IMFTrackedSample_INTERFACE_DEFINED__
        slots_->takeSlot();
        struct SlotGuard{SurfaceSlotCallback* cb;bool transferred=false;~SlotGuard(){if(!transferred)cb->releaseSlot();}} slotGuard{slots_};
        // Each sample gets its own NV12 surface. Sink Writer retains ownership
        // until the sample is consumed; no unsafe reuse of in-flight texture.
        D3D11_TEXTURE2D_DESC td{};td.Width=w_;td.Height=h_;td.MipLevels=1;td.ArraySize=1;
        td.Format=DXGI_FORMAT_NV12;td.SampleDesc.Count=1;td.Usage=D3D11_USAGE_DEFAULT;td.BindFlags=D3D11_BIND_RENDER_TARGET;
        Com<ID3D11Texture2D> nv12;gpuCheck(gpu_.device()->CreateTexture2D(&td,nullptr,nv12.put()),"MF NV12 surface");
        D3D11_VIDEO_PROCESSOR_INPUT_VIEW_DESC iv{};iv.ViewDimension=D3D11_VPIV_DIMENSION_TEXTURE2D;
        D3D11_VIDEO_PROCESSOR_OUTPUT_VIEW_DESC ov{};ov.ViewDimension=D3D11_VPOV_DIMENSION_TEXTURE2D;
        Com<ID3D11VideoProcessorInputView> input;Com<ID3D11VideoProcessorOutputView> output;
        gpuCheck(vd_->CreateVideoProcessorInputView(gpu_.masked(),enumerator_.get(),&iv,input.put()),"MF BGRA input view");
        gpuCheck(vd_->CreateVideoProcessorOutputView(nv12.get(),enumerator_.get(),&ov,output.put()),"MF NV12 output view");
        D3D11_VIDEO_PROCESSOR_STREAM stream{};stream.Enable=TRUE;stream.pInputSurface=input.get();
        gpuCheck(vc_->VideoProcessorBlt(processor_.get(),output.get(),0,1,&stream),"GPU BGRA-to-NV12 conversion");
        Com<IMFMediaBuffer> buffer;Com<IMFSample> sample;
        gpuCheck(MFCreateDXGISurfaceBuffer(__uuidof(ID3D11Texture2D),nv12.get(),0,FALSE,buffer.put()),"MF wrap GPU surface");
        DWORD max=0;if(SUCCEEDED(buffer->GetMaxLength(&max))&&max)gpuCheck(buffer->SetCurrentLength(max),"MF GPU buffer length");
        Com<IMFTrackedSample> tracked;gpuCheck(MFCreateTrackedSample(tracked.put()),"MF tracked surface sample");
        gpuCheck(tracked.as(sample),"MF sample interface");
        gpuCheck(tracked->SetAllocator(slots_,nullptr),"MF bounded surface release callback");slotGuard.transferred=true;
        gpuCheck(sample->AddBuffer(buffer.get()),"MF add GPU buffer");
        const LONGLONG start=LONGLONG(slot)*10000000/fps_,end=LONGLONG(slot+1)*10000000/fps_;
        gpuCheck(sample->SetSampleTime(start),"MF sample time");
        gpuCheck(sample->SetSampleDuration(end-start),"MF sample duration");
        gpuCheck(writer_->WriteSample(stream_,sample.get()),"MF encode surface");
#else
        (void)slot;throw std::runtime_error("Tracked MF surfaces are unavailable.");
#endif
    }
    void finish(){if(started_&&!finalized_){gpuCheck(writer_->Finalize(),"MF finalize MP4");finalized_=true;}}
};
}
