#pragma once

// GLSL ES translation of engine/render/ltmetal.mm's GPU stages.
// Shared world code supplies the original Metal-space matrix (Y up, Z 0..W).
// GL clips at -W..W, so only the Z conversion is undone.
static const char* kWorldV = R"GLSL(#version 310 es
precision highp float;
layout(location=0) in vec3 pos;
layout(location=1) in vec2 uv;
layout(location=2) in vec3 rgb;
layout(location=3) in vec2 lm;
layout(location=4) in vec2 uv2;
uniform mat4 mvp;
uniform vec2 fogK;
out vec2 vUV, vLM, vUV2;
out vec3 vRGB, vPos, vFog;
out vec4 vClip;
flat out float vNoLight;
void main(){
    vec4 p=mvp*vec4(pos,1.0);
    vClip=p;
    gl_Position=vec4(p.xy,2.0*p.z-p.w,p.w);
    vUV=uv; vUV2=uv2; vLM=lm;
    vRGB=abs(rgb); vPos=pos;
    vFog=vec3(p.xy*fogK,p.w);
    vNoLight=any(lessThan(rgb,vec3(0.0)))?1.0:0.0;
}
)GLSL";

static const char* kSkinV = R"GLSL(#version 310 es
precision highp float;
precision highp int;
// Explicit 16-byte words match the C++ packed structs without vec3 padding.
layout(std430,binding=0) readonly buffer Corners { uvec4 corners[]; };
layout(std430,binding=1) readonly buffer Verts { uvec4 verts[]; };
layout(std430,binding=2) readonly buffer Weights { uvec4 weights[]; };
layout(std430,binding=3) readonly buffer Palette { vec4 pal[]; };
uniform mat4 mvp;
uniform vec2 fogK;
uniform vec3 normalRows[3], ambient, lightDir[8], lightColor[8];
uniform int poseOfs, nodes, mirrorX, mirrorU, lit, skinNormal, biasNorm, lightCount;
out vec2 vUV, vLM, vUV2;
out vec3 vRGB,vPos,vFog;
out vec4 vClip;
flat out float vNoLight;
void main(){
    uvec4 c=corners[gl_VertexID];
    uvec4 pp=verts[c.x*2u], nn=verts[c.x*2u+1u];
    vec3 p=uintBitsToFloat(pp.xyz), n=uintBitsToFloat(nn.xyz);
    if(poseOfs>=0 && nn.w>0u){
        vec3 ps=vec3(0.0), ns=vec3(0.0); float sum=0.0;
        for(uint i=0u;i<nn.w;i++){
            uint wi=(pp.w+i)*2u; vec4 w=uintBitsToFloat(weights[wi]);
            uint node=weights[wi+1u].x;
            if(node>=uint(nodes)) continue;
            uint b=uint(poseOfs)+node*6u;
            ps+=vec3(dot(pal[b].xyz,w.xyz)+pal[b].w*w.w,
                     dot(pal[b+1u].xyz,w.xyz)+pal[b+1u].w*w.w,
                     dot(pal[b+2u].xyz,w.xyz)+pal[b+2u].w*w.w);
            ns+=vec3(dot(pal[b+3u].xyz,n),dot(pal[b+4u].xyz,n),
                     dot(pal[b+5u].xyz,n))*w.w;
            sum+=w.w;
        }
        if(biasNorm!=0 && sum>1e-6) ps/=sum;
        p=ps;
        if(skinNormal!=0 && length(ns)>1e-6) n=normalize(ns);
    }
    if(mirrorX!=0){p.x=-p.x;n.x=-n.x;}
    vec3 nw=vec3(dot(normalRows[0],n),dot(normalRows[1],n),dot(normalRows[2],n));
    if(lit!=0){
        if(length(nw)>1e-6) nw=normalize(nw);
        vec3 cc=ambient;
        for(int i=0;i<lightCount;i++) cc+=lightColor[i]*max(0.0,-dot(nw,lightDir[i]));
        vRGB=min(cc,vec3(1.0));
    }else{
        vRGB=vec3(min(0.35+0.65*abs(dot(nw,vec3(-0.40824829,0.81649658,0.40824829))),1.0));
    }
    vec4 clip=mvp*vec4(p,1.0);
    gl_Position=vec4(clip.xy,2.0*clip.z-clip.w,clip.w);
    vClip=clip; vFog=vec3(clip.xy*fogK,clip.w); vPos=p;
    vUV=vec2(uintBitsToFloat(c.y)*(mirrorU!=0?-1.0:1.0),uintBitsToFloat(c.z));
    vLM=vec2(-1.0); vUV2=vec2(0.0); vNoLight=1.0;
}
)GLSL";

static const char* kWorldF = R"GLSL(#version 310 es
precision highp float;
precision highp int;
in vec2 vUV,vLM,vUV2;
in vec3 vRGB,vPos,vFog;
in vec4 vClip;
flat in float vNoLight;
layout(location=0) out vec4 color;
uniform sampler2D baseTex, envTex, lmTex;
uniform int alphaTest, blendMode, screenTex, envMode, fogOn, rangeFog;
uniform float alphaRef,constAlpha,lmScale,fogNear,fogFar,dynSat,dynScale;
uniform vec3 fogRGB,dynEye;
uniform int dynCount;
uniform vec4 dynPos[32],dynColor[32];
void main(){
    vec3 nrm=cross(dFdx(vPos),dFdy(vPos));
    if(screenTex!=0){
        // GL-rendered reflections have bottom-up texture coordinates.
        color=vec4(texture(baseTex,vClip.xy/vClip.w*0.5+0.5).rgb,1.0); return;
    }
    vec4 t=texture(baseTex,vUV);
    if(alphaTest!=0 && t.a<alphaRef) discard;
    vec3 b=t.rgb;
    if(envMode!=0){
        vec3 e=texture(envTex,vUV2).rgb;
        float a=(envMode&1)!=0?t.a:1.0;
        b=(envMode&2)!=0?mix(e,b,a):min(b+a*e,vec3(1.0));
    }
    vec3 vc=vRGB;
    if(vLM.x>=0.0) vc*=texture(lmTex,vLM).rgb*lmScale;
    if(dynCount>0 && vNoLight==0.0){
        vec3 acc=vec3(0.0);
        float side=dot(nrm,dynEye-vPos);
        for(int i=0;i<dynCount;i++){
            vec3 d=vPos-dynPos[i].xyz;
            float x=1.0-dot(d,d)*dynPos[i].w;
            if(x<=0.0 || (dynColor[i].w!=0.0 && dot(nrm,-d)*side<0.0)) continue;
            acc+=dynColor[i].rgb*min(1.0,x*dynSat);
        }
        vc+=dynScale*min(acc,vec3(1.0));
    }
    vec3 c=b*vc;
    if(fogOn!=0 && fogNear!=fogFar){
        float fd=rangeFog!=0?length(vFog):vFog.z;
        c=mix(c,fogRGB,clamp((fd-fogNear)/(fogFar-fogNear),0.0,1.0));
    }
    float a=blendMode==2?constAlpha:t.a*constAlpha;
    color=vec4(c,blendMode!=0?clamp(a,0.0,1.0):1.0);
}
)GLSL";

static const char* kCanvasV=R"GLSL(#version 310 es
precision highp float;
layout(location=0) in vec3 pos;
layout(location=1) in vec2 uv;
layout(location=2) in vec4 rgba;
uniform mat4 mvp;
out vec2 vUV;
out vec4 vColor;
void main(){ vec4 p=mvp*vec4(pos,1.0);
gl_Position=vec4(p.xy,2.0*p.z-p.w,p.w); vUV=uv;vColor=rgba; }
)GLSL";
static const char* kCanvasF=R"GLSL(#version 310 es
precision highp float;
in vec2 vUV;
in vec4 vColor;
uniform sampler2D baseTex;
uniform int colorOp,alphaOp;
out vec4 color;
vec4 op(int o,vec4 t,vec4 d){
    if(o==1)return t; if(o==2)return d; if(o==4)return t+d;
    if(o==5)return t+d-0.5; return t*d;
}
void main(){vec4 t=texture(baseTex,vUV),d=clamp(vColor,0.0,1.0);
color=clamp(vec4(op(colorOp,t,d).rgb,op(alphaOp,t,d).a),0.0,1.0);}
)GLSL";

static const char* kFullV=R"GLSL(#version 310 es
precision highp float;
void main(){vec2 p=vec2(float((gl_VertexID<<1)&2),float(gl_VertexID&2));
gl_Position=vec4(p*2.0-1.0,0.0,1.0);}
)GLSL";
static const char* kScaleF=R"GLSL(#version 310 es
precision highp float;
uniform vec3 lightAdd;
out vec4 color;
void main(){color=vec4(lightAdd,0.0);}
)GLSL";
static const char* kCompositeF=R"GLSL(#version 310 es
precision highp float;
precision highp int;
uniform sampler2D sceneTex,layerB,layerG;
uniform vec4 dst,src;
uniform vec2 layerSize,outSize;
uniform int sceneMode;
out vec4 color;
float delta(vec3 a,vec3 g,vec3 b,vec3 h){
    vec3 d=max(abs(a-b),abs(g-h));return max(d.r,max(d.g,d.b));
}
void main(){
    // CPU surfaces are top-down, FBO textures are bottom-up.
    vec2 p=vec2(gl_FragCoord.x,outSize.y-gl_FragCoord.y);
    vec2 s=src.xy+(p-dst.xy)*(src.zw/dst.zw);
    vec3 a,g;
    bool inside=all(greaterThanEqual(p,dst.xy))&&all(lessThan(p,dst.xy+dst.zw));
    if(inside){
        a=texture(layerB,s/layerSize).rgb; g=texture(layerG,s/layerSize).rgb;
    }else{
        if(sceneMode!=1){color=vec4(0,0,0,1);return;}
        // Preserve the upstream three-vote rule for widescreen fades/bars.
        vec2 lo=src.xy+0.5,hi=src.xy+src.zw-0.5;
        vec2 e=floor(clamp(s,lo,hi))+0.5, f,m;
        if(s.x<lo.x||s.x>hi.x){
            f=vec2(floor(s.x<lo.x?hi.x:lo.x)+0.5,e.y);
            m=vec2(floor(src.x+src.z*0.5)+0.5,e.y);
        }else{
            f=vec2(e.x,floor(s.y<lo.y?hi.y:lo.y)+0.5);
            m=vec2(e.x,floor(src.y+src.w*0.5)+0.5);
        }
        vec3 an=texture(layerB,e/layerSize).rgb,gn=texture(layerG,e/layerSize).rgb;
        vec3 af=texture(layerB,f/layerSize).rgb,gf=texture(layerG,f/layerSize).rgb;
        vec3 am=texture(layerB,m/layerSize).rgb,gm=texture(layerG,m/layerSize).rgb;
        const float k=2.5/255.0;
        if(delta(an,gn,af,gf)<=k){a=an;g=gn;}
        else if(delta(af,gf,am,gm)<=k){a=af;g=gf;}
        else if(delta(an,gn,am,gm)<=k){a=an;g=gn;}
        else{a=vec3(0);g=vec3(128.0/255.0);}
    }
    vec3 c=a;
    if(sceneMode!=0)
        c+=texture(sceneTex,gl_FragCoord.xy/outSize).rgb*max(g-a,0.0)*(255.0/128.0);
    color=vec4(min(c,vec3(1.0)),1.0);
}
)GLSL";
