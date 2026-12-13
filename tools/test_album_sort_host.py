#!/usr/bin/env python3
"""Compile the real album snapshot code; verify canonical tile mapping with JPEGs."""
from pathlib import Path
import subprocess,tempfile
from PIL import Image,ImageDraw
import json,hashlib
root=Path(__file__).resolve().parents[1]
code=r'''
#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>
#include <string.h>
#include <setjmp.h>
#include <stdint.h>
#include <jpeglib.h>
#include <assert.h>
#include "slfeed_manifest.h"
typedef struct {struct jpeg_error_mgr pub;jmp_buf jump;int warnings;} ShareJpegError;
static void shareJpegFatal(j_common_ptr j){longjmp(((ShareJpegError*)j->err)->jump,1);}
static void shareJpegMessage(j_common_ptr j,int n){if(n<0)((ShareJpegError*)j->err)->warnings++;}
typedef int CURL;
typedef struct {unsigned char*data;size_t n,cap;} SLFSink;
#define SLF_DIR "."
static int slf_cancel;static SLFIndex slf_index;static SLFFeed slf_pending;
static bool slf_read(const char*path,SLFSink*b){FILE*f=fopen(path,"rb");if(!f)return false;b->n=fread(b->data,1,b->cap,f);bool ok=!ferror(f)&&fgetc(f)==EOF;fclose(f);return ok;}
static bool slf_hash(SLFSink*b,const SLFPost*p){return b->n==p->bytes;}
static bool slf_get(CURL*c,const char*rel,SLFSink*b){if(!c)return false;int page=-1;if(sscanf(rel,"api/v2/page?library=example&page=%d",&page)==1){char path[64];snprintf(path,sizeof(path),"manifest-%d.json",page);return slf_read(path,b);}return false;}
static bool slf_write(const char*path,SLFSink*b){(void)path;(void)b;return false;}
#include "slalbum_sort.h"
int main(void){
 SLAlbumSort*p=calloc(1,sizeof(*p));assert(p);p->count=40;p->pages=2;p->revision=4;p->lib=0;strcpy(slf_index.libs[0].id,"example");
 for(int i=0;i<40;i++){snprintf(p->posts[i].id,65,"photo-%d",i);p->posts[i].likes=i%2?i:0;p->posts[i].comment_count=40-i;}
 for(int i=0;i<2;i++){char path[256];slas_path(path,p,i);FILE*f=fopen(path,"rb");assert(f);fseek(f,0,SEEK_END);p->atlas[i].bytes=ftell(f);fclose(f);}
 p->mode=0;slas_order(p);for(int i=0;i<40;i++)assert(p->order[i]==i);
 p->mode=1;slas_order(p);for(int i=0;i<40;i++)assert(p->order[i]==39-i);
 p->mode=3;slas_order(p);for(int i=0;i<40;i++)assert(p->order[i]==i);
 p->mode=2;slas_order(p);for(int i=0;i<20;i++)assert(p->order[i]==39-i*2);for(int i=0;i<20;i++)assert(p->order[20+i]==i*2);
 for(unsigned y=0;y<512;y++)for(unsigned x=0;x<512;x++){unsigned m=0;for(unsigned b=0;b<3;b++)m|=((x>>b)&1)<<(b*2),m|=((y>>b)&1)<<(b*2+1);assert(slas_offset(x,y)==(((y/8)*64+x/8)*64+m)*4);}
 for(int page=0;page<2;page++){assert(slas_compose(p,page));for(int i=0;i<20;i++){int src=p->order[page*20+i];assert(!strcmp(slf_pending.posts[i].id,p->posts[src].id));unsigned char*pixel=slas_pixels+slas_offset((i%4)*128+64,(i/4)*96+48);assert(pixel[0]==255);assert(abs((int)pixel[3]-(20+src*5))<=3);assert(abs((int)pixel[2]-100)<=3);assert(abs((int)pixel[1]-150)<=3);}free(slas_pixels);slas_pixels=NULL;}
 SLAlbumSort*scan=calloc(1,sizeof(*scan));assert(scan);scan->lib=0;scan->pages=2;scan->revision=4;scan->mode=2;slf_index.libs[0].count=40;slas_plan=scan;SLFSink b={malloc(100000),0,100000};CURL curl=1;assert(b.data);assert(slas_scan(&curl,&b));assert(scan->missingCount==0&&scan->missingBytes==0&&scan->count==40);assert(rename("atlas-example-1.jpg","saved.jpg")==0);assert(slas_scan(&curl,&b));assert(scan->missingCount==1&&scan->missingBytes==p->atlas[1].bytes);assert(!slas_download(NULL));assert(rename("saved.jpg","atlas-example-1.jpg")==0);assert(slas_download(NULL));free(b.data);free(scan);slas_plan=NULL;
 slas_active=p;SLFPost v=p->posts[39];v.likes=100;v.liked=1;slas_syncPost(&v);assert(p->posts[39].likes==100&&p->posts[39].liked);slf_cancel=1;assert(!slas_compose(p,0));assert(!slas_pixels);free(p);puts("PASS: all four global sort orders, cross-atlas JPEG composition, exact tiled addressing, post identity, reaction snapshot, cache-aware byte estimate and cancellation");
}
'''
with tempfile.TemporaryDirectory() as td:
 p=Path(td)
 for j in range(2):
  im=Image.new('RGB',(512,512));d=ImageDraw.Draw(im)
  for i in range(20):
   x=i%4*128;y=i//4*96;d.rectangle((x,y,x+127,y+95),fill=(20+(j*20+i)*5,100,150))
  atlas=p/f'atlas-example-{j}.jpg';im.save(atlas,quality=100,subsampling=0)
  def post(i):
   return dict(id=f'photo-{i}',title='Photo',nickname='Tester',image='images/test.jpg',sha256='a'*64,bytes=100,width=640,height=480,format='jpeg',likes=i if i%2 else 0,comment_count=40-i)
  a=post(j);a.update(id=f'atlas-{j}',width=512,height=512,bytes=atlas.stat().st_size,sha256=hashlib.sha256(atlas.read_bytes()).hexdigest())
  (p/f'manifest-{j}.json').write_text(json.dumps(dict(schema_version=1,revision=4,atlas=a,posts=[post(i) for i in range(j*20,j*20+20)])))
 (p/'test.c').write_text(code)
 subprocess.run(['cc','-std=c11','-O2','-I',str(root/'source'),str(p/'test.c'),'-ljpeg','-o',str(p/'test')],check=True)
 subprocess.run([str(p/'test')],cwd=p,check=True)
