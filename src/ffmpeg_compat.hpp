#pragma once
#include "core.hpp"
#include <cctype>
#include <sstream>
namespace geo::compat {
inline std::string lower(std::string s){
    for(char& ch:s)ch=static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
    return s;
}
// FFmpeg table rows have a flags column followed by the exact device/encoder name.
inline bool listed(const std::string& listing,const std::string& name){
    std::istringstream rows(listing);std::string row;
    while(std::getline(rows,row)){
        std::istringstream words(row);std::string flags,entry;
        if(words>>flags>>entry){
            if(entry==name&&flags.find_first_not_of("ABCDEFGHIJKLMNOPQRSTUVWXYZ.")==std::string::npos)return true;
        }
    }
    return false;
}
inline bool probeHintRejected(const std::string& log){
    auto s=lower(log);
    bool option=s.find("probesize")!=std::string::npos||s.find("analyzeduration")!=std::string::npos;
    return option&&(s.find("unrecognized option")!=std::string::npos||s.find("cannot be applied")!=std::string::npos||
        s.find("option not found")!=std::string::npos||s.find("error parsing")!=std::string::npos);
}
enum class Failure { Source, EncoderOrOther };
inline Failure classify(const std::string& log){
    auto s=lower(log);
    if(s.find("error parsing options for input")!=std::string::npos||
       s.find("error opening input")!=std::string::npos||
       s.find("cannot be applied to input")!=std::string::npos||
       s.find("unknown input format")!=std::string::npos)
        return Failure::Source;
    return Failure::EncoderOrOther;
}
}
