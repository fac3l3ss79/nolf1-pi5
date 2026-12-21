#pragma once

// Linux-only SDL/GLES bridge. The GPU scene API itself stays in ltmetal.h;
// that name is retained for source compatibility with the shared world code.
bool LTGLES_Init();
// 0 normal, 1 allow equal-depth glass overlay, 2 ignore depth for NOZ sprites.
void LTGLES_SetDepthMode(int mode);
bool LTGLES_Wanted();
bool LTGLES_OutputSize(int* w, int* h);
void LTGLES_PresentRGBA(const unsigned char* rgba, int w, int h,
                        int x, int y, int dw, int dh);
