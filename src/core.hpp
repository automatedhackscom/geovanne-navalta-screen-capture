#pragma once
#include <string>
#include <string_view>
#include <vector>
#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <sstream>
#include <iomanip>
#include <cstdint>
#include <algorithm>
#include <initializer_list>

namespace geo {
enum class Output { Raw, DataUrl, Html, Javascript, File, Hybrid };
enum class AudioMode { System, Microphone, Both, DirectShow, Silent };
inline bool wantsAudio(AudioMode m){return m!=AudioMode::Silent;}
inline bool nativeAudio(AudioMode m){return m==AudioMode::System||m==AudioMode::Microphone||m==AudioMode::Both;}
inline std::string base64(std::string_view bytes) {
    constexpr char chars[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::string out;
    out.reserve((bytes.size()+2)/3*4);
    for (size_t i=0;i<bytes.size();i+=3) {
        uint32_t v=uint32_t(uint8_t(bytes[i]))<<16;
        if(i+1<bytes.size()) v|=uint32_t(uint8_t(bytes[i+1]))<<8;
        if(i+2<bytes.size()) v|=uint8_t(bytes[i+2]);
        out+=chars[(v>>18)&63]; out+=chars[(v>>12)&63];
        out+=i+1<bytes.size()?chars[(v>>6)&63]:'=';
        out+=i+2<bytes.size()?chars[v&63]:'=';
    }
    return out;
}
inline constexpr uint64_t maxClipboardBytes=64ull*1024*1024;
inline std::string readBinary(const std::filesystem::path& p, uint64_t maxBytes=maxClipboardBytes) {
    auto size=std::filesystem::file_size(p);
    if(size>maxBytes) throw std::runtime_error("MP4 exceeds the 64 MiB Base64 safety limit. Use MP4 file mode or lower bitrate/duration.");
    if(size==0) throw std::runtime_error("Empty MP4.");
    std::ifstream in(p,std::ios::binary);
    if(!in) throw std::runtime_error("Cannot read MP4.");
    std::string data(size,'\0');
    if(!in.read(data.data(),static_cast<std::streamsize>(size))) throw std::runtime_error("Incomplete MP4 read.");
    return data;
}
inline std::string dataUrl(const std::string& b64) { return "data:video/mp4;base64,"+b64; }
inline std::string htmlVideo(const std::string& b64) {
    return "<video controls playsinline preload=\"metadata\" style=\"width:100%;max-width:960px;height:auto\" src=\""+dataUrl(b64)+"\">Your browser does not support MP4 video.</video>";
}
inline std::string standaloneHtml(const std::string& b64) {
    return "<!doctype html>\n<html lang=\"en\"><meta charset=\"utf-8\"><meta name=\"viewport\" content=\"width=device-width,initial-scale=1\"><title>Geo Screen Capture</title><style>body{background:#101722;color:#e8edf5;font:16px system-ui;margin:24px}main{max-width:960px;margin:auto}video{background:#000;border-radius:12px}</style><main><h1>Screen capture</h1>"+htmlVideo(b64)+"</main></html>";
}
inline std::string javascript(const std::string& b64) {
    return "(()=>{const v=document.createElement('video');v.controls=true;v.playsInline=true;v.style.cssText='width:100%;max-width:960px;height:auto';v.src='"+dataUrl(b64)+"';(document.body||document.documentElement).appendChild(v);})();";
}
inline std::string outputText(Output mode, const std::string& b64) {
    switch(mode) {
        case Output::Raw:return b64;
        case Output::DataUrl:return dataUrl(b64);
        case Output::Javascript:return javascript(b64);
        case Output::Html:case Output::Hybrid:return htmlVideo(b64);
        default:return {};
    }
}
inline std::string cfHtml(const std::string& fragment) {
    const std::string prefix="<html><body><!--StartFragment-->";
    const std::string suffix="<!--EndFragment--></body></html>";
    auto header=[](size_t a,size_t b,size_t c,size_t d) {
        std::ostringstream o;
        o<<"Version:1.0\r\n"<<std::setfill('0')
         <<"StartHTML:"<<std::setw(10)<<a<<"\r\n"
         <<"EndHTML:"<<std::setw(10)<<b<<"\r\n"
         <<"StartFragment:"<<std::setw(10)<<c<<"\r\n"
         <<"EndFragment:"<<std::setw(10)<<d<<"\r\n";
        return o.str();
    };
    auto start=header(0,0,0,0).size();
    auto sf=start+prefix.size(), ef=sf+fragment.size(), end=ef+suffix.size();
    return header(start,end,sf,ef)+prefix+fragment+suffix;
}
// Windows command-line quoting for CreateProcessW; no cmd.exe/shell interpolation.
inline std::wstring quote(const std::wstring& s) {
    std::wstring result=L"\""; size_t backslashes=0;
    for(wchar_t ch:s) {
        if(ch==L'\\') { ++backslashes; continue; }
        if(ch==L'"') { result.append(backslashes*2+1,L'\\'); result+=L'"'; }
        else { result.append(backslashes,L'\\'); result+=ch; }
        backslashes=0;
    }
    result.append(backslashes*2,L'\\'); result+=L'"'; return result;
}
inline std::wstring command(const std::vector<std::wstring>& args) {
    std::wstring result; for(auto& a:args){if(!result.empty()) result+=L' ';result+=quote(a);}return result;
}
inline void writeFile(const std::filesystem::path& p,const std::string& s) {
    std::ofstream o(p,std::ios::binary|std::ios::trunc);
    if(!o||!o.write(s.data(),static_cast<std::streamsize>(s.size()))) throw std::runtime_error("Cannot write output file.");
}
struct CaptureConfig {
    int x=0,y=0,width=1920,height=1080,duration=10,fps=30,maxHeight=720,kbps=1000;
    bool cursor=true;
    std::wstring audio;
    int qualityCrf=-1; // -1 preserves legacy bitrate mode
    bool chroma444=false;
    int audioKbps=128;
};
inline std::pair<int,int> targetSize(const CaptureConfig& c) {
    if(c.width<2||c.height<2)throw std::runtime_error("Capture region is too small.");
    int h=c.height,w=c.width;
    if(c.maxHeight>0&&h>c.maxHeight) {w=int(int64_t(w)*c.maxHeight/h);h=c.maxHeight;}
    return {w-w%2,h-h%2};
}
inline std::wstring pixelFormatForEncoder(const std::wstring& encoder) {
    // Intel Quick Sync H.264 requires nv12 for standard 8-bit encoding.
    if(encoder==L"h264_qsv")return L"nv12";
    return L"yuv420p";
}
inline std::vector<std::wstring> encoderCandidates(int encoderChoice,bool nvencRuntimeAvailable) {
    switch(encoderChoice){
        case 1:return {L"libx264"};
        case 2:return nvencRuntimeAvailable?std::vector<std::wstring>{L"h264_nvenc",L"libx264"}:std::vector<std::wstring>{L"libx264"};
        case 3:return {L"h264_qsv",L"libx264"};
        case 4:return {L"h264_amf",L"libx264"};
        default:
            if(nvencRuntimeAvailable)return {L"h264_qsv",L"h264_nvenc",L"h264_amf",L"libx264"};
            return {L"h264_qsv",L"h264_amf",L"libx264"};
    }
}
inline std::vector<std::wstring> encoderSpecificArgs(const std::wstring& encoder,int kbps,int fps) {
    auto n=[](int x){return std::to_wstring(x);};
    auto fmt=pixelFormatForEncoder(encoder);
    std::vector<std::wstring> a={L"-c:v",encoder};
    if(encoder==L"libx264"){
        a.insert(a.end(),{L"-preset",L"veryfast"});
    }else if(encoder==L"h264_qsv"){
        a.insert(a.end(),{L"-preset",L"medium"});
    }else if(encoder==L"h264_nvenc"){
        a.insert(a.end(),{L"-preset",L"p4"});
    }else if(encoder==L"h264_amf"){
        a.insert(a.end(),{L"-quality",L"speed"});
    }
    a.insert(a.end(),{L"-b:v",n(kbps)+L"k",L"-maxrate",n(kbps)+L"k",L"-bufsize",n(kbps*2)+L"k",
        L"-g",n(fps*2),L"-pix_fmt",fmt});
    return a;
}
// Quality-based encoding is separate from the original fixed-bitrate path.
inline std::wstring qualityPixelFormat(const std::wstring& encoder,bool chroma444) {
    if(chroma444)return L"yuv444p"; // caller restricts this to CPU encoders
    return encoder.ends_with(L"_qsv")?L"nv12":L"yuv420p";
}
inline std::vector<std::wstring> qualityEncoderArgs(const std::wstring& enc,int q,int fps,bool chroma444,bool realtime) {
    if(q<0||q>51)throw std::runtime_error("Invalid quality value.");
    auto n=[](int x){return std::to_wstring(x);};
    std::vector<std::wstring> a={L"-c:v",enc};
    auto add=[&](std::initializer_list<std::wstring> b){a.insert(a.end(),b.begin(),b.end());};
    if(enc==L"libx264"||enc==L"libx265"){
        add({L"-preset",realtime?L"veryfast":L"medium",L"-crf",n(q)});
    }else if(enc==L"libaom-av1"){
        add({L"-cpu-used",L"6",L"-crf",n(q+4),L"-b:v",L"0",L"-row-mt",L"1"});
    }else if(enc.ends_with(L"_nvenc")){
        add({L"-preset",realtime?L"p4":L"p5",L"-rc",L"vbr",L"-cq",n(q),L"-b:v",L"0"});
    }else if(enc.ends_with(L"_qsv")){
        add({L"-preset",realtime?L"veryfast":L"medium",L"-global_quality",n(q)});
    }else if(enc.ends_with(L"_amf")){
        add({L"-quality",realtime?L"speed":L"quality",L"-rc",L"cqp",L"-qp_i",n(q),L"-qp_p",n(q)});
    }else throw std::runtime_error("Unknown quality encoder.");
    add({L"-g",n(fps*2),L"-pix_fmt",qualityPixelFormat(enc,chroma444)});
    return a;
}
inline std::wstring capturePixelFormat(const CaptureConfig& c,const std::wstring& enc){
    return c.qualityCrf<0?pixelFormatForEncoder(enc):qualityPixelFormat(enc,c.chroma444);
}
inline std::vector<std::wstring> captureEncoderArgs(const CaptureConfig& c,const std::wstring& enc){
    return c.qualityCrf<0?encoderSpecificArgs(enc,c.kbps,c.fps):qualityEncoderArgs(enc,c.qualityCrf,c.fps,c.chroma444,true);
}
inline std::vector<std::wstring> encoderProbeArgs(const CaptureConfig& c,const std::wstring& encoder) {
    auto n=[](int x){return std::to_wstring(x);};
    auto [w,h]=targetSize(c);
    auto fmt=capturePixelFormat(c,encoder);
    std::vector<std::wstring> a={L"-hide_banner",L"-loglevel",L"error",
        L"-f",L"lavfi",L"-i",L"color=c=black:s="+n(w)+L"x"+n(h)+L":r="+n(c.fps),
        L"-frames:v",L"4",L"-vf",L"format="+fmt};
    auto enc=captureEncoderArgs(c,encoder);
    a.insert(a.end(),enc.begin(),enc.end());
    a.insert(a.end(),{L"-f",L"null",L"-"});
    return a;
}
// Input-only arguments must precede their corresponding -i. FFmpeg versions
// differ in whether thread_queue_size is accepted on inputs; omit it entirely
// (including DShow) and let the installed FFmpeg choose its input queues.
inline std::vector<std::wstring> captureInputArgs(const CaptureConfig& c,bool probeHints=true) {
    if(c.width<2||c.height<2||c.fps<1)throw std::runtime_error("Invalid capture source.");
    auto n=[](int x){return std::to_wstring(x);};
    std::vector<std::wstring> a={L"-hide_banner",L"-loglevel",L"warning",L"-y"};
    if(probeHints)a.insert(a.end(),{L"-probesize",L"10M",L"-analyzeduration",L"1000000"});
    a.insert(a.end(),{L"-f",L"gdigrab",L"-framerate",n(c.fps),L"-draw_mouse",c.cursor?L"1":L"0",
        L"-offset_x",n(c.x),L"-offset_y",n(c.y),L"-video_size",n(c.width)+L"x"+n(c.height),L"-i",L"desktop"});
    if(!c.audio.empty())a.insert(a.end(),{L"-f",L"dshow",L"-i",L"audio="+c.audio});
    return a;
}
inline std::vector<std::wstring> inputPreflightArgs(const CaptureConfig& c,bool probeHints=true){
    auto a=captureInputArgs(c,probeHints);
    a.insert(a.end(),{L"-t",L"1",L"-map",L"0:v:0"});
    if(!c.audio.empty())a.insert(a.end(),{L"-map",L"1:a:0"});
    else a.push_back(L"-an");
    a.insert(a.end(),{L"-f",L"null",L"-"});
    return a;
}
// Verify the generated commands have exactly the expected input section and
// output-only options; the real FFmpeg preflight remains authoritative.
inline bool validCaptureCommand(const std::vector<std::wstring>& a,const CaptureConfig& c,bool probeHints=true){
    auto input=captureInputArgs(c,probeHints);
    if(a.size()<=input.size()||!std::equal(input.begin(),input.end(),a.begin()))return false;
    for(size_t i=input.size();i<a.size();++i){
        if(a[i]==L"-i"||a[i]==L"-thread_queue_size"||a[i]==L"-probesize"||a[i]==L"-analyzeduration"||
            a[i]==L"-offset_x"||a[i]==L"-offset_y"||a[i]==L"-video_size"||a[i]==L"-draw_mouse"||a[i]==L"-framerate")return false;
    }
    return a[input.size()]==L"-t";
}
inline std::vector<std::wstring> captureArgs(const CaptureConfig& c,const std::wstring& encoder,const std::wstring& dest,bool probeHints=true) {
    auto n=[](int x){return std::to_wstring(x);};
    auto [w,h]=targetSize(c);
    if(w<2||h<2)throw std::runtime_error("Scaled capture is too small.");
    auto fmt=capturePixelFormat(c,encoder);
    auto a=captureInputArgs(c,probeHints);
    auto add=[&](std::initializer_list<std::wstring> b){a.insert(a.end(),b.begin(),b.end());};
    add({L"-t",n(c.duration),L"-map",L"0:v:0"});
    if(!c.audio.empty())add({L"-map",L"1:a:0",L"-af",L"aresample=48000:async=1:first_pts=0,apad",L"-c:a",L"aac",L"-b:a",n(c.audioKbps)+L"k",L"-ac",L"2"});
    else add({L"-an"});
    add({L"-vf",L"scale="+n(w)+L":"+n(h)+(c.qualityCrf<0?L"":L":flags=lanczos")+L",format="+fmt,L"-r",n(c.fps)});
    auto enc=captureEncoderArgs(c,encoder);
    a.insert(a.end(),enc.begin(),enc.end());
    add({L"-movflags",L"+faststart",L"-f",L"mp4",dest});
    return a;
}
struct ProbeSummary {
    bool hasVideo=false,hasAudio=false;
    std::string videoCodec,audioCodec,frameRate,pixelFormat,averageFrameRate,videoBitrate;
    int width=0,height=0,nbFrames=0,streamCount=0;
    double videoDuration=0.0,audioDuration=0.0,formatDuration=0.0;
};
inline ProbeSummary parseFfprobeCompact(const std::string& text) {
    ProbeSummary ps;
    auto field=[](const std::string& row,const std::string& key)->std::string {
        auto pos=row.find(key+"=");
        if(pos==std::string::npos)return {};
        if(pos>0&&row[pos-1]!='|')return {};
        pos+=key.size()+1;
        return row.substr(pos,row.find('|',pos)-pos);
    };
    auto toDouble=[&](const std::string& row,const char* k){
        try{auto v=field(row,k);return v.empty()?0.0:std::stod(v);}catch(...){return 0.0;}
    };
    auto toInt=[&](const std::string& row,const char* k){
        try{auto v=field(row,k);return v.empty()?0:std::stoi(v);}catch(...){return 0;}
    };
    std::istringstream in(text);
    std::string line;
    while(std::getline(in,line)){
        if(!line.empty()&&line.back()=='\r')line.pop_back();
        if(line.rfind("stream|",0)==0){
            ++ps.streamCount;
            auto type=field(line,"codec_type");
            auto codec=field(line,"codec_name");
            if(type=="video"){
                ps.hasVideo=true;
                ps.videoCodec=codec;
                ps.width=toInt(line,"width");
                ps.height=toInt(line,"height");
                ps.frameRate=field(line,"r_frame_rate");
                ps.averageFrameRate=field(line,"avg_frame_rate");
                ps.pixelFormat=field(line,"pix_fmt");
                ps.videoBitrate=field(line,"bit_rate");
                ps.nbFrames=toInt(line,"nb_frames");
                ps.videoDuration=toDouble(line,"duration");
            }else if(type=="audio"){
                ps.hasAudio=true;
                ps.audioCodec=codec;
                ps.audioDuration=toDouble(line,"duration");
            }
        }else if(line.rfind("format|",0)==0){
            ps.formatDuration=toDouble(line,"duration");
        }
    }
    return ps;
}
inline bool probeMeetsExpectations(const ProbeSummary& ps,int targetDuration,bool audioRequired) {
    if(!ps.hasVideo||ps.videoCodec!="h264")return false;
    if(ps.formatDuration+0.35<targetDuration||ps.videoDuration+0.35<targetDuration)return false;
    if(audioRequired&&(!ps.hasAudio||ps.audioCodec!="aac"||ps.audioDuration+0.35<targetDuration))return false;
    return true;
}
// Merge captured WASAPI WAV(s) into the original H.264 MP4 without re-encoding video.
inline std::vector<std::wstring> audioMuxArgs(const std::wstring& video,const std::vector<std::wstring>& wavs,
                                                double offset,int duration,const std::wstring& dest,int audioKbps=128) {
    if(wavs.empty()||wavs.size()>2||offset<0||duration<1)throw std::runtime_error("Invalid audio mux settings.");
    std::vector<std::wstring> a={L"-hide_banner",L"-loglevel",L"warning",L"-y",L"-i",video};
    for(const auto& wav:wavs){a.push_back(L"-i");a.push_back(wav);}
    std::wstring f;
    for(size_t i=0;i<wavs.size();++i) {
        if(i)f+=L";";
        f+=L"["+std::to_wstring(i+1)+L":a]atrim=start="+std::to_wstring(offset)+
            L",asetpts=PTS-STARTPTS,aresample=48000,aformat=sample_fmts=fltp:channel_layouts=stereo,apad,atrim=duration="+std::to_wstring(duration)+L"[a"+std::to_wstring(i)+L"]";
    }
    if(wavs.size()==2)f+=L";[a0][a1]amix=inputs=2:duration=longest:normalize=1[aout]";
    std::vector<std::wstring> tail={L"-filter_complex",f,L"-map",L"0:v:0",L"-map",wavs.size()==2?L"[aout]":L"[a0]",
        L"-c:v",L"copy",L"-c:a",L"aac",L"-b:a",std::to_wstring(audioKbps)+L"k",L"-ar",L"48000",L"-ac",L"2",
        L"-t",std::to_wstring(duration),L"-movflags",L"+faststart",L"-f",L"mp4",dest};
    a.insert(a.end(),tail.begin(),tail.end());return a;
}

}
