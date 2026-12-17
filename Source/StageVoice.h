#pragma once
#include <algorithm>
#include <cmath>

// Two integrators with a trapezoidal update. Return unity-gain band and low taps.
struct StageBand {
    float u=0,v=0,g=0,k=1;
    void tune(float rate,float hz,float q) {
        g=std::tan(3.14159265f*hz/rate); k=1.f/q;
    }
    float tick(float x,float& low) {
        float b=(u+g*(x-v))/(1.f+g*(g+k));
        low=v+g*b;
        u=2*b-u; v=2*low-v;
        return b*k;
    }
};

// Low strings need to survive the input coupling. The upper register gets
// a short, bright attack before settling into a darker sustained vowel.
struct StageVoice {
    StageBand round, wood, hollow, pick, finish;
    float attack=0, sustain=0, charge=0, prev=0, dc=0, tail=0;
    float fast, slow, recovery, bleed, dcPole;
    static float pole(float sr,float ms) {return -std::expm1(-1000.f/(ms*sr));}
    void prepare(float sr) {
        *this=StageVoice{};
        round.tune(sr,985,.73f); wood.tune(sr,345,1.35f);
        hollow.tune(sr,795,1.18f); pick.tune(sr,2120,.86f);
        finish.tune(sr,4900,.72f);
        fast=pole(sr,1.1f); slow=pole(sr,29); recovery=pole(sr,80);
        bleed=pole(sr,12); dcPole=pole(sr,9);
    }
    static float bend(float x) {
        const float head=x>0?.315f:.39f;
        const float e=std::abs(x)-head;
        return e<=0?x:std::copysign(head+.078f*std::tanh(e/.078f),x);
    }
    float tick(float x,float drive,float tone,float low) {
        const float ax=std::abs(x);
        attack+=(ax-attack)*(ax>attack?fast:bleed);
        sustain+=(attack-sustain)*slow;
        float accent=std::clamp((attack-sustain)*8.f,0.f,1.f);
        float lp,unused;
        round.tick(x,lp);
        float core=lp+(.035f+.36f*tone*tone)*(x-lp);
        core+=low*.48f*wood.tick(x,unused)-.49f*hollow.tick(lp,unused);
        core+=(.015f+.82f*accent*accent)*pick.tick(x,unused);
        float hot=core*(1.f+4.2f*drive*drive)*(1.f+.61f*accent*accent)/(1.f+charge*.62f);
        // Integrate the knee on each half-sample. Retain the low-level linear path.
        float half=bend(.5f*(hot+prev)), end=bend(hot);
        float result=.25f*(tail+2.f*half+end);
        prev=hot; tail=end;
        const float load=std::min(.7f,std::abs(hot-end));
        charge+=(load-charge)*(load>charge?bleed:recovery);
        dc+=(result-dc)*dcPole;
        finish.tick(result-dc,lp);
        return lp;
    }
};
