#pragma once
// Drift. Mono instrument input; matched stereo ambience. All delay memory is preallocated.
enum {Trim,Drive,Squeeze,Body,Air,Vowel,Bloom,Drift,Chorus,Echo,Time,Space,Decay,Level,Brass,Mute,N};
static const char* labels[N]={"Input","Drive","Squeeze","Body","Air","Vowel","Bloom","Drift","Chorus","Echo","Time","Space","Decay","Output","Brass","Mute"};
static const char* names[]={"Bent Wire","Night Glass","Heel Tap","Split Rail","Lagoon","Sunroom","Silk Route","Velvet"};
static const float scenes[][N]={
{50,71,40,67,38,44,70,64,14,22,30,37,56,43,66,26},
{50,83,65,76,26,28,54,78,42,31,43,48,71,39,52,12},
{50,34,13,56,52,15,0,0,0,8,9,12,20,50,0,74},
{50,78,22,44,64,21,0,6,2,11,11,19,32,39,19,13},
{50,14,51,54,55,12,12,9,78,42,44,34,56,59,0,15},
{50,25,36,43,73,22,4,12,32,25,38,25,45,54,0,21},
{50,15,38,28,69,72,6,3,4,20,34,43,46,52,0,31},
{50,17,43,63,32,48,17,8,11,13,27,32,52,55,0,6}};
inline float ab(float x){return __builtin_fabsf(x);}
inline float sat(float x){return x/__builtin_sqrtf(1+x*x);}
inline float lp(float& y,float x,float k){return y+=k*(x-y);}
inline float wave(float t){return t*(2-ab(t));}
template<unsigned L> struct Ring{
 float buf[L];
 float tap(unsigned i,float d)const{int n=int(d);unsigned k=i-n;return buf[k&(L-1)]*(1-(d-n))+buf[(k-1)&(L-1)]*(d-n);}
 void put(unsigned i,float x){buf[i&(L-1)]=x;}
};
struct Engine{
 Ring<262144> echo;
 Ring<8192> mod;
 Ring<16384> room[4];
 unsigned i;
 Ring<4096> diffuse[3];
 float rect,reed,edge,drylow,rate,p[N],bass,dc,env,fast,slow,mid,band,low,top,prev,post,anti,phase,flutter,sweep,feedback,damp[4],delay;
 void init(float sr,const float* target){
 rate=sr;for(int j=0;j<N;j++)p[j]=target[j]*.01f;delay=(.04f+.76f*p[Time])*rate;
 }
 void tick(float x,float& l,float& r,const float* target){
 float s=48000/rate;
 for(int j=0;j<N;j++)lp(p[j],target[j]*.01f,.003f*s);
 float g=.25f+3*p[Trim]*p[Trim];
 x*=g;x-=lp(dc,x,.007f*s);
 float a=ab(x);
 lp(env,a,(a>env?.005f:.00018f)*s);
 lp(fast,a,(a>fast?.021f:.0008f)*s);
 lp(slow,a,.00065f*s);
 float onset=(fast-slow)/(.012f+fast+slow);
 x*=(1+p[Squeeze]*.72f)/(1+env*9*p[Squeeze]);
 x-=lp(drylow,x,.032f*s)*p[Vowel]*.8f;
 x+=lp(bass,x,.031f*s)*(p[Body]-.5f)*1.6f;
 // Resonance follows the pick and relaxes into a parked-wah colour.
 float f=(.085f+.052f*p[Air]+.073f*onset*p[Bloom])*s;
 low+=f*band;band+=f*(x-low-(.68f-.43f*p[Vowel])*band);
 x=x*(1-.72f*p[Vowel])+band*.92f*p[Vowel];
 x*=1-onset*p[Bloom]*.91f;
 // Parallel rectified harmonics add a brassy rasp at high excitation.
 float push=p[Brass]*p[Brass];
 float folded=ab(x);folded-=lp(rect,folded,.026f*s);
 float rasp=sat((x+folded*.6f)*34);
 rasp-=lp(reed,rasp,.073f*s);
 x+=push*(.13f*rasp+.24f*folded);
 float gain=1+23*p[Drive]*p[Drive];
 float b=.18f*p[Drive],offset=sat(b);
 float h=sat((prev+x)*.5f*gain+b)-offset;
 float z=sat(x*gain+b)-offset;prev=x;
 x=(anti+2*h+z)*.25f;anti=z;
 x*=1/(1+.21f*(gain-1));
 x-=lp(post,x,.006f*s);
 float k=(.19f+.66f*p[Air]*p[Air])*s;k=k>.96f?.96f:k;
 x=lp(top,x,k);x=lp(mid,x,k);
 phase+=1.44f/rate;if(phase>=2)phase-=4;
 flutter+=21.4f/rate;if(flutter>=2)flutter-=4;
 sweep+=2.43f/rate;if(sweep>=2)sweep-=4;
 float open=fast/(fast+.034f);
 x*=1-p[Mute]*(1-open*open);
 x*=1+1.6f*p[Mute]*onset;
 mod.put(i,x);
 float d=p[Drift];
 float wobble=mod.tap(i,rate*(.004f+.0023f*wave(phase)+.00019f*wave(flutter)));
 x+=d*(wobble-x);
 float ch=p[Chorus]*.93f;
 float left=x*(1-.76f*ch)+ch*mod.tap(i,rate*(.014f+.003f*wave(sweep)));
 float right=x*(1-.76f*ch)+ch*mod.tap(i,rate*(.017f-.003f*wave(sweep)));
 lp(delay,rate*(.04f+.76f*p[Time]),.00065f*s);
 float rep=lp(feedback,echo.tap(i,delay),.26f*s);
 echo.put(i,sat(x+rep*(.19f+.55f*p[Echo])));
 rep*=p[Echo]*.92f;
 float send=x+rep;
 const float sm[]={.0047f,.0073f,.0113f};
 for(int j=0;j<3;j++){
  float u=diffuse[j].tap(i,rate*sm[j]);
  float w=send+.62f*u;diffuse[j].put(i,w);send=u-.62f*w;
 }
 float v[4],sum=0;
 const float lengths[]={.0297f,.0371f,.0411f,.0533f};
 for(int j=0;j<4;j++){v[j]=lp(damp[j],room[j].tap(i,rate*lengths[j]),.4f*s);sum+=v[j];}
 for(int j=0;j<4;j++)room[j].put(i,send*.55f+(.46f+.49f*p[Decay])*(v[j]-.5f*sum));
 float vol=.27f+2.92f*p[Level]*p[Level];
 l=sat(vol*(left+rep+p[Space]*(v[0]+v[1]-v[2])));
 r=sat(vol*(right+rep+p[Space]*(v[1]+v[2]-v[3])));
 i++;
 }
};
