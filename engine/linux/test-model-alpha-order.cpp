// Synthetic meshes only: no game assets or GPU needed.
#include "ltabc.h"
#include "ltmodeldraw.h"
#include <cassert>
#include <cstdio>
#include <cstring>
#include <vector>

struct Capture : LTModelDraw::ISink
{
    std::vector<const LT3DTexture*> order;
    void Tri(const LT3DTexture* t, const float [3][3], const LT3DVert*) override
    { order.push_back(t); }
};

static void addFace(LTABCPiece& p, float z)
{
    if (p.m_Lods.empty()) p.m_Lods.resize(1);
    auto& l = p.m_Lods[0];
    const float xy[3][2] = {{-.8f,-.8f},{.8f,-.8f},{0,.8f}};
    LTABCFace f = {};
    for (int i=0; i<3; ++i)
    {
        LTABCVertex v = {};
        v.m_Pos[0]=xy[i][0]; v.m_Pos[1]=xy[i][1]; v.m_Pos[2]=z;
        v.m_Normal[2]=1;
        f.m_Verts[i].m_nIndex=(unsigned short)l.m_Verts.size();
        l.m_Verts.push_back(v);
    }
    l.m_Faces.push_back(f);
}

int main(int argc, char**)
{
    const bool disabled = argc > 1;
    CLTABCModel model;
    // The test owns a mutable model; populate its pieces without an ABC file.
    auto& pieces = const_cast<std::vector<LTABCPiece>&>(model.GetPieces());
    pieces.resize(2);
    pieces[0].m_nTexture=0; pieces[1].m_nTexture=1;
    addFace(pieces[0], -2); // near label, deliberately first in file
    addFace(pieces[1], -4); // far surface, deliberately second
    unsigned char red[4]={255,0,0,255}, green[4]={0,255,0,255};
    LT3DTexture skins[2];
    for (int i=0;i<2;++i)
    {
        skins[i].m_pRGBA=i?green:red;
        skins[i].m_Width=skins[i].m_Height=1;
        skins[i].m_bBlend=true;
        skins[i].m_fConstAlpha=.999f;
        skins[i].m_bTexAlpha=true;
    }
    float proj[16];
    LT3D::Perspective(1.2f,1,.1f,100,proj);
    LT3DTarget target;
    Capture capture;
    LTModelDraw::LTModelLighting light = {};
    light.m_Ambient[0]=light.m_Ambient[1]=light.m_Ambient[2]=1;
    auto draw = [&](Capture* sink) {
        return LTModelDraw::Draw(target,model,proj,nullptr,skins,2,0,false,nullptr,sink,false,&light,0);
    };
    assert(LTModelDraw::AlphaFaceSortNeeded(model,skins,2,0)==!disabled);
    assert(draw(&capture).m_nTriangles==2);
    assert(capture.order.size()==2);
    assert(capture.order[0]==&skins[disabled?0:1]);
    assert(capture.order[1]==&skins[disabled?1:0]);

    // Actual software compositing: the near solid label must win; old order
    // produces the far surface on top. Both triangles cover the centre pixel.
    unsigned char pixels[32*32*4]={};
    float depth[32*32]={};
    target.m_Width=target.m_Height=32;
    target.m_pRGBA=pixels; target.m_pDepth=depth;
    assert(draw(nullptr).m_nPixels>0);
    unsigned char* centre=pixels+(16*32+16)*4;
    assert(centre[disabled?1:0]>240 && centre[disabled?0:1]<5);
    assert(depth[16*32+16]==0); // glass continues to test depth but never writes it
    red[3]=128;
    std::memset(pixels,0,sizeof pixels);
    draw(nullptr);
    if (!disabled) assert(centre[0]>120 && centre[0]<140 && centre[1]>120 && centre[1]<140);

    // Flip near/far using an alternate view matrix, keeping both in front.
    float turn[16], reversed[16];
    LT3D::Identity(turn); turn[10]=-1; turn[11]=-6;
    LT3D::Multiply(proj,turn,reversed);
    std::memcpy(proj,reversed,sizeof proj);
    capture.order.clear(); draw(&capture);
    assert(capture.order[0]==&skins[0] && capture.order[1]==&skins[1]);

    // Equal-depth faces keep file order.
    float z=-2;
    for (auto& v : pieces[1].m_Lods[0].m_Verts) v.m_Pos[2]=z;
    capture.order.clear(); draw(&capture);
    assert(capture.order[0]==&skins[0] && capture.order[1]==&skins[1]);

    // Additive and opaque are never sorted, including mixed modes.
    skins[1].m_nBlendOp=1;
    assert(!LTModelDraw::AlphaFaceSortNeeded(model,skins,2,0));
    skins[0].m_nBlendOp=1;
    assert(!LTModelDraw::AlphaFaceSortNeeded(model,skins,2,0));
    skins[0].m_nBlendOp=skins[1].m_nBlendOp=0;
    skins[0].m_bBlend=skins[1].m_bBlend=false;
    assert(!LTModelDraw::AlphaFaceSortNeeded(model,skins,2,0));
    skins[0].m_bBlend=skins[1].m_bBlend=true;
    for (int i=0;i<1023;++i) addFace(pieces[1],-2);
    assert(!LTModelDraw::AlphaFaceSortNeeded(model,skins,2,0));

    std::printf("model alpha ordering: %s checks passed\n",disabled?"legacy":"sorted");
}
