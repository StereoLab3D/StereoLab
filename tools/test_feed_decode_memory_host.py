#!/usr/bin/env python3
"""Compare streamed social preview to an independent full-buffer bilinear reference."""
from pathlib import Path
from PIL import Image
import tempfile, subprocess
root=Path(__file__).resolve().parents[1]
code=r'''
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <stdbool.h>
#include <assert.h>
#include <math.h>
#include <setjmp.h>
#include <jpeglib.h>
#define PREVIEW_W 512
#define PREVIEW_H 256
static bool failAlloc=false;
static void*linearAlloc(size_t n){return failAlloc?NULL:malloc(n);}
#define linearFree free
#define GPU_RGBA8 0
#define GPU_LINEAR 0
typedef struct{void*data;} C3D_Tex;
static bool C3D_TexInit(C3D_Tex*t,int w,int h,int f){return false;}
static void C3D_TexUpload(C3D_Tex*t,void*p){}
static void C3D_TexSetFilter(C3D_Tex*t,int a,int b){}
typedef struct {struct jpeg_error_mgr pub;jmp_buf jump;int warnings;} ShareJpegError;
static void shareJpegFatal(j_common_ptr c){longjmp(((ShareJpegError*)c->err)->jump,1);}
static void shareJpegMessage(j_common_ptr c,int level){if(level<0)((ShareJpegError*)c->err)->warnings++;}
#include "slfeed_decode.h"
static unsigned offset(unsigned x,unsigned y){unsigned m=0;for(int b=0;b<3;b++)m|=((x>>b)&1)<<(2*b)|((y>>b)&1)<<(2*b+1);return (((y/8)*(PREVIEW_W/8)+x/8)*64+m)*4;}
static void compare(const char*path){
 float aspect;unsigned char*actual=slf_decodePreview(path,&aspect);assert(actual);
 FILE*f=fopen(path,"rb");assert(f);struct jpeg_decompress_struct j={0};struct jpeg_error_mgr e;j.err=jpeg_std_error(&e);jpeg_create_decompress(&j);jpeg_stdio_src(&j,f);jpeg_read_header(&j,TRUE);j.scale_num=1;j.scale_denom=2;j.out_color_space=JCS_RGB;jpeg_start_decompress(&j);
 unsigned w=j.output_width,h=j.output_height;assert(fabsf(aspect-(float)j.image_width/j.image_height)<.00001f);unsigned char*p=malloc(w*h*3);assert(p);while(j.output_scanline<h){JSAMPROW r=p+j.output_scanline*w*3;assert(jpeg_read_scanlines(&j,&r,1)==1);}jpeg_finish_decompress(&j);jpeg_destroy_decompress(&j);fclose(f);
 for(unsigned y=0;y<PREVIEW_H;y++)for(unsigned x=0;x<PREVIEW_W;x++){
  float fx=fmaxf(0,((float)x+.5f)*w/PREVIEW_W-.5f),fy=fmaxf(0,((float)y+.5f)*h/PREVIEW_H-.5f);unsigned x0=(unsigned)fx,y0=(unsigned)fy,x1=x0+1<w?x0+1:x0,y1=y0+1<h?y0+1:y0;float tx=fx-x0,ty=fy-y0;unsigned o=offset(x,y);assert(actual[o]==255);
  for(int k=0;k<3;k++){float top=p[(y0*w+x0)*3+k]*(1-tx)+p[(y0*w+x1)*3+k]*tx,bot=p[(y1*w+x0)*3+k]*(1-tx)+p[(y1*w+x1)*3+k]*tx;assert(actual[o+3-k]==(unsigned char)(top*(1-ty)+bot*ty+.5f));}
 }free(p);linearFree(actual);
}
int main(int argc,char**argv){compare(argv[1]);compare(argv[2]);compare(argv[3]);assert(!slf_decodePreview(argv[4],NULL));assert(slf_decodeFailure[0]);failAlloc=true;assert(!slf_decodePreview(argv[1],NULL));assert(strstr(slf_decodeFailure,"allocation"));failAlloc=false;compare(argv[1]);return 0;}
'''
with tempfile.TemporaryDirectory() as d:
 p=Path(d);paths=[]
 for i,(w,h) in enumerate([(127,85),(1025,767),(23,1)]):
  im=Image.new('RGB',(w,h));im.putdata([((x*13+y*5)%256,(x*3+y*17)%256,(x*7+y*11)%256) for y in range(h) for x in range(w)]);f=p/f'{i}.jpg';im.save(f,quality=91);paths.append(f)
 bad=p/'bad.jpg';bad.write_bytes(paths[0].read_bytes()[:-80]);src=p/'test.c';src.write_text(code);exe=p/'test';subprocess.run(['cc','-std=c11','-O2','-I',str(root/'source'),str(src),'-ljpeg','-lm','-o',str(exe)],check=True);subprocess.run([str(exe),*(str(x) for x in paths),str(bad)],check=True)
print('PASS: streamed preview equals full-buffer bilinear reference at every pixel; truncated JPEG and allocation failure recover cleanly')
