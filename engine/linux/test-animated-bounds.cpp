// Synthetic models only. This tests the same pose/skin math used by both
// backends, without game assets, a display or an OpenGL context.
#include "ltabc.h"
#include "ltmodeldraw.h"
#include "ltworld.h"
#include "ltworldvis.h"
#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <limits>

using namespace LTModelDraw;

static LTABCWeight weight(unsigned node, float bias, float x, float y, float z)
{
    LTABCWeight w{};
    w.m_nNode = node;
    w.m_fBias = bias;
    w.m_Offset[0] = x*bias;
    w.m_Offset[1] = y*bias;
    w.m_Offset[2] = z*bias;
    return w;
}

static LTABCTransform key(float x, float y, float z, float angle)
{
    LTABCTransform k{};
    k.m_Pos[0]=x; k.m_Pos[1]=y; k.m_Pos[2]=z;
    k.m_Quat[2]=std::sin(angle*0.5f);
    k.m_Quat[3]=std::cos(angle*0.5f);
    return k;
}

static void checkContained(const CLTABCModel& model, const LTModelPose& pose,
                           const float* placement, bool mirror, const VisibilityBox& b)
{
    assert(b.valid);
    for (const auto& piece : model.GetPieces())
        if (!piece.m_Lods.empty())
            for (const auto& v : piece.m_Lods[0].m_Verts)
            {
                float p[3], world[4];
                if (!SkinPosition(model, v, pose, p))
                    for (int k=0; k<3; ++k) p[k]=v.m_Pos[k];
                if (mirror) p[0]=-p[0];
                LT3D::TransformPoint(placement, p, world);
                for (int k=0; k<3; ++k)
                    assert(world[k]>=b.min[k] && world[k]<=b.max[k]);
            }
}

static void moveNode(unsigned n, float* matrix, void*)
{
    if (n==1) matrix[7] += 80;  // node-control offset after composition
}

// A minimal real BSP: the camera's PVS sees only the front of x=200.
// The actor's original object centre stays in the other cell.
static void buildVisibility(CLTWorldVis& vis, CLTWorldVis::View& view)
{
    CLTWorld world;
    auto& models=const_cast<std::vector<LTWorldModelHeader>&>(world.GetModels());
    models.resize(1);
    auto& m=models[0];
    m.m_nLeafs=2; m.m_bBodyParsed=true; m.m_nRootNode=0;
    m.m_Nodes.resize(3); m.m_Leaves.resize(2); m.m_Polys.resize(1);
    m.m_Points.resize(3);
    const float yz[3][2]={{0,0},{1,0},{0,1}};
    for (unsigned i=0; i<3; ++i)
    {
        m.m_Points[i].m_Pos[0]=200;
        m.m_Points[i].m_Pos[1]=yz[i][0];
        m.m_Points[i].m_Pos[2]=yz[i][1];
        LTWorldPolyVert pv{}; pv.m_nPoint=i;
        m.m_Polys[0].m_Verts.push_back(pv);
    }
    m.m_Nodes[0]={0,0xffff,{1,2}};
    m.m_Nodes[1]={0,0,{-2,-1}};
    m.m_Nodes[2]={0,1,{-2,-1}};
    for (auto& leaf : m.m_Leaves) leaf.m_nShare=-1;
    // Root's back bit=0, front bit=1, front child owns a visible leaf=1.
    m.m_Leaves[1].m_Lists.push_back({0,{6}});
    assert(vis.Build(world));
    const float camera[3]={400,0,0};
    assert(vis.LeafAt(camera)==1);
    assert(vis.ComputeView(1,view));
    assert(!view.m_bAll && vis.LeafCountIn(view)==1);
}

int main()
{
    CLTABCModel model;
    auto& nodes=const_cast<std::vector<LTABCNode>&>(model.GetNodes());
    nodes.resize(2); nodes[0].m_nChildren=1;
    auto& pieces=const_cast<std::vector<LTABCPiece>&>(model.GetPieces());
    pieces.resize(1); pieces[0].m_Lods.resize(1);
    auto& v=pieces[0].m_Lods[0].m_Verts;

    // A vertex whose origin is on the other side of a visibility partition.
    LTABCVertex a{}; a.m_Weights={weight(0,0.95f,2,0,0)}; v.push_back(a);
    // Non-unit sums and multiple influences, including an innocuous zero.
    LTABCVertex b{}; b.m_Weights={weight(0,0.6f,-7,4,0),
                                  weight(1,0.1f,0,-12,6),
                                  weight(1,0,0,0,0)}; v.push_back(b);
    LTABCVertex raw{}; raw.m_Pos[2]=8; v.push_back(raw);

    // Real clip sampling, interrupted fade and overlay on the same hierarchy.
    auto& anims=const_cast<std::vector<LTABCAnim>&>(model.GetAnims());
    anims.resize(3);
    for (unsigned i=0; i<3; ++i)
    {
        auto& an=anims[i];
        an.m_Keyframes.resize(2);
        an.m_Keyframes[1].m_nTime=1000;
        an.m_Transforms.resize(2);
        an.m_Transforms[0]={key(0,0,0,0),key(300.0f+200*i,0,0,0.4f*i)};
        an.m_Transforms[1]={key(3,0,0,0),key(3,10,0,0.5f*i)};
    }
    auto& sets=const_cast<std::vector<LTABCWeightSet>&>(model.GetWeightSets());
    sets.resize(1); sets[0].m_Weights={0,2};
    Layer overlay{2,0,0,1,0.75f};

    AnimatedVisibilityBounds cached;
    if (std::getenv("LT_NOBIASNORM"))
    {
        assert(!BuildAnimatedVisibilityBounds(model,cached));
        puts("legacy non-normalized skinning: fail-open PASS");
        return 0;
    }
    assert(BuildAnimatedVisibilityBounds(model,cached));

    LTModelPose pose;
    float placement[16]; LT3D::Identity(placement);
    assert(BuildPoseSpan(model,0,0,1,1,pose,nullptr,nullptr,nullptr,0));
    VisibilityBox bounds;
    assert(PosedVisibilityBounds(cached,pose,placement,false,bounds));
    checkContained(model,pose,placement,false,bounds);
    // The old sphere (centred at 0, even with generous padding) cannot
    // reach a hypothetical visible region beginning at x=200. The new
    // box contains the mesh when it travels there and retains static verts.
    assert(bounds.max[0]>300);
    assert(bounds.min[0]<=0);
    CLTWorldVis vis; CLTWorldVis::View view;
    buildVisibility(vis,view);
    const float oldLo[3]={-100,-100,-100}, oldHi[3]={100,100,100};
    assert(!vis.BoxVisibleIn(view,oldLo,oldHi));
    assert(vis.BoxVisibleIn(view,bounds.min,bounds.max));
    assert(BuildPoseSpan(model,0,0,1,0,pose,nullptr,nullptr,nullptr,0));
    assert(PosedVisibilityBounds(cached,pose,placement,false,bounds));
    assert(bounds.max[0]<200);  // the same cached mesh can still be culled
    assert(!vis.BoxVisibleIn(view,bounds.min,bounds.max));

    // Cross-fades, additional animation trackers, callback-driven bones.
    auto snapshot=std::make_shared<TransitionPose>();
    assert(CaptureTransitionPose(model,0,0,1,0.87f,nullptr,*snapshot,
                                 &overlay,1,true));
    BlendFrom fade;
    fade.m_nAnim=0; fade.m_nKey=1; fade.m_pSnapshot=snapshot;

    for (int i=0; i<=20; ++i)
    {
        const float frac=i/20.0f;
        fade.m_fWeight=frac;
        assert(BuildPoseSpan(model,1,0,1,frac,pose,moveNode,nullptr,&overlay,1,&fade));
        const float q[4]={0,std::sin(frac),0,std::cos(frac)};
        const float pos[3]={-250,20,900}; // includes binding/placement translation
        LT3D::FromQuatPos(q,pos,placement);
        for (int r=0; r<3; ++r)
        {
            placement[r*4]*=1.5f;
            placement[r*4+1]*=0.4f;
            placement[r*4+2]*=2.2f;
        }
        for (bool mirror : {false,true})
        {
            assert(PosedVisibilityBounds(cached,pose,placement,mirror,bounds));
            checkContained(model,pose,placement,mirror,bounds);
        }
    }

    // Invalid input is unknown, not a usable empty AABB.
    LTModelPose wrong;
    assert(!PosedVisibilityBounds(cached,wrong,placement,false,bounds));
    assert(!bounds.valid);
    const float saved=pose.m_Node[15];
    pose.m_Node[15]=0.5f;
    assert(!PosedVisibilityBounds(cached,pose,placement,false,bounds));
    pose.m_Node[15]=saved;
    pose.m_Node[3]=std::numeric_limits<float>::quiet_NaN();
    assert(!PosedVisibilityBounds(cached,pose,placement,false,bounds));
    assert(!bounds.valid);
    v[0].m_Weights[0].m_fBias=-0.5f;
    assert(!BuildAnimatedVisibilityBounds(model,cached));
    v[0].m_Weights[0]=weight(99,1,0,0,0);
    assert(!BuildAnimatedVisibilityBounds(model,cached));
    v[0].m_Weights[0]=weight(0,0,0,0,0);
    assert(!BuildAnimatedVisibilityBounds(model,cached));
    v[0].m_Weights[0]=weight(0,1,0,0,0);
    v[0].m_Weights[0].m_Offset[1]=std::numeric_limits<float>::infinity();
    assert(!BuildAnimatedVisibilityBounds(model,cached));
    puts("animated visibility bounds: PASS");
}
