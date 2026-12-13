#!/usr/bin/env python3
"""Regression: cold cached-inventory gallery has empty thumbnail slots and D-pad repeats in wall-clock time."""
from pathlib import Path
from source_view import main_source
import subprocess,tempfile
root=Path(__file__).resolve().parents[1]
s=main_source(root)
def extract(signature):
    i=s.index(signature+' {'); j=s.index('{',i); depth=1; k=j+1
    while depth:
        depth+=(s[k]=='{')-(s[k]=='}');k+=1
    return s[i:k]
# Confirm this runs on application startup, not merely on slow scan path.
assert 'thumbCacheLoadSettings();\n    /* Static slot arrays' in s
assert 'clearThumbs();\n    navy' in s
pre=r'''
#include <stdbool.h>
#include <stdint.h>
#include <assert.h>
#include <stdio.h>
#define PAGE_SIZE 48
#define KEY_DUP 1
#define KEY_DDOWN 2
#define KEY_DLEFT 4
#define KEY_DRIGHT 8
typedef uint32_t u32; typedef uint64_t u64;
#include "sl_dpad_repeat.h"
static bool thumbReady[PAGE_SIZE],thumbFailed[PAGE_SIZE];static int thumbCell[PAGE_SIZE],thumbAge[PAGE_SIZE],thumbs[PAGE_SIZE];
static unsigned cacheClock;
static void cancelThumbJob(void){}
#define C3D_TexDelete(...) ((void)0)
static void ga_release(int i){(void)i;}static void ga_clearGpu(void){}
'''
post=r'''
int main(void){
 for(int i=0;i<PAGE_SIZE;i++)assert(thumbCell[i]==0);
 clearThumbs();for(int i=0;i<PAGE_SIZE;i++)assert(thumbCell[i]==-1&&!thumbReady[i]&&!thumbFailed[i]);
 assert(findThumb(0)==-1&&findThumb(1)==-1);thumbCell[0]=1;assert(findThumb(1)==0&&findThumb(0)==-1);
 SLDpadRepeat r={0};assert(slDpadRepeat(&r,KEY_DDOWN,KEY_DDOWN,100)==KEY_DDOWN);
 assert(!slDpadRepeat(&r,0,KEY_DDOWN,379));assert(slDpadRepeat(&r,0,KEY_DDOWN,380)==KEY_DDOWN);
 assert(!slDpadRepeat(&r,0,KEY_DDOWN,464));assert(slDpadRepeat(&r,0,KEY_DDOWN,465)==KEY_DDOWN);
 assert(!slDpadRepeat(&r,0,0,466));assert(slDpadRepeat(&r,KEY_DUP,KEY_DUP,470)==KEY_DUP);
 assert(slDpadRepeat(&r,KEY_DLEFT,KEY_DLEFT,480)==KEY_DLEFT);
 puts("PASS: empty thumbnail slots on cached startup; immediate, delayed, repeated and changed D-pad input");
}
'''
with tempfile.TemporaryDirectory() as d:
    p=Path(d)/'t.c';p.write_text(pre+extract('static void clearThumbs(void)')+'\n'+extract('static int findThumb(int cell)')+post)
    exe=Path(d)/'t';subprocess.run(['cc','-std=c11','-I',str(root/'source'),str(p),'-o',str(exe)],check=True);subprocess.run([str(exe)],check=True)
