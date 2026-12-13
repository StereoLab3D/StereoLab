#!/usr/bin/env python3
"""Exercise production welcome input with host stubs, including touch release."""
from pathlib import Path
import tempfile, subprocess
root=Path(__file__).resolve().parents[1]
code=(root/'source/slwelcome_ui.h').read_text().split('static void slwelcome_button',1)[0].replace('#pragma once\n','')
pre=r'''
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <assert.h>
typedef uint32_t u32;
#define KEY_B 1u
#define KEY_A 2u
#define KEY_DLEFT 4u
#define KEY_DRIGHT 8u
#define KEY_L 16u
#define KEY_R 32u
#define KEY_X 64u
#define KEY_Y 128u
#define KEY_TOUCH 256u
#define SL_FACTORY_DONE "done"
#define SL_FACTORY_PENDING "nonexistent.pending"
static bool slwelcome_open=true,slwelcome_localCache=true,slwelcome_socialCache=true;
static int slwelcome_page=0,thumbCachePending,applied,marked;
static void thumbCacheApply(void){applied++;}
static void slf_prefApply(int mode,int n){assert(mode==0||mode==1);assert(n==10);applied++;}
static bool slfactory_mark(const char *p){(void)p;marked++;return true;}
static void slr_postError(const char *p){(void)p;assert(0);}
typedef struct {int px,py;} touchPosition;
static touchPosition pos;
static void hidTouchRead(touchPosition*t){*t=pos;}
'''
post=r'''
static void press(int x,int y){pos=(touchPosition){x,y};slwelcome_input(KEY_TOUCH,KEY_TOUCH,0);}
static void release(void){slwelcome_input(0,0,KEY_TOUCH);}
static void tap(int x,int y){press(x,y);release();}
int main(void){
 assert(slwelcome_hit(100,205)==-1);
 press(260,58);assert(slwelcome_open&&slwelcome_pressed==SLW_CLOSE);pos.px=100;slwelcome_input(0,KEY_TOUCH,0);assert(slwelcome_pressed==-1);release();assert(slwelcome_open&&!marked);
 tap(159,177);assert(slwelcome_page==2);
 press(160,132);assert(slwelcome_localCache);release();assert(!slwelcome_localCache);
 tap(160,156);assert(!slwelcome_socialCache);
 slwelcome_input(KEY_L,KEY_L,0);assert(slwelcome_page==1);slwelcome_input(KEY_R,KEY_R,0);assert(slwelcome_page==2);
 tap(183,177);assert(slwelcome_page==4);slwelcome_input(KEY_R,KEY_R,0);assert(slwelcome_page==4);
 press(200,205);assert(slwelcome_open&&!applied);release();assert(!slwelcome_open&&marked==1&&applied==2&&thumbCachePending==0);
 slwelcome_open=true;press(260,58);assert(slwelcome_open&&slwelcome_pressed==SLW_CLOSE);release();assert(!slwelcome_open&&marked==2&&applied==2);
 slwelcome_open=true;slwelcome_page=0;slwelcome_input(KEY_A,KEY_A,0);assert(slwelcome_page==0);slwelcome_input(0,0,KEY_A);assert(slwelcome_page==1);
 slwelcome_open=true;slwelcome_replay=true;slwelcome_page=4;slwelcome_localCache=true;slwelcome_socialCache=true;tap(200,205);assert(!slwelcome_open&&!slwelcome_replay&&marked==2&&applied==2);
 puts("PASS: welcome page dots, shoulder keys, cache toggles, release-only close, drag cancellation and Finish");return 0;
}
'''
with tempfile.TemporaryDirectory() as td:
    p=Path(td)/'welcome.c';p.write_text(pre+code+post)
    exe=p.with_suffix('');subprocess.run(['cc','-std=c99','-Wall','-Wextra','-Werror',str(p),'-o',str(exe)],check=True);subprocess.run([str(exe)],check=True)
