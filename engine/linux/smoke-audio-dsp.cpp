// Asset-free checks for sample arithmetic and environmental routing.
#include "ltmixer.h"
#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>
#include <algorithm>

static int peak(const std::vector<short>& v,size_t start=0){
    int p=0;for(size_t i=start;i<v.size();++i)p=std::max(p,std::abs((int)v[i]));return p;
}
static double energy(const std::vector<short>& v,size_t from){
    double p=0;for(size_t i=from;i<v.size();++i)p+=(double)v[i]*v[i];return p;
}
static void music(float* out,unsigned n){
    for(unsigned i=0;i<n;++i){out[2*i]+=0.125f;out[2*i+1]-=0.25f;}
}
static std::vector<short> pulse(bool reverb,float decay,bool enabled){
    setenv("LT_AUDIO_ENV",enabled?"1":"0",1);
    CLTMixer mx;CLTMixer::Reverb room;
    room.volume=1;room.decay=decay;room.reflection=0.02f;mx.SetReverb(room);
    short impulse[64]={20000};CLTMixer::Params p;p.m_bReverb=reverb;
    unsigned id=mx.Play(impulse,64,CLTMixer::kRate,1,p);assert(id);
    std::vector<short> out(CLTMixer::kRate*2);
    mx.Render(out.data(),out.size()/2);assert(mx.IsDone(id));
    return out;
}
int main(){
    setenv("LT_AUDIO_ENV","1",1);
    {
        CLTMixer mx;short ramp[]={0,10000,20000};
        CLTMixer::Params p;p.m_bLoop=true;
        unsigned id=mx.Play(ramp,3,22050,1,p);assert(id);
        short out[14]={};mx.Render(out,7);
        const short want[]={0,5000,10000,15000,20000,10000,0};
        for(int i=0;i<7;++i)assert(out[i*2]==want[i]&&out[i*2+1]==want[i]);
    }
    {
        CLTMixer mx;short stereo[]={10000,0,10000,0};
        CLTMixer::Params p;p.m_eMode=CLTMixer::k3D;p.m_bLoop=true;p.m_Pos[0]=10;
        unsigned id=mx.Play(stereo,4,CLTMixer::kRate,2,p);assert(id);
        short out[4];mx.Render(out,2);assert(abs(out[0])<2&&out[1]==5000);
        const float pos[]={-10,0,0};mx.SetVoicePosition(id,pos);
        mx.Render(out,2);assert(out[1]>4900&&out[0]>0); // smooth motion
        assert(mx.SetOcclusion(id,0.8f,false));float x=0;
        assert(mx.GetOcclusion(id,x,false)&&fabs(x-0.8f)<1e-6f);
        assert(mx.SetOcclusion(id,0.3f,true));
        assert(mx.GetOcclusion(id,x,true)&&fabs(x-0.3f)<1e-6f);
        assert(!mx.SetOcclusion(0,0,true));
        mx.SetPaused(true);unsigned before=0,after=1;assert(mx.VoiceCursor(id,before));
        mx.Render(out,2);assert(mx.VoiceCursor(id,after)&&before==after);
        assert(out[0]==0&&out[1]==0);
        LTMixer_SetMusicSource(music);mx.Render(out,2);
        assert(out[0]==4095&&out[1]==-8191);LTMixer_SetMusicSource(nullptr);
    }
    {
        // Occluding a high-frequency alternating signal actually reduces its
        // amplitude; getter-only support would fail the negative control.
        std::vector<short> tone(4096);
        for(size_t i=0;i<tone.size();++i)tone[i]=i%2?10000:-10000;
        std::vector<short> dry(8192),blocked(8192);
        CLTMixer mx,oc;CLTMixer::Params p;
        mx.Play(tone.data(),tone.size(),CLTMixer::kRate,1,p);
        unsigned id=oc.Play(tone.data(),tone.size(),CLTMixer::kRate,1,p);
        assert(oc.SetOcclusion(id,1,false));
        mx.Render(dry.data(),4096);oc.Render(blocked.data(),4096);
        assert(peak(blocked,2048)<peak(dry,2048)/10);
    }
    auto wet=pulse(true,2,true),shortTail=pulse(true,0.1f,true),
         dry=pulse(false,2,true),disabled=pulse(true,2,false);
    assert(wet[0]==dry[0]&&dry[0]==disabled[0]);
    assert(peak(wet,128)>50&&peak(dry,128)==0&&peak(disabled,128)==0);
    assert(energy(wet,CLTMixer::kRate)>energy(shortTail,CLTMixer::kRate));
    bool stereoTail=false;for(size_t i=128;i<wet.size();i+=2)if(wet[i]!=wet[i+1])stereoTail=true;
    assert(stereoTail);
    printf("PASS: linear interpolation and loop boundary, point-source stereo panning, smooth movement, pause/music isolation, occlusion low-pass, room reverb energy, stereo tail and dry fallback\n");
    printf("tail peak %d, short-decay late energy %.0f, long-decay late energy %.0f\n",peak(wet,128),energy(shortTail,CLTMixer::kRate),energy(wet,CLTMixer::kRate));
}
