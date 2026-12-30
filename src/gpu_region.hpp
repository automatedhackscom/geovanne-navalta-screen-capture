#pragma once
#include <windows.h>
#include <d3d11.h>
#include <dxgi1_2.h>
#include <d3dcompiler.h>
#include <memory>
#include <vector>
#include <stdexcept>
#include <cstring>
#include "freehand.hpp"
namespace geo::region {
// Tiny COM owner, avoids a dependency on WRL/ATL.
template<class T> class Com {
    T* v_=nullptr;
public:
    Com()=default;~Com(){reset();}
    Com(const Com&)=delete;Com& operator=(const Com&)=delete;
    Com(Com&& o)noexcept:v_(o.v_){o.v_=nullptr;}
    Com& operator=(Com&& o)noexcept{if(this!=&o){reset();v_=o.v_;o.v_=nullptr;}return *this;}
    void reset(){if(v_){v_->Release();v_=nullptr;}}
    T* get()const{return v_;} T* operator->()const{return v_;} explicit operator bool()const{return v_!=nullptr;}
    T** put(){reset();return &v_;}
    template<class U> HRESULT as(Com<U>& u)const{return v_?v_->QueryInterface(__uuidof(U),reinterpret_cast<void**>(u.put())):E_POINTER;}
};
inline void gpuCheck(HRESULT hr,const char* what){
    if(FAILED(hr))throw std::runtime_error(std::string(what)+" HRESULT="+std::to_string(static_cast<unsigned long>(hr)));
}
class GpuRegion {
    struct Output { DXGI_OUTPUT_DESC desc{}; Com<IDXGIOutputDuplication> dup; };
    Com<ID3D11Device> device_;Com<ID3D11DeviceContext> ctx_;
    std::vector<Output> outputs_;Output* selected_=nullptr;
    Com<ID3D11VertexShader> vs_;Com<ID3D11PixelShader> ps_;
    Com<ID3D11Texture2D> local_,mask_,masked_,staging_,pointer_;
    Com<ID3D11ShaderResourceView> localView_,maskView_,pointerView_;
    Com<ID3D11RenderTargetView> render_;
    Com<ID3D11Buffer> colors_;
    Rect rect_{};int pw_=0,ph_=0;bool fresh_=false,hasDesktop_=false,drawCursor_=false;
    struct Params { float rgba[4]; int cursor[4]; int meta[4]; } params_{};
    bool pointerValid_=false;
    int pointerW_=0,pointerH_=0,pointerKind_=0,pointerX_=0,pointerY_=0;
    bool pointerVisible_=false;
    LARGE_INTEGER minPresent_{};
    static constexpr const char* shader=R"HLSL(
Texture2D<float4> desktop : register(t0);
Texture2D<float> selection : register(t1);
Texture2D<uint4> pointerImage : register(t2);
cbuffer MaskParams : register(b0) { float4 background; int4 cursorRect; int4 cursorMeta; }
float4 vsMain(uint vid : SV_VertexID) : SV_Position {
    float2 uv=float2((vid<<1)&2,vid&2);
    return float4(uv*float2(2,-2)+float2(-1,1),0,1);
}
float4 psMain(float4 position : SV_Position) : SV_Target {
    int2 p=int2(position.xy);
    float a=selection.Load(int3(p,0));
    if(a<=0) return float4(background.rgb,0);
    float3 rgb=desktop.Load(int3(p,0)).rgb;
    int2 c=p-cursorRect.xy;
    if(cursorMeta.x!=0 && all(c>=0) && all(c<cursorRect.zw)) {
        uint4 cursor=pointerImage.Load(int3(c,0));
        if(cursorMeta.x==1) rgb=lerp(rgb,float3(cursor.rgb)/255.0,float(cursor.a)/255.0);
        else {
            uint3 v=uint3(round(saturate(rgb)*255.0));
            if(cursorMeta.x==2) v=(v & cursor.r) ^ cursor.g;
            else v=(cursor.a==255)?(v ^ cursor.rgb):cursor.rgb;
            rgb=float3(v)/255.0;
        }
    }
    return float4(lerp(background.rgb,rgb,a),a);
}
)HLSL";
    Com<ID3D11Texture2D> texture(int w,int h,DXGI_FORMAT format,UINT bind,D3D11_USAGE usage=D3D11_USAGE_DEFAULT,UINT cpu=0,const void* bytes=nullptr,UINT pitch=0){
        D3D11_TEXTURE2D_DESC d{};d.Width=w;d.Height=h;d.MipLevels=1;d.ArraySize=1;d.Format=format;d.SampleDesc.Count=1;d.Usage=usage;d.BindFlags=bind;d.CPUAccessFlags=cpu;
        D3D11_SUBRESOURCE_DATA init{};init.pSysMem=bytes;init.SysMemPitch=pitch;
        Com<ID3D11Texture2D> t;gpuCheck(device_->CreateTexture2D(&d,bytes?&init:nullptr,t.put()),"D3D11 texture");return t;
    }
    void updatePointer(const DXGI_OUTDUPL_FRAME_INFO& info){
        if(!drawCursor_)return;
        if(info.LastMouseUpdateTime.QuadPart!=0){
            pointerVisible_=info.PointerPosition.Visible!=FALSE;
            pointerX_=info.PointerPosition.Position.x+selected_->desc.DesktopCoordinates.left-rect_.left;
            pointerY_=info.PointerPosition.Position.y+selected_->desc.DesktopCoordinates.top-rect_.top;
        }
        if(info.PointerShapeBufferSize){
            if(info.PointerShapeBufferSize>16u*1024*1024)throw std::runtime_error("DXGI pointer shape too large.");
            std::vector<uint8_t> bytes(info.PointerShapeBufferSize);UINT actual=0;DXGI_OUTDUPL_POINTER_SHAPE_INFO shape{};
            gpuCheck(selected_->dup->GetFramePointerShape(UINT(bytes.size()),bytes.data(),&actual,&shape),"DXGI pointer shape");
            if(!shape.Width||!shape.Height||shape.Width>1024||shape.Height>2048)throw std::runtime_error("Invalid DXGI pointer shape.");
            pointerW_=int(shape.Width);pointerH_=int(shape.Height);
            if(shape.Type==DXGI_OUTDUPL_POINTER_SHAPE_TYPE_MONOCHROME){
                if(pointerH_%2)throw std::runtime_error("Invalid monochrome pointer height.");
                pointerH_/=2;pointerKind_=2;
                if(shape.Pitch<(shape.Width+7)/8)throw std::runtime_error("Invalid monochrome pointer pitch.");
            }else if(shape.Type==DXGI_OUTDUPL_POINTER_SHAPE_TYPE_COLOR||shape.Type==DXGI_OUTDUPL_POINTER_SHAPE_TYPE_MASKED_COLOR){
                pointerKind_=shape.Type==DXGI_OUTDUPL_POINTER_SHAPE_TYPE_COLOR?1:3;
                if(shape.Pitch<shape.Width*4)throw std::runtime_error("Invalid color pointer pitch.");
            }else throw std::runtime_error("Unsupported DXGI pointer type.");
            if(uint64_t(shape.Pitch)*shape.Height>actual||actual>bytes.size())throw std::runtime_error("Truncated DXGI pointer shape.");
            std::vector<uint8_t> rgba(size_t(pointerW_)*pointerH_*4);
            for(int y=0;y<pointerH_;++y)for(int x=0;x<pointerW_;++x){
                auto d=rgba.data()+4*(size_t(y)*pointerW_+x);
                if(pointerKind_==2){
                    const uint8_t bit=uint8_t(128>>(x&7));
                    d[0]=(bytes[size_t(y)*shape.Pitch+x/8]&bit)?255:0;
                    d[1]=(bytes[size_t(y+pointerH_)*shape.Pitch+x/8]&bit)?255:0;
                    d[2]=0;d[3]=255;
                }else{
                    const auto b=bytes.data()+size_t(y)*shape.Pitch+4*x;
                    d[0]=b[2];d[1]=b[1];d[2]=b[0];d[3]=b[3];
                }
            }
            pointer_=texture(pointerW_,pointerH_,DXGI_FORMAT_R8G8B8A8_UINT,D3D11_BIND_SHADER_RESOURCE,D3D11_USAGE_IMMUTABLE,0,rgba.data(),pointerW_*4);
            gpuCheck(device_->CreateShaderResourceView(pointer_.get(),nullptr,pointerView_.put()),"GPU pointer view");pointerValid_=true;
        }
        // If an independent visible pointer has no shape yet, fall back to GDI
        // instead of pretending to render it. Embedded pointers arrive in the desktop.
        if(pointerVisible_&&!pointerValid_)throw std::runtime_error("GPU pointer metadata unavailable.");
    }
    void renderMask(){
        ID3D11RenderTargetView* target=render_.get();ctx_->OMSetRenderTargets(1,&target,nullptr);
        D3D11_VIEWPORT vp{};vp.Width=float(pw_);vp.Height=float(ph_);vp.MaxDepth=1;ctx_->RSSetViewports(1,&vp);
        ctx_->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
        ctx_->VSSetShader(vs_.get(),nullptr,0);ctx_->PSSetShader(ps_.get(),nullptr,0);
        params_.cursor[0]=pointerX_;params_.cursor[1]=pointerY_;params_.cursor[2]=pointerW_;params_.cursor[3]=pointerH_;
        params_.meta[0]=drawCursor_&&pointerVisible_&&pointerValid_?pointerKind_:0;
        ctx_->UpdateSubresource(colors_.get(),0,nullptr,&params_,0,0);
        ID3D11ShaderResourceView* inputs[]={localView_.get(),maskView_.get(),pointerView_.get()};ctx_->PSSetShaderResources(0,3,inputs);
        ID3D11Buffer* cb=colors_.get();ctx_->PSSetConstantBuffers(0,1,&cb);
        ctx_->Draw(3,0);
        ID3D11ShaderResourceView* empty[]={nullptr,nullptr,nullptr};ctx_->PSSetShaderResources(0,3,empty);
        ctx_->OMSetRenderTargets(0,nullptr,nullptr);
    }
public:
    GpuRegion(){
        Com<IDXGIFactory1> factory;gpuCheck(CreateDXGIFactory1(__uuidof(IDXGIFactory1),reinterpret_cast<void**>(factory.put())),"DXGI factory");
        for(UINT i=0;;++i){
            Com<IDXGIAdapter1> adapter;HRESULT hr=factory->EnumAdapters1(i,adapter.put());if(hr==DXGI_ERROR_NOT_FOUND)break;gpuCheck(hr,"DXGI adapter");
            DXGI_ADAPTER_DESC1 info{};gpuCheck(adapter->GetDesc1(&info),"DXGI adapter description");
            if(info.VendorId!=0x8086||(info.Flags&DXGI_ADAPTER_FLAG_SOFTWARE))continue;
            if(FAILED(D3D11CreateDevice(adapter.get(),D3D_DRIVER_TYPE_UNKNOWN,nullptr,D3D11_CREATE_DEVICE_BGRA_SUPPORT|D3D11_CREATE_DEVICE_VIDEO_SUPPORT,
                nullptr,0,D3D11_SDK_VERSION,device_.put(),nullptr,ctx_.put())))continue;
            for(UINT n=0;;++n){
                Com<IDXGIOutput> output;HRESULT hr2=adapter->EnumOutputs(n,output.put());if(hr2==DXGI_ERROR_NOT_FOUND)break;if(FAILED(hr2))break;
                Output o;if(FAILED(output->GetDesc(&o.desc))||!o.desc.AttachedToDesktop||o.desc.Rotation!=DXGI_MODE_ROTATION_IDENTITY)continue;
                Com<IDXGIOutput1> output1;if(FAILED(output.as(output1)))continue;
                if(SUCCEEDED(output1->DuplicateOutput(device_.get(),o.dup.put())))outputs_.push_back(std::move(o));
            }
            if(!outputs_.empty())break;
            ctx_.reset();device_.reset();
        }
        if(outputs_.empty())throw std::runtime_error("No available unrotated Intel DXGI output.");
        // Shader compilation is completed BEFORE the selector appears.
        Com<ID3DBlob> v,p,e;
        gpuCheck(D3DCompile(shader,strlen(shader),nullptr,nullptr,nullptr,"vsMain","vs_4_0",0,0,v.put(),e.put()),"D3D11 vertex shader");
        gpuCheck(D3DCompile(shader,strlen(shader),nullptr,nullptr,nullptr,"psMain","ps_4_0",0,0,p.put(),e.put()),"D3D11 mask shader");
        gpuCheck(device_->CreateVertexShader(v->GetBufferPointer(),v->GetBufferSize(),nullptr,vs_.put()),"D3D11 vertex shader create");
        gpuCheck(device_->CreatePixelShader(p->GetBufferPointer(),p->GetBufferSize(),nullptr,ps_.put()),"D3D11 mask shader create");
    }
    bool supports(Rect r)const{
        for(const auto& o:outputs_){const auto& d=o.desc.DesktopCoordinates;
            if(r.left>=d.left&&r.top>=d.top&&r.right<=d.right&&r.bottom<=d.bottom)return true;}
        return false;
    }
    void configure(Rect r,const std::vector<uint8_t>& coverage,uint32_t background,LARGE_INTEGER firstPresent,bool cursor){
        selected_=nullptr;
        for(auto& o:outputs_){const auto& d=o.desc.DesktopCoordinates;
            if(r.left>=d.left&&r.top>=d.top&&r.right<=d.right&&r.bottom<=d.bottom){selected_=&o;break;}}
        if(!selected_)throw std::runtime_error("Selection crosses an output or unsupported rotation.");
        rect_=r;pw_=evenPad(r.width());ph_=evenPad(r.height());minPresent_=firstPresent;drawCursor_=cursor;
        if(!coverage.empty()&&coverage.size()!=size_t(r.width())*r.height())throw std::runtime_error("GPU mask size mismatch.");
        std::vector<uint8_t> pixels(size_t(pw_)*ph_,0);
        for(int y=0;y<r.height();++y){
            auto* row=pixels.data()+size_t(y)*pw_;
            if(coverage.empty())std::fill_n(row,r.width(),uint8_t(255));
            else std::copy_n(coverage.data()+size_t(y)*r.width(),r.width(),row);
        }
        local_=texture(pw_,ph_,DXGI_FORMAT_B8G8R8A8_UNORM,D3D11_BIND_SHADER_RESOURCE);
        mask_=texture(pw_,ph_,DXGI_FORMAT_R8_UNORM,D3D11_BIND_SHADER_RESOURCE,D3D11_USAGE_IMMUTABLE,0,pixels.data(),pw_);
        masked_=texture(pw_,ph_,DXGI_FORMAT_B8G8R8A8_UNORM,D3D11_BIND_RENDER_TARGET|D3D11_BIND_SHADER_RESOURCE);
        gpuCheck(device_->CreateShaderResourceView(local_.get(),nullptr,localView_.put()),"desktop view");
        gpuCheck(device_->CreateShaderResourceView(mask_.get(),nullptr,maskView_.put()),"mask view");
        gpuCheck(device_->CreateRenderTargetView(masked_.get(),nullptr,render_.put()),"masked target");
        params_.rgba[0]=float((background>>16)&255)/255;params_.rgba[1]=float((background>>8)&255)/255;params_.rgba[2]=float(background&255)/255;params_.rgba[3]=1;
        D3D11_BUFFER_DESC cd{};cd.ByteWidth=sizeof(Params);cd.Usage=D3D11_USAGE_DEFAULT;cd.BindFlags=D3D11_BIND_CONSTANT_BUFFER;
        D3D11_SUBRESOURCE_DATA data{};data.pSysMem=&params_;
        gpuCheck(device_->CreateBuffer(&cd,&data,colors_.put()),"mask background");
    }
    // Immediate GDI first frame is already masked. Upload once; subsequent fresh
    // frames use the GPU crop and GPU mask. This bootstrap is not zero-copy.
    void bootstrap(const std::vector<uint32_t>& first){
        if(first.size()!=size_t(pw_)*ph_)throw std::runtime_error("GPU bootstrap dimensions mismatch.");
        ctx_->UpdateSubresource(masked_.get(),0,nullptr,first.data(),pw_*4,0);fresh_=true;
    }
    bool acquire(){
        if(!selected_)throw std::runtime_error("GPU region not configured.");
        DXGI_OUTDUPL_FRAME_INFO info{};Com<IDXGIResource> resource;
        HRESULT hr=selected_->dup->AcquireNextFrame(0,&info,resource.put());
        if(hr==DXGI_ERROR_WAIT_TIMEOUT)return false;
        gpuCheck(hr,"DXGI acquire");
        struct Release{IDXGIOutputDuplication* p;~Release(){p->ReleaseFrame();}} release{selected_->dup.get()};
        if(info.LastPresentTime.QuadPart&&info.LastPresentTime.QuadPart<minPresent_.QuadPart)return false;
        updatePointer(info);
        if(!info.LastPresentTime.QuadPart){
            if(hasDesktop_&&drawCursor_&&info.LastMouseUpdateTime.QuadPart){renderMask();return true;}
            return false;
        }
        Com<ID3D11Texture2D> src;gpuCheck(resource.as(src),"DXGI desktop texture");
        D3D11_TEXTURE2D_DESC desc{};src->GetDesc(&desc);
        const auto& d=selected_->desc.DesktopCoordinates;
        UINT x=rect_.left-d.left,y=rect_.top-d.top;
        if(desc.Format!=DXGI_FORMAT_B8G8R8A8_UNORM||x+rect_.width()>desc.Width||y+rect_.height()>desc.Height)
            throw std::runtime_error("DXGI source changed or unsupported pixel format.");
        D3D11_BOX box{x,y,0,x+UINT(rect_.width()),y+UINT(rect_.height()),1};
        ctx_->CopySubresourceRegion(local_.get(),0,0,0,0,src.get(),0,&box);
        hasDesktop_=true;renderMask();fresh_=true;return true;
    }
    void read(std::vector<uint32_t>& out){
        if(!fresh_)throw std::runtime_error("No GPU masked frame.");
        if(!staging_)staging_=texture(pw_,ph_,DXGI_FORMAT_B8G8R8A8_UNORM,0,D3D11_USAGE_STAGING,D3D11_CPU_ACCESS_READ);
        ctx_->CopyResource(staging_.get(),masked_.get());
        D3D11_MAPPED_SUBRESOURCE m{};gpuCheck(ctx_->Map(staging_.get(),0,D3D11_MAP_READ,0,&m),"masked GPU readback");
        try{out.resize(size_t(pw_)*ph_);for(int y=0;y<ph_;++y)memcpy(out.data()+size_t(y)*pw_,static_cast<const char*>(m.pData)+size_t(y)*m.RowPitch,size_t(pw_)*4);}
        catch(...){ctx_->Unmap(staging_.get(),0);throw;}
        ctx_->Unmap(staging_.get(),0);
    }
    ID3D11Device* device()const{return device_.get();}
    ID3D11DeviceContext* context()const{return ctx_.get();}
    ID3D11Texture2D* masked()const{return masked_.get();}
    int width()const{return pw_;}int height()const{return ph_;}
};
}
