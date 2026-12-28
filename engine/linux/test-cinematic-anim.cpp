#include "ltabc.h"
#include "ltmodeldraw.h"
#include <cassert>
#include <cmath>
#include <cstdio>

using namespace LTModelDraw;
static void check(float a, float b) { assert(std::fabs(a-b) < 0.0001f); }
static void checkPose(const LTModelPose& a, const LTModelPose& b)
{
    assert(a.m_Node.size()==b.m_Node.size());
    for (size_t i=0; i<a.m_Node.size(); ++i) check(a.m_Node[i],b.m_Node[i]);
}
static LTABCTransform key(float x, float angle)
{
    LTABCTransform k{};
    k.m_Pos[0]=x;
    k.m_Quat[2]=std::sin(angle*0.5f);
    k.m_Quat[3]=std::cos(angle*0.5f);
    return k;
}
int main()
{
    CLTABCModel model;
    // The object is non-const; populate its synthetic data through the
    // read-only loader accessors. No game assets or original animations used.
    auto& nodes=const_cast<std::vector<LTABCNode>&>(model.GetNodes());
    nodes.resize(2); nodes[0].m_nChildren=1;
    auto& an=const_cast<std::vector<LTABCAnim>&>(model.GetAnims());
    an.resize(3);
    for (unsigned a=0;a<3;++a)
    {
        an[a].m_Keyframes.resize(2);
        an[a].m_Keyframes[1].m_nTime=100;
        an[a].m_Transforms.resize(2);
        an[a].m_Transforms[0]={key(float(a)*20,0.2f*a),key(float(a)*20+10,0.7f+0.2f*a)};
        an[a].m_Transforms[1]={key(5,0.1f*a),key(5,0.4f+0.1f*a)};
    }
    auto& bindings=const_cast<std::vector<std::vector<LTABCAnimBinding>>&>(model.GetAnimBindings());
    bindings.resize(1); bindings[0].resize(3);
    bindings[0][0].m_Translation[0]=2;
    bindings[0][1].m_Translation[0]=10;
    bindings[0][2].m_Translation[0]=20;

    // Switch midway between two original keys: first cross-fade frame must
    // match the old pose, not jump to the next key.
    unsigned k0=0,k1=0; float f=0;
    PoseKeys(model,0,0.025f,false,&k0,&k1,&f);
    check(f,0.25f);
    LTModelPose before, after;
    assert(BuildPoseSpan(model,0,k0,k1,f,before,nullptr,nullptr,nullptr,0));
    auto snap=std::make_shared<TransitionPose>();
    assert(CaptureTransitionPose(model,0,k0,k1,f,nullptr,*snap));
    check(snap->nodes[0].pos[0],2.5f);
    BlendFrom fade; fade.m_nAnim=0; fade.m_nKey=1; fade.m_pSnapshot=snap; fade.m_fWeight=0;
    assert(BuildPoseSpan(model,1,0,0,0,after,nullptr,nullptr,nullptr,0,&fade));
    checkPose(before,after);
    float ofs[3]; BlendOriginOffset(model,1,&fade,ofs); check(ofs[0],2);

    // Interrupted transition: the first frame of the second fade must match
    // the in-progress first fade, including bone rotation and origin offset.
    fade.m_fWeight=0.4f;
    assert(BuildPoseSpan(model,1,0,0,0,before,nullptr,nullptr,nullptr,0,&fade));
    BlendOriginOffset(model,1,&fade,ofs); check(ofs[0],5.2f);
    auto interrupted=std::make_shared<TransitionPose>();
    assert(CaptureTransitionPose(model,1,0,0,0,&fade,*interrupted));
    BlendFrom next; next.m_nAnim=1; next.m_pSnapshot=interrupted; next.m_fWeight=0;
    assert(BuildPoseSpan(model,2,0,0,0,after,nullptr,nullptr,nullptr,0,&next));
    checkPose(before,after);
    BlendOriginOffset(model,2,&next,ofs); check(ofs[0],5.2f);

    // Final frame agrees with the unblended destination.
    next.m_fWeight=1;
    assert(BuildPoseSpan(model,2,0,0,0,after,nullptr,nullptr,nullptr,0,&next));
    assert(BuildPoseSpan(model,2,0,0,0,before,nullptr,nullptr,nullptr,0));
    checkPose(before,after);
    BlendOriginOffset(model,2,&next,ofs); check(ofs[0],20);
    puts("cinematic animation continuity: PASS");
}
