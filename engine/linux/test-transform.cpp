// Asset-free regression test for shared client/server transform math.
#include "windows.h"
#include "lithtech.h"
#include "ilttransform.h"
#include <cassert>
#include <cmath>
#include <cstdio>
#include <limits>
#include "ltstub.h"

static bool closeEnough(float a,float b) { return std::fabs(a-b)<0.001f; }
static void point(const LTVector& v,float x,float y,float z)
{ assert(closeEnough(v.x,x)&&closeEnough(v.y,y)&&closeEnough(v.z,z)); }
static void same(ILTTransform& api,LTransform a,LTransform b)
{
    LTMatrix m,n;
    assert(api.ToMatrix(a,m)==LT_OK && api.ToMatrix(b,n)==LT_OK);
    for(int r=0;r<4;r++)for(int c=0;c<4;c++)assert(closeEnough(m.m[r][c],n.m[r][c]));
}
int main()
{
    // This is the actual base class inherited by both runtime hosts.
    ILTTransform api;
    LTransform parent,local,global,result,inv,identity;
    const float s=std::sqrt(0.5f);
    parent.m_Pos.Init(100,20,-40); parent.m_Rot.Init(0,s,0,s);
    local.m_Pos.Init(0,5,12); local.m_Rot.Init(s,0,0,s);
    identity.m_Pos.Init(0,0,0); identity.m_Rot.Init();
    assert(api.Multiply(global,parent,local)==LT_OK);
    point(global.m_Pos,112,25,-40);
    assert(api.Difference(result,global,parent)==LT_OK); same(api,result,local);
    assert(api.Inverse(inv,parent)==LT_OK);
    assert(api.Multiply(result,parent,inv)==LT_OK); same(api,result,identity);
    assert(api.Multiply(result,inv,parent)==LT_OK); same(api,result,identity);
    LTMatrix m;assert(api.ToMatrix(global,m)==LT_OK);
    assert(api.FromMatrix(result,m)==LT_OK);same(api,result,global);
    // Aliased output must be safe (the input is still needed).
    result=parent;assert(api.Multiply(result,result,local)==LT_OK);same(api,result,global);
    assert(api.Difference(result,result,parent)==LT_OK);same(api,result,local);
    // A scaled unit quaternion represents the same rotation.
    result=parent;for(float& q:result.m_Rot.m_Quat)q*=2; same(api,result,parent);
    // A non-rigid or non-finite matrix cannot be represented.
    m.Identity(); m.m[0][0]=2;assert(api.FromMatrix(result,m)==LT_INVALIDPARAMS);same(api,result,identity);
    m.Identity(); m.m[0][0]=-1;assert(api.FromMatrix(result,m)==LT_INVALIDPARAMS);
    m.Identity();m.m[1][3]=std::numeric_limits<float>::quiet_NaN();
    assert(api.FromMatrix(result,m)==LT_INVALIDPARAMS);
    result=parent;result.m_Rot.Init(0,0,0,0);
    assert(api.ToMatrix(result,m)==LT_INVALIDPARAMS && closeEnough(m.m[0][0],1));
    assert(api.Inverse(result,result)==LT_INVALIDPARAMS);same(api,result,identity);
    assert(LTStub_Count()==0);
    std::puts("PASS: matrix conversion, composed and relative attachment frames, inverse, aliasing and invalid-input handling");
}
