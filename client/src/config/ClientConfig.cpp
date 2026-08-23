/*
    Project: LegacyStrike
    Author: D4NTE
    Repository: github.com/D4NTE98/LegacyStrike.git
    License: GNU General Public License v3.0

    Class/File: ClientConfig.cpp
    Module: client / src / config

    Dependencies:
    - GLM
    - C++20 Standard Library
    - C++20

    Used assets:
    - User-supplied original Counter-Strike compatible models, maps, textures and sounds may be used for testing and compatibility.
    - Rights to third-party game assets remain with their respective owners.
*/

#include "config/ClientConfig.hpp"
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <algorithm>
namespace LegacyStrike {
namespace {
std::string readAll(const std::string& p){std::ifstream f(p); if(!f)return{}; std::ostringstream s;s<<f.rdbuf();return s.str();}
float number(const std::string& s,const char* key,float def){auto p=s.find(std::string("\"")+key+"\"");if(p==std::string::npos)return def;p=s.find(':',p);if(p==std::string::npos)return def;try{return std::stof(s.substr(p+1));}catch(...){return def;}}
std::string stringValue(const std::string& s,const char* key,const std::string& def){auto p=s.find(std::string("\"")+key+"\"");if(p==std::string::npos)return def;p=s.find(':',p);if(p==std::string::npos)return def;p=s.find('"',p);if(p==std::string::npos)return def;auto e=s.find('"',p+1);if(e==std::string::npos)return def;return s.substr(p+1,e-p-1);}
bool boolean(const std::string& s,const char* key,bool def){auto p=s.find(std::string("\"")+key+"\"");if(p==std::string::npos)return def;p=s.find(':',p);if(p==std::string::npos)return def;auto t=s.substr(p+1,8);if(t.find("true")!=std::string::npos)return true;if(t.find("false")!=std::string::npos)return false;return def;}
}
std::string ClientConfig::configPath(){
#if defined(_WIN32)
    const char* base=std::getenv("APPDATA"); std::filesystem::path p=base?base:".";
#else
    const char* home=std::getenv("HOME"); std::filesystem::path p=home?home:"."; p/=".config";
#endif
    p/="LegacyStrike"; std::filesystem::create_directories(p); p/="config.json"; return p.string();
}
bool ClientConfig::load(ClientConfigData& d){auto s=readAll(configPath());if(s.empty())return false;d.sensitivity=std::clamp(number(s,"sensitivity",d.sensitivity),0.02f,0.30f);d.reverseMouseY=boolean(s,"reverseMouseY",d.reverseMouseY);d.rawMouse=boolean(s,"rawMouse",d.rawMouse);d.vsync=boolean(s,"vsync",d.vsync);d.masterVolume=std::clamp(number(s,"masterVolume",d.masterVolume),0.0f,1.0f);d.crosshairSize=std::clamp(number(s,"crosshairSize",d.crosshairSize),0.5f,3.0f);d.crosshairColor.r=std::clamp(number(s,"crosshairR",d.crosshairColor.r),0.0f,1.0f);d.crosshairColor.g=std::clamp(number(s,"crosshairG",d.crosshairColor.g),0.0f,1.0f);d.crosshairColor.b=std::clamp(number(s,"crosshairB",d.crosshairColor.b),0.0f,1.0f);d.nickname=stringValue(s,"nickname",d.nickname);return true;}
bool ClientConfig::save(const ClientConfigData& d){std::ofstream f(configPath(),std::ios::trunc);if(!f)return false;f<<"{\n"<<"  \"nickname\": \""<<d.nickname<<"\",\n"<<"  \"sensitivity\": "<<d.sensitivity<<",\n"<<"  \"reverseMouseY\": "<<(d.reverseMouseY?"true":"false")<<",\n"<<"  \"rawMouse\": "<<(d.rawMouse?"true":"false")<<",\n"<<"  \"vsync\": "<<(d.vsync?"true":"false")<<",\n"<<"  \"masterVolume\": "<<d.masterVolume<<",\n"<<"  \"crosshairSize\": "<<d.crosshairSize<<",\n"<<"  \"crosshairR\": "<<d.crosshairColor.r<<",\n"<<"  \"crosshairG\": "<<d.crosshairColor.g<<",\n"<<"  \"crosshairB\": "<<d.crosshairColor.b<<"\n}\n";return true;}
}
