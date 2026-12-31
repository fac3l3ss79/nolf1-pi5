// Stage 4: synthetic math and the real CPU model-draw path (no game data).
#include "ltabc.h"
#include "ltmodeldraw.h"
#include "../world/ltmodellightfill.h"
#include <cassert>
#include <cmath>
#include <limits>
#include <vector>

using namespace LTModelDraw;
using namespace LTModelVertexLight;
static bool near(float a, float b) { return std::fabs(a-b) < 2e-6f; }

struct Capture : ISink
{
    std::vector<LT3DVert> vertices;
    void Tri(const LT3DTexture*, const float [3][3], const LT3DVert* v) override
    { vertices.insert(vertices.end(), v, v+3); }
};

int main(int argc, char** argv)
{
    if (argc == 2)
    {
        assert(near(LTModelLightFill::VertexAttenuationBlend(), std::strtof(argv[1], nullptr)));
        return 0;
    }
    const float origin[3] = {0,0,0};
    Point light{};
    assert(Configure(light, origin, 100.f, .75f));
    const float closest[3] = {50,0,0}, other[3] = {75,0,0}, edge[3] = {100,0,0};
    assert(near(Scale(light, closest, .25f), 1.f));
    assert(near(Scale(light, other, .25f), .75f+.25f*(.4375f/.75f)));
    assert(near(Scale(light, edge, .25f), .75f));
    assert(near(Scale(light, edge, 1.f), 0.f));
    assert(Scale(light, other, 0.f)==1.f);
    assert(Scale(light, origin, 1.f)==1.f); // peak never exceeds calibrated reference
    const float nan = std::numeric_limits<float>::quiet_NaN(), bad[3]={nan,0,0};
    assert(Scale(light,bad,.25f)==1.f);
    assert(!Configure(light, bad, 100.f, .75f));
    assert(light.invRadius2==0.f);
    assert(!Configure(light, origin, 0.f, .75f));
    assert(!Configure(light, origin, 100.f, 0.f));
    assert(!Configure(light, origin, 100.f, nan));

    // Make sure local ambient + direct replace only the selected source.
    assert(Configure(light, origin, 100.f, .75f));
    float direct[3]={.30f,.15f,.05f};
    for (int k=0;k<3;++k) light.ambient[k]=.20f;
    for (float dd : {-1.f,0.f,.5f,1.f})
        for (float blend : {0.f,.25f,.5f,1.f})
        {
            float rgb[3]={.4f,.4f,.4f};
            const float scale=Scale(light,edge,blend);
            Add(rgb,light,direct,dd,scale);
            for (int k=0;k<3;++k)
            {
                const float legacy=.4f+std::max(dd,0.f)*direct[k];
                assert(near(rgb[k],.2f+scale*(.2f+std::max(dd,0.f)*direct[k])));
                assert(rgb[k]>=.2f-1e-6f && rgb[k]<=legacy+1e-6f);
            }
        }

    // Real Draw: a posed, mirrored, scaled character with an origin offset.
    // The light and posed vertices are world-space; the normal transform
    // deliberately differs from the full model placement.
    CLTABCModel model;
    auto& nodes=const_cast<std::vector<LTABCNode>&>(model.GetNodes());
    nodes.resize(1);
    LT3D::Identity(nodes[0].m_Matrix);
    LTModelPose pose;
    pose.m_Node.resize(16);
    LT3D::Identity(pose.m_Node.data());
    pose.m_Node[3]=3.f;
    auto& pieces=const_cast<std::vector<LTABCPiece>&>(model.GetPieces());
    pieces.resize(1);
    pieces[0].m_Lods.resize(1);
    auto& lod=pieces[0].m_Lods[0];
    LTABCFace face{};
    const float offsets[3]={1.f,2.f,4.f};
    for (int i=0;i<3;++i)
    {
        LTABCVertex v{};
        v.m_Pos[0]=100.f; // wrong bind position would make every vertex dark
        v.m_Normal[0]=i==1?1.f:-1.f;
        LTABCWeight w{};
        w.m_nNode=0; w.m_fBias=.5f; w.m_Offset[0]=offsets[i]*.5f;
        v.m_Weights.push_back(w);
        lod.m_Verts.push_back(v);
        face.m_Verts[i].m_nIndex=i;
    }
    lod.m_Faces.push_back(face);
    float world[16], place[16], clip[16];
    const float pos[3]={20,10,0}, quat[4]={0,0,0,1};
    const float scale[3]={2,1,1}, ofs[3]={1,0,0};
    BuildObjectFrames(pos,quat,scale,ofs,true,1.f,world,place);
    LT3D::Identity(clip);
    LT3DTarget target;
    LTModelLighting lighting{};
    lighting.m_nLights=2;
    lighting.m_nVertexLights=1;
    lighting.m_VertexBlend=.25f;
    for (int k=0;k<16;++k) lighting.m_VertexWorld[k]=place[k];
    const float source[3]={12,10,0}; // posed vertex x = 10,8,4
    assert(Configure(lighting.m_Vertex[0],source,8.f,.9375f));
    for (int k=0;k<3;++k)
    {
        lighting.m_Ambient[k]=.4f;
        lighting.m_Color[0][k]=.3f;
        lighting.m_Color[1][k]=.05f; // untouched legacy directional light
        lighting.m_Vertex[0].ambient[k]=.2f;
    }
    lighting.m_Dir[0][0]=lighting.m_Dir[1][0]=-1.f;
    auto draw=[&] {
        Capture capture;
        assert(Draw(target,model,clip,world,nullptr,0,0,false,&pose,
                    &capture,false,&lighting,1).m_nTriangles==1);
        assert(capture.vertices.size()==3);
        return capture.vertices;
    };
    const auto lit=draw();
    assert(near(lit[0].m_R,.75f));                      // closest, facing light
    assert(near(lit[1].m_R,.2f+.2f*(.75f+.25f*.75f/.9375f))); // rear-facing
    assert(near(lit[2].m_R,.25f+.5f*.75f));            // outside radius (25% blend)
    for (const auto& v : lit) assert(near(v.m_R,v.m_G) && near(v.m_G,v.m_B));
    lighting.m_VertexBlend=1.f;
    const auto full=draw();
    assert(near(full[0].m_R,.75f) && near(full[2].m_R,.25f));
    lighting.m_VertexBlend=0.f;
    const auto legacy=draw();
    assert(near(legacy[0].m_R,.75f) && near(legacy[1].m_R,.4f) && near(legacy[2].m_R,.75f));
    lighting.m_nVertexLights=0;
    lighting.m_VertexBlend=.25f;
    const auto unselected=draw();
    for (int i=0;i<3;++i) assert(unselected[i].m_R==legacy[i].m_R);

    std::puts("Model per-vertex attenuation: math and actual draw path passed");
}
