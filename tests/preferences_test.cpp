#include "../src/preferences.hpp"
#include "../src/preferences_store.hpp"
#include <cassert>
#include <iostream>
#include <chrono>
int main(){
    using namespace geo;
    Preferences p;
    p.outputFolder="D:\\Mga Video\\Geo = 100%\\Pilipinas - ñ - 日本語";
    p.sourceKey="monitor:\\\\.\\DISPLAY2";
    p.audioDevice="Microphone (USB = 50%)";
    p.duration=35;p.fpsIndex=3;p.resolutionIndex=2;p.bitrate=3500;p.encoderIndex=4;p.audioMode=2;p.clipboardMode=5;
    p.cursor=false;p.autoCopy=false;p.sidecars=true;p.minimize=false;
    p.annotation={false,false,false,false,4,3,4,36};
    p.selector={0x38D9F5,3,10,165,true,true,true,false,true,false};
    p.hasCustom=true;p.left=-1920;p.top=-50;p.right=-400;p.bottom=900;
    auto serialized=encodePreferences(p);
    assert(decodePreferences(serialized)==p);
    assert(prefUnescape(prefEscape("value\r\n=100%"))=="value\r\n=100%");
    auto corrupt=decodePreferences("schema=1\nduration=9999\nvideo_bitrate=abc\nclipboard_mode=100\nshow_cursor=3\noutput_folder=\n",p);
    assert(corrupt==p);
    auto partial=decodePreferences("schema=1\noutput_folder=E:\\Screen Recordings\naudio_mode=1\n");
    assert(partial.outputFolder=="E:\\Screen Recordings"&&partial.audioMode==1&&partial.duration==10);
    assert(partial.annotation==ink::Options{});
    assert(partial.selector==region::Options{});
    auto badSel=decodePreferences("schema=1\nselector_border_color=invalid\nselector_border_width=99\nselector_handle_size=1\nselector_overlay_opacity=5\n",p);
    assert(badSel.selector==p.selector);
    auto invalidRegion=decodePreferences("schema=1\nhas_custom_region=1\ncustom_left=100\ncustom_right=10\n");
    assert(!invalidRegion.hasCustom);
    bool bad=false;try{decodePreferences("schema=999\n");}catch(...){bad=true;}assert(bad);
    auto invalidText=decodePreferences("schema=1\noutput_folder=bad%00path\n",p);assert(invalidText.outputFolder==p.outputFolder);
    auto tempDir=std::filesystem::temp_directory_path()/("geo_prefs_test_"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    auto temp=tempDir/"settings.ini";
    atomicWritePreferences(temp,serialized);
    assert(decodePreferences(readPreferencesFile(temp))==p);
    auto p2=p;p2.outputFolder="E:\\Recordings = 25%";p2.audioMode=4;p2.duration=120;
    atomicWritePreferences(temp,encodePreferences(p2));
    assert(decodePreferences(readPreferencesFile(temp))==p2);
    bool unsuccessful=false;try{atomicWritePreferences(temp,std::string(256*1024+1,'x'));}catch(...){unsuccessful=true;}
    assert(unsuccessful&&decodePreferences(readPreferencesFile(temp))==p2);
    size_t files=0;for(auto& item:std::filesystem::directory_iterator(tempDir)){assert(item.path()==temp);++files;}
    assert(files==1);std::filesystem::remove_all(tempDir);
    std::cout<<"Settings tests passed: all fields, Unicode paths, percent and equals, recovery defaults, region validation, atomic replacement, failed-write preservation, and disk readback.\n";
}
