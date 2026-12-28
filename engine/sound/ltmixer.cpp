// ----------------------------------------------------------------------- //
//
// MODULE  : ltmixer.cpp
//
// See ltmixer.h.
//
// ----------------------------------------------------------------------- //

#include "ltmixer.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <algorithm>
#include <atomic>
#include <cmath>

namespace
{
    // ⚠️ SLOTS, NOT VOICES (5et). Every sound that lives holds a slot; only
    // the best m_nChannelsMax in earshot are mixed (Assign). The old 32 were
    // both at once, so a level's silent ambient loops -- 29 of 32 in M14S01,
    // thousands of units away at gain 0 -- held every voice and the player's
    // own gun was refused. 256 is a CHOICE: the cap still turns a bug that
    // starts a sound per frame into refused sounds, not unbounded memory. The
    // vector is reserved once and never grows past it, because the device
    // thread walks it. LT_OLDVOICES=1 = the old 32, first come first served.
    bool OldVoices()
    {
        static const bool b = []() {
            const bool bOld = (getenv("LT_OLDVOICES") != 0);
            if (bOld) { printf("[SOUND] LT_OLDVOICES=1 -- 32 voices, first come first served, silent loops hold theirs (old)\n"); fflush(stdout); }
            return bOld; }();
        return b;
    }
    const size_t kMaxSlots = 256;
    size_t MaxSlots() { return OldVoices() ? 32 : kMaxSlots; }

    inline float Clamp01(float f) { return !std::isfinite(f) ? 0.0f : std::clamp(f,0.0f,1.0f); }
}


CLTMixer::CLTMixer()
    : m_nNextId(1), m_fMaster(1.0f), m_bPaused(false)
{
    m_Listener[0] = m_Listener[1] = m_Listener[2] = 0.0f;
    m_Right[0] = 1.0f; m_Right[1] = 0.0f; m_Right[2] = 0.0f;
    m_Voices.reserve(kMaxSlots);
    const char* env=getenv("LT_AUDIO_ENV");
    m_Environment=!env||strcmp(env,"0")!=0;
    if(m_Environment){
        // Prime-length, mutually decorrelated tails; all storage is allocated
        // before SDL starts the callback. The first-reflection delay covers
        // the complete SDK 0..5 second range.
        const int lengths[]={1013,1361,1867,2381};
        for(size_t i=0;i<m_Delays.size();++i)m_Delays[i].data.resize(lengths[i]);
        m_Early.data.resize(kRate*5+2);
        SetReverb(m_Reverb);
    }
}


// ⚠️ THE ROLLOFF, AND IT IS A STATED CHOICE RATHER THAN A RECOVERED FACT.
// PlaySoundInfo gives an inner radius ("maximum volume inside this") and an
// outer one ("no sound outside this") and says nothing about the curve between
// them. This uses INVERSE-DISTANCE between the two, normalised so it is exactly
// 1 at the inner radius and 0 at the outer -- which is how distance actually
// behaves and is far closer than a straight line, but it is not claimed to be
// what the original engine did. If the real curve is ever recovered, this is
// the one place it changes.
float CLTMixer::DistanceGain(float fDistance, float fInner, float fOuter)
{
    if (fOuter <= 0.0f)        return 1.0f;        // no radii: not attenuated
    if (fDistance <= fInner)   return 1.0f;
    if (fDistance >= fOuter)   return 0.0f;
    if (fOuter <= fInner)      return 1.0f;

    // inverse distance, then rescaled so g(inner)=1 and g(outer)=0
    const float fRef = (fInner > 0.0f) ? fInner : 1.0f;
    const float g    = fRef / fDistance;
    const float gOut = fRef / fOuter;
    return Clamp01((g - gOut) / (1.0f - gOut));
}


void CLTMixer::SetListener(const float* pPos3, const float* pRight3)
{ Guard lock(m_Mutex);
    if (pPos3)   for (int k = 0; k < 3; ++k) m_Listener[k] = pPos3[k];
    if (pRight3)
    {
        float l = sqrtf(pRight3[0]*pRight3[0] + pRight3[1]*pRight3[1] + pRight3[2]*pRight3[2]);
        if (l > 1e-6f) for (int k = 0; k < 3; ++k) m_Right[k] = pRight3[k] / l;
    }
    // The ears moved: who is in earshot, and who ranks, changes with them.
    // Once a frame at least (the host updates the listener every frame), as
    // the donor's CSoundMgr::Update re-sorts every frame (5et).
    Assign();
}


void CLTMixer::SetVolume(float f) { Guard lock(m_Mutex); m_fMaster = Clamp01(f); }


CLTMixer::Voice* CLTMixer::Find(unsigned int nId)
{
    for (size_t i = 0; i < m_Voices.size(); ++i)
        if (m_Voices[i].m_nId == nId && m_Voices[i].m_bActive) return &m_Voices[i];
    return 0;
}

const CLTMixer::Voice* CLTMixer::Find(unsigned int nId) const
{
    for (size_t i = 0; i < m_Voices.size(); ++i)
        if (m_Voices[i].m_nId == nId && m_Voices[i].m_bActive) return &m_Voices[i];
    return 0;
}


unsigned int CLTMixer::Play(const short* pSamples, unsigned int nSamples,
                            unsigned int nRate, unsigned int nChannels,
                            const Params& p)
{ Guard lock(m_Mutex);
    if (!pSamples || !nRate || (nChannels!=1&&nChannels!=2) || nSamples<nChannels) return 0;

    // A free slot the device thread cannot still be reading: retired by the
    // renderer itself, or freed here before the last completed render pass.
    // (Not for LT_OLDVOICES, which reused any free slot at once.)
    const unsigned int nGen = m_nRenderGen;
    const bool bGuard = !OldVoices();
    Voice* pV = 0;
    for (size_t i = 0; i < m_Voices.size() && !pV; ++i)
        if (!m_Voices[i].m_bActive && (!bGuard || nGen > m_Voices[i].m_nFreedGen)) pV = &m_Voices[i];

    if (!pV)
    {
        if (m_Voices.size() >= MaxSlots()) { ++m_nDropped; return 0; }    // refused, not grown
        m_Voices.push_back(Voice());
        pV = &m_Voices.back();
    }

    pV->m_pSamples  = pSamples;
    pV->m_nSamples  = nSamples;
    pV->m_nRate     = nRate;
    pV->m_nChannels = nChannels;
    pV->m_fCursor   = 0.0;
    pV->m_Params    = p;
    if(!std::isfinite(pV->m_Params.m_fPitch))pV->m_Params.m_fPitch=1;
    pV->m_Occlusion=pV->m_Obstruction=pV->m_LowL=pV->m_LowR=0;
    pV->m_Filter=1;pV->m_Smoothed=false;
    pV->m_bAudible  = OldVoices();      // Assign decides, before any render can mix it
    pV->m_nSerial   = ++m_nSerial;
    pV->m_bActive   = true;
    pV->m_nId       = m_nNextId++;
    if (m_nNextId == 0) m_nNextId = 1;      // never hand out 0: it means "none"
    const unsigned int nNow = ActiveVoices();
    if (nNow > m_nPeak) m_nPeak = nNow;
    const unsigned int nId = pV->m_nId;
    Assign();
    return nId;
}


void CLTMixer::Assign()
{ Guard lock(m_Mutex);
    if (OldVoices()) return;

    struct Rank { int i; bool bLocal, bEar, bHeard; float fScore; unsigned int nSerial; };
    static thread_local std::vector<Rank> s_R;           // main thread only
    s_R.clear();s_R.reserve(m_Voices.size());
    for (size_t i = 0; i < m_Voices.size(); ++i)
    {
        const Voice& v = m_Voices[i];
        if (!v.m_bActive) continue;
        Rank r;
        r.i = (int)i;
        r.bLocal = (v.m_Params.m_eMode == kLocal);
        const float fVol = Clamp01(v.m_Params.m_fVolume);
        float fDist = 0.0f;
        if (!r.bLocal)
        {
            float d[3];
            for (int k = 0; k < 3; ++k) d[k] = v.m_Params.m_Pos[k] - m_Listener[k];
            fDist = sqrtf(d[0]*d[0] + d[1]*d[1] + d[2]*d[2]);
        }
        // The donor's earshot (soundinstance.cpp PreUpdatePositionalSound):
        // within 1.5 x the outer radius and not at volume 0. A local sound is
        // always in earshot; no radius means not attenuated, so in earshot.
        r.bEar = (fVol > 0.0f) &&
                 (r.bLocal || v.m_Params.m_fOuter <= 0.0f || fDist <= 1.5f * v.m_Params.m_fOuter);
        // ...and its rank: the game's priority, plus volume / distance in 0..1.
        r.fScore = (float)v.m_Params.m_nPriority + (fDist > 1.0f ? fVol / fDist : fVol);
        r.bHeard = v.m_bAudible;
        r.nSerial = v.m_nSerial;
        s_R.push_back(r);
    }
    std::sort(s_R.begin(), s_R.end(), [](const Rank& a, const Rank& b) {
        if (a.bLocal != b.bLocal) return a.bLocal;          // local sounds first (CompareSoundInstances)
        if (a.fScore != b.fScore) return a.fScore > b.fScore;
        if (a.bHeard != b.bHeard) return a.bHeard;          // playing beats not yet playing
        return a.nSerial > b.nSerial;                       // then the newest
    });
    unsigned int n = 0;
    for (size_t k = 0; k < s_R.size(); ++k)
    {
        const bool bWant = s_R[k].bEar && n < m_nChannelsMax;
        if (bWant) ++n;
        m_Voices[(size_t)s_R[k].i].m_bAudible = bWant;
        m_Voices[(size_t)s_R[k].i].m_bEar     = s_R[k].bEar;
    }
}


void CLTMixer::Snapshot(std::vector<VoiceInfo>& out) const
{ Guard lock(m_Mutex);
    out.clear();
    for (size_t i = 0; i < m_Voices.size(); ++i)
    {
        const Voice& v = m_Voices[i];
        if (!v.m_bActive) continue;
        float fL = 0.0f, fR = 0.0f;
        GainsFor(v, fL, fR);
        VoiceInfo vi;
        vi.m_pTag = v.m_Params.m_pTag; vi.m_eMode = v.m_Params.m_eMode;
        vi.m_nPriority = v.m_Params.m_nPriority; vi.m_bLoop = v.m_Params.m_bLoop;
        vi.m_bHeard = v.m_bAudible;
        vi.m_fGain = std::max(fL,fR)*m_fMaster;
        float d[3];
        for (int k = 0; k < 3; ++k) d[k] = v.m_Params.m_Pos[k] - m_Listener[k];
        vi.m_fDist = (v.m_Params.m_eMode == kLocal) ? 0.0f : sqrtf(d[0]*d[0] + d[1]*d[1] + d[2]*d[2]);
        out.push_back(vi);
    }
}


void CLTMixer::Stop(unsigned int nVoice)
{ Guard lock(m_Mutex);
    if (Voice* pV = Find(nVoice)) { pV->m_nFreedGen = m_nRenderGen; pV->m_bActive = false; }
}

void CLTMixer::StopAll()
{ Guard lock(m_Mutex);
    for(auto& d:m_Delays){std::fill(d.data.begin(),d.data.end(),0);d.at=0;d.low=0;}
    std::fill(m_Early.data.begin(),m_Early.data.end(),0);m_Early.at=0;
    for (size_t i = 0; i < m_Voices.size(); ++i)
        if (m_Voices[i].m_bActive) { m_Voices[i].m_nFreedGen = m_nRenderGen; m_Voices[i].m_bActive = false; }
}

bool CLTMixer::IsDone(unsigned int nVoice) const { Guard lock(m_Mutex); return Find(nVoice) == 0; }

bool CLTMixer::VoiceDuration(unsigned int nVoice, float& fSeconds) const
{ Guard lock(m_Mutex);
    fSeconds = 0.0f;
    const Voice* pV = Find(nVoice);
    if (!pV || !pV->m_nRate || !pV->m_nChannels) return false;

    const float fPitch = (pV->m_Params.m_fPitch > 0.0f) ? pV->m_Params.m_fPitch : 1.0f;
    fSeconds = (float)(pV->m_nSamples / pV->m_nChannels)
             / ((float)pV->m_nRate * fPitch);
    return true;
}

bool CLTMixer::VoiceData(unsigned int nVoice, const short*& pSamples,
                         unsigned int& nSamples, unsigned int& nRate,
                         unsigned int& nChannels) const
{ Guard lock(m_Mutex);
    const Voice* pV = Find(nVoice);
    if (!pV || !pV->m_pSamples) return false;
    pSamples  = pV->m_pSamples;
    nSamples  = pV->m_nSamples;
    nRate     = pV->m_nRate;
    nChannels = pV->m_nChannels;
    return true;
}

bool CLTMixer::VoiceCursor(unsigned int nVoice, unsigned int& nFrame) const
{ Guard lock(m_Mutex);
    const Voice* pV = Find(nVoice);
    if (!pV) return false;
    nFrame = (pV->m_fCursor > 0.0) ? (unsigned int)pV->m_fCursor : 0u;
    return true;
}

void CLTMixer::SetVoicePosition(unsigned int nVoice, const float* pPos3)
{ Guard lock(m_Mutex);
    if (!pPos3) return;
    if (Voice* pV = Find(nVoice))
        for (int k = 0; k < 3; ++k) pV->m_Params.m_Pos[k] = pPos3[k];
}

bool CLTMixer::GetVoicePosition(unsigned int nVoice, float* pPos3) const
{ Guard lock(m_Mutex);
    const Voice* pV = Find(nVoice);
    if (!pV || !pPos3) return false;
    for (int k = 0; k < 3; ++k) pPos3[k] = pV->m_Params.m_Pos[k];
    return true;
}

unsigned int CLTMixer::ActiveVoices() const
{ Guard lock(m_Mutex);
    unsigned int n = 0;
    for (size_t i = 0; i < m_Voices.size(); ++i) if (m_Voices[i].m_bActive) ++n;
    return n;
}


void CLTMixer::GainsFor(const Voice& v, float& fL, float& fR) const
{
    float g = Clamp01(v.m_Params.m_fVolume);

    if (v.m_Params.m_eMode == kLocal)
    {
        fL = fR = g;                    // inside the head: centred, unattenuated
        return;
    }

    float d[3];
    for (int k = 0; k < 3; ++k) d[k] = v.m_Params.m_Pos[k] - m_Listener[k];
    const float fDist = sqrtf(d[0]*d[0] + d[1]*d[1] + d[2]*d[2]);

    g *= DistanceGain(fDist, v.m_Params.m_fInner, v.m_Params.m_fOuter);

    if (v.m_Params.m_eMode == kAmbient || fDist < 1e-4f)
    {
        fL = fR = g;                    // ambient: distance but no direction
        return;
    }

    // ⚠️ CONSTANT POWER, not a linear crossfade. A linear pan dips by 3 dB in
    // the middle, so a sound crossing in front of the player gets quieter as it
    // passes -- audible as a hole, and easy to mistake for a distance bug.
    const float fDot  = (d[0]*m_Right[0] + d[1]*m_Right[1] + d[2]*m_Right[2]) / fDist;
    const float fPan  = Clamp01((fDot + 1.0f) * 0.5f);   // 0 = hard left
    const float kHalfPi = 1.57079633f;

    fL = g * cosf(fPan * kHalfPi);
    fR = g * sinf(fPan * kHalfPi);
}


void CLTMixer::SetReverb(const Reverb& value)
{
    Guard lock(m_Mutex);
    if(!m_Environment)return;
    m_Reverb=value;
    m_Reverb.volume=Clamp01(value.volume);
    m_Reverb.reflection=std::isfinite(value.reflection)?std::clamp(value.reflection,0.0f,5.0f):0.02f;
    m_Reverb.decay=std::isfinite(value.decay)?std::clamp(value.decay,0.1f,20.0f):1.0f;
    m_Reverb.damping=std::isfinite(value.damping)?std::clamp(value.damping,0.0f,2.0f):1.0f;
    for(auto& d:m_Delays)
        d.feedback=powf(0.001f,float(d.data.size())/(kRate*m_Reverb.decay));
    m_ReverbNorm=0.10f*sqrtf(std::max(0.02f,1.0f-m_Delays[0].feedback));
}

bool CLTMixer::SetOcclusion(unsigned int id,float level,bool obstruction)
{
    Guard lock(m_Mutex); Voice* v=Find(id);
    if(!m_Environment||!v||!std::isfinite(level))return false;
    (obstruction?v->m_Obstruction:v->m_Occlusion)=Clamp01(level);
    return true;
}
bool CLTMixer::GetOcclusion(unsigned int id,float& level,bool obstruction) const
{
    Guard lock(m_Mutex); const Voice* v=Find(id);
    if(!m_Environment||!v)return false;
    level=obstruction?v->m_Obstruction:v->m_Occlusion;
    return true;
}

void CLTMixer::MixReverb(float in,float& l,float& r)
{
    // One predelay followed by four damped feedback combs, stereo taps.
    // Smooth room parameters, and suppress denormals on long quiet tails.
    m_Wet+=(m_Reverb.volume-m_Wet)*0.001f;
    const float damp=m_Reverb.underwater?2.0f:m_Reverb.damping;
    m_Damping+=(damp-m_Damping)*0.001f;
    const float wanted=m_Reverb.reflection*kRate;
    m_Reflection+=std::clamp(wanted-m_Reflection,-0.25f,0.25f);
    auto& e=m_Early;
    size_t delay=(size_t)m_Reflection;
    e.data[e.at]=in;
    const size_t idx=e.at>=delay?e.at-delay:e.at+e.data.size()-delay;
    const size_t prev=idx?idx-1:e.data.size()-1;
    float early=e.data[idx]+(e.data[prev]-e.data[idx])*(m_Reflection-delay);
    if(++e.at==e.data.size())e.at=0;
    const float lowGain=1.0f-0.65f*std::max(0.0f,1.0f-m_Damping);
    const float highGain=1.0f-0.8f*std::max(0.0f,m_Damping-1.0f);
    float late[4]={};
    for(size_t i=0;i<m_Delays.size();++i){
        auto& d=m_Delays[i];float x=d.data[d.at];late[i]=x;
        d.low+=0.18f*(x-d.low);
        float next=early+(d.low*lowGain+(x-d.low)*highGain)*d.feedback;
        d.data[d.at]=fabsf(next)<1e-10f?0:next;
        if(++d.at==d.data.size())d.at=0;
    }
    // Modest wet gain; normalize tail energy for long decay settings.
    const float norm=m_ReverbNorm;
    l+=m_Wet*(0.16f*early+norm*(late[0]+late[2]+0.35f*late[1]));
    r+=m_Wet*(0.16f*early+norm*(late[1]+late[3]+0.35f*late[2]));
}

static std::atomic<LTMixerMusicFn> g_pfnMusic{nullptr};
void LTMixer_SetMusicSource(LTMixerMusicFn fn) { g_pfnMusic.store(fn); }

void CLTMixer::Render(short* pOut, unsigned int nFrames)
{ Guard lock(m_Mutex);
    if(!pOut||!nFrames)return;
    // Fixed scratch; sum floats before the final clip. Music remains
    // independent of gameplay pause, position, master SFX volume and reverb.
    for(unsigned int f0=0;f0<nFrames;f0+=512){
        const unsigned int n=std::min(512u,nFrames-f0);
        float music[1024]={},dry[1024]={},send[512]={};
        if(auto fn=g_pfnMusic.load())fn(music,n);
        if(!m_bPaused){
            for(auto& v:m_Voices){
                if(!v.m_bActive)continue;
                if(!v.m_bAudible){AdvanceVoice(v,n);v.m_Smoothed=false;continue;}
                float l=0,r=0;GainsFor(v,l,r);
                const float oc=m_Environment?v.m_Occlusion:0;
                const float ob=m_Environment?v.m_Obstruction:0;
                l*=1.0f-0.8f*oc;l*=1.0f-0.45f*ob;
                r*=1.0f-0.8f*oc;r*=1.0f-0.45f*ob;
                const bool wet=m_Environment&&v.m_Params.m_bReverb;
                const float filter=std::max(0.045f,1.0f-0.94f*std::max({oc,ob,wet&&m_Reverb.underwater?0.93f:0.0f}));
                const unsigned int frames=v.m_nSamples/v.m_nChannels;
                const double step=(double)v.m_nRate/kRate*(v.m_Params.m_fPitch>0?v.m_Params.m_fPitch:1.0f);
                if(!v.m_Smoothed){
                    v.m_GainL=l;v.m_GainR=r;v.m_Filter=filter;v.m_Smoothed=true;
                }
                for(unsigned int f=0;f<n;++f){
                    if(v.m_fCursor>=frames){
                        if(!v.m_Params.m_bLoop){v.m_bActive=false;break;}
                        v.m_fCursor=fmod(v.m_fCursor,(double)frames);
                    }
                    const unsigned int at=(unsigned int)v.m_fCursor;
                    const unsigned int next=at+1<frames?at+1:v.m_Params.m_bLoop?0:at;
                    const float t=(float)(v.m_fCursor-at);
                    const short* a=v.m_pSamples+(size_t)at*v.m_nChannels;
                    const short* b=v.m_pSamples+(size_t)next*v.m_nChannels;
                    float sl=a[0]+(b[0]-a[0])*t,sr=sl;
                    if(v.m_nChannels==2){
                        sr=a[1]+(b[1]-a[1])*t;
                        // A stereo positional asset is a single point source;
                        // preserve stereo for ambient and local recordings.
                        if(v.m_Params.m_eMode==k3D)sl=sr=(sl+sr)*0.5f;
                    }
                    v.m_GainL+=(l-v.m_GainL)*0.005f;
                    v.m_GainR+=(r-v.m_GainR)*0.005f;
                    v.m_Filter+=(filter-v.m_Filter)*0.005f;
                    v.m_LowL+=v.m_Filter*(sl-v.m_LowL);
                    v.m_LowR+=v.m_Filter*(sr-v.m_LowR);
                    const float dl=v.m_LowL*v.m_GainL,dr=v.m_LowR*v.m_GainR;
                    dry[2*f]+=dl;dry[2*f+1]+=dr;
                    if(wet)send[f]+=(dl+dr)*0.5f;
                    v.m_fCursor+=step;
                }
                // Match headless Advance at exact buffer/loop boundaries.
                if(v.m_fCursor>=frames){
                    if(v.m_Params.m_bLoop)v.m_fCursor=fmod(v.m_fCursor,(double)frames);
                    else v.m_bActive=false;
                }
            }
        }
        for(unsigned int f=0;f<n;++f){
            float l=dry[2*f],r=dry[2*f+1];
            if(m_Environment&&!m_bPaused)MixReverb(send[f],l,r);
            l=l*m_fMaster+music[2*f]*32767.0f;
            r=r*m_fMaster+music[2*f+1]*32767.0f;
            pOut[2*(size_t)(f0+f)]=(short)std::clamp(l,-32768.0f,32767.0f);
            pOut[2*(size_t)(f0+f)+1]=(short)std::clamp(r,-32768.0f,32767.0f);
        }
    }
    ++m_nRenderGen;
}


void CLTMixer::Advance(unsigned int nFrames)
{ Guard lock(m_Mutex);
    // ⚠️ PAUSED MEANS PAUSED, here as in Render. A paused mixer whose cursors
    // kept moving would let the game's pause menu silently run every line of
    // dialogue to its end behind the player's back.
    if (!nFrames || m_bPaused) return;

    for (size_t i = 0; i < m_Voices.size(); ++i)
        if (m_Voices[i].m_bActive) AdvanceVoice(m_Voices[i], nFrames);
    m_nRenderGen = m_nRenderGen + 1;
}


void CLTMixer::AdvanceVoice(Voice& v, unsigned int nFrames)
{
    const double fStep = ((double)v.m_nRate / (double)kRate)
                       * (v.m_Params.m_fPitch > 0.0f ? v.m_Params.m_fPitch : 1.0f);

    const unsigned int nFramesIn = v.m_nSamples / v.m_nChannels;
    if (!nFramesIn) { v.m_bActive = false; return; }

    v.m_fCursor += fStep * (double)nFrames;

    if (v.m_fCursor < (double)nFramesIn) return;

    if (!v.m_Params.m_bLoop) { v.m_bActive = false; return; }

    // fmod, not a subtract: a frame's worth of time can be many passes of
    // a short loop, and one subtraction would leave the cursor past the end
    // and retire a looping voice that should never retire.
    v.m_fCursor = fmod(v.m_fCursor, (double)nFramesIn);
}
