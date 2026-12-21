// Linux software-only renderer: all Metal capabilities report unavailable.
#include "ltmetal.h"
#include <cstdio>

bool LTMetal_Available() { return false; }
bool LTMetal_Attach(int nWidth, int nHeight) { return false; }
void LTMetal_Shutdown() {  }
bool LTMetal_SelfTest(char* pErr, int nErrBytes) { if (pErr && nErrBytes>0) std::snprintf(pErr,nErrBytes,"%s",LTMetal_LastError()); return false; }
bool LTMetal_BeginFrame(float fR, float fG, float fB) { return false; }
void LTMetal_ClearDepth() {  }
bool LTMetal_BeginReflection(int nSlot, int nWidth, int nHeight) { return false; }
void LTMetal_EndReflection() {  }
void LTMetal_ResumeAfterReflections() {  }
unsigned int LTMetal_ReflectionTexture(int nSlot) { return 0; }
bool LTMetal_BeginOffscreen(int nWidth, int nHeight, float fR, float fG, float fB) { return false; }
bool LTMetal_ReadPixels(unsigned char* pRGBA, int nWidth, int nHeight) { return false; }
void LTMetal_EndFrame() {  }
unsigned int LTMetal_CreateTexture(const unsigned char* const* ppLevels,
                                   const int* pW, const int* pH, int nLevels,
                                   bool bCutout, float fAlphaRef) { return 0; }
void LTMetal_UpdateTextureRegion(unsigned int nTexture, int x, int y, int w, int h,
                                 const unsigned char* pRGBA, int nStride) {  }
void LTMetal_SetLightMap(unsigned int nTexture, float fScale) {  }
void LTMetal_SetDynLights(const LT3DDynLights* p) {  }
void LTMetal_DrawTris(const float* pMVP, unsigned int nTexture,
                      const LTMetalVert* pVerts, int nVerts,
                      bool bAlphaTest, float fAlphaRef, bool bBlend,
                      float fConstAlpha, bool bTexAlpha,
                      int nBlendOp) {  }
void LTMetal_DrawEnvTris(const float* pMVP, unsigned int nTexture, unsigned int nEnvTexture,
                         const LTMetalEnvVert* pVerts, int nVerts,
                         bool bAlphaTest, float fAlphaRef, bool bBaseAlpha,
                         bool bChrome) {  }
unsigned int LTMetal_CreateBuffer(const LTMetalVert* pVerts, int nVerts) { return 0; }
void LTMetal_FreeBuffer(unsigned int nBuffer) {  }
void LTMetal_DrawTrisFrom(const float* pMVP, unsigned int nTexture,
                          unsigned int nBuffer, int nFirst, int nVerts,
                          bool bAlphaTest, float fAlphaRef, bool bBlend,
                          float fConstAlpha, bool bTexAlpha,
                          int nBlendOp) {  }
unsigned int LTMetal_CreateIndexBuffer(const unsigned int* pIdx, int nIdx) { return 0; }
void LTMetal_DrawTrisFromIndexed(const float* pMVP, unsigned int nTexture,
                                 unsigned int nBuffer, unsigned int nIndexBuf,
                                 int nFirst, int nCount,
                                 bool bAlphaTest, float fAlphaRef, bool bBlend,
                                 float fConstAlpha, bool bTexAlpha,
                                 int nBlendOp) {  }
void LTMetal_SetFog(bool bOn, float fNear, float fFar, const float* pRGB255) {  }
void LTMetal_SetFogRange(float fKX, float fKY) {  }
void LTMetal_SetWorldCull(int nMode) {  }
unsigned int LTMetal_CreateSkinMesh(const LTMetalSkinVert* pVerts, int nVerts,
                                    const LTMetalSkinWeight* pWeights, int nWeights,
                                    const LTMetalSkinCorner* pCorners, int nCorners) { return 0; }
void LTMetal_FreeSkinMesh(unsigned int nMesh) {  }
int LTMetal_PushPalette(const float* pPalette, int nNodes) { return -1; }
void LTMetal_DrawSkinned(const float* pMVP, unsigned int nTexture, unsigned int nMesh,
                         int nFirstCorner, int nCorners, const LTMetalSkinDraw& sd,
                         bool bAlphaTest, float fAlphaRef, bool bBlend,
                         float fConstAlpha, bool bTexAlpha, int nBlendOp) {  }
bool LTMetal_SkinningAvailable() { return false; }
bool LTMetal_CompAttach() { return false; }
bool LTMetal_CompOutputSize(int* pW, int* pH) { return false; }
bool LTMetal_BeginScene(int nOutW, int nOutH, int vx, int vy, int vw, int vh, bool bClear) { return false; }
void LTMetal_SceneLightScale(const float* pScale3, const float* pAdd3) {  }
void LTMetal_EndScene() {  }
bool LTMetal_Composite(const unsigned char* pB, const unsigned char* pG,
                       int nLayerW, int nLayerH, const LTCompMap& map,
                       int nOutW, int nOutH, bool bPresent, unsigned char* pRead) { return false; }
void LTMetal_CompFrameEnd() {  }
bool LTMetal_TakeGpuTime(double* pMs, int* pnFrames, int* pnErrors) { return false; }
void LTMetal_CompShutdown() {  }
unsigned int LTMetal_FrameTriangles() { return 0; }
const char* LTMetal_LastError() { return "Metal is unavailable on Linux; using the upstream CPU renderer"; }
void LTMetal_DrawCanvas(const float* pMVP, unsigned int nTexture,
                        const LTMetalCanvasVert* pVerts, int nVerts,
                        const LTMetalCanvasState& s) {  }
