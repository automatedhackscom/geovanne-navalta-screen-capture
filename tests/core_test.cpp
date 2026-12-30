#include "../src/core.hpp"
#include <cassert>
#include <iostream>
#include <cstring>
#include <algorithm>
int main(int argc,char**argv){
    using namespace geo;
    assert(base64("")=="");assert(base64("f")=="Zg==");assert(base64("fo")=="Zm8=");assert(base64("foo")=="Zm9v");
    assert(base64(std::string("\0\xff\x80",3))=="AP+A");
    auto fragment=htmlVideo("YWJj");
    auto html=cfHtml(fragment);
    auto val=[&](const char* key){return std::stoul(html.substr(html.find(key)+strlen(key),10));};
    assert(html.substr(val("StartFragment:"),val("EndFragment:")-val("StartFragment:"))==fragment);
    assert(val("EndHTML:")==html.size());assert(html[val("StartHTML:")]=='<');
    assert(quote(L"")==L"\"\"");assert(quote(L"a b")==L"\"a b\"");assert(quote(L"a\\")==L"\"a\\\\\"");
    assert(quote(L"a\"b")==L"\"a\\\"b\"");
    CaptureConfig c;c.width=1921;c.height=1081;auto [w,h]=targetSize(c);assert(w%2==0&&h==720);
    c.x=-1920;c.audio=L"Mic (USB)";auto args=captureArgs(c,L"libx264",L"C:\\My Videos\\clip.mp4");
    assert(std::find(args.begin(),args.end(),L"-1920")!=args.end());
    assert(std::find(args.begin(),args.end(),L"audio=Mic (USB)")!=args.end());
    assert(std::find(args.begin(),args.end(),L"+faststart")!=args.end());
    assert(outputText(Output::DataUrl,"YWJj")=="data:video/mp4;base64,YWJj");
    if(argc>1){auto b=base64(readBinary(argv[1]));writeFile("test-output.html",standaloneHtml(b));writeFile("test-output.b64",b);}
    // v1.3.1 encoder, QSV nv12, NVENC skip, gdigrab probesize, and ffprobe verification tests
    assert(pixelFormatForEncoder(L"h264_qsv")==L"nv12");
    assert(pixelFormatForEncoder(L"h264_nvenc")==L"yuv420p");
    assert(pixelFormatForEncoder(L"libx264")==L"yuv420p");
    auto noNvenc=encoderCandidates(0,false);
    assert(std::find(noNvenc.begin(),noNvenc.end(),L"h264_nvenc")==noNvenc.end());
    assert(noNvenc.front()==L"h264_qsv"&&noNvenc.back()==L"libx264");
    auto withNvenc=encoderCandidates(0,true);
    assert(std::find(withNvenc.begin(),withNvenc.end(),L"h264_nvenc")!=withNvenc.end());
    auto qsvArgs=captureArgs(c,L"h264_qsv",L"clip.mp4");
    assert(std::find(qsvArgs.begin(),qsvArgs.end(),L"nv12")!=qsvArgs.end());
    assert(std::find(qsvArgs.begin(),qsvArgs.end(),L"veryfast")==qsvArgs.end());
    assert(std::find(qsvArgs.begin(),qsvArgs.end(),L"-probesize")!=qsvArgs.end());
    assert(std::find(qsvArgs.begin(),qsvArgs.end(),L"-analyzeduration")!=qsvArgs.end());
    auto qsvProbe=encoderProbeArgs(c,L"h264_qsv");
    assert(std::find(qsvProbe.begin(),qsvProbe.end(),L"format=nv12")!=qsvProbe.end());
    auto videoOnlyProbe=parseFfprobeCompact(
        "stream|codec_name=h264|codec_type=video|width=1280|height=720|r_frame_rate=30/1|nb_frames=300|duration=10.000000\n"
        "format|duration=10.000000\n");
    assert(videoOnlyProbe.hasVideo&&!videoOnlyProbe.hasAudio&&videoOnlyProbe.streamCount==1);
    assert(probeMeetsExpectations(videoOnlyProbe,10,false));
    assert(!probeMeetsExpectations(videoOnlyProbe,10,true));
    auto avProbe=parseFfprobeCompact(
        "stream|codec_name=h264|codec_type=video|width=1280|height=720|r_frame_rate=30/1|nb_frames=300|duration=10.000000\n"
        "stream|codec_name=aac|codec_type=audio|duration=10.000000\n"
        "format|duration=10.000000\n");
    assert(avProbe.hasVideo&&avProbe.hasAudio&&avProbe.streamCount==2);
    assert(probeMeetsExpectations(avProbe,10,true));
    std::cout<<"Core tests passed\n";
}
