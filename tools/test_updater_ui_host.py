#!/usr/bin/env python3
"""Exercise signed required policy and the production updater input controller."""
from pathlib import Path
import tempfile, subprocess, zipfile
from updater_release import publish, verify
from pages_release import bundle
ROOT=Path(__file__).resolve().parents[1]
with tempfile.TemporaryDirectory() as td:
    t=Path(td); key=t/'key.pem';pub=t/'pub.pem';image=t/'test.3dsx';image.write_bytes(b'3DSX'+b'x'*64)
    subprocess.run(['openssl','genpkey','-algorithm','RSA','-pkeyopt','rsa_keygen_bits:2048','-out',str(key)],check=True,stderr=subprocess.DEVNULL)
    subprocess.run(['openssl','pkey','-in',str(key),'-pubout','-out',str(pub)],check=True)
    m=publish('1.5.9.3.35.94',image,key,pub,t/'site','beta',True)
    assert verify(m,image,pub)=='1.5.9.3.35.94'
    assert b'\nrequired=1\n' in m.read_bytes()
    bad=t/'bad.slu';bad.write_bytes(m.read_bytes().replace(b'required=1',b'required=0'))
    try: verify(bad,image,pub)
    except (ValueError,subprocess.CalledProcessError): pass
    else: raise AssertionError('required policy tamper accepted')
    with zipfile.ZipFile(bundle(t/'site',t/'deploy.zip')) as z: assert z.read('updates/beta/latest.slu')==m.read_bytes()
    s=t/'test.c';s.write_text(r'''
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <stdint.h>
#include <stdbool.h>
#include "slupdate_manifest.h"
typedef uint32_t u32;typedef uint64_t u64;
#define KEY_TOUCH 1u
#define KEY_L 64u
#define KEY_X 2u
#define KEY_A 4u
#define KEY_B 8u
#define KEY_DLEFT 16u
#define KEY_DRIGHT 32u
#define SLU_CANDIDATE "image"
#define SLU_MANIFEST "manifest"
static int slf_job,starts,cancels;
static bool config=true,exists,busy,slf_quietNext,slu_uiOK,slu_uiAvailable;
static unsigned slu_uiSerial;static int slu_uiJob;
static SLUManifest slu_uiManifest,stored;
static char slu_uiNotice[80];static u64 now=100;
static u64 osGetTime(void){return now;}
static bool slu_configured(void){return config;}
static bool slu_exists(const char*p){(void)p;return exists;}
static bool slu_readCandidate(SLUManifest*m){*m=stored;return exists;}
static bool slf_busy(void){return busy;}
static bool slf_updateBusy(void){return busy;}
static bool slf_start(int j){assert(!busy&&slf_quietNext);slf_job=j;busy=true;starts++;return true;}
static void slf_updateCancel(void){cancels++;}
static void slh_resetClock(void){}
static void sl_gpu_idle(void){}
static void slload_artFor(int c){(void)c;}
static void slload_end(void){}
typedef struct{int px,py;}touchPosition;static touchPosition pos;
static void hidTouchRead(touchPosition*t){*t=pos;}
'''+(ROOT/'source/slupdate_ui.h').read_text().replace('#pragma once\n','',1).split('static void sluu_button(int id',1)[0]+r'''
int main(int argc,char**argv){assert(argc==2);FILE*f=fopen(argv[1],"rb");assert(f);char b[2049];size_t n=fread(b,1,sizeof b,f);fclose(f);assert(slu_parse(b,n,&stored)&&stored.required);assert(slu_newer(&stored,"1.5.9.3.35.93")==1);
 bool install=false;assert(!sluu_input(0,0,0,true,true,&install));assert(sluu_lightState()==0&&!starts);
 sluu_checked=true;assert(sluu_lightState()==0);now=4000;assert(!sluu_input(0,0,0,true,true,&install));assert(starts==1&&slf_job==11);
 busy=false;slu_uiJob=11;slu_uiOK=true;slu_uiAvailable=true;slu_uiManifest=stored;++slu_uiSerial;
 sluu_input(0,0,0,true,true,&install);assert(sluu_lightState()==3);
 assert(sluu_splashLight());
 pos=(touchPosition){135,50};assert(!sluu_input(KEY_TOUCH,KEY_TOUCH,0,true,false,&install)&&!sluu_open);
 pos=(touchPosition){156,23};assert(sluu_input(KEY_TOUCH,KEY_TOUCH,0,true,false,&install));
 pos=(touchPosition){230,23};assert(sluu_input(0,KEY_TOUCH,0,true,false,&install));assert(sluu_input(0,0,KEY_TOUCH,true,false,&install)&&!sluu_open);
 pos=(touchPosition){156,23};assert(sluu_input(KEY_TOUCH,KEY_TOUCH,0,true,false,&install));assert(sluu_input(0,0,KEY_TOUCH,true,false,&install)&&sluu_open);
 assert(sluu_focus==1);sluu_input(KEY_A,KEY_A,0,true,false,&install);sluu_input(0,0,KEY_A,true,false,&install);assert(!sluu_open&&starts==1&&!sluu_splashLight()&&sluu_lightState()==3);
 ++slu_uiSerial;sluu_input(0,0,0,true,false,&install);assert(!sluu_splashLight());
 strcpy(slu_uiManifest.version,"1.5.9.3.35.95");assert(sluu_splashLight());slu_uiManifest=stored;assert(!sluu_splashLight());
 pos=(touchPosition){156,23};assert(!sluu_input(KEY_TOUCH,KEY_TOUCH,0,true,false,&install));
 pos=(touchPosition){135,50};assert(sluu_input(KEY_TOUCH,KEY_TOUCH,0,true,true,&install));assert(sluu_input(0,0,KEY_TOUCH,true,true,&install)&&sluu_open);
 sluu_input(KEY_B,0,0,true,true,&install);assert(!sluu_open&&!sluu_splashLight()&&sluu_lightState()==3);
 sluu_input(KEY_X,KEY_L,0,true,true,&install);assert(sluu_open);sluu_input(KEY_DLEFT,0,0,true,true,&install);sluu_input(KEY_A,KEY_A,0,true,true,&install);sluu_input(0,0,KEY_A,true,true,&install);assert(busy&&slf_job==12&&starts==2&&!install);
 sluu_input(KEY_B,0,0,true,true,&install);assert(cancels==1&&sluu_open);
 busy=false;exists=true;slu_uiJob=12;slu_uiAvailable=false;++slu_uiSerial;sluu_input(0,0,0,true,true,&install);assert(sluu_staged&&sluu_focus==1&&sluu_splashLight());
 sluu_input(KEY_DLEFT,0,0,true,true,&install);sluu_input(KEY_A,KEY_A,0,true,true,&install);sluu_input(0,0,KEY_A,true,true,&install);assert(install);
 return 0;
}
''');exe=t/'test';subprocess.run(['cc','-std=c99','-Wall','-Wextra','-Werror','-I',str(ROOT/'source'),str(s),'-o',str(exe)],check=True);subprocess.run([str(exe),str(m)],check=True)
print('PASS: signed required flag, tamper rejection, automatic check, splash dismissal, Inbox access, new-version reminder, drag cancellation, download, cancel and install confirmation')
