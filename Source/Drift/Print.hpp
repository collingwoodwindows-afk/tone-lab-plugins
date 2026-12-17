#pragma once
#include "Learned.hpp"
#include <algorithm>
#include <cmath>
#include <cstring>
namespace capture {
struct Print {
 static constexpr int branches=sizeof(kernels)/sizeof(kernels[0]),width=640;
 float taps[branches][width]{},history[branches][width*2]{};
 int pos=0,len=96;
 float p[2]={50,50},pre=1,post=1,low=0,alpha=.067f;
 void prepare(double sampleRate){
 std::memset(history,0,sizeof history);pos=0;low=0;
 double ratio=sampleRate/modelRate;
 alpha=1-std::pow(.933,1/ratio);
 len=std::min(width,int(std::ceil(ratio*96)));
 // Distribute original FIR taps between adjacent times at a different host rate.
 std::memset(taps,0,sizeof taps);
 for(int k=0;k<branches;k++)for(int j=0;j<96;j++){
 double t=j*ratio;int n=int(t);if(n>=len)break;
 taps[k][n]+=kernels[k][j]*(1-(t-n));
 if(n+1<len)taps[k][n+1]+=kernels[k][j]*(t-n);
 }
 pre=p[0]*.02f;post=p[1]*.02f;
 }
 void run(const float** in,float* const* out,uint32_t frames){
 for(unsigned j=0;j<frames;j++){
 pre+=.003f*(p[0]*.02f-pre);post+=.003f*(p[1]*.02f-post);
 float x=pre*(in[0][j]+in[1][j])*.5f;
 low+=alpha*(x-low);float h=x-low;
 float v[9]={x,std::tanh(6*x),std::tanh(28*x),std::tanh(100*x),std::fabs(x),std::tanh(12*h),std::tanh(55*h),std::tanh(210*h),std::fabs(h)};
 if(--pos<0)pos=len-1;
 float y=0;
 for(int k=0;k<branches;k++){
 float* q=history[k]+pos;q[0]=q[len]=v[k];float z=0;
 for(int m=0;m<len;m++)z+=q[m]*taps[k][m];
 y+=z;
 }
 out[0][j]=out[1][j]=std::min(.99f,std::max(-.99f,y*post));
 }
 }
};
}
