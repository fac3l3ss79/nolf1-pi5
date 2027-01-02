#!/usr/bin/env python3
# Headless Mesa EGL/GLES: exercise the actual world shader alpha on a grid.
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
    src=re.search(r'\b'+name+r'\s*=\s*R"GLSL\((.*?)\)GLSL";',s,re.S).group(1).encode()
    sh=gl('CreateShader',U,U)(kind)
    gl('ShaderSource',None,U,I,C.POINTER(S),C.POINTER(I))(sh,1,C.byref(S(src)),None)
    gl('CompileShader',None,U)(sh)
    out=I();gl('GetShaderiv',None,U,U,C.POINTER(I))(sh,0x8b81,C.byref(out))
    if not out.value:
        b=C.create_string_buffer(8192);gl('GetShaderInfoLog',None,U,I,C.POINTER(I),P)(sh,len(b),None,b);raise RuntimeError(b.value)
    return sh

p=gl('CreateProgram',U)()
for sh in (shader('kWorldV',0x8b31),shader('kWorldF',0x8b30)): gl('AttachShader',None,U,U)(p,sh)
gl('LinkProgram',None,U)(p)
out=I();gl('GetProgramiv',None,U,U,C.POINTER(I))(p,0x8b82,C.byref(out))
if not out.value:
    b=C.create_string_buffer(8192);gl('GetProgramInfoLog',None,U,I,C.POINTER(I),P)(p,len(b),None,b);raise RuntimeError(b.value)
gl('UseProgram',None,U)(p)
loc=gl('GetUniformLocation',I,U,S)
gl('Uniform1i',None,I,I)(loc(p,b'blendMode'),1)
gl('Uniform1f',None,I,F)(loc(p,b'constAlpha'),.8)
gl('Uniform3f',None,I,F,F,F)(loc(p,b'brushRGB'),1,1,1)
gl('UniformMatrix4fv',None,I,I,C.c_ubyte,C.POINTER(F))(loc(p,b'mvp'),1,0,(F*16)(1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1))
vao=U();vbo=U();tex=U()
gl('GenVertexArrays',None,I,C.POINTER(U))(1,C.byref(vao));gl('BindVertexArray',None,U)(vao)
gl('GenBuffers',None,I,C.POINTER(U))(1,C.byref(vbo));gl('BindBuffer',None,U,U)(0x8892,vbo)
for index,size,offset in [(0,3,0),(1,2,12),(2,3,20),(3,2,32)]:
    gl('EnableVertexAttribArray',None,U)(index)
    gl('VertexAttribPointer',None,U,I,U,C.c_ubyte,I,P)(index,size,0x1406,0,40,P(offset))
gl('GenTextures',None,I,C.POINTER(U))(1,C.byref(tex))
gl('BindTexture',None,U,U)(0x0de1,tex)
gl('TexImage2D',None,U,I,I,I,I,I,U,U,P)(0x0de1,0,0x1908,1,1,0,0x1908,0x1401,(C.c_ubyte*4)(255,255,255,255))
gl('TexParameteri',None,U,U,I)(0x0de1,0x2801,0x2600)
gl('TexParameteri',None,U,U,I)(0x0de1,0x2800,0x2600)
gl('Viewport',None,I,I,I,I)(0,0,w,h)
for room in [False,True]:
    verts=[]
    for u,v in [(0,0),(1,0),(0,1),(1,1)]:
        verts.extend([u*2-1,v*2-1,.5,u,v,-1,-1,-1,-2-u if room else -1,-2-v if room else -1])
    ar=(F*len(verts))(*verts)
    gl('BufferData',None,U,C.c_ssize_t,P,U)(0x8892,C.sizeof(ar),ar,0x88e4)
    gl('ClearColor',None,F,F,F,F)(0,0,0,0);gl('Clear',None,U)(0x4000)
    gl('DrawArrays',None,U,I,I)(5,0,4)
    data=(C.c_ubyte*(w*h*4))();gl('ReadPixels',None,I,I,I,I,U,U,P)(0,0,w,h,0x1908,0x1401,data)
    def smooth(t):
        t=max(0,min(1,t));return t*t*(3-2*t)
    for y in range(h):
        for x in range(w):
            u,v=(x+.5)/w,(y+.5)/h
            edge=smooth(min(u,1-u,v,1-v)/.18) if room else 1
            obs=data[(y*w+x)*4+3]
            assert abs(obs-204*edge)<=1.05,(room,x,y,obs,204*edge)
print('PASS: actual GLES world shader, room edge alpha and unchanged ordinary quad, 132098 samples')

# W2 ordinary water: the existing shader must blend the raised cached
# coverage equally on either face, without a haze perimeter mask.
gl('Disable',None,U)(0x0b44) # GL_CULL_FACE, as in the PolyGrid pass
gl('Enable',None,U)(0x0be2) # GL_BLEND
gl('BlendFunc',None,U,U)(0x0302,0x0303) # SRC_ALPHA, ONE_MINUS_SRC_ALPHA
gl('Uniform1f',None,I,F)(loc(p,b'constAlpha'),.76)
gl('TexImage2D',None,U,I,I,I,I,I,U,U,P)(0x0de1,0,0x1908,1,1,0,0x1908,0x1401,(C.c_ubyte*4)(60,120,200,198))
for reverse in (False,True):
    verts=[]
    order=[(0,0),(1,0),(0,1),(1,1)] if not reverse else [(1,0),(0,0),(1,1),(0,1)]
    for u,v in order:
        verts.extend([u*2-1,v*2-1,.5,u,v,1,1,1,-1,-1])
    ar=(F*len(verts))(*verts)
    gl('BufferData',None,U,C.c_ssize_t,P,U)(0x8892,C.sizeof(ar),ar,0x88e4)
    gl('ClearColor',None,F,F,F,F)(100/255,100/255,100/255,1)
    gl('Clear',None,U)(0x4000)
    gl('DrawArrays',None,U,I,I)(5,0,4)
    data=(C.c_ubyte*(w*h*4))();gl('ReadPixels',None,I,I,I,I,U,U,P)(0,0,w,h,0x1908,0x1401,data)
    alpha=.76*198/255
    for q in range(0,len(data),4):
        for c,src in enumerate((60,120,200)):
            assert abs(data[q+c]-(100*(1-alpha)+src*alpha))<=1.5,(reverse,q,c,data[q+c])
print('PASS: ordinary water source-over on both GLES windings, no edge fade')
