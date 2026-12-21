// SDL2 output + mpg123 in-memory MP3 decoding; retains the original mixer and
// DirectMusic/DLS playback. No conversion of the user's REZ archives.
#include <SDL.h>
#include <mpg123.h>
#include <cstdio>
#include <cstring>
#include <memory>
#include <vector>
#include "ltaudio.h"
#include "ltmixer.h"

namespace {
SDL_AudioDeviceID device=0;
bool audioInit=false;
char error[256]{};
void callback(void* userdata, Uint8* stream, int len) {
    auto* mixer=static_cast<CLTMixer*>(userdata);
    std::memset(stream,0,len);
    if (mixer) mixer->Render(reinterpret_cast<short*>(stream),unsigned(len/(sizeof(short)*CLTMixer::kChannels)));
}
void fail(const char* message) { std::snprintf(error,sizeof(error),"%s",message); }
}
bool LTAudio_Start(CLTMixer* mixer) {
    if (device) return true;
    error[0]=0;
    if (!mixer) { fail("no mixer"); return false; }
    if (SDL_InitSubSystem(SDL_INIT_AUDIO)!=0) { fail(SDL_GetError()); return false; }
    audioInit=true;
    SDL_AudioSpec want{};
    want.freq=CLTMixer::kRate; want.channels=CLTMixer::kChannels;
    want.format=AUDIO_S16SYS; want.samples=1024;
    want.callback=callback; want.userdata=mixer;
    device=SDL_OpenAudioDevice(nullptr,0,&want,nullptr,0);
    if (!device) { fail(SDL_GetError()); LTAudio_Stop(); return false; }
    SDL_PauseAudioDevice(device,0);
    return true;
}
void LTAudio_Stop() {
    if (device) { SDL_CloseAudioDevice(device); device=0; }
    if (audioInit) { SDL_QuitSubSystem(SDL_INIT_AUDIO); audioInit=false; }
}
bool LTAudio_Running() { return device!=0; }
const char* LTAudio_LastError() { return error[0]?error:nullptr; }

bool LTAudio_DecodeMP3(const void* data,unsigned size,std::vector<short>& samples,
                       unsigned& rate,unsigned& channels) {
    if (!data || size<4) return false;
    static const int initialized=mpg123_init();
    if (initialized!=MPG123_OK) return false;
    int err=0;
    std::unique_ptr<mpg123_handle,decltype(&mpg123_delete)> mh(mpg123_new(nullptr,&err),mpg123_delete);
    if (!mh) return false;
    // Force native signed 16-bit mono/stereo for every supported sample rate.
    mpg123_format_none(mh.get());
    const long* rates=nullptr; size_t nrates=0; mpg123_rates(&rates,&nrates);
    for (size_t i=0;i<nrates;++i)
        mpg123_format(mh.get(),rates[i],MPG123_MONO|MPG123_STEREO,MPG123_ENC_SIGNED_16);
    if (mpg123_open_feed(mh.get())!=MPG123_OK ||
        mpg123_feed(mh.get(),static_cast<const unsigned char*>(data),size)!=MPG123_OK) return false;
    long hz=0; int ch=0, enc=0;
    std::vector<short> out, chunk(8192);
    for (;;) {
        size_t got=0;
        int rc=mpg123_read(mh.get(),reinterpret_cast<unsigned char*>(chunk.data()),chunk.size()*sizeof(short),&got);
        if (rc==MPG123_NEW_FORMAT) {
            long nextHz; int nextCh,nextEnc;
            if (mpg123_getformat(mh.get(),&nextHz,&nextCh,&nextEnc)!=MPG123_OK ||
                (nextCh!=1 && nextCh!=2) || nextEnc!=MPG123_ENC_SIGNED_16 ||
                (hz && (hz!=nextHz || ch!=nextCh))) return false;
            hz=nextHz; ch=nextCh; enc=nextEnc;
        }
        if (got%sizeof(short)) return false;
        out.insert(out.end(),chunk.begin(),chunk.begin()+got/sizeof(short));
        if (rc==MPG123_DONE || rc==MPG123_NEED_MORE) break;
        if (rc!=MPG123_OK && rc!=MPG123_NEW_FORMAT) return false;
        if (rc==MPG123_OK && !got) return false;
    }
    if (out.empty() || hz<=0 || ch<=0 || enc!=MPG123_ENC_SIGNED_16 || out.size()%ch) return false;
    samples.swap(out); rate=unsigned(hz); channels=unsigned(ch); return true;
}
