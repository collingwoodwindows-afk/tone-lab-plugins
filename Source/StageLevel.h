#pragma once
#include <array>
#include <algorithm>
#include <cmath>

// Measure raw DI in 20 ms windows. Use the median of the loudest five
// windows so a cable click cannot set the gain for an entire session.
struct StageLevel {
    int window=1, remaining=0, count=0, active=0;
    float peak=0;
    std::array<float,5> top{};
    void start(double sr){
        window=std::max(1,int(sr*.02+.5));
        remaining=250; count=active=0; peak=0; top.fill(0);
    }
    void push(float sample){
        if(!remaining)return;
        peak=std::max(peak,std::abs(sample));
        if(++count<window)return;
        if(peak>.01f)++active;
        for(auto& p:top)if(peak>p)std::swap(peak,p);
        count=0; peak=0; --remaining;
    }
    float result()const{
        if(top[1]>.993f)return -101;
        if(active<18 || top[2]<.032f)return -100;
        return std::clamp(20.f*std::log10(.42f/top[2]),-12.f,15.f);
    }
};
