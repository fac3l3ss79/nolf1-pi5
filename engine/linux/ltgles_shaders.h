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
layout(location=5) in float cloudReceiver;
uniform mat4 mvp;
uniform vec2 fogK;
uniform vec4 heightRow;
out vec2 vUV, vLM, vUV2;
out vec3 vRGB, vPos, vFog;
out vec4 vClip;
flat out float vNoLight,vCloud;
out float vHeight;
void main(){
    vec4 p=mvp*vec4(pos,1.0);
    vClip=p;
    gl_Position=vec4(p.xy,2.0*p.z-p.w,p.w);
    vUV=uv; vUV2=uv2; vLM=lm;
    vRGB=abs(rgb); vPos=pos;
    vFog=vec3(p.xy*fogK,p.w); vHeight=dot(heightRow,p); vCloud=cloudReceiver;
    vNoLight=any(lessThan(rgb,vec3(0.0)))?1.0:0.0;
}
)GLSL";

static const char* kSkinV = R"GLSL(#version 310 es
precision highp float;
precision highp int;
// Two equivalent storage paths. Vertex-stage SSBOs are optional; the
// integer/float texture path only needs core GLES texture fetch support.
// Every buffer word is one RGBA texel, using a fixed 256-texel row.
#ifdef LT_SKIN_TEXTURES
uniform highp usampler2D cornerTex, vertTex, weightTex;
uniform highp sampler2D paletteTex;
ivec2 addr(uint i){return ivec2(int(i&255u),int(i>>8u));}
uvec4 getCorner(uint i){return texelFetch(cornerTex,addr(i),0);}
uvec4 getVert(uint i){return texelFetch(vertTex,addr(i),0);}
uvec4 getWeight(uint i){return texelFetch(weightTex,addr(i),0);}
vec4 getPal(uint i){return texelFetch(paletteTex,addr(i),0);}
#else
// Explicit 16-byte words match the C++ packed structs without vec3 padding.
layout(std430,binding=0) readonly buffer Corners { uvec4 corners[]; };
layout(std430,binding=1) readonly buffer Verts { uvec4 verts[]; };
layout(std430,binding=2) readonly buffer Weights { uvec4 weights[]; };
layout(std430,binding=3) readonly buffer Palette { vec4 pal[]; };
uvec4 getCorner(uint i){return corners[i];}
uvec4 getVert(uint i){return verts[i];}
uvec4 getWeight(uint i){return weights[i];}
vec4 getPal(uint i){return pal[i];}
#endif
uniform mat4 mvp;
uniform vec2 fogK;
uniform vec4 heightRow;
uniform vec3 normalRows[3], ambient, lightDir[8], lightColor[8];
uniform int poseOfs, nodes, mirrorX, mirrorU, lit, skinNormal, biasNorm, lightCount;
out vec2 vUV, vLM, vUV2;
out vec3 vRGB,vPos,vFog;
out vec4 vClip;
flat out float vNoLight,vCloud;
out float vHeight;
void main(){
    uvec4 c=getCorner(uint(gl_VertexID));
    uvec4 pp=getVert(c.x*2u), nn=getVert(c.x*2u+1u);
    vec3 p=uintBitsToFloat(pp.xyz), n=uintBitsToFloat(nn.xyz);
    if(poseOfs>=0 && nn.w>0u){
        vec3 ps=vec3(0.0), ns=vec3(0.0); float sum=0.0;
        for(uint i=0u;i<nn.w;i++){
            uint wi=(pp.w+i)*2u; vec4 w=uintBitsToFloat(getWeight(wi));
            uint node=getWeight(wi+1u).x;
            if(node>=uint(nodes)) continue;
            uint b=uint(poseOfs)+node*6u;
            vec4 r0=getPal(b), r1=getPal(b+1u), r2=getPal(b+2u);
            ps+=vec3(dot(r0,w),dot(r1,w),dot(r2,w));
            if(skinNormal!=0){
                ns+=vec3(dot(getPal(b+3u).xyz,n),dot(getPal(b+4u).xyz,n),
                         dot(getPal(b+5u).xyz,n))*w.w;
            }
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
    vHeight=dot(heightRow,clip);vCloud=0.0;
}
)GLSL";

static const char* kWorldF = R"GLSL(#version 310 es
precision highp float;
precision highp int;
in vec2 vUV,vLM,vUV2;
in vec3 vRGB,vPos,vFog;
in vec4 vClip;
flat in float vNoLight,vCloud;
in float vHeight;
layout(location=0) out vec4 color;
uniform sampler2D baseTex, envTex, lmTex, cloudTex;
uniform float cloudStrength;
uniform vec4 cloudPan,fogHeight,fogHeightParams;
uniform int verticalFog;
uniform int alphaTest, blendMode, screenTex, envMode, fogOn, rangeFog;
uniform vec3 brushRGB;
uniform int brushGlow;
uniform float alphaRef,constAlpha,lmScale,fogNear,fogFar,dynSat,dynScale;
uniform float lmHighlightInvCap;
uniform vec3 fogRGB,dynEye;
uniform float envReflectionStrength;
uniform int dynCount;
uniform vec4 dynFlashAxis[32],dynFlashShape[32];
// Same smooth footprint as LTFlashFootprintWeight. Only explicitly marked
// guard lights take this branch; ordinary lights sample the old expression.
float flashWeight(int i,vec3 d){
    vec4 axis=dynFlashAxis[i],shape=dynFlashShape[i];
    float axial=dot(d,axis.xyz),t=axial+shape.x-axis.w;
    if(t<=0.0 || t>shape.x+shape.z) return 0.0;
    float radius=mix(shape.y,shape.z,min(1.0,t/shape.x));
    float radial2=max(0.0,dot(d,d)-axial*axial);
    float edge=max(0.0,1.0-radial2/(radius*radius));
    float weight=edge*edge*(3.0-2.0*edge);
    if(shape.w>0.5){
        float nearSpan=min(shape.y,shape.x*0.25);
        float a=min(1.0,t/nearSpan);
        float b=clamp((shape.x+shape.z-t)/(shape.z*0.45),0.0,1.0);
        weight*=a*a*(3.0-2.0*a)*b*b*(3.0-2.0*b);
    }
    return weight;
}
uniform vec4 dynPos[32],dynColor[32];
// Integral of the clamped linear density profile, relative to minY.
float heightIntegral(float y){
    float h=fogHeight.y-fogHeight.x;
    float t=y-fogHeight.x, x=clamp(t,0.0,h);
    return fogHeight.z*(min(t,0.0)+x)+
        (fogHeight.w-fogHeight.z)*x*x/(2.0*h)+fogHeight.w*max(t-h,0.0);
}
float verticalOpacity(float distance){
    float eye=fogHeightParams.x, dy=vHeight-eye;
    float density=abs(dy)>0.01?(heightIntegral(vHeight)-heightIntegral(eye))/dy:
        mix(fogHeight.z,fogHeight.w,clamp((eye-fogHeight.x)/(fogHeight.y-fogHeight.x),0.0,1.0));
    return min(fogHeightParams.z,1.0-exp(-max(0.0,density)*distance/fogHeightParams.y));
}
void main(){
    vec3 nrm=cross(dFdx(vPos),dFdy(vPos));
    if(screenTex!=0){
        // GL-rendered reflections have bottom-up texture coordinates.
        color=vec4(texture(baseTex,vClip.xy/vClip.w*0.5+0.5).rgb,1.0); return;
    }
    vec4 t=texture(baseTex,vUV);
    if(alphaTest!=0 && t.a<alphaRef) discard;
    vec3 b=t.rgb;
    vec3 reflected=vec3(0.0);
    float reflectWeight=0.0;
    bool protectEnv=envMode!=0 && (envMode&2)==0 && envReflectionStrength>=0.0;
    if(envMode!=0){
        vec3 e=texture(envTex,vUV2).rgb;
        float a=(envMode&1)!=0?t.a:1.0;
        if(protectEnv){reflected=e; reflectWeight=a*envReflectionStrength;}
        else b=(envMode&2)!=0?mix(e,b,a):min(b+a*e,vec3(1.0));
    }
    b*=brushRGB;
    vec3 vc=vRGB;
    if(vLM.x>=0.0){
        vec3 baked=texture(lmTex,vLM).rgb*lmScale;
        // Limit the baked-light multiplier before diffuse texture and dynamic
        // lighting, preserving the contrast of bright surface markings.
        float peak=max(baked.r,max(baked.g,baked.b));
        vc*=baked/max(1.0,peak*lmHighlightInvCap);
    }
    // Only the baked component receives the moving cloud mask; local lamps
    // and the flashlight remain independent. Receiver mask excludes roofs
    // over indoor geometry and any non-static/non-world vertex.
    if(cloudStrength>0.0 && vCloud>0.5 && vNoLight==0.0){
        vec4 cloud=texture(cloudTex,vPos.xz*cloudPan.zw+cloudPan.xy);
        vc*=mix(1.0,dot(cloud.rgb,vec3(0.299,0.587,0.114)),cloudStrength*cloud.a);
    }
    if(dynCount>0 && vNoLight==0.0){
        vec3 acc=vec3(0.0);
        float side=dot(nrm,dynEye-vPos);
        for(int i=0;i<dynCount;i++){
            vec3 d=vPos-dynPos[i].xyz;
            float x=1.0-dot(d,d)*abs(dynPos[i].w);
            if(dynPos[i].w<0.0) { x=max(x,0.0); x*=x; }
            if(x<=0.0) continue;
            float weight=min(1.0,x*dynSat);
            if(dynColor[i].w>1.5){
                if(dot(nrm,-dynFlashAxis[i].xyz)*side<0.0) continue;
                weight*=flashWeight(i,d);
            }else if(dynColor[i].w!=0.0 && dot(nrm,-d)*side<0.0) continue;
            acc+=dynColor[i].rgb*weight;
        }
        vc+=dynScale*min(acc,vec3(1.0));
    }
    // Scripted near-opaque coloured overlays emit their own RGB; do not
    // darken that colour a second time with the unlit/baked background.
    vec3 c=brushGlow!=0?b:b*vc;
    // Reserve reflectance from the lit base rather than adding highlights
    // only to unused headroom (which is zero on saturated lit surfaces).
    // Blend by the authored alpha mask; strength=0 is exactly the base.
    // Chrome and actual planar mirrors keep their separate paths.
    if(protectEnv && reflectWeight>0.0)
        c=mix(clamp(c,0.0,1.0),reflected*clamp(vc,0.0,1.0),reflectWeight);
    if(fogOn!=0){
        float fd=rangeFog!=0?length(vFog):vFog.z;
        float f=fogNear!=fogFar?clamp((fd-fogNear)/(fogFar-fogNear),0.0,1.0):0.0;
        if(verticalFog!=0)f=1.0-(1.0-f)*(1.0-verticalOpacity(max(fd,0.0)));
        c=mix(c,fogRGB,f);
    }
    float a=blendMode==2?constAlpha:t.a*constAlpha;
    // Only selected room-haze PolyGrids carry this negative LM sentinel.
    // Feather the actual grid perimeter, not the panning/repeating texture.
    if(blendMode!=0 && vLM.x < -1.5 && vLM.y < -1.5){
        vec2 localUV=vec2(-2.0)-vLM;
        vec2 edge=min(localUV,vec2(1.0)-localUV);
        a*=smoothstep(0.0,0.18,min(edge.x,edge.y));
    }
    color=vec4(c,blendMode!=0?clamp(a,0.0,1.0):1.0);
}
)GLSL";

static const char* kCanvasV=R"GLSL(#version 310 es
precision highp float;
layout(location=0) in vec3 pos;
layout(location=1) in vec2 uv;
layout(location=2) in vec4 rgba;
uniform mat4 mvp;
uniform highp int colorOp;
out vec2 vUV;
out vec4 vColor;
void main(){ vec4 p=mvp*vec4(pos,1.0);
gl_Position=vec4(p.xy,2.0*p.z-p.w,p.w); vUV=uv;vColor=rgba;
    // Private additive op: axial alpha is a projected coordinate.
    // Preweight by clip.w before clipping; fragment undoes perspective.
    if(colorOp==4099 || colorOp==4100) vColor.a*=p.w;
}
)GLSL";
static const char* kCanvasF=R"GLSL(#version 310 es
precision highp float;
in vec2 vUV;
in vec4 vColor;
uniform sampler2D baseTex;
uniform highp int colorOp;
uniform int alphaOp;
out vec4 color;
vec4 op(int o,vec4 t,vec4 d){
    if(o==1)return t; if(o==2)return d; if(o==4)return t+d;
    if(o==5)return t+d-0.5; return t*d;
}
void main(){
    vec4 d=clamp(vColor,0.0,1.0);
    // Private player-flashlight operation (kLTFlashGradientColorOp).
    // Both varying coordinates are physical distances; their ratio keeps
    // the profile symmetric even when the quad's two ends differ in width.
    bool softCap=(colorOp==4099 || colorOp==4100);
    if(colorOp==4097 || colorOp==4098 || softCap){
        float r=abs(vUV.y)/max(vUV.x,0.00001);
        float x=max(0.0,1.0-r*r);
        // Stage 10B uses the same squared falloff as the receiving pool.
        // Keep the cubic radial profile for NPC beams, even with a soft end.
        float weight=(colorOp==4097 || colorOp==4100) ? x*x*x : x*x;
        if(softCap){
            float screenT=vColor.a*gl_FragCoord.w;
            float u=clamp((1.0-screenT)/0.35,0.0,1.0);
            weight*=u*u*(3.0-2.0*u);
        }
        // The scene target is RGBA8. Round the additive contribution
        // spatially, with one stable sub-LSB threshold for all channels.
        // This removes quantization contours without changing average gain.
        float noise=fract(52.9829189*fract(dot(floor(gl_FragCoord.xy),
                    vec2(0.06711056,0.00583715))));
        vec3 rgb=floor(clamp(d.rgb*weight,0.0,1.0)*255.0+noise)/255.0;
        color=vec4(rgb,softCap ? 0.0 : d.a*weight);
        return;
    }
    vec4 t=texture(baseTex,vUV);
    color=clamp(vec4(op(colorOp,t,d).rgb,op(alphaOp,t,d).a),0.0,1.0);
}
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
