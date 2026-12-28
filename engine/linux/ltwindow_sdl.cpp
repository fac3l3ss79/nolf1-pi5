// Linux SDL2 platform backend. The engine retains ownership of RGBA pixels,
// input bindings and frame pacing; SDL handles the desktop and presentation.
#include <SDL.h>
#include <algorithm>
#include <cstdlib>
#include <cstdio>
#include <cstring>
#include "ltwindow.h"
#include "ltinput.h"
#include "windows.h"
#include "ltgles.h"
#include "ltmetal.h"

namespace {
SDL_Window* win = nullptr;
SDL_Renderer* renderer = nullptr;
SDL_GLContext glContext = nullptr;
SDL_Texture* texture = nullptr;
int sw = 0, sh = 0;
bool closing = false, wantLook = false, focused = false, videoInit = false;
bool mouseInside = false, fullWanted = false, stretch = false;
LTWindowPointMapFn mapper = nullptr;

bool envOn(const char* name) {
    const char* p = std::getenv(name);
    return p && *p && std::strcmp(p,"0");
}
bool initVideo() {
    if (videoInit) return true;
    if (SDL_InitSubSystem(SDL_INIT_VIDEO) != 0) {
        std::fprintf(stderr,"[SDL] video: %s\n", SDL_GetError()); return false;
    }
    videoInit = true;
    return true;
}
void syncPointer();
bool captureRetryPending = false;
Uint32 captureRetryAt = 0;

// Relative mode is a request, not a guarantee. A compositor can reject it
// transiently while a fullscreen window is acquiring keyboard/pointer focus.
// Reconcile the actual SDL state without resetting working mouse deltas.
void capture(bool immediate = false) {
    if (!win) return;
    if (SDL_GetMouseFocus() == win) mouseInside = true;
    const SDL_bool on = (wantLook && focused) ? SDL_TRUE : SDL_FALSE;
    const SDL_bool before = SDL_GetRelativeMouseMode();
    bool attempted = false;
    if (before != on) {
        const Uint32 now = SDL_GetTicks();
        if (immediate || !captureRetryPending || Sint32(now-captureRetryAt) >= 0) {
            attempted = true;
            if (SDL_SetRelativeMouseMode(on) != 0) {
                if (!captureRetryPending || envOn("LT_MOUSETRACE"))
                    std::fprintf(stderr,"[SDL] mouse mode %s failed: %s\n",
                                 on ? "relative" : "absolute", SDL_GetError());
            }
        }
    }
    const SDL_bool actual = SDL_GetRelativeMouseMode();
    if (actual == on) captureRetryPending = false;
    else if (attempted) {
        // Also handle a backend acknowledging the request before applying it.
        captureRetryPending = true;
        captureRetryAt = SDL_GetTicks() + 200;
    }

    // The game always paints its menu cursor. Even if relative mode is
    // temporarily unavailable, don't also show the OS cursor over gameplay.
    const bool hide = focused && (mouseInside || wantLook || actual);
    const int cursor = hide ? SDL_DISABLE : SDL_ENABLE;
    if (immediate || attempted || SDL_ShowCursor(SDL_QUERY) != cursor)
        SDL_ShowCursor(cursor);
    if (envOn("LT_MOUSETRACE") && (immediate || attempted))
        std::fprintf(stderr,"[SDL-MOUSE] focus=%d inside=%d requested=%d actual=%d cursor=%d\n",
                     int(focused), int(mouseInside), int(on), int(actual),
                     SDL_ShowCursor(SDL_QUERY));
    if (before != actual && !actual && !on) syncPointer();
}
void logWindow() {
    int w=0,h=0,rw=0,rh=0;
    SDL_GetWindowSize(win,&w,&h);
    if (glContext) LTGLES_OutputSize(&rw,&rh);
    else if (renderer) SDL_GetRendererOutputSize(renderer,&rw,&rh);
    std::printf("[SDL] video=%s window=%dx%d output=%dx%d game=%dx%d fullscreen=%s%s\n",
                SDL_GetCurrentVideoDriver(),w,h,rw,rh,sw,sh,
                SDL_GetWindowFlags(win)&SDL_WINDOW_FULLSCREEN ? "yes" : "no",
                fullWanted && !(SDL_GetWindowFlags(win)&SDL_WINDOW_FULLSCREEN) ? " (requested)" : "");
    std::fflush(stdout);
}
void setFullscreen(bool on) {
    fullWanted=on;
    if (SDL_SetWindowFullscreen(win,on ? SDL_WINDOW_FULLSCREEN_DESKTOP : 0) != 0) {
        std::fprintf(stderr,"[SDL] fullscreen: %s; %s\n",SDL_GetError(),
                     on ? "trying a maximized borderless window" : "could not exit fullscreen");
        if (on) {
            SDL_SetWindowBordered(win,SDL_FALSE);
            SDL_MaximizeWindow(win);
        } else {
            fullWanted=(SDL_GetWindowFlags(win)&SDL_WINDOW_FULLSCREEN)!=0;
        }
    }
    if (!fullWanted) {
        SDL_SetWindowBordered(win,SDL_TRUE);
        SDL_RestoreWindow(win);
        SDL_SetWindowSize(win,sw,sh);
    }
    logWindow();
    capture(true);
    syncPointer();
}
SDL_Rect viewport(int w, int h) {
    if (stretch || sw <= 0 || sh <= 0 || w <= 0 || h <= 0) return {0,0,w,h};
    int dw = w, dh = int((long long)w * sh / sw);
    if (dh > h) { dh = h; dw = int((long long)h * sw / sh); }
    return {(w-dw)/2,(h-dh)/2,dw,dh};
}
void point(int x,int y,int& gx,int& gy) {
    int w=1,h=1; SDL_GetWindowSize(win,&w,&h);
    if (mapper && (renderer || glContext)) {
        int rw=w,rh=h;
        if (glContext) LTGLES_OutputSize(&rw,&rh);
        else SDL_GetRendererOutputSize(renderer,&rw,&rh);
        if (w>0 && h>0 && mapper(float(x)*rw/w,float(y)*rh/h,&gx,&gy)) return;
    }
    SDL_Rect v=viewport(w,h);
    gx=std::clamp(int((long long)(x-v.x)*sw/std::max(1,v.w)),0,std::max(0,sw-1));
    gy=std::clamp(int((long long)(y-v.y)*sh/std::max(1,v.h)),0,std::max(0,sh-1));
}
// Update the game cursor even if the user has not moved the mouse since
// opening, refocusing, leaving mouse-look or resizing the window.
void syncPointer() {
    if (!win || !focused || !mouseInside || SDL_GetRelativeMouseMode()) return;
    int x=0,y=0;
    SDL_GetMouseState(&x,&y);
    LTInputEvent e{};
    e.m_Kind=LTInputEvent::kMouseMove;
    point(x,y,e.m_X,e.m_Y);
    LTInput_Push(e);
}
int vk(SDL_Scancode s) {
    if (s >= SDL_SCANCODE_A && s <= SDL_SCANCODE_Z) return 'A'+s-SDL_SCANCODE_A;
    if (s >= SDL_SCANCODE_1 && s <= SDL_SCANCODE_9) return '1'+s-SDL_SCANCODE_1;
    if (s >= SDL_SCANCODE_F1 && s <= SDL_SCANCODE_F12) return VK_F1+s-SDL_SCANCODE_F1;
    if (s >= SDL_SCANCODE_KP_1 && s <= SDL_SCANCODE_KP_9) return VK_NUMPAD1+s-SDL_SCANCODE_KP_1;
    switch(s) {
    case SDL_SCANCODE_0: return '0';
    case SDL_SCANCODE_RETURN: case SDL_SCANCODE_KP_ENTER: return VK_RETURN;
    case SDL_SCANCODE_ESCAPE: return VK_ESCAPE;
    case SDL_SCANCODE_BACKSPACE: return VK_BACK;
    case SDL_SCANCODE_TAB: return VK_TAB;
    case SDL_SCANCODE_SPACE: return VK_SPACE;
    case SDL_SCANCODE_LEFT: return VK_LEFT;
    case SDL_SCANCODE_RIGHT: return VK_RIGHT;
    case SDL_SCANCODE_UP: return VK_UP;
    case SDL_SCANCODE_DOWN: return VK_DOWN;
    case SDL_SCANCODE_PAGEUP: return VK_PRIOR;
    case SDL_SCANCODE_PAGEDOWN: return VK_NEXT;
    case SDL_SCANCODE_HOME: return VK_HOME;
    case SDL_SCANCODE_END: return VK_END;
    case SDL_SCANCODE_INSERT: return VK_INSERT;
    case SDL_SCANCODE_DELETE: return VK_DELETE;
    case SDL_SCANCODE_LSHIFT: return VK_SHIFT;
    case SDL_SCANCODE_RSHIFT: return VK_RSHIFT;
    case SDL_SCANCODE_LCTRL: return VK_CONTROL;
    case SDL_SCANCODE_RCTRL: return VK_RCONTROL;
    case SDL_SCANCODE_LALT: return VK_MENU;
    case SDL_SCANCODE_RALT: return VK_RMENU;
    case SDL_SCANCODE_CAPSLOCK: return VK_CAPITAL;
    case SDL_SCANCODE_NUMLOCKCLEAR: return VK_NUMLOCK;
    case SDL_SCANCODE_SCROLLLOCK: return VK_SCROLL;
    case SDL_SCANCODE_PAUSE: return VK_PAUSE;
    case SDL_SCANCODE_PRINTSCREEN: return VK_SNAPSHOT;
    case SDL_SCANCODE_KP_0: return VK_NUMPAD0;
    case SDL_SCANCODE_KP_PERIOD: return VK_DECIMAL;
    case SDL_SCANCODE_KP_DIVIDE: return VK_DIVIDE;
    case SDL_SCANCODE_KP_MULTIPLY: return VK_MULTIPLY;
    case SDL_SCANCODE_KP_MINUS: return VK_SUBTRACT;
    case SDL_SCANCODE_KP_PLUS: return VK_ADD;
    case SDL_SCANCODE_SEMICOLON: return 0xBA;
    case SDL_SCANCODE_EQUALS: return 0xBB;
    case SDL_SCANCODE_COMMA: return 0xBC;
    case SDL_SCANCODE_MINUS: return 0xBD;
    case SDL_SCANCODE_PERIOD: return 0xBE;
    case SDL_SCANCODE_SLASH: return 0xBF;
    case SDL_SCANCODE_GRAVE: return 0xC0;
    case SDL_SCANCODE_LEFTBRACKET: return 0xDB;
    case SDL_SCANCODE_BACKSLASH: return 0xDC;
    case SDL_SCANCODE_RIGHTBRACKET: return 0xDD;
    case SDL_SCANCODE_APOSTROPHE: return 0xDE;
    case SDL_SCANCODE_NONUSBACKSLASH: return 0xE2;
    default: return 0;
    }
}
void pushChar(unsigned c) {
    if (c >= 32 && c <= 255) {
        LTInputEvent e{}; e.m_Kind=LTInputEvent::kChar; e.m_Code=int(c); LTInput_Push(e);
    }
}
}

unsigned LTWindow_LinuxKeyLabel(int key) {
    if (envOn("LT_USKEYLABELS") || !videoInit) return 0;
    for (int s=0; s<SDL_NUM_SCANCODES; ++s) {
        if (vk(SDL_Scancode(s)) != key) continue;
        SDL_Keycode c=SDL_GetKeyFromScancode(SDL_Scancode(s));
        if (c >= 'a' && c <= 'z') c -= 'a'-'A';
        if (c > 32 && c < 127) return unsigned(c);
    }
    return 0;
}

bool LTWindow_Wanted() { return envOn("LT_WINDOW"); }
bool LTWindow_Open(int w,int h,const char* title) {
    if (win) return true;
    if (!LTWindow_Wanted() || w<=0 || h<=0 || !initVideo()) return false;
    closing=false; sw=w; sh=h;
    stretch=envOn("LT_STRETCH");
    Uint32 flags=SDL_WINDOW_RESIZABLE | SDL_WINDOW_ALLOW_HIGHDPI;
    if (LTGLES_Wanted()) {
        // SDL owns the EGL window/context. Do not mix SDL_Renderer and a
        // raw GLES context on the same window.
        SDL_GL_ResetAttributes();
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK,SDL_GL_CONTEXT_PROFILE_ES);
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION,3);
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION,1);
        SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER,1);
        SDL_GL_SetAttribute(SDL_GL_RED_SIZE,8);
        SDL_GL_SetAttribute(SDL_GL_GREEN_SIZE,8);
        SDL_GL_SetAttribute(SDL_GL_BLUE_SIZE,8);
        SDL_GL_SetAttribute(SDL_GL_ALPHA_SIZE,8);
        SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE,0); // scene FBO owns depth
        win=SDL_CreateWindow(title,SDL_WINDOWPOS_CENTERED,SDL_WINDOWPOS_CENTERED,w,h,flags|SDL_WINDOW_OPENGL);
        if (win) glContext=SDL_GL_CreateContext(win);
        if (!glContext || !LTGLES_Init()) {
            std::fprintf(stderr,"[GLES] unavailable (%s; %s) -- trying SDL software path\n",
                         SDL_GetError(),LTMetal_LastError());
            if (glContext) { LTMetal_Shutdown(); SDL_GL_DeleteContext(glContext); glContext=nullptr; }
            if (win) SDL_DestroyWindow(win);
            win=nullptr;
        } else {
            // The host's existing pacing handles the 60 FPS limit.
            SDL_GL_SetSwapInterval(envOn("LT_GLES_VSYNC")?1:0);
        }
    }
    if (!win) {
        win=SDL_CreateWindow(title,SDL_WINDOWPOS_CENTERED,SDL_WINDOWPOS_CENTERED,w,h,flags);
        if (!win) { std::fprintf(stderr,"[SDL] window: %s\n",SDL_GetError()); return false; }
        SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY,"linear");
        renderer=SDL_CreateRenderer(win,-1,SDL_RENDERER_ACCELERATED);
        if (!renderer) renderer=SDL_CreateRenderer(win,-1,SDL_RENDERER_SOFTWARE);
        if (!renderer) {
            std::fprintf(stderr,"[SDL] renderer: %s\n",SDL_GetError());
            LTWindow_Close(); return false;
        }
        SDL_RendererInfo inf{};
        if (!SDL_GetRendererInfo(renderer,&inf))
            std::printf("[SDL] framebuffer presenter: %s (3D software)\n",inf.name);
    }
    SDL_StartTextInput();
    focused=(SDL_GetWindowFlags(win)&SDL_WINDOW_INPUT_FOCUS)!=0;
    mouseInside=SDL_GetMouseFocus()==win;
    if (envOn("LT_FULLSCREEN")) setFullscreen(true);
    else logWindow();
    capture(true);
    syncPointer();
    return true;
}
void LTWindow_Present(const unsigned char* rgba,int w,int h) {
    if (!rgba || w<=0 || h<=0) return;
    if (glContext) {
        if (sw!=w || sh!=h) { sw=w; sh=h; syncPointer(); }
        int rw=0,rh=0;
        if (!LTGLES_OutputSize(&rw,&rh)) return;
        SDL_Rect dst=viewport(rw,rh);
        LTGLES_PresentRGBA(rgba,w,h,dst.x,dst.y,dst.w,dst.h);
        return;
    }
    if (!renderer) return;
    if (!texture || sw!=w || sh!=h) {
        if (texture) SDL_DestroyTexture(texture);
        texture=SDL_CreateTexture(renderer,SDL_PIXELFORMAT_RGBA32,SDL_TEXTUREACCESS_STREAMING,w,h);
        sw=w; sh=h;
        if (!texture) { std::fprintf(stderr,"[SDL] texture: %s\n",SDL_GetError()); return; }
        SDL_SetTextureBlendMode(texture,SDL_BLENDMODE_NONE);
        syncPointer();
    }
    if (SDL_UpdateTexture(texture,nullptr,rgba,w*4)!=0) return;
    int rw=w,rh=h; SDL_GetRendererOutputSize(renderer,&rw,&rh);
    SDL_Rect dst=viewport(rw,rh);
    SDL_SetRenderDrawColor(renderer,0,0,0,255);
    SDL_RenderClear(renderer);
    SDL_RenderCopy(renderer,texture,nullptr,&dst);
    SDL_RenderPresent(renderer);
}
void LTWindow_PumpEvents() {
    if (!win) return;
    SDL_Event s;
    while (SDL_PollEvent(&s)) {
        LTInputEvent e{};
        switch(s.type) {
        case SDL_QUIT: closing=true; break;
        case SDL_WINDOWEVENT:
            if (s.window.event==SDL_WINDOWEVENT_CLOSE) closing=true;
            if (s.window.event==SDL_WINDOWEVENT_FOCUS_LOST) {
                focused=false; capture(true); e.m_Kind=LTInputEvent::kFocusLost; LTInput_Push(e);
            }
            if (s.window.event==SDL_WINDOWEVENT_FOCUS_GAINED) {
                focused=true; mouseInside=SDL_GetMouseFocus()==win; capture(true); syncPointer();
            }
            if (s.window.event==SDL_WINDOWEVENT_ENTER) {
                mouseInside=true; capture(true); syncPointer();
            }
            if (s.window.event==SDL_WINDOWEVENT_LEAVE) { mouseInside=false; capture(true); }
            if (s.window.event==SDL_WINDOWEVENT_SIZE_CHANGED) { logWindow(); capture(true); syncPointer(); }
            break;
        case SDL_KEYDOWN: case SDL_KEYUP:
            if (s.type==SDL_KEYDOWN && !s.key.repeat &&
                s.key.keysym.scancode==SDL_SCANCODE_RETURN && (s.key.keysym.mod & KMOD_ALT)) {
                setFullscreen(!LTWindow_IsFullScreen());
                break;
            }
            e.m_Kind=s.type==SDL_KEYDOWN?LTInputEvent::kKeyDown:LTInputEvent::kKeyUp;
            e.m_Code=vk(s.key.keysym.scancode); e.m_Repeat=s.key.repeat;
            if (e.m_Code) LTInput_Push(e);
            break;
        case SDL_TEXTINPUT:
            for (const unsigned char* p=(const unsigned char*)s.text.text; *p;) {
                unsigned c=*p++;
                if (c<128) pushChar(c);
                else if ((c==0xc2 || c==0xc3) && (*p&0xc0)==0x80) pushChar(((c&0x1f)<<6)|(*p++&0x3f));
                else while ((*p&0xc0)==0x80) ++p;
            }
            break;
        case SDL_MOUSEMOTION:
            e.m_Kind=LTInputEvent::kMouseMove;
            point(s.motion.x,s.motion.y,e.m_X,e.m_Y);
            if (SDL_GetRelativeMouseMode()) { e.m_DX=s.motion.xrel; e.m_DY=s.motion.yrel; }
            LTInput_Push(e); break;
        case SDL_MOUSEBUTTONDOWN: case SDL_MOUSEBUTTONUP:
            if (s.button.button==SDL_BUTTON_LEFT) e.m_Button=0;
            else if (s.button.button==SDL_BUTTON_RIGHT) e.m_Button=1;
            else if (s.button.button==SDL_BUTTON_MIDDLE) e.m_Button=2;
            else break;
            point(s.button.x,s.button.y,e.m_X,e.m_Y);
            if (!SDL_GetRelativeMouseMode()) {
                LTInputEvent move{};
                move.m_Kind=LTInputEvent::kMouseMove;
                move.m_X=e.m_X; move.m_Y=e.m_Y;
                LTInput_Push(move);
            }
            if (s.type==SDL_MOUSEBUTTONUP) e.m_Kind=LTInputEvent::kMouseUp;
            else e.m_Kind=s.button.clicks>=2?LTInputEvent::kMouseDblClick:LTInputEvent::kMouseDown;
            LTInput_Push(e); break;
        case SDL_MOUSEWHEEL: {
            int y=s.wheel.y;
            if (s.wheel.direction==SDL_MOUSEWHEEL_FLIPPED) y=-y;
            e.m_Kind=LTInputEvent::kWheel; e.m_DY=y>0?1:-1;
            for (int n=0;n<std::min(16,std::abs(y));++n) LTInput_Push(e);
            break;
        }
        default: break;
        }
    }
    // Focus and mode events can be reordered or coalesced by SDL/Wayland.
    // Retry an unsuccessful mode switch on subsequent frames, and recover
    // the software cursor after a late pointer-enter/focus transition.
    const bool wasInside = mouseInside;
    capture();
    if (!wasInside && mouseInside) syncPointer();
}
bool LTWindow_ShouldClose() { return closing; }
void LTWindow_RequestClose() { closing=true; }
extern "C" void NOLF1_RequestQuit() { LTWindow_RequestClose(); }
void* LTWindow_GetContentView() { return nullptr; }
void LTWindow_SetTitle(const char* text) { if (win) SDL_SetWindowTitle(win,text); }
void LTWindow_SetMouseLook(bool on) {
    const bool changed = wantLook != on;
    wantLook=on;
    if (changed) captureRetryPending=false;
    capture(changed);
}
bool LTWindow_GetMouseLook() { return wantLook; }
bool LTWindow_ScreenSize(int* w,int* h) {
    if (!LTWindow_Wanted() || !initVideo()) return false;
    SDL_DisplayMode m{};
    int i=win?SDL_GetWindowDisplayIndex(win):0;
    if (i<0 || SDL_GetDesktopDisplayMode(i,&m)!=0) return false;
    if(w)*w=m.w; if(h)*h=m.h; return true;
}
float LTWindow_ScreenAspect() {
    int w,h; return LTWindow_ScreenSize(&w,&h)&&h>0 ? float(w)/h : 0;
}
void LTWindow_SetPointMapper(LTWindowPointMapFn fn) { mapper=fn; }
void LTWindow_SetContentSize(int w,int h) {
    if (win && !LTWindow_IsFullScreen() && w>0 && h>0) SDL_SetWindowSize(win,w,h);
}
bool LTWindow_IsFullScreen() { return win && (fullWanted || (SDL_GetWindowFlags(win)&SDL_WINDOW_FULLSCREEN)); }
// Host already has a sleep-based real-time fallback. No competing vsync wait.
bool LTWindow_WaitForRefresh() { return false; }
double LTWindow_RefreshInterval() { return 0.0; }
void LTWindow_Close() {
    wantLook=false; focused=false; mouseInside=false; capture(true);
    if (win) SDL_ShowCursor(SDL_ENABLE);
    if (win) SDL_StopTextInput();
    if(texture) SDL_DestroyTexture(texture);
    if(renderer) SDL_DestroyRenderer(renderer);
    if(glContext) { LTMetal_Shutdown(); SDL_GL_DeleteContext(glContext); glContext=nullptr; }
    if(win) SDL_DestroyWindow(win);
    texture=nullptr; renderer=nullptr; win=nullptr;
    if(videoInit) SDL_QuitSubSystem(SDL_INIT_VIDEO);
    videoInit=false; fullWanted=false; sw=sh=0;
    captureRetryPending=false; captureRetryAt=0;
}
