#!/usr/bin/env python3
"""Exercise the actual logo compositor and the authored common alpha mask."""
from pathlib import Path
from source_view import main_source
import tempfile, subprocess
root=Path(__file__).resolve().parents[1]
assets=sorted((root/'romfs/splash').glob('splash_logo-*.bin'))
assert len(assets)==7
raw=[p.read_bytes() for p in assets]
assert all(len(x)==512*128*4 for x in raw)
assert all(x[0::4]==raw[0][0::4] for x in raw)
assert any(0<a<255 for a in raw[0][0::4])
s=main_source(root)
fn=s[s.index('static void slpng_drawMixed('):s.index('static void slterrainLoadSettings(void)')]
code=r'''
#include <stdint.h>
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <assert.h>
#include <stdio.h>
typedef uint8_t u8;
typedef struct{void*data;} C3D_Tex;
typedef struct{C3D_Tex*tex;int*sub;} C2D_Image;
#define GPU_RGBA8 0
#define GPU_LINEAR 0
static bool C3D_TexInit(C3D_Tex*t,int w,int h,int f){(void)f;return (t->data=malloc(w*h*4))!=NULL;}
#define C3D_TexSetFilter(...) ((void)0)
#define C3D_TexFlush(...) ((void)0)
static C3D_Tex slpng_tex[9],slpng_mixTex;static int slpng_sub[9];static bool slpng_ready[9],slpng_mixReady;static int slpng_mixA=-1,slpng_mixB=-1,slpng_mixStep=-1;
static int calls=0,which=-1;
static void slpng_drawOne(int i,float x,float y,float a,float scale){(void)x;(void)y;(void)scale;assert(a==1);which=i;calls++;}
static void C2D_DrawImageAt(C2D_Image im,float x,float y,float z,void*t,float sx,float sy){(void)x;(void)y;(void)z;(void)t;(void)sx;(void)sy;assert(im.tex==&slpng_mixTex);calls++;which=-1;}
'''+fn+r'''
int main(int argc,char**argv){assert(argc==3);for(int k=0;k<2;k++){FILE*f=fopen(argv[k+1],"rb");assert(f);assert(C3D_TexInit(&slpng_tex[k],512,128,0));assert(fread(slpng_tex[k].data,1,512*128*4,f)==512*128*4);fclose(f);slpng_ready[k]=true;}
slpng_drawMixed(0,1,0,0,0,1);assert(calls==1&&which==0);
for(int step=1;step<32;step++){calls=0;slpng_drawMixed(0,1,step/32.f,0,0,1);assert(calls==1&&which==-1);const u8*a=slpng_tex[0].data,*b=slpng_tex[1].data,*o=slpng_mixTex.data;for(unsigned i=0;i<512u*128u*4u;i+=4){assert(o[i]==a[i]);for(int k=1;k<4;k++)assert(o[i+k]==((a[i+k]*(32-step)+b[i+k]*step+16)>>5));}}
calls=0;slpng_drawMixed(0,1,1,0,0,1);assert(calls==1&&which==1);free(slpng_tex[0].data);free(slpng_tex[1].data);free(slpng_mixTex.data);puts("PASS: one draw per eye, all 31 intermediate colors preserve the authored alpha");}
'''
with tempfile.TemporaryDirectory() as d:
 p=Path(d);(p/'test.c').write_text(code);subprocess.run(['cc','-std=c11','-O2',str(p/'test.c'),'-lm','-o',str(p/'test')],check=True);subprocess.run([str(p/'test'),str(assets[0]),str(assets[-1])],check=True)
