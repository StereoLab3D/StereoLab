#!/usr/bin/env python3
"""Exercise real streaming export sampler against a synthetic stereo pair."""
from pathlib import Path
import subprocess, tempfile
root=Path(__file__).resolve().parents[1]
s=(root/'source/sledit_export.h').read_text()
pre=r'''
#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>
#include <math.h>
#include <string.h>
#include <setjmp.h>
#include <assert.h>
#include <jpeglib.h>
#include "slphoto_zoom.h"
#include "sledit_framing.h"
#define PATH_LEN 256
#define ADJ_SHARPEN 0
static int featherMode=SL_EDGE_NONE,editCrop,editAdj[1],exportJpegQuality=100,exportCropMode;
static float viewZoom,previewAspect=4.f/3.f,stereoShift=16,editorCropPanX,editorCropPanY,vertical;
static bool rightPreviewReady=true,editorCropVerticalAlignment,editMirror,editMirrorV,exportFeatherCrop=true,slload_active,sl_app_closing;
static unsigned char *baseRight=(unsigned char*)1;
static float leftVerticalOffset(void){return vertical;}
static float rightVerticalOffset(void){return -vertical;}
static bool spoolJpegRGB(const char *p,long offset,const char *spool,unsigned *w,unsigned *h){
 (void)p;(void)offset; *w=320;*h=240;FILE*f=fopen(spool,"wb");if(!f)return false;
 for(int y=0;y<240;y++)for(int x=0;x<320;x++){unsigned char c[3]={64+x/2,80+y/2,128};fwrite(c,1,3,f);}return fclose(f)==0;
}
static bool exportNeedsColorAdjust(void){return false;}
static void adjustFullPixel(unsigned char*c){(void)c;}
static void exportExifStamp(char *s){*s=0;}
static size_t buildPhotoExif(unsigned char *p,size_t n,const char*s){(void)p;(void)n;(void)s;return 0;}
static void slload_update(const char*a,const char*b,int c,int d,bool e){(void)a;(void)b;(void)c;(void)d;(void)e;}
struct JpegError{struct jpeg_error_mgr pub;jmp_buf jump;};
static void jpegFail(j_common_ptr c){longjmp(((struct JpegError*)c->err)->jump,1);}
'''
geom=s[s.index('static float featherOpacityBounds'):s.index('/* Full-resolution streaming exporter.')]
export=s[s.index('static char spoolCachePath'):s.index('/* MPF APP2 metadata')]
preview_stubs=r'''
#include <stdint.h>
#define PREVIEW_W 320
#define PREVIEW_H 240
#define KEY_L 1u
#define KEY_R 2u
#define KEY_X 4u
#define GPU_RGBA8 0
#define GPU_LINEAR 0
typedef uint32_t u32;
typedef struct { unsigned char *data; size_t bytes; } C3D_Tex;
typedef struct { unsigned width,height;float left,right,top,bottom; } Tex3DS_SubTexture;
typedef struct { C3D_Tex *tex;Tex3DS_SubTexture *sub; } C2D_Image;
static unsigned char *exportLeft,*exportRight;
static bool exportJpegPair,exportMpo,exportCameraMpo,slider3DActive;
static int exportJpegMode;
static unsigned white;
#define linearAlloc malloc
#define linearFree free
static int clampStep(int v,int lo,int hi){return v<lo?lo:v>hi?hi:v;}
static bool C3D_TexInit(C3D_Tex*t,int w,int h,int fmt){(void)fmt;t->bytes=(size_t)w*h*4;t->data=malloc(t->bytes);return t->data!=NULL;}
static void C3D_TexUpload(C3D_Tex*t,const void*p){memcpy(t->data,p,t->bytes);}
static void C3D_TexDelete(C3D_Tex*t){free(t->data);t->data=NULL;}
#define C3D_TexSetFilter(...) ((void)0)
#define C2D_DrawRectSolid(...) ((void)0)
#define C2D_DrawImageAt(...) ((void)0)
#define C2D_Color32(...) 0
#define printCentered(...) ((void)0)
#include "sledit_preview.h"
static void initPreviewEyes(void){
 exportLeft=malloc(PREVIEW_W*PREVIEW_H*4);exportRight=malloc(PREVIEW_W*PREVIEW_H*4);assert(exportLeft&&exportRight);
 for(int y=0;y<PREVIEW_H;y++)for(int x=0;x<PREVIEW_W;x++){
  size_t p=slep_offset(x,y,PREVIEW_W);unsigned char rgb[]={255,128,80+y/2,64+x/2};
  memcpy(exportLeft+p,rgb,4);memcpy(exportRight+p,rgb,4);
 }
}
static int previewRed(int eye,int x,int y){const unsigned char*p=slep_tex[eye].data+slep_offset(x,y,SLEP_TEX_SIZE);assert(p[0]==255);return p[3];}
static void checkPreview(void){
 initPreviewEyes();viewZoom=0;stereoShift=16;vertical=0;editorCropVerticalAlignment=false;previewAspect=4.f/3.f;
 exportJpegPair=true;exportJpegMode=2;exportMpo=false;exportCameraMpo=true;
 exportCropMode=SL_CROP_FLUSH;slep_open();assert(slep_active&&!slep_camera&&slep_pair&&slep_ready[0]&&slep_ready[1]);
 assert(fabsf(slep_aspect-1.2f)<.001f);assert(previewRed(0,0,128)>=64&&previewRed(0,0,128)<=65);assert(previewRed(1,0,128)>=79&&previewRed(1,0,128)<=81);
 slep_input(KEY_X);assert(slep_right);slep_input(KEY_R);assert(slep_camera&&fabsf(slep_aspect-4.f/3.f)<.001f);assert(previewRed(0,0,128)==0);slep_input(KEY_L);assert(!slep_camera);
 exportCropMode=SL_CROP_BARS;slep_build();assert(previewRed(0,0,128)==0&&previewRed(1,255,128)==0);
 exportCropMode=SL_CROP_SMEAR;slep_build();assert(previewRed(0,0,128)==64&&previewRed(1,255,128)==223);
 stereoShift=0;previewAspect=5.f/3.f;exportCropMode=SL_CROP_FLUSH;slep_build();assert(fabsf(slep_aspect-5.f/3.f)<.001f);assert(previewRed(0,128,0)>0);
 slep_input(KEY_R);assert(slep_camera);assert(previewRed(0,128,24)==0&&previewRed(0,128,26)>0&&previewRed(0,128,229)>0&&previewRed(0,128,231)==0);
 slep_close();assert(!slep_active&&!slep_ready[0]&&!slep_ready[1]);
 exportCameraMpo=false;exportJpegMode=1;slep_open();assert(!slep_pair&&slep_rightOnly&&!slep_ready[0]&&slep_ready[1]);
 rightPreviewReady=false;slep_sync();assert(!slep_native&&!slep_ready[1]);rightPreviewReady=true;slep_sync();assert(slep_ready[1]);
 slep_close();free(exportLeft);free(exportRight);puts("PASS export confirmation: native and Camera aspect, opaque bars, Flush, Smear, both eyes, format switch, late stereo decode, cleanup");
}
'''
post=r''' 
static void check(const char*name,int width,int height,int redMin,int redMax){
 FILE*f=fopen(name,"rb");assert(f);struct jpeg_decompress_struct d={0};struct jpeg_error_mgr e;d.err=jpeg_std_error(&e);jpeg_create_decompress(&d);jpeg_stdio_src(&d,f);jpeg_read_header(&d,TRUE);jpeg_start_decompress(&d);assert(d.output_width==(unsigned)width&&d.output_height==(unsigned)height);
 unsigned char*row=malloc(width*3);while(d.output_scanline<d.output_height){JSAMPROW r=row;jpeg_read_scanlines(&d,&r,1);if(d.output_scanline==height/2){assert(row[0]>=redMin&&row[0]<=redMax);}}
 free(row);jpeg_finish_decompress(&d);jpeg_destroy_decompress(&d);fclose(f);
}
static void emit(const char*name,long off,bool camera){assert(exportFullEye("fake",off,name,off?"tmp_r.rgb":"tmp_l.rgb",camera));}
static int near(float a,float b){return fabsf(a-b)<.001f;}
int main(void){
 for(int i=0;i<3;i++)assert(sledit_cropFromDisk(sledit_cropToDisk(i))==i);
 assert(sledit_cropFromDisk(0)==SL_CROP_FLUSH&&sledit_cropFromDisk(1)==SL_CROP_BARS);
 assert(featherOpacityBounds(0,0,320,240)==0);
 exportCropMode=SL_CROP_FLUSH;emit("left.jpg",0,false);emit("right.jpg",1,false);
 check("left.jpg",288,240,61,67);check("right.jpg",288,240,77,83);
 exportCropMode=SL_CROP_BARS;emit("bars.jpg",0,false);check("bars.jpg",320,240,0,3);
 exportCropMode=SL_CROP_SMEAR;emit("smear.jpg",0,false);check("smear.jpg",320,240,61,67);
 exportCropMode=SL_CROP_FLUSH;editMirror=true;emit("mirror.jpg",1,false);check("mirror.jpg",288,240,220,226);editMirror=false;
 stereoShift=0;rightPreviewReady=false;emit("mono.jpg",0,false);check("mono.jpg",320,240,61,67);
 rightPreviewReady=true;stereoShift=16;viewZoom=2;SLEditFrame f=sledit_frame(432,324,0,0,16,0,0,SL_CROP_FLUSH,false);assert(near(f.x0,0)&&near(f.x1,400));
 viewZoom=0;vertical=8;editorCropVerticalAlignment=true;emit("vert.jpg",0,false);check("vert.jpg",288,224,61,67);
 f=sledit_frame(400,240,3,0,16,0,-12,SL_CROP_FLUSH,true);assert(near(f.x0,19)&&near(f.x1,387)&&near(f.y0,0)&&near(f.y1,228));
 f=sledit_frame(400,225,0,0,0,0,0,SL_CROP_FLUSH,false);assert(near(f.y0,7.5)&&near(f.y1,232.5));
 emit("camera.jpg",0,true);check("camera.jpg",640,480,0,3);
 clearExportSpoolCache();checkPreview();puts("PASS actual JPEG export: flush both eyes, bars, smear, mirror, mono, overscan, vertical crop, native wide frame, 640x480 Camera MPO canvas, None feather, old config mapping");return 0;
}
'''
with tempfile.TemporaryDirectory() as d:
 p=Path(d);(p/'test.c').write_text(pre+geom+export+preview_stubs+post)
 subprocess.run(['cc','-std=c11','-I',str(root/'source'),str(p/'test.c'),'-ljpeg','-lm','-o',str(p/'test')],check=True)
 subprocess.run([str(p/'test')],cwd=d,check=True)
