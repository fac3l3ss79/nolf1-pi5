#include "ltanimtimeline.h"
#include "ltabc.h"
#include "ltmodeldraw.h"
#include "lt3d.h"
#include <cassert>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

using namespace LTModelDraw;
static void check(float a,float b) { assert(std::fabs(a-b)<0.0002f); }

int main()
{
    using namespace LTAnimTimeline;
    struct Key { int m_nTime; std::string m_sCommand; };
    const std::vector<Key> keys={{0,"open"},{25,"step"},{100,"end"}};
    std::vector<std::string> events;
    auto emit=[&](const Key& k){events.push_back(k.m_sCommand);};
    CrossedKeys(keys,-1,-5,true,emit); assert(events.empty());
    CrossedKeys(keys,-1,25,true,emit);
    assert((events==std::vector<std::string>{"open","step"}));
    events.clear();
    CrossedKeys(keys,25,125,true,emit);
    assert((events==std::vector<std::string>{"end","open","step"}));
    events.clear();
    CrossedKeys(keys,90,100,true,emit);
    assert((events==std::vector<std::string>{"end","open"}));
    events.clear();
    CrossedKeys(keys,100,100,true,emit); assert(events.empty());
    CrossedKeys(keys,100,300,true,emit);
    assert((events==std::vector<std::string>{"step","end","open","step","end","open"}));
    events.clear();
    CrossedKeys(keys,-1,10000000,true,emit); assert(events.size()<=12);
    events.clear();
    CrossedKeys(keys,25,900,false,emit); assert((events==std::vector<std::string>{"end"}));
    events.clear();
    const std::vector<Key> zero={{0,"only"}};
    CrossedKeys(zero,-1,0,false,emit); CrossedKeys(zero,0,100,false,emit);
    assert((events==std::vector<std::string>{"only"}));
    check(SampleMs(125,100,true),25);
    check(SampleMs(125,100,false),100);
    check(SampleMs(-25,100,false),0);
    assert(!Done(-1,0,false) && Done(0,0,false) && !Done(200,100,true));
    check(ClockMs(2.25,2.0),ClockMs(4.25,4.0));

    CLTABCModel model;
    auto& nodes=const_cast<std::vector<LTABCNode>&>(model.GetNodes());
    nodes.resize(1);
    auto& anims=const_cast<std::vector<LTABCAnim>&>(model.GetAnims());
    anims.resize(2);
    auto& a=anims[0];
    a.m_Keyframes.resize(2); a.m_Keyframes[1].m_nTime=100;
    a.m_Transforms.resize(1);
    LTABCTransform x{}, y{};
    x.m_Quat[3]=2; y.m_Quat[2]=-0.777817459f; y.m_Quat[3]=-0.777817459f;
    y.m_Pos[0]=10;
    a.m_Transforms[0]={x,y};
    LTModelPose pose;
    assert(BuildPoseSpan(model,0,0,1,0.5f,pose,nullptr,nullptr,nullptr,0));
    const float* m=pose.Get(0);
    check(m[3],5);
    check(m[0],0.70710678f);
    check(std::fabs(m[1]),0.70710678f);
    check(m[0]*m[0]+m[1]*m[1]+m[2]*m[2],1);
    check(m[0]*m[4]+m[1]*m[5]+m[2]*m[6],0);
    auto& bindings=const_cast<std::vector<std::vector<LTABCAnimBinding>>&>(model.GetAnimBindings());
    bindings.resize(1); bindings[0].resize(2);
    bindings[0][0].m_Translation[0]=2; bindings[0][1].m_Translation[0]=10;
    BlendFrom old; old.m_nAnim=0; old.m_fWeight=0.25f;
    float offset[3]; BlendOriginOffset(model,1,&old,offset); check(offset[0],4);

    const float pos[]={100,10,20}, quat[]={0,0,0,2}, scale[]={2,3,4}, root[]={5,2,-1};
    float world[16], place[16], out[4];
    BuildObjectFrames(pos,quat,scale,root,true,1,world,place);
    check(place[3],90); check(place[7],16); check(place[11],16);
    check(world[3],place[3]); check(world[7],place[7]); check(world[11],place[11]);
    check(world[0],1); check(place[0],2); check(place[5],3); check(place[10],4);
    const float mirroredNode[]={-3,4,5};
    LT3D::TransformPoint(place,mirroredNode,out);
    check(out[0],84); check(out[1],28); check(out[2],36);
    puts("animation system: clock, loop keys, quaternion, root blend and scaled placement OK");
}
