#include "CombatFeedback.h"
#include "audio/MusicSystem.h"
#if defined(_WIN32) && !defined(__EMSCRIPTEN__)
#define NOMINMAX
#include <windows.h>
#include <mmsystem.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

namespace {
constexpr int rate=22050;
void word(std::vector<unsigned char>& b,unsigned n){b.push_back(n&255);b.push_back((n>>8)&255);}
void dword(std::vector<unsigned char>& b,unsigned n){word(b,n&65535);word(b,n>>16);}
void tag(std::vector<unsigned char>& b,const char* s){for(int i=0;i<4;++i)b.push_back(static_cast<unsigned char>(s[i]));}
std::vector<unsigned char> Effect(int kind,int volume){
    // Three short, non-musical synthesized impact textures. No samples/assets.
    const int count=rate*(kind==0?180:kind==1?105:145)/1000;
    std::vector<unsigned char> wav;wav.reserve(44+count*2);
    tag(wav,"RIFF");dword(wav,36+count*2);tag(wav,"WAVE");tag(wav,"fmt ");
    dword(wav,16);word(wav,1);word(wav,1);dword(wav,rate);dword(wav,rate*2);word(wav,2);word(wav,16);
    tag(wav,"data");dword(wav,count*2);
    std::uint32_t noise=0x5b38a21u;
    constexpr double pi=3.14159265358979323846;
    for(int i=0;i<count;++i){
        double t=double(i)/rate;
        noise=noise*1664525u+1013904223u;
        double n=double((noise>>16)&65535)/32767.5-1.0;
        double sample=0;
        if(kind==0){ // clear, ringing metallic deflection
            sample=(.48*std::sin(2*pi*1627*t)*std::exp(-t*27)+.28*std::sin(2*pi*2791*t)*std::exp(-t*40)+.16*n*std::exp(-t*95));
        }else if(kind==1){ // short, muted contact
            sample=(.48*std::sin(2*pi*240*t)*std::exp(-t*45)+.25*n*std::exp(-t*70));
        }else{ // heavy, rough and falling impact
            sample=(.62*std::sin(2*pi*(135*t-260*t*t))*std::exp(-t*20)+.32*n*std::exp(-t*32));
        }
        double envelope=std::min(1.0,t*850)*std::min(1.0,(double(count-i)/rate)*80);
        int pcm=static_cast<int>(std::clamp(sample*envelope*volume/100.0,-1.0,1.0)*26000);
        word(wav,static_cast<std::uint16_t>(static_cast<std::int16_t>(pcm)));
    }
    return wav;
}
}
#endif
namespace CombatFeedback {
void Play(DefenseCueGrade grade){
#if defined(_WIN32) && !defined(__EMSCRIPTEN__)
    const int volume=std::clamp(MusicSystem::GetVolume(),0,100);
    if(MusicSystem::IsMuted()||volume==0)return;
    const int kind=grade==DefenseCueGrade::Perfect?0:grade==DefenseCueGrade::Block?1:2;
    // SND_MEMORY data remains alive for async playback, even after volume changes.
    static std::array<std::array<std::vector<unsigned char>,101>,3> cache;
    auto& wav=cache[kind][volume];
    if(wav.empty())wav=Effect(kind,volume);
    PlaySoundA(reinterpret_cast<LPCSTR>(wav.data()),nullptr,SND_MEMORY|SND_ASYNC|SND_NODEFAULT);
#else
    (void)grade;
#endif
}
}
