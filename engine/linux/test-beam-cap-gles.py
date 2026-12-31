#!/usr/bin/env python3
# Headless Mesa EGL/GLES: exercise the actual canvas shader with perspective.
import os,re,ctypes as C
from pathlib import Path
os.environ['EGL_PLATFORM']='surfaceless'
E=C.CDLL('libEGL.so.1'); G=C.CDLL('libGLESv2.so.2')
I=C.c_int; U=C.c_uint; P=C.c_void_p; F=C.c_float; S=C.c_char_p
def api(lib,name,ret,args):
    f=getattr(lib,name); f.restype=ret; f.argtypes=args; return f
def egl(name,ret,*args): return api(E,'egl'+name,ret,args)
def gl(name,ret,*args): return api(G,'gl'+name,ret,args)
display=egl('GetDisplay',P,P)(None)
major=I(); minor=I()
assert egl('Initialize',U,P,C.POINTER(I),C.POINTER(I))(display,C.byref(major),C.byref(minor))
assert egl('BindAPI',U,U)(0x30a0)
attrs=(I*13)(0x3033,1,0x3040,0x40,0x3024,8,0x3023,8,0x3022,8,0x3021,8,0x3038)
cfg=P(); n=I()
assert egl('ChooseConfig',U,P,C.POINTER(I),C.POINTER(P),I,C.POINTER(I))(display,attrs,C.byref(cfg),1,C.byref(n)) and n.value
w=h=257
surface=egl('CreatePbufferSurface',P,P,P,C.POINTER(I))(display,cfg,(I*5)(0x3057,w,0x3056,h,0x3038))
ctx=egl('CreateContext',P,P,P,P,C.POINTER(I))(display,cfg,None,(I*3)(0x3098,3,0x3038))
assert surface and ctx and egl('MakeCurrent',U,P,P,P,P)(display,surface,surface,ctx)
print(gl('GetString',S,U)(0x1f02).decode())
s=Path(__file__).resolve().with_name('ltgles_shaders.h').read_text()
def shader(name,kind):
    src=re.search(r'\b'+name+r'=R"GLSL\((.*?)\)GLSL";',s,re.S).group(1).encode()
    sh=gl('CreateShader',U,U)(kind)
    gl('ShaderSource',None,U,I,C.POINTER(S),C.POINTER(I))(sh,1,C.byref(S(src)),None)
    gl('CompileShader',None,U)(sh)
    out=I();gl('GetShaderiv',None,U,U,C.POINTER(I))(sh,0x8b81,C.byref(out))
    if not out.value:
        b=C.create_string_buffer(8192);gl('GetShaderInfoLog',None,U,I,C.POINTER(I),P)(sh,len(b),None,b);raise RuntimeError(b.value)
    return sh
p=gl('CreateProgram',U)()
for sh in (shader('kCanvasV',0x8b31),shader('kCanvasF',0x8b30)): gl('AttachShader',None,U,U)(p,sh)
gl('LinkProgram',None,U)(p)
out=I();gl('GetProgramiv',None,U,U,C.POINTER(I))(p,0x8b82,C.byref(out))
if not out.value:
    b=C.create_string_buffer(8192);gl('GetProgramInfoLog',None,U,I,C.POINTER(I),P)(p,len(b),None,b);raise RuntimeError(b.value)
gl('UseProgram',None,U)(p)
loc=gl('GetUniformLocation',I,U,S)
vao=U();vbo=U()
gl('GenVertexArrays',None,I,C.POINTER(U))(1,C.byref(vao));gl('BindVertexArray',None,U)(vao)
gl('GenBuffers',None,I,C.POINTER(U))(1,C.byref(vbo));gl('BindBuffer',None,U,U)(0x8892,vbo)
for index,size,offset in [(0,3,0),(1,2,12),(2,4,20)]:
    gl('EnableVertexAttribArray',None,U)(index)
    gl('VertexAttribPointer',None,U,I,U,C.c_ubyte,I,P)(index,size,0x1406,0,36,P(offset))
gl('Viewport',None,I,I,I,I)(0,0,w,h)
maxerr=0; samples=0
for far in [12.,177.5,689.2,1500.]:
    vertices=[]
    for x,y,z,t in [(-.3,-.8,12.,0.),(.3,-.8,12.,0.),(-.3,.8,far,1.),(.3,.8,far,1.)]:
        vertices.extend([x*z,y*z,z,.3*z,x*z,.25,.25,.25,t])
    ar=(F*len(vertices))(*vertices)
    gl('BufferData',None,U,C.c_ssize_t,P,U)(0x8892,C.sizeof(ar),C.cast(ar,P),0x88e4)
    for clip in [False,True]:
        if clip and far==12: continue
        a,b=((.75*far+6)/(far-12),-6-12*(.75*far+6)/(far-12)) if clip else (.75,0.)
        # p = (x, y, a*z+b, z)
        mat=(F*16)(1,0,0,0,0,1,0,0,0,0,a,1,0,0,b,0)
        gl('UniformMatrix4fv',None,I,I,C.c_ubyte,C.POINTER(F))(loc(p,b'mvp'),1,0,mat)
        for op in [4097,4098,4099,4100]:
            if clip and op not in (4099,4100): continue
            gl('ClearColor',None,F,F,F,F)(0,0,0,0);gl('Clear',None,U)(0x4000)
            gl('Uniform1i',None,I,I)(loc(p,b'colorOp'),op)
            gl('DrawArrays',None,U,I,I)(5,0,4)
            data=(C.c_ubyte*(w*h*4))();gl('ReadPixels',None,I,I,I,I,U,U,P)(0,0,w,h,0x1908,0x1401,data)
            tw=12./(12.+1.5*far)
            ts=far*tw/(12*(1-tw)+far*tw)
            for yi in range(h):
                t=(2*(yi+.5)/h-1+.8)/1.6
                if not 0<t<1 or (clip and t<ts+.01): continue
                for xi in [w//2,w//2+12,w//2-12]:
                    r=(2*(xi+.5)/w-1)/.3
                    u=max(0,min(1,(1-t)/.35))
                    fade=u*u*(3-2*u) if op in (4099,4100) else 1
                    want=255*.25*(1-r*r)**(3 if op in (4097,4100) else 2)*fade
                    obs=data[(yi*w+xi)*4]
                    err=abs(obs-want)
                    assert err<=1.05,(far,clip,op,xi,yi,obs,want)
                    maxerr=max(err,maxerr);samples+=1
                    if op in (4099,4100): assert data[(yi*w+xi)*4+3]==0
            assert data[(255*w+w//2)*4]==0
print(f'PASS: actual GLES canvas 4097/4098/4099/4100, {samples} sample comparisons, near-plane clipping, max error {maxerr:.3f} RGBA8 LSB')

# Compile and link the actual world shader pair as well. Then exercise its
# exact flashWeight function in isolation to sample both clipping planes
# without depending on the world geometry or baked light maps.
def compile_src(src,kind):
    sh=gl('CreateShader',U,U)(kind)
    gl('ShaderSource',None,U,I,C.POINTER(S),C.POINTER(I))(sh,1,C.byref(S(src.encode())),None)
    gl('CompileShader',None,U)(sh)
    out=I();gl('GetShaderiv',None,U,U,C.POINTER(I))(sh,0x8b81,C.byref(out))
    if not out.value:
        b=C.create_string_buffer(8192);gl('GetShaderInfoLog',None,U,I,C.POINTER(I),P)(sh,len(b),None,b);raise RuntimeError(b.value)
    return sh
def link_src(v,f):
    program=gl('CreateProgram',U)()
    for src,kind in [(v,0x8b31),(f,0x8b30)]:
        gl('AttachShader',None,U,U)(program,compile_src(src,kind))
    gl('LinkProgram',None,U)(program)
    out=I();gl('GetProgramiv',None,U,U,C.POINTER(I))(program,0x8b82,C.byref(out))
    if not out.value:
        b=C.create_string_buffer(8192);gl('GetProgramInfoLog',None,U,I,C.POINTER(I),P)(program,len(b),None,b);raise RuntimeError(b.value)
    return program
def source(name):
    return re.search(r'\b'+name+r'\s*=\s*R"GLSL\((.*?)\)GLSL";',s,re.S).group(1)
link_src(source('kWorldV'),source('kWorldF'))
footprint=re.search(r'float flashWeight\(.*?\n\}',source('kWorldF'),re.S).group(0)
vs="""#version 310 es
void main(){
    gl_Position=vec4((gl_VertexID==1?3.0:-1.0),(gl_VertexID==2?3.0:-1.0),0.0,1.0);
}
"""
fs="""#version 310 es
precision highp float;
uniform vec4 dynFlashAxis[32],dynFlashShape[32];
out vec4 color;
"""+footprint+"""
void main(){
    float t=gl_FragCoord.x*132.0/257.0-1.0;
    float r=gl_FragCoord.y*35.0/257.0;
    color=vec4(vec3(flashWeight(0,vec3(r,0.0,t-98.0))),1.0);
}
"""
p=link_src(vs,fs);gl('UseProgram',None,U)(p)
uniform4f=gl('Uniform4f',None,I,F,F,F,F)
uniform4f(loc(p,b'dynFlashAxis[0]'),0.,0.,1.,2.)
samples=0
for soft in (0,1):
    uniform4f(loc(p,b'dynFlashShape[0]'),100.,5.,30.,float(soft))
    gl('DrawArrays',None,U,I,I)(4,0,3)
    data=(C.c_ubyte*(w*h*4))();gl('ReadPixels',None,I,I,I,I,U,U,P)(0,0,w,h,0x1908,0x1401,data)
    def smooth(q):
        q=max(0.,min(1.,q));return q*q*(3.-2.*q)
    for yi in [0,4,50,100,200]:
        r=(yi+.5)*35./257.
        for xi in range(w):
            t=(xi+.5)*132./257.-1.
            radius=5.+25.*min(1.,t/100.)
            expected=smooth(1.-(r/radius)**2) if 0.<t<=130. else 0.
            if soft:
                expected*=smooth(t/5.)*smooth((130.-t)/13.5)
            obs=data[(yi*w+xi)*4]
            assert abs(obs-expected*255.)<=1.05,(soft,t,r,obs,expected)
            samples+=1
print(f'PASS: world shaders link, actual GLES footprint function, {samples} sample comparisons')
