#!/usr/bin/env python3
"""Regression: camera exports must not become inferred AVI date anchors or reuse AVI stems."""
from pathlib import Path
import subprocess, tempfile
root = Path(__file__).resolve().parents[1]
inv = (root/'source/slgallery_inventory.h').read_text()
badges = (root/'source/slgallery_badges.h').read_text()
exp = (root/'source/sledit_export.h').read_text()
code = r'''
#include <assert.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#include <unistd.h>
#include <dirent.h>
#include <errno.h>
#define MAX_PHOTOS 16
#define PHOTO_PATH_LEN 192
#define PATH_LEN 512
typedef struct {
 char stem[192],name[256],mpo[192],jpg[192],avi[192],timestamp[20];
 bool isVideo,hasDate,hasMpo,slExport;
} Photo;
static Photo photos[MAX_PHOTOS];
static int photoCount,selected;
static bool galleryProgressExit=false;
static void galleryProgress(const char *s,int a,int b,bool c){(void)s;(void)a;(void)b;(void)c;}
''' + inv[inv.index('#define INVENTORY_VERSION'):inv.index('typedef struct {unsigned magic')] + badges[badges.index('static void markStereoLabExport('):badges.index('/* Insert only')] + exp[exp.index('static bool cameraOutputPath('):exp.index('static void markStereoLabExport(')] + r'''
static const char *old="2015:07:01 12:00:00",*now="2026:12:13 01:02:03";
static void photo(int i,const char *dir,int n,const char *date){
 Photo *p=&photos[i];memset(p,0,sizeof *p);snprintf(p->name,sizeof p->name,"HNI_%04d",n);
 snprintf(p->stem,sizeof p->stem,"%.100s/HNI_%04d",dir,n);
 snprintf(p->mpo,sizeof p->mpo,"%.100s/HNI_%04d.MPO",dir,n);p->hasMpo=p->hasDate=true;strcpy(p->timestamp,date);
}
static void video(int i,const char *dir,int n,const char *date){
 Photo*p=&photos[i];memset(p,0,sizeof *p);snprintf(p->name,sizeof p->name,"HNI_%04d",n);
 snprintf(p->avi,sizeof p->avi,"%.100s/HNI_%04d.AVI",dir,n);p->isVideo=true;
 if(date){p->hasDate=true;strcpy(p->timestamp,date);}
}
static void put(const char*p,const char*s){FILE*f=fopen(p,"wb");assert(f);fputs(s,f);assert(fclose(f)==0);}
int main(void){
 assert(INVENTORY_VERSION==3);
 const char *dir="sdmc:/DCIM/100NIN03",*other="sdmc:/DCIM/101NIN03";
 mkdir("sdmc:",0777);mkdir("sdmc:/3ds",0777);mkdir("sdmc:/DCIM",0777);mkdir(dir,0777);mkdir(other,0777);
 photoCount=7;
 photo(0,dir,1,old);video(1,dir,4,NULL);video(2,dir,5,NULL);photo(3,dir,4,now);
 photo(4,other,1,now);video(5,dir,6,"2014:02:03 04:05:06");video(6,other,2,NULL);
 /* Same tag writer as an actual Camera MPO export, across a simulated rescan. */
 markStereoLabExport(photos[3].mpo);assert(!photos[3].slExport);
 inventoryRepairDates();
 assert(inventoryExportTagsReady&&inventoryExportTagCount==1);
 assert(photos[1].hasDate&&!strcmp(photos[1].timestamp,old));
 assert(photos[2].hasDate&&!strcmp(photos[2].timestamp,old));
 assert(!strcmp(photos[5].timestamp,"2014:02:03 04:05:06"));
 assert(photos[6].hasDate&&!strcmp(photos[6].timestamp,now));
 /* An in-memory export flag is sufficient too. Without a genuine anchor, stay unknown. */
 photos[0].slExport=true;photos[1].hasDate=photos[2].hasDate=false;
 inventoryRepairDates();assert(!photos[1].hasDate&&!photos[2].hasDate);
 assert(!strcmp(photos[1].timestamp,"0000:00:00 00:00:00"));
 /* New Camera MPO allocation skips AVI and JPEG stems; original AVI bytes remain untouched. */
 selected=0;put(photos[0].mpo,"source photo");
 put("sdmc:/DCIM/100NIN03/HNI_0002.AVI","original AVI");
 put("sdmc:/DCIM/100NIN03/HNI_0003.JPG","existing JPEG");
 char out[160];assert(cameraOutputPath(out));assert(!strcmp(out,"sdmc:/DCIM/100NIN03/HNI_0004.MPO"));
 FILE*f=fopen("sdmc:/DCIM/100NIN03/HNI_0002.AVI","rb");assert(f);char buf[32]={0};assert(fread(buf,1,sizeof buf-1,f)==12);fclose(f);assert(!strcmp(buf,"original AVI"));
 puts("PASS: tagged exports excluded after rescan; two AVI estimates preserved; real dates untouched; no-anchor unknown; AVI filename protected");return 0;
}
'''
with tempfile.TemporaryDirectory() as d:
    p=Path(d)/'test.c';p.write_text(code)
    subprocess.run(['cc','-std=c11','-Wall','-Wextra','-Werror',str(p),'-o',d+'/test'],check=True)
    subprocess.run([d+'/test'],cwd=d,check=True)
