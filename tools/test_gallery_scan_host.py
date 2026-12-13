from pathlib import Path
from source_view import main_source
import tempfile, subprocess
s=main_source()
s=s.replace('#include "slphoto_zoom.h"', "")
s=s.replace('#include "sledit_framing.h"', "")
s=s.replace('#include "slphoto_catalog.h"', (Path(__file__).resolve().parents[1]/"source/slphoto_catalog.h").read_text())
def between(a,b): return s[s.index(a):s.index(b,s.index(a))]
code='''#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <stdbool.h>
#include <stdint.h>
#include <sys/stat.h>
#include <dirent.h>
#include <unistd.h>
#include <assert.h>
#include <errno.h>
typedef uint64_t u64;
static u64 osGetTime(void){return 0;}
'''+between('#define MAX_PHOTOS','/* v1.5.9.3.35.12:')+'''
static int cacheRefreshMode=0;
static char newestDcimFolder[PATH_LEN]="";
static bool readExifDate(const char *path,char out[20]){(void)path;strcpy(out,"2026:11:24 00:00:00");return true;}
static void addVideoFile(const char *p,const char *n,const struct stat *st){(void)p;(void)n;(void)st;}
'''+between('static const char *extension','/* Read EXIF')+between('#define DATE_CACHE_FILE','/* Stage 1:')+between('static void addFile','static int sortPhotos')+'''
static void makefile(const char *p,const char *v){FILE *f=fopen(p,"w");assert(f);fputs(v,f);fclose(f);}
static void scan(void){photoCount=0;memset(&galleryScanProfile,0,sizeof(galleryScanProfile));beginDateCache();assert(scanDir("sdmc:/DCIM",0));endDateCache();}
int main(void){
mkdir("sdmc:",0777);mkdir("sdmc:/3ds",0777);mkdir("sdmc:/3ds/StereoLab",0777);mkdir("sdmc:/3ds/StereoLab/cache",0777);mkdir("sdmc:/3ds/StereoLab/cache/gallery",0777);mkdir("sdmc:/3ds/StereoLab/cache/diagnostics",0777);mkdir("sdmc:/3ds/StereoLab/data",0777);mkdir("sdmc:/3ds/StereoLab/data/gallery",0777);mkdir("sdmc:/DCIM",0777);mkdir("sdmc:/DCIM/100NIN03",0777);
makefile("sdmc:/DCIM/100NIN03/HNI_0001.JPG","a");makefile("sdmc:/DCIM/100NIN03/HNI_0001.MPO","b");makefile("sdmc:/DCIM/100NIN03/HNI_0002.JPG","c");
scan();assert(photoCount==2);assert(galleryScanProfile.exifReads==2);assert(galleryScanProfile.skippedStats==1);assert(access(DATE_CACHE_FILE,F_OK)==0);
scan();assert(photoCount==2);assert(galleryScanProfile.exifHits==2);assert(galleryScanProfile.exifReads==0);assert(!dateCacheDirty);
makefile("sdmc:/DCIM/100NIN03/HNI_0002.JPG","changed");scan();assert(galleryScanProfile.exifReads==1);assert(galleryScanProfile.exifHits==1);
cacheRefreshMode=1;scan();assert(galleryScanProfile.exifReads==2);cacheRefreshMode=0;
remove("sdmc:/DCIM/100NIN03/HNI_0002.JPG");scan();assert(photoCount==1);assert(dateCacheDirty);
scan();assert(photoCount==1);assert(!dateCacheDirty);
photoCount=0;photoMapCount=-1;beginDateCache();struct stat st={0};st.st_size=123;st.st_mtime=12345;
for(int i=0;i<10000;i++){char path[128];snprintf(path,sizeof path,"sdmc:/DCIM/%03dNIN03/HNI_%04d.JPG",100+i/1000,i%1000);addFile(path,strrchr(path,'/')+1,&st);}
assert(photoCount==10000&&photoCapacity==10000&&galleryPhotos==photos);
for(int i=9999;i>=0;i--){char path[128];snprintf(path,sizeof path,"sdmc:/DCIM/%03dNIN03/HNI_%04d.MPO",100+i/1000,i%1000);addFile(path,strrchr(path,'/')+1,&st);}
assert(photoCount==10000);for(int i=0;i<10000;i++)assert(photos[i].hasJpg&&photos[i].hasMpo);addFile("sdmc:/DCIM/999NIN03/HNI_9999.JPG","HNI_9999.JPG",&st);assert(photoCount==10000);
free(dateCache);free(galleryPhotos);puts("PASS: paired files, warm cache, changed file, forced refresh, deletion, 10,000 paired entries and capacity limit");return 0;}
'''
code=code.replace('static void galleryProgress(const char *stage,int done,int total,bool force);','static void galleryProgress(const char *stage,int done,int total,bool force){(void)stage;(void)done;(void)total;(void)force;}')
with tempfile.TemporaryDirectory() as d:
 p=Path(d)/'test.c';p.write_text(code);subprocess.run(['gcc','-std=gnu11','-Wall','-Wextra',str(p),'-o',d+'/test'],check=True);subprocess.run([d+'/test'],cwd=d,check=True)
