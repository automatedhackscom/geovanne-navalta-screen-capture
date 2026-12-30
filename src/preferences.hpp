#pragma once
#include <charconv>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <map>
#include <stdexcept>
#include <string>
#include <string_view>
#include "annotation_core.hpp"
#include "quality.hpp"
#include "region_selector.hpp"
#include "face_continuity.hpp"
#include "tracking_core.hpp"

namespace geo {
// The on-disk schema is versioned independently of the application release.
struct Preferences {
    std::string outputFolder,sourceKey="desktop",audioDevice;
    int duration=10,fpsIndex=2,resolutionIndex=1,bitrate=1000,encoderIndex=0,audioMode=0,clipboardMode=2;
    bool cursor=true,autoCopy=true,sidecars=false,minimize=true,hasCustom=false;
    int left=0,top=0,right=0,bottom=0;
    ink::Options annotation;
    region::Options selector;
    bool freehandAlpha=false;
    uint32_t freehandBackground=0;
    quality::Options quality;
    face::ContinuityOptions faceContinuity;
    tracking::Options tracking;
    bool operator==(const Preferences&) const=default;
};
inline bool validRegion(int l,int t,int r,int b) {
    constexpr int max=1000000;
    return l>=-max&&l<=max&&t>=-max&&t<=max&&r>=-max&&r<=max&&b>=-max&&b<=max&&
        int64_t(r)-l>=32&&int64_t(b)-t>=32;
}
// Printable UTF-8 is preserved, including Windows backslashes and '='.
// Percent-escape literal '%' and ASCII controls to keep every value single-line.
inline std::string prefEscape(std::string_view input) {
    constexpr char digits[]="0123456789ABCDEF";
    std::string out;
    for(unsigned char c:input){
        if(c=='%'||c<32||c==127){out.push_back('%');out.push_back(digits[c>>4]);out.push_back(digits[c&15]);}
        else out.push_back(static_cast<char>(c));
    }
    return out;
}
inline std::string prefUnescape(std::string_view input) {
    auto hex=[](char c)->int{
        if(c>='0'&&c<='9')return c-'0';
        if(c>='A'&&c<='F')return c-'A'+10;
        if(c>='a'&&c<='f')return c-'a'+10;
        return -1;
    };
    std::string out;
    for(size_t i=0;i<input.size();++i){
        if(input[i]=='%'&&i+2<input.size()){
            auto a=hex(input[i+1]),b=hex(input[i+2]);
            if(a>=0&&b>=0){out.push_back(static_cast<char>((a<<4)|b));i+=2;continue;}
        }
        out.push_back(input[i]);
    }
    return out;
}
inline int prefInt(std::string_view value,int fallback,int min,int max) {
    if(value.empty())return fallback;
    int n=0;
    auto [end,ec]=std::from_chars(value.data(),value.data()+value.size(),n);
    return ec==std::errc{}&&end==value.data()+value.size()&&n>=min&&n<=max?n:fallback;
}
inline bool validPrefText(std::string_view value,size_t limit) {
    if(value.size()>limit)return false;
    for(unsigned char c:value)if(c<32||c==127)return false;
    return true;
}
inline std::string encodePreferences(const Preferences& p) {
    std::string s="# Geo Instant Screen Capture - per-user preferences (UTF-8)\nschema=1\n";
    auto text=[&](const char* key,const std::string& value){s+=std::string(key)+"="+prefEscape(value)+"\n";};
    auto num=[&](const char* key,int value){text(key,std::to_string(value));};
    text("output_folder",p.outputFolder);text("source_key",p.sourceKey);text("directshow_device",p.audioDevice);
    num("duration",p.duration);num("fps_index",p.fpsIndex);num("resolution_index",p.resolutionIndex);
    num("video_bitrate",p.bitrate);num("encoder_index",p.encoderIndex);num("audio_mode",p.audioMode);num("clipboard_mode",p.clipboardMode);
    num("show_cursor",p.cursor);num("auto_copy",p.autoCopy);num("export_sidecars",p.sidecars);num("minimize",p.minimize);
    num("has_custom_region",p.hasCustom);num("custom_left",p.left);num("custom_top",p.top);num("custom_right",p.right);num("custom_bottom",p.bottom);
    num("annotation_enabled",p.annotation.enabled);num("annotation_halo",p.annotation.halo);num("annotation_clicks",p.annotation.clicks);
    num("annotation_toolbar",p.annotation.toolbar);num("annotation_tool",p.annotation.tool);num("annotation_color",p.annotation.color);
    num("annotation_width",p.annotation.width);num("annotation_radius",p.annotation.radius);
    text("selector_border_color",region::hexColor(p.selector.borderColor));
    num("selector_border_width",p.selector.borderThickness);num("selector_handle_size",p.selector.handleSize);
    num("selector_overlay_opacity",p.selector.overlayOpacity);num("selector_show_dimensions",p.selector.showDimensions);
    num("selector_show_coordinates",p.selector.showCoordinates);num("selector_restore_last",p.selector.restoreLastSelection);
    num("selector_show_toolbar",p.selector.showToolbar);
    num("freehand_alpha_webm",p.freehandAlpha);text("freehand_background",region::hexColor(p.freehandBackground));
    num("selector_debug_mode",p.selector.debugMode);num("selector_debug_visual",p.selector.debugVisual);
    num("quality_mode",p.quality.mode);num("quality_codec",p.quality.codec);
    num("quality_resolution",p.quality.resolution);num("quality_sharpen",p.quality.sharpen);
    num("quality_color",p.quality.color);num("quality_denoise",p.quality.denoise);
    num("quality_custom_width",p.quality.customWidth);num("quality_custom_height",p.quality.customHeight);num("quality_scaling_mode",p.quality.scalingMode);
    num("quality_chroma444",p.quality.chroma444);num("quality_keep_original",p.quality.keepOriginal);
    num("face_continue_audio",p.faceContinuity.enabled);num("face_missing_video_mode",p.faceContinuity.fallback);
    num("track_confidence",p.tracking.confidence);
    num("track_similarity",p.tracking.similarity);
    num("track_interval",p.tracking.interval);
    num("track_lostMs",p.tracking.lostMs);
    num("track_resumeMs",p.tracking.resumeMs);
    num("track_minSize",p.tracking.minSize);
    num("track_smoothing",p.tracking.smoothing);
    num("track_maxSide",p.tracking.maxSide);
    num("track_objectScore",p.tracking.objectScore);
    num("track_bufferMs",p.tracking.bufferMs);
    num("track_durationMode",p.tracking.durationMode);
    num("track_kind",p.tracking.kind);
    num("track_profile",p.tracking.profile);
    num("track_profileSlot",p.tracking.profileSlot);
    num("track_backend",p.tracking.backend);
    num("track_fpsMode",p.tracking.fpsMode);
    num("track_queueMs",p.tracking.queueMs);
    num("track_sceneDebounceMs",p.tracking.sceneDebounceMs);
    num("track_margin",p.tracking.margin);
    num("track_activeSearchSec",p.tracking.activeSearchSec);
    num("track_manualCapSec",p.tracking.manualCapSec);
    num("track_reacquire",p.tracking.reacquire);
    num("track_multiAngle",p.tracking.multiAngle);
    num("track_occlusion",p.tracking.occlusion);
    num("track_diagnostics",p.tracking.diagnostics);
    num("track_adaptive",p.tracking.adaptive);
    num("track_scene",p.tracking.scene);
    num("track_crop",p.tracking.crop);
    num("track_all",p.tracking.all);
    num("track_multi",p.tracking.multi);
    return s;
}
inline Preferences decodePreferences(std::string_view bytes,const Preferences& defaults={}) {
    if(bytes.size()>256*1024)throw std::runtime_error("Settings file exceeds the supported size.");
    if(bytes.starts_with("\xEF\xBB\xBF"))bytes.remove_prefix(3);
    std::map<std::string,std::string> rows;
    while(!bytes.empty()){
        auto end=bytes.find('\n');auto row=bytes.substr(0,end);
        if(!row.empty()&&row.back()=='\r')row.remove_suffix(1);
        if(!row.empty()&&row.front()!='#'&&row.front()!=';'){
            auto eq=row.find('=');
            if(eq!=std::string_view::npos&&eq>0)rows[std::string(row.substr(0,eq))]=prefUnescape(row.substr(eq+1));
        }
        if(end==std::string_view::npos)break;
        bytes.remove_prefix(end+1);
    }
    auto schema=rows.find("schema");
    if(schema==rows.end()||schema->second!="1")throw std::runtime_error("Settings file is missing a supported schema.");
    auto p=defaults;
    auto text=[&](const char* key,std::string& dest,size_t max,bool allowEmpty=true){
        auto i=rows.find(key);
        if(i!=rows.end()&&(allowEmpty||!i->second.empty())&&validPrefText(i->second,max))dest=i->second;
    };
    auto num=[&](const char* key,int fallback,int min,int max){
        auto i=rows.find(key);return i==rows.end()?fallback:prefInt(i->second,fallback,min,max);
    };
    text("output_folder",p.outputFolder,128*1024,false);text("source_key",p.sourceKey,16384,false);text("directshow_device",p.audioDevice,16384);
    p.duration=num("duration",p.duration,10,300);p.fpsIndex=num("fps_index",p.fpsIndex,0,3);
    p.resolutionIndex=num("resolution_index",p.resolutionIndex,0,3);p.bitrate=num("video_bitrate",p.bitrate,200,15000);
    p.encoderIndex=num("encoder_index",p.encoderIndex,0,4);p.audioMode=num("audio_mode",p.audioMode,0,4);
    p.clipboardMode=num("clipboard_mode",p.clipboardMode,0,5);
    p.cursor=num("show_cursor",p.cursor,0,1)!=0;p.autoCopy=num("auto_copy",p.autoCopy,0,1)!=0;
    p.sidecars=num("export_sidecars",p.sidecars,0,1)!=0;p.minimize=num("minimize",p.minimize,0,1)!=0;
    p.hasCustom=num("has_custom_region",p.hasCustom,0,1)!=0;
    p.left=num("custom_left",p.left,-1000000,1000000);p.top=num("custom_top",p.top,-1000000,1000000);
    p.right=num("custom_right",p.right,-1000000,1000000);p.bottom=num("custom_bottom",p.bottom,-1000000,1000000);
    if(!validRegion(p.left,p.top,p.right,p.bottom))p.hasCustom=false;
    p.annotation.enabled=num("annotation_enabled",p.annotation.enabled,0,1)!=0;
    p.annotation.halo=num("annotation_halo",p.annotation.halo,0,1)!=0;
    p.annotation.clicks=num("annotation_clicks",p.annotation.clicks,0,1)!=0;
    p.annotation.toolbar=num("annotation_toolbar",p.annotation.toolbar,0,1)!=0;
    p.annotation.tool=num("annotation_tool",p.annotation.tool,0,4);
    p.annotation.color=num("annotation_color",p.annotation.color,0,6);
    p.annotation.width=num("annotation_width",p.annotation.width,0,4);
    p.annotation.radius=num("annotation_radius",p.annotation.radius,12,48);
    p.annotation=ink::normalized(p.annotation);
    if(auto c=rows.find("selector_border_color");c!=rows.end())p.selector.borderColor=region::parseHexColor(c->second,p.selector.borderColor);
    p.selector.borderThickness=num("selector_border_width",p.selector.borderThickness,1,4);
    p.selector.handleSize=num("selector_handle_size",p.selector.handleSize,6,16);
    p.selector.overlayOpacity=num("selector_overlay_opacity",p.selector.overlayOpacity,40,230);
    p.selector.showDimensions=num("selector_show_dimensions",p.selector.showDimensions,0,1)!=0;
    p.selector.showCoordinates=num("selector_show_coordinates",p.selector.showCoordinates,0,1)!=0;
    p.selector.restoreLastSelection=num("selector_restore_last",p.selector.restoreLastSelection,0,1)!=0;
    p.selector.showToolbar=num("selector_show_toolbar",p.selector.showToolbar,0,1)!=0;
    p.selector.debugMode=num("selector_debug_mode",p.selector.debugMode,0,1)!=0;
    p.selector.debugVisual=num("selector_debug_visual",p.selector.debugVisual,0,1)!=0;
    p.selector=region::normalized(p.selector);
    p.freehandAlpha=num("freehand_alpha_webm",p.freehandAlpha,0,1)!=0;
    if(auto c=rows.find("freehand_background");c!=rows.end())p.freehandBackground=region::parseHexColor(c->second,0);
    if(p.freehandAlpha)p.freehandBackground=0;
    p.quality.mode=num("quality_mode",p.quality.mode,0,3);
    p.quality.codec=num("quality_codec",p.quality.codec,0,2);
    p.quality.resolution=num("quality_resolution",p.quality.resolution,0,4);
    p.quality.sharpen=num("quality_sharpen",p.quality.sharpen,0,3);
    p.quality.color=num("quality_color",p.quality.color,0,1)!=0;
    p.quality.denoise=num("quality_denoise",p.quality.denoise,0,1)!=0;
    p.quality.chroma444=num("quality_chroma444",p.quality.chroma444,0,1)!=0;
    p.quality.keepOriginal=num("quality_keep_original",p.quality.keepOriginal,0,1)!=0;
    p.quality.customWidth=num("quality_custom_width",p.quality.customWidth,32,4096);
    p.quality.customHeight=num("quality_custom_height",p.quality.customHeight,32,4096);
    p.quality.scalingMode=num("quality_scaling_mode",p.quality.scalingMode,0,3);
    p.faceContinuity.enabled=num("face_continue_audio",p.faceContinuity.enabled,0,1)!=0;
    p.faceContinuity.fallback=num("face_missing_video_mode",p.faceContinuity.fallback,0,4);
    p.quality=quality::normalized(p.quality);
    p.tracking.confidence=num("track_confidence",p.tracking.confidence,10,99);
    p.tracking.similarity=num("track_similarity",p.tracking.similarity,20,99);
    p.tracking.interval=num("track_interval",p.tracking.interval,16,1000);
    p.tracking.lostMs=num("track_lostMs",p.tracking.lostMs,0,3000);
    p.tracking.resumeMs=num("track_resumeMs",p.tracking.resumeMs,0,2000);
    p.tracking.minSize=num("track_minSize",p.tracking.minSize,16,128);
    p.tracking.smoothing=num("track_smoothing",p.tracking.smoothing,0,100);
    p.tracking.maxSide=num("track_maxSide",p.tracking.maxSide,480,1600);
    p.tracking.objectScore=num("track_objectScore",p.tracking.objectScore,40,99);
    p.tracking.bufferMs=num("track_bufferMs",p.tracking.bufferMs,0,10000);
    p.tracking.durationMode=num("track_durationMode",p.tracking.durationMode,0,3);
    p.tracking.kind=num("track_kind",p.tracking.kind,0,1);
    p.tracking.profile=num("track_profile",p.tracking.profile,0,2);
    p.tracking.profileSlot=num("track_profileSlot",p.tracking.profileSlot,1,5);
    p.tracking.backend=num("track_backend",p.tracking.backend,0,2);
    p.tracking.fpsMode=num("track_fpsMode",p.tracking.fpsMode,0,2);
    p.tracking.queueMs=num("track_queueMs",p.tracking.queueMs,100,2000);
    p.tracking.sceneDebounceMs=num("track_sceneDebounceMs",p.tracking.sceneDebounceMs,0,2000);
    p.tracking.margin=num("track_margin",p.tracking.margin,0,25);
    p.tracking.activeSearchSec=num("track_activeSearchSec",p.tracking.activeSearchSec,0,1800);
    p.tracking.manualCapSec=num("track_manualCapSec",p.tracking.manualCapSec,60,1800);
    p.tracking.reacquire=num("track_reacquire",p.tracking.reacquire,0,1)!=0;
    p.tracking.multiAngle=num("track_multiAngle",p.tracking.multiAngle,0,1)!=0;
    p.tracking.occlusion=num("track_occlusion",p.tracking.occlusion,0,1)!=0;
    p.tracking.diagnostics=num("track_diagnostics",p.tracking.diagnostics,0,1)!=0;
    p.tracking.adaptive=num("track_adaptive",p.tracking.adaptive,0,1)!=0;
    p.tracking.scene=num("track_scene",p.tracking.scene,0,1)!=0;
    p.tracking.crop=num("track_crop",p.tracking.crop,0,1)!=0;
    p.tracking.all=num("track_all",p.tracking.all,0,1)!=0;
    p.tracking.multi=num("track_multi",p.tracking.multi,0,1)!=0;
    return p;
}
inline std::string readPreferencesFile(const std::filesystem::path& path) {
    auto size=std::filesystem::file_size(path);
    if(size>256*1024)throw std::runtime_error("Settings file exceeds the supported size.");
    std::ifstream in(path,std::ios::binary);
    if(!in)throw std::runtime_error("Cannot open settings file.");
    std::string bytes(static_cast<size_t>(size),'\0');
    if(size&&!in.read(bytes.data(),static_cast<std::streamsize>(size)))throw std::runtime_error("Cannot read complete settings file.");
    return bytes;
}
}
