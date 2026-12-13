#!/usr/bin/env python3
"""Exercise real share preference, hit-test and HTTP response functions."""
from pathlib import Path
from source_view import main_source
import tempfile,subprocess
root=Path(__file__).resolve().parents[1];s=main_source(root)
settings=s[s.index('static bool shareWantMpo='):s.index('static unsigned long long shareOriginalBytes=')]
response=s[s.index('static void shareMakeResponse(void){'):s.index('static void sharePoll(void){')]
token=s[s.index('static bool shareNewToken(void){'):s.index('static bool shareStart(int index){')]
pre=r'''
#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>
#include <string.h>
#include <strings.h>
#include <assert.h>
#define SHARE_SBS_PATH "sbs.jpg"
static char shareToken[17]="abcdefghijklmnop";
typedef int Result;
#define R_FAILED(x) ((x)<0)
static int psFailure;
static Result psInit(void){return psFailure==1?-1:0;}
static void psExit(void){}
static Result PS_GenerateRandomBytes(void *out,size_t n){if(psFailure==2)return -1;for(size_t i=0;i<n;i++)((unsigned char*)out)[i]=(unsigned char)i;return 0;}
static char shareRequest[4096],shareLastRoute[64],sharePath[256]="test.mpo",sharePage[4096],shareHeader[2048],shareStatus[96],shareDetail[96],share2dPath[256]="preview.jpg";
static int shareRequestLen,sharePageLen,shareHeaderLen;static unsigned shareRequestCount,shareErrorCount;
static long shareRemaining,share2dSize=4;static bool shareHeadOnly,shareResponseFailed,shareSbsReady,shareSbsAttempted;static FILE *shareFile;
static bool shareIsVideo(void){return false;}static bool shareIsMpo(void){return true;}
static void shareHtmlFilename(char*p,size_t n){snprintf(p,n,"test.mpo");}
static long shareFileLength(FILE*f){fseek(f,0,SEEK_END);long n=ftell(f);rewind(f);return n;}
static long sharePathLength(const char*p){FILE*f=fopen(p,"rb");if(!f)return -1;long n=shareFileLength(f);fclose(f);return n;}
static bool sharePrepare2d(void){return true;}static bool shareMakeSbs(void){assert(!"Disabled SBS route attempted conversion");return false;}
static bool shareParseRange(const char*r,long n,long*a,long*b,bool*c){return true;}
static void shareSafeFilename(char*p,bool j,bool s){strcpy(p,"test.mpo");}
'''
post=r'''
static void requestRaw(const char*route){if(shareFile){fclose(shareFile);shareFile=NULL;}sharePage[0]=0;shareHeader[0]=0;shareRequestLen=snprintf(shareRequest,sizeof(shareRequest),"GET %s HTTP/1.1\r\n\r\n",route);shareMakeResponse();}
static void request(const char*route){char target[128];snprintf(target,sizeof(target),"/%s%s",shareToken,route);requestRaw(target);}
int main(void){
 assert(shareNewToken()&&!strcmp(shareToken,"AAECAwQFBgcICQoL"));
 psFailure=1;assert(!shareNewToken());psFailure=2;assert(!shareNewToken());psFailure=0;
 strcpy(shareToken,"abcdefghijklmnop");
 requestRaw("/");assert(strstr(shareHeader,"404"));
 requestRaw("/download-original");assert(strstr(shareHeader,"404"));
 requestRaw("/abcdefghijklmnox/preview.jpg");assert(strstr(shareHeader,"404"));
 requestRaw("/abcdefghijklmnopx/preview.jpg");assert(strstr(shareHeader,"404"));
 requestRaw("/abcdefghijklmnop/../preview.jpg");assert(strstr(shareHeader,"404"));
 assert(shareHit(221,163)==3&&shareHit(221,186)==4&&shareHit(221,209)==0&&shareHit(238,55)==1&&shareHit(265,29)==2);
 shareLoadPrefs();assert(shareWantMpo&&shareWantSbs);request("/");assert(strstr(sharePage,"Download Original MPO")&&strstr(sharePage,"Download SBS JPEG")&&strstr(sharePage,"src='preview.jpg'")&&strstr(shareHeader,"Referrer-Policy: no-referrer"));
 shareWantMpo=false;shareWantSbs=false;shareSavePrefs();sharePrefsLoaded=false;shareWantMpo=shareWantSbs=true;shareLoadPrefs();assert(!shareWantMpo&&!shareWantSbs);
 request("/");assert(!strstr(sharePage,"Download Original MPO")&&!strstr(sharePage,"Download SBS JPEG")&&strstr(sharePage,"Download 2D JPEG"));
 request("/download-original");assert(strstr(shareHeader,"404"));request("/download-sbs.jpg");assert(strstr(shareHeader,"404"));request("/preview.jpg");assert(strstr(shareHeader,"200 OK"));
 shareWantMpo=true;request("/download-original");assert(strstr(shareHeader,"200 OK"));shareWantSbs=true;shareSbsReady=true;request("/download-sbs.jpg");assert(strstr(shareHeader,"200 OK"));if(shareFile){fclose(shareFile);shareFile=NULL;}
 shareToken[0]=0;requestRaw("/abcdefghijklmnop/preview.jpg");assert(strstr(shareHeader,"404"));
 return 0;
}
'''
assert 'if(shareIsMpo()&&shareWantSbs)' in s and 'if(shareWantSbs)shareMakeSbs()' in s
with tempfile.TemporaryDirectory() as d:
 p=Path(d);(p/'sdmc:/3ds/StereoLab/data/settings').mkdir(parents=True)
 for n in ['test.mpo','preview.jpg','sbs.jpg']:(p/n).write_bytes(b'test')
 c=p/'test.c';c.write_text(pre+settings+token+response+post);exe=p/'test';subprocess.run(['cc','-std=c11',str(c),'-o',str(exe)],check=True);subprocess.run([str(exe)],cwd=p,check=True)
print('PASS: actual QR option persistence, touch hitboxes, phone page and disabled route enforcement')
