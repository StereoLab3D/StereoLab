#pragma once
/* Photo identity, in-memory catalog and case-insensitive stem index.
 * Included by main.c; keep Photo disk inventory ABI unchanged. */
#define MAX_PHOTOS 10000
#define PHOTO_PATH_LEN 192 /* DCIM paths; reject overflow, never truncate identity. */
#define PATH_LEN 512
#define PAGE_SIZE 44
#define CACHE_MARGIN 12
#define THUMB_W 64
#define THUMB_H 64
#define PREVIEW_W 512
#define PREVIEW_H 256

typedef struct {
    char stem[PHOTO_PATH_LEN];
    char name[256];
    char jpg[PHOTO_PATH_LEN];
    char mpo[PHOTO_PATH_LEN];
    bool hasJpg, hasMpo;
    bool isVideo;
    char avi[PHOTO_PATH_LEN];
    char videoRight[PHOTO_PATH_LEN];
    bool mode3D; /* Per-photo toggle, kept in memory for this session. */
    char timestamp[20];
    bool hasDate;
    bool slExport;
    bool hasSavedEdits;
    /* Per-source fingerprints for the persistent inventory. */
    long long jpgSize,jpgMtime,mpoSize,mpoMtime,aviSize,aviMtime;
} Photo;

static int photoCount = 0, selected = 0;
static Photo *galleryPhotos=NULL,*photos=NULL;
static int photoCapacity=0,galleryCapacity=0;static bool photoAllocFailed=false;
static bool photoReserve(int wanted){
 if(wanted>MAX_PHOTOS)return false;
 if(wanted<=photoCapacity)return true;
 int cap=photoCapacity?photoCapacity+photoCapacity/2:64;
 if(cap<wanted)cap=wanted;
 if(cap>MAX_PHOTOS)cap=MAX_PHOTOS;
 bool live=photos==galleryPhotos;
 Photo *next=realloc(photos,(size_t)cap*sizeof(Photo));if(!next){photoAllocFailed=true;return false;}
 photos=next;photoCapacity=cap;if(live){galleryPhotos=next;galleryCapacity=cap;}return true;
}
#define PHOTO_MAP_N 32768
static int photoMap[PHOTO_MAP_N],photoMapCount=-1;
static Photo *photoMapOwner=NULL;
static unsigned photoStemKey(const char *p){unsigned h=2166136261u;for(;*p;p++){unsigned c=(unsigned char)*p;if(c>='A'&&c<='Z')c+=32;h=(h^c)*16777619u;}return h;}
static void photoMapInsert(int i){unsigned k=photoStemKey(photos[i].stem)&(PHOTO_MAP_N-1);while(photoMap[k])k=(k+1)&(PHOTO_MAP_N-1);photoMap[k]=i+1;}
static int photoFindStem(const char *stem){if(photoMapOwner!=photos||photoMapCount!=photoCount){memset(photoMap,0,sizeof photoMap);for(int i=0;i<photoCount;i++)photoMapInsert(i);photoMapOwner=photos;photoMapCount=photoCount;}unsigned k=photoStemKey(stem)&(PHOTO_MAP_N-1);while(photoMap[k]){int i=photoMap[k]-1;if(!strcasecmp(photos[i].stem,stem))return i;k=(k+1)&(PHOTO_MAP_N-1);}return -1;}
static void photoMapAdded(void){if(photoMapCount==photoCount-1){photoMapOwner=photos;photoMapInsert(photoCount-1);photoMapCount=photoCount;}else photoMapCount=-1;}

