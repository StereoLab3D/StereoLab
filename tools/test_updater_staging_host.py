#!/usr/bin/env python3
"""Exercise production updater client with offline curl transport and OpenSSL crypto shims."""
from pathlib import Path
import shutil
import subprocess
import tempfile
from updater_release import configure, publish
from binary_patch import create
ROOT=Path(__file__).resolve().parents[1]
with tempfile.TemporaryDirectory() as tmp:
    t=Path(tmp); key=t/'private.pem';pub=t/'public.pem'
    subprocess.run(['openssl','genpkey','-algorithm','RSA','-pkeyopt','rsa_keygen_bits:2048','-out',str(key)],check=True,stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL)
    subprocess.run(['openssl','pkey','-in',str(key),'-pubout','-out',str(pub)],check=True)
    image=t/'test.3dsx';image.write_bytes(b'3DSX'+bytes(range(256))*4)
    base=t/'base.3dsx';old=bytearray(image.read_bytes());old[200]^=1;base.write_bytes(old)
    patch=t/'test.slp';patch.write_bytes(create(bytes(old),image.read_bytes()));assert patch.stat().st_size<image.stat().st_size
    manifest=publish('1.5.9.3.35.92',image,key,pub,t,'beta')
    configure(pub,'https://example.com/','beta',t/'slupdate_trust.h')
    for name in ('slupdate_client.h','slupdate_manifest.h','slupdate_delta.h'):
        shutil.copyfile(ROOT/'source'/name,t/name)
    (t/'test.c').write_text(r'''
#include <assert.h>
#include <stdio.h>
#include <stdarg.h>
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include <curl/curl.h>
#include <mbedtls/sha256.h>
#define SL_VERSION "1.5.9.3.35.91"
static int slf_cancel;
typedef struct {unsigned char *data;size_t n,cap;} SLFSink;
static size_t slf_recv(char*d,size_t s,size_t n,void*arg){SLFSink*b=arg;if(b->n>b->cap||(s&&n>(b->cap-b->n)/s))return 0;size_t len=s*n;memcpy(b->data+b->n,d,len);b->n+=len;return len;}
static int slf_progress(void*p,curl_off_t a,curl_off_t b,curl_off_t c,curl_off_t d){(void)p;(void)a;(void)b;(void)c;(void)d;return slf_cancel;}
static char *url;static curl_write_callback callback;static void *sink;
static unsigned char manifestBytes[2048],imageBytes[2048],patchBytes[2048];static size_t manifestN,imageN,patchN;static int patchCalls,fullCalls;
static int transferMode;static long httpStatus=200;
static bool peer,host,noRedirect;static long timeout,lowLimit,lowTime;
static void fake_reset(CURL *c){(void)c;url=NULL;callback=NULL;sink=NULL;peer=host=noRedirect=false;timeout=lowLimit=lowTime=0;}
static CURLcode fake_setopt(CURL*c,CURLoption opt,...){(void)c;va_list ap;va_start(ap,opt);
    if(opt==CURLOPT_URL)url=va_arg(ap,char*);
    else if(opt==CURLOPT_WRITEFUNCTION)callback=va_arg(ap,curl_write_callback);
    else if(opt==CURLOPT_WRITEDATA)sink=va_arg(ap,void*);
    else if(opt==CURLOPT_SSL_VERIFYPEER)peer=va_arg(ap,long)==1;
    else if(opt==CURLOPT_SSL_VERIFYHOST)host=va_arg(ap,long)==2;
    else if(opt==CURLOPT_TIMEOUT)timeout=va_arg(ap,long);
    else if(opt==CURLOPT_LOW_SPEED_LIMIT)lowLimit=va_arg(ap,long);
    else if(opt==CURLOPT_LOW_SPEED_TIME)lowTime=va_arg(ap,long);
    else if(opt==CURLOPT_FOLLOWLOCATION)noRedirect=va_arg(ap,long)==0;
    va_end(ap);return CURLE_OK;
}
static CURLcode fake_perform(CURL*c){(void)c;assert(url&&callback&&sink&&peer&&host&&noRedirect);
    bool isManifest=strstr(url,"/latest.slu")!=NULL;
    assert(isManifest?timeout==25:timeout==2700&&lowLimit==1&&lowTime==90);
    bool isPatch=strstr(url,".slp")!=NULL;if(isPatch)patchCalls++;else if(!isManifest)fullCalls++;
    assert(!strcmp(url,isPatch?"https://example.com/updates/beta/1.5.9.3.35.91--1.5.9.3.35.92.slp":isManifest?"https://example.com/updates/beta/latest.slu":"https://example.com/updates/beta/1.5.9.3.35.92.3dsx"));
    unsigned char *data=isPatch?patchBytes:isManifest?manifestBytes:imageBytes;size_t n=isPatch?patchN:isManifest?manifestN:imageN;
    if(!isManifest&&transferMode==1)n--;
    if(!isManifest&&transferMode==2)n++;
    for(size_t i=0;i<n;){size_t m=n-i>97?97:n-i;if(callback((char*)data+i,1,m,sink)!=m)return CURLE_WRITE_ERROR;i+=m;if(transferMode==3){slf_cancel=1;return CURLE_ABORTED_BY_CALLBACK;}if(transferMode==4&&!isManifest)return CURLE_OPERATION_TIMEDOUT;}
    return CURLE_OK;
}
static CURLcode fake_info(CURL*c,CURLINFO info,long *status){(void)c;assert(info==CURLINFO_RESPONSE_CODE);*status=httpStatus;return CURLE_OK;}
#undef curl_easy_setopt
#undef curl_easy_getinfo
#define curl_easy_setopt fake_setopt
#define curl_easy_reset fake_reset
#define curl_easy_perform fake_perform
#define curl_easy_getinfo fake_info
#include "slupdate_client.h"
static size_t readfile(const char*p,unsigned char*b,size_t max){FILE*f=fopen(p,"rb");assert(f);size_t n=fread(b,1,max,f);assert(!ferror(f));fclose(f);return n;}
static void assertEmpty(void){assert(access(SLU_DIR "/download.part",F_OK)!=0&&access(SLU_DIR "/candidate.3dsx",F_OK)!=0&&access(SLU_DIR "/candidate.slu",F_OK)!=0);}
int main(int argc,char**argv){assert(argc==5);patchN=readfile(argv[4],patchBytes,sizeof patchBytes);manifestN=readfile(argv[1],manifestBytes,sizeof manifestBytes);imageN=readfile(argv[2],imageBytes,sizeof imageBytes);
    mkdir("sdmc:",0777);mkdir("sdmc:/config",0777);mkdir("sdmc:/config/ssl",0777);mkdir("sdmc:/3ds",0777);mkdir("sdmc:/3ds/StereoLab",0777);mkdir("sdmc:/3ds/StereoLab/cache",0777);
    FILE*f=fopen("sdmc:/config/ssl/cacert.pem","wb");assert(f);fclose(f);
    CURL *c=(CURL*)1;assert(slu_configured());assert(slu_check(c)&&slu_available);
    imageBytes[20]^=1;assert(!slu_stage(c));assertEmpty();imageBytes[20]^=1;
    for(transferMode=1;transferMode<=3;transferMode++){assert(!slu_stage(c));assertEmpty();slf_cancel=0;}transferMode=4;assert(!slu_stage(c));assertEmpty();assert(strstr(slu_notice,"timed out"));transferMode=0;
    httpStatus=500;assert(!slu_stage(c));assertEmpty();httpStatus=200;
    manifestBytes[manifestN-3]^=1;assert(!slu_check(c)&&!slu_available);manifestBytes[manifestN-3]^=1;
    assert(slu_check(c)&&slu_available);assert(slu_stage(c)&&!slu_available);
    unsigned char check[2048];assert(readfile(SLU_DIR "/candidate.3dsx",check,sizeof check)==imageN&&!memcmp(check,imageBytes,imageN));
    assert(readfile(SLU_DIR "/candidate.slu",check,sizeof check)==manifestN&&!memcmp(check,manifestBytes,manifestN));
    assert(slu_check(c)&&!slu_stage(c));assert(access(SLU_DIR "/candidate.3dsx",F_OK)==0);
    remove(SLU_DIR "/candidate.3dsx");remove(SLU_DIR "/candidate.slu");
    unsigned char old[2048];size_t oldN=readfile(argv[3],old,sizeof old);f=fopen("sdmc:/3ds/StereoLab/StereoLab.3dsx","wb");assert(f&&fwrite(old,1,oldN,f)==oldN);fclose(f);
    int prevFull=fullCalls;assert(slu_check(c)&&slu_stage(c)&&patchCalls==1&&fullCalls==prevFull);
    assert(slu_transferPhase==SLU_PHASE_VERIFY&&slu_progressBytes==imageN&&slu_progressTotal==imageN);
    assert(readfile(SLU_DIR "/candidate.3dsx",check,sizeof check)==imageN&&!memcmp(check,imageBytes,imageN));
    remove(SLU_DIR "/candidate.3dsx");remove(SLU_DIR "/candidate.slu");
    patchBytes[76]=2; /* illegal operation */
    assert(slu_check(c)&&slu_stage(c)&&patchCalls==2&&fullCalls==prevFull+1);
    assert(slu_transferPhase==SLU_PHASE_VERIFY&&slu_progressBytes==imageN&&slu_progressTotal==imageN);
    assert(readfile(SLU_DIR "/candidate.3dsx",check,sizeof check)==imageN&&!memcmp(check,imageBytes,imageN));
    remove(SLU_DIR "/candidate.3dsx");remove(SLU_DIR "/candidate.slu");
    patchBytes[76]=0; /* oversized copy rejected even with valid base */
    memset(patchBytes+81,255,4);assert(slu_check(c)&&slu_stage(c)&&fullCalls==prevFull+2);
    assert(access(SLU_DIR "/delta.part",F_OK)!=0);
    return 0;
}
''')
    exe=t/'test';subprocess.run(['cc','-std=c99','-Wall','-Wextra','-Werror','-I',str(ROOT/'tools/fixtures/updater_crypto'),str(t/'test.c'),'-o',str(exe),'-lcrypto'],check=True)
    subprocess.run([str(exe),str(manifest),str(image),str(base),str(patch)],cwd=t,check=True)
print('PASS: actual updater staging and verification with offline transport; reject tamper, truncation, overflow, cancellation, HTTP error, overwrite, delta reconstruction and malformed-delta fallback')
