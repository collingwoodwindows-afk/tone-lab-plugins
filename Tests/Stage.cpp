#include "../Source/StageVoice.h"
#include "../Source/StageLevel.h"
#include <cassert>
#include <iostream>
int main(){
    for(int rate:{32000,44100,48000,88200,96000,192000}){
        for(float a:{0.f,.005f,.1f,.21f,.42f,.84f,1.f}){
            StageLevel fit;
            fit.start(rate);
            for(int i=0;i<rate*5;++i)fit.push(i==0?1.f:a*std::sin(i*6.2831853f*125/rate));
            assert(fit.remaining==0);
            if(a<.01f)assert(fit.result()==-100);
            else if(a==1.f)assert(fit.result()==-101);
            else assert(std::abs(fit.result()-20*std::log10(.42f/a))<.05f);
        }
        for(float g:{0.f,.34f,1.f}){
            StageVoice v;
            v.prepare(rate);
            float peak=0;
            for(int i=0;i<rate*2;++i){
                float t=float(i)/rate;
                float y=v.tick(t<1?12.f*std::sin(t*6.2831853f*(50+1000*t)):0.f,g,1,1);
                assert(std::isfinite(y)&&std::abs(y)<1.f);
                if(t>1.9f)assert(std::abs(y)<1.e-4f);
                peak=std::max(peak,std::abs(y));
            }
            assert(peak>.1f);
        }
        std::cout<<rate<<" Hz passed\n";
    }
}
