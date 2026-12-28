#pragma once
#include "ltatmosphere.h"

// Linux-only SDL/GLES bridge. The GPU scene API itself stays in ltmetal.h;
// that name is retained for source compatibility with the shared world code.
bool LTGLES_Init();
// Atmosphere belongs to one camera pass; null view matrix resets both effects.
// pan = UV offset X/Z and world-to-UV scale X/Z of the loaded mask.
void LTGLES_SetAtmosphere(const LTVerticalFog& fog,float eyeY,const float* viewProjection,
                          unsigned cloudTexture,const float* pan,float cloudStrength);
// 0 normal, 1 allow equal-depth glass overlay, 2 ignore depth for NOZ sprites.
void LTGLES_SetDepthMode(int mode);
// Live world-model tint. Null restores white; independent of opacity.
void LTGLES_SetBrushRGB(const float* rgb, bool glow = false);
// Conservative NDC rectangle for the next reflection; null = whole viewport.
void LTGLES_SetReflectionBounds(const float* ndc);
bool LTGLES_Wanted();
bool LTGLES_OutputSize(int* w, int* h);
void LTGLES_PresentRGBA(const unsigned char* rgba, int w, int h,
                        int x, int y, int dw, int dh);
