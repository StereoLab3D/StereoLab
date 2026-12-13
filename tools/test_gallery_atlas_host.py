#!/usr/bin/env python3
"""Exercise actual atlas page code against mock GPU textures and disk files."""
from pathlib import Path
import subprocess,tempfile
root=Path(__file__).resolve().parents[1]
code=r'''
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <stdbool.h>
#include <string.h>
#include <unistd.h>
#include <sys/stat.h>
#include <dirent.h>
#include <errno.h>
#include <assert.h>
#define MAX_PHOTOS 10000
#define PAGE_SIZE 44
#define THUMB_CACHE_DIR "cache"
#define GPU_RGBA8 0
#define GPU_LINEAR 0
#define GPU_NEAREST 1
static bool sl_app_closing=false;
static void sl_gpu_idle(void){}
typedef struct{char stem[192],jpg[192],mpo[192];bool hasJpg;} Photo;
static Photo list[120],*photos=list;
typedef struct{void*data;} C3D_Tex;
typedef struct{float left,right,top,bottom;int width,height;} Tex3DS_SubTexture;
static C3D_Tex thumbs[PAGE_SIZE];static Tex3DS_SubTexture thumbSubs[PAGE_SIZE];static bool thumbReady[PAGE_SIZE];
static bool C3D_TexInit(C3D_Tex*t,int w,int h,int f){(void)f;t->data=calloc(w*h,4);return t->data!=NULL;}
static void C3D_TexDelete(C3D_Tex*t){free(t->data);t->data=NULL;}
static void C3D_TexFlush(C3D_Tex*t){(void)t;}
static void C3D_TexSetFilter(C3D_Tex*t,int a,int b){(void)t;(void)a;(void)b;}
#include "slgallery_atlas.h"
static void pixel(unsigned char *buf,int n){for(int i=0;i<64*64*4;i++)buf[i]=(i*7+n)%256;}
static void release(int slot){ga_release(slot);thumbReady[slot]=false;}
int main(void){mkdir("cache",0777);for(int i=0;i<120;i++){snprintf(list[i].stem,192,"media%04d",i);snprintf(list[i].jpg,192,"media%04d.jpg",i);list[i].hasJpg=true;FILE*f=fopen(list[i].jpg,"wb");assert(f);fputc(i,f);fclose(f);}
 unsigned char buf[64*64*4];pixel(buf,0);assert(!ga_store(0,buf));ga_open(2);
 for(int i=0;i<65;i++){pixel(buf,i);assert(ga_store(i,buf));}assert(ga_flush());ga_open(0);ga_open(2);assert(ga_valid(0)&&ga_valid(64));assert(ga_load(0,0)&&ga_load(1,1));assert(ga_texture(0)==ga_texture(1));unsigned char*tex=ga_texture(0)->data;pixel(buf,1);for(int row=0;row<8;row++)assert(!memcmp(tex+(row*32+8)*256,buf+row*8*256,8*256));
 assert(ga_load(16,2)&&ga_load(32,3)&&ga_load(48,4));assert(!ga_slot[4]&&thumbReady[4]);pixel(buf,48);assert(!memcmp(thumbs[4].data,buf,sizeof buf));for(int i=0;i<5;i++)release(i);ga_clearGpu();
 // Uncommitted additions disappear, committed records survive.
 pixel(buf,65);assert(ga_store(65,buf));ga_open(0);ga_open(2);assert(!ga_valid(65)&&ga_valid(64));
 // A truncated primary with an intact backup recovers, without trusting a bad file.
 char path[160],bak[168];ga_path(0,path,sizeof path);snprintf(bak,sizeof bak,"%s.bak",path);assert(!rename(path,bak));FILE*f=fopen(path,"wb");fputs("bad",f);fclose(f);ga_open(0);ga_open(2);assert(ga_valid(0));assert(ga_load(0,0));release(0);ga_clearGpu();
 // Hide a tile: affected page and its backup disappear.
 ga_purge(0);assert(access(path,F_OK)&&access(bak,F_OK)&&!ga_valid(0)&&ga_valid(16));
 // Recent mode never allocates more than 100 records; all mode remains separate.
 ga_open(1);for(int i=0;i<120;i++){pixel(buf,i);assert(ga_store(i,buf));}assert(ga_flush());int count=0;for(int i=0;i<GA_PAGES*GA_TILES;i++)if(ga_records[i].key)count++;assert(count==100);assert(!ga_valid(0)&&ga_valid(119));ga_open(0);assert(!ga_store(0,buf));ga_open(1);assert(ga_valid(119));ga_open(0);puts("PASS: shared atlas texture, Morton tile layout, sparse fallback, interruption, backup recovery, hidden purge, recent 100 and disabled mode");return 0;}
'''
with tempfile.TemporaryDirectory() as d:
 p=Path(d)/'test.c';p.write_text(code);exe=Path(d)/'test';subprocess.run(['cc','-std=gnu11','-O2','-Werror=implicit-function-declaration','-I',str(root/'source'),str(p),'-o',str(exe)],check=True);subprocess.run([str(exe)],cwd=d,check=True)
