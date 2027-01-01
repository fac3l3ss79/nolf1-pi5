#include "ltabc.h"
#include "ltmodeldraw.h"
#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstdlib>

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
    // A cutscene switches main clips and disables its old overlay in the
    // same game update. Its first visible frame must still include the old
    // overlay and must not apply the new overlay twice.
    auto& sets=const_cast<std::vector<LTABCWeightSet>&>(model.GetWeightSets());
    sets.resize(2);
    sets[0].m_Weights={0.0f,1.0f};
    sets[1].m_Weights={0.0f,2.0f};
    Layer oldLayer{2,0,0,1,0.65f};
    Layer newLayer{1,0,1,1,0.8f};
    assert(BuildPoseSpan(model,0,k0,k1,f,before,nullptr,nullptr,&oldLayer,1));
    auto full=std::make_shared<TransitionPose>();
    assert(CaptureTransitionPose(model,0,k0,k1,f,nullptr,*full,&oldLayer,1,true));
    assert(full->includesLayers);
    fade.m_pSnapshot=full; fade.m_fWeight=0;
    assert(BuildPoseSpan(model,1,0,0,0,after,nullptr,nullptr,&newLayer,1,&fade));
    checkPose(before,after);
    assert(BuildPoseSpan(model,1,0,0,0,after,nullptr,nullptr,nullptr,0,&fade));
    checkPose(before,after);

    // New clip is already progressing during the visual-only fade.
    fade.m_fWeight=0.5f;
    assert(BuildPoseSpan(model,1,0,1,0.3f,before,nullptr,nullptr,&newLayer,1,&fade));
    auto fullInterrupted=std::make_shared<TransitionPose>();
    assert(CaptureTransitionPose(model,1,0,1,0.3f,&fade,*fullInterrupted,&newLayer,1,true));
    next.m_pSnapshot=fullInterrupted; next.m_fWeight=0;
    assert(BuildPoseSpan(model,1,0,0,0,after,nullptr,nullptr,nullptr,0,&next));
    checkPose(before,after); // same-animation restart during the previous fade
    next.m_fWeight=1;
    assert(BuildPoseSpan(model,1,0,1,0.8f,after,nullptr,nullptr,&newLayer,1,&next));
    assert(BuildPoseSpan(model,1,0,1,0.8f,before,nullptr,nullptr,&newLayer,1));
    checkPose(before,after);

    // Switching from an ordinary main-only fade to a full snapshot must
    // preserve the exact pose with its currently active layer as well.
    fade.m_pSnapshot=snap; fade.m_fWeight=0.25f;
    assert(BuildPoseSpan(model,1,0,0,0,before,nullptr,nullptr,&newLayer,1,&fade));
    auto mixed=std::make_shared<TransitionPose>();
    assert(CaptureTransitionPose(model,1,0,0,0,&fade,*mixed,&newLayer,1,true));
    next.m_pSnapshot=mixed; next.m_fWeight=0;
    assert(BuildPoseSpan(model,2,0,0,0,after,nullptr,nullptr,&oldLayer,1,&next));
    checkPose(before,after);

    // A parent ABC has its own binding block and independent blocks for
    // inherited animations. The merged animation index is not a local index.
    an.resize(7);
    bindings.resize(3);
    bindings[1].resize(2);
    bindings[1][0].m_sName="ChildIdle";
    bindings[1][0].m_Translation[0]=42;
    bindings[1][1].m_sName="ChildRun";
    bindings[1][1].m_Translation[0]=-12;
    bindings[2].resize(1);
    bindings[2][0].m_sName="ChildIdle";
    bindings[2][0].m_Translation[0]=99;
    // The animation and binding lists intentionally have different orders.
    an[3].m_sName="childrun"; an[3].m_nBindingChild=1; an[3].m_nBindingIndex=0;
    an[4].m_sName="ChildIdle"; an[4].m_nBindingChild=2; an[4].m_nBindingIndex=0;
    an[5].m_sName="Missing"; an[5].m_nBindingChild=1; an[5].m_nBindingIndex=0;
    an[6].m_sName="ChildIdle"; an[6].m_nBindingChild=1; an[6].m_nBindingIndex=0;
    float inherited[3]={123, 0, 0};
    if (std::getenv("LT_LEGACYCHILDORIGIN"))
    {
        assert(!model.GetOriginOffset(3,inherited));
        check(inherited[0],123);
    }
    else
    {
        assert(model.GetOriginOffset(3,inherited)); check(inherited[0],-12);
        assert(model.GetOriginOffset(4,inherited)); check(inherited[0],99);
        assert(!model.GetOriginOffset(5,inherited)); check(inherited[0],99);
        assert(model.GetOriginOffset(6,inherited)); check(inherited[0],42);
        // Same blended offset is used by renderer and server-side attachments.
        an[6].m_Keyframes=an[0].m_Keyframes;
        an[6].m_Transforms=an[0].m_Transforms;
        auto childSnap=std::make_shared<TransitionPose>();
        assert(CaptureTransitionPose(model,6,0,1,0.5f,nullptr,*childSnap));
        check(childSnap->origin[0],42);
        BlendFrom childFade;
        childFade.m_nAnim=6; childFade.m_fWeight=0.25f;
        childFade.m_pSnapshot=childSnap;
        BlendOriginOffset(model,3,&childFade,inherited); check(inherited[0],28.5f);
    }
    assert(model.GetOriginOffset(1,inherited)); check(inherited[0],10);
    // A stationary terminal joint can rotate abruptly without a position
    // change. Use synthetic rigid transforms; no original game assets.
    LTModelPose oldPose, newPose;
    oldPose.m_Node={1,0,0,0, 0,1,0,0, 0,0,1,0, 0,0,0,1};
    newPose.m_Node={-1,0,0,0, 0,-1,0,0, 0,0,1,0, 0,0,0,1};
    float origin[3]={0,0,0};
    TransitionMotion motion;
    assert(MeasureTransitionMotion(oldPose,newPose,origin,origin,1,motion));
    check(motion.maxNodeDistance,0);
    check(motion.maxNodeAngleDegrees,180);
    check(AdaptiveCinematicFade(0.15f,100,motion,2),0.26f);
    check(AdaptiveCinematicFade(0,100,motion,2),0.26f);
    check(AdaptiveCinematicFade(0,100,motion,0.2f),0.06f);
    check(AdaptiveCinematicFade(0.15f,100,motion,0.2f),0.15f);
    check(AdaptiveCinematicFade(0.5f,100,motion,0.2f),0.5f);
    // Identical and small changes do not generate first-camera candidates.
    assert(MeasureTransitionMotion(oldPose,oldPose,origin,origin,1,motion));
    check(AdaptiveCinematicFade(0,100,motion,2),0);
    newPose=oldPose; newPose.m_Node[3]=30;
    assert(MeasureTransitionMotion(oldPose,newPose,origin,origin,1,motion));
    check(motion.maxNodeDistance,30);
    check(AdaptiveCinematicFade(0.15f,100,motion,2),0.24f);
    newPose.m_Node[3]=80;
    assert(MeasureTransitionMotion(oldPose,newPose,origin,origin,1,motion));
    check(AdaptiveCinematicFade(0.15f,100,motion,2),0.35f);
    // Large authored origin changes need entrance/root-motion investigation.
    float relocated[3]={80,0,0};
    assert(MeasureTransitionMotion(oldPose,newPose,origin,relocated,1,motion));
    check(AdaptiveCinematicFade(0,100,motion,2),0);
    check(AdaptiveCinematicFade(0.15f,100,motion,2),0.15f);
    check(AdaptiveCinematicFade(0.15f,0,motion,2),0.15f);
    newPose.m_Node[0]=0;
    assert(!MeasureTransitionMotion(oldPose,newPose,origin,origin,1,motion));
    puts("cinematic animation continuity, binding offsets and A2 adaptive limits: PASS");
}
