#!/usr/bin/env python3
from pathlib import Path
from source_view import main_source
import tempfile,subprocess,re
root=Path(__file__).resolve().parents[1];s=main_source(root)
def fn(name):
 m=re.search(r'^static [^\n]+ '+name+r'\([^;\n]*\) *\{',s,re.M);assert m,name
 start=m.start();i=m.end();depth=1
 while depth:
  depth+=(s[i]=='{')-(s[i]=='}');i+=1
 return s[start:i]
pre=r'''
#include <stdbool.h>
#include <string.h>
#include <strings.h>
#include <stdlib.h>
#include <assert.h>
#include <stdio.h>
#define FAVORITE_FILTER_BIT 64u
typedef struct {bool hasMpo,hasJpg,isVideo,slExport,mode3D,hasDate,hasSavedEdits;char mpo[512],timestamp[20];} Photo;
static Photo photos[6];static bool favorite[6],hiddenPhoto[6],viewSaved[6],uploadPicker=true,hiddenMode=false;
static unsigned dateMonthMask,dateYearMask,filterMask;static int dateYearCount,dateYearList[32];
static bool hiddenAllowed(int i){return !hiddenPhoto[i];}static bool hiddenIsListed(int i){return hiddenPhoto[i];}
static int popupX=85,popupY=64,popupAnchorX=160,popupAction=0;static bool popupConfirm=false;
'''
post=r'''
int main(void){for(int i=0;i<6;i++){photos[i].hasMpo=true;strcpy(photos[i].mpo,"sdmc:/DCIM/100NIN03/HNI_0001.MPO");}photos[1].hasMpo=false;photos[2].isVideo=true;photos[3].slExport=true;hiddenPhoto[4]=true;strcpy(photos[5].mpo,"sdmc:/elsewhere/HNI_0001.MPO");filterMask=4;assert(filterMatch(0));assert(!filterMatch(1)&&!filterMatch(2)&&filterMatch(3)&&!filterMatch(4)&&filterMatch(5));filterMask=64;favorite[3]=true;assert(filterMatch(3)&&!filterMatch(0));filterMask=0;photos[3].hasDate=true;strcpy(photos[3].timestamp,"2026:12:05 10:00:00");dateMonthMask=1u<<11;assert(filterMatch(3)&&!filterMatch(0));dateMonthMask=0;assert(popupHit(popupOptionButtonX(0)+10,popupY+55)==6);assert(popupHit(popupOptionButtonX(1)+10,popupY+55)==7);assert(popupHit(popupX+135,popupY+10)==4);assert(popupHit(popupX+20,popupY+85)==-1);for(int x=0;x<320;x++){popupAnchorX=x;int p=popupClampX(x-75);assert(p>=4&&p<=166);}uploadPicker=false;filterMask=0;assert(filterMatch(1)&&filterMatch(2)&&!filterMatch(4));return 0;}
'''
with tempfile.TemporaryDirectory() as d:
 p=Path(d)/'test.c';p.write_text(pre+'\n'.join(fn(n) for n in ['filterMatch','popupClampX','popupOptionButtonX','popupConfirmX','popupConfirmY','popupConfirmButtonX','popupHit'])+post);subprocess.run(['cc','-std=c11',str(p),'-o',d+'/test'],check=True);subprocess.run([d+'/test'],check=True)
print('PASS: actual upload filter accepts stereo exports, excludes JPG/video/hidden, honors date/favorites and uses gallery YES/NO/close hit targets and clamp')
