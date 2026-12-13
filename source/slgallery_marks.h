#pragma once
#include "slstorage_paths.h"
/* Local gallery marks, privacy preferences and photo color cache.
 * Hidden marks are preserved across scans; no on-disk format changes. */
static bool hiddenMode=false,showHiddenInFavorites=false;
#define HIDDEN_FILE SL_GALLERY_ROOT "/hidden_v1.bin"
#define HIDDEN_PREFS SL_SETTINGS_ROOT "/hidden_gallery_v1.cfg"
static bool hiddenSavePending=false,hiddenSaveError=false;
#define HIDDEN_HASH_CAP 20000
static unsigned hiddenSavedHashes[HIDDEN_HASH_CAP];
static int hiddenSavedHashCount=0;
static void saveHiddenSettings(void){
 FILE *f=fopen(HIDDEN_PREFS,"w");if(!f)return;
 fprintf(f,"%d %d\n",hiddenMode?1:0,showHiddenInFavorites?1:0);fclose(f);
}
static void loadHiddenSettings(void){
 FILE *f=fopen(HIDDEN_PREFS,"r");if(!f)return;
 int a=0,b=0;if(fscanf(f,"%d %d",&a,&b)==2){
  /* Privacy-friendly startup: always return to ordinary Favorites mode. */
  hiddenMode=false;showHiddenInFavorites=b!=0;
 }
 fclose(f);
}
static bool hiddenIsListed(int i){return i>=0&&i<photoCount&&hiddenPhoto[i];}
static bool hiddenAllowed(int i){return hiddenMode || showHiddenInFavorites || !hiddenIsListed(i);}

#define FAVORITES_FILE SL_GALLERY_ROOT "/favorites_v1.bin"
static bool gradientReady[MAX_PHOTOS];
static unsigned char gradientRGB[MAX_PHOTOS][3];
static unsigned photoHash(int index) {
    unsigned h=2166136261u;
    const unsigned char *p=(const unsigned char*)photos[index].stem;
    while(*p){h^=*p++;h*=16777619u;}
    return h;
}
static int compareHash(const void *a,const void *b){unsigned x=*(const unsigned*)a,y=*(const unsigned*)b;return x<y?-1:x>y;}
static bool hasHash(const unsigned *list,int n,unsigned hash){return bsearch(&hash,list,n,sizeof *list,compareHash)!=NULL;}
static void loadFavorites(void){
 memset(favorite,0,sizeof favorite);FILE*f=fopen(FAVORITES_FILE,"rb");if(!f)f=fopen(FAVORITES_FILE ".bak","rb");if(!f)return;
 static unsigned marks[HIDDEN_HASH_CAP];int n=(int)fread(marks,sizeof *marks,HIDDEN_HASH_CAP,f);fclose(f);qsort(marks,n,sizeof *marks,compareHash);
 for(int i=0;i<photoCount;i++)favorite[i]=hasHash(marks,n,photoHash(i));
}
static void loadHidden(void){
 memset(hiddenPhoto,0,sizeof hiddenPhoto);hiddenSavedHashCount=0;
 FILE*f=fopen(HIDDEN_FILE,"rb");if(!f)f=fopen(HIDDEN_FILE ".bak","rb");if(!f)return;
 hiddenSavedHashCount=(int)fread(hiddenSavedHashes,sizeof(unsigned),HIDDEN_HASH_CAP,f);fclose(f);
 qsort(hiddenSavedHashes,hiddenSavedHashCount,sizeof(unsigned),compareHash);
 for(int i=0;i<photoCount;i++)hiddenPhoto[i]=hasHash(hiddenSavedHashes,hiddenSavedHashCount,photoHash(i));
}
/* Preserve missing-media marks while removing explicitly unmarked live media. */
static bool saveHidden(void){
 static unsigned entries[HIDDEN_HASH_CAP],live[MAX_PHOTOS];int count=0;
 for(int i=0;i<photoCount;i++)live[i]=photoHash(i);
 qsort(live,photoCount,sizeof *live,compareHash);
 for(int i=0;i<hiddenSavedHashCount;i++)if(!hasHash(live,photoCount,hiddenSavedHashes[i])){if(count>=HIDDEN_HASH_CAP)return false;entries[count++]=hiddenSavedHashes[i];}
 for(int i=0;i<photoCount;i++)if(hiddenPhoto[i]){if(count>=HIDDEN_HASH_CAP)return false;entries[count++]=photoHash(i);}
 qsort(entries,count,sizeof *entries,compareHash);int unique=0;for(int i=0;i<count;i++)if(!unique||entries[i]!=entries[unique-1])entries[unique++]=entries[i];count=unique;
 FILE*f=fopen(HIDDEN_FILE ".tmp","wb");if(!f)return false;bool ok=fwrite(entries,sizeof(unsigned),(size_t)count,f)==(size_t)count;if(fclose(f))ok=false;
 if(!ok){remove(HIDDEN_FILE ".tmp");return false;}if(access(HIDDEN_FILE,F_OK)==0){remove(HIDDEN_FILE ".bak");if(rename(HIDDEN_FILE,HIDDEN_FILE ".bak")){remove(HIDDEN_FILE ".tmp");return false;}}
 if(rename(HIDDEN_FILE ".tmp",HIDDEN_FILE)){if(access(HIDDEN_FILE,F_OK)!=0)rename(HIDDEN_FILE ".bak",HIDDEN_FILE);remove(HIDDEN_FILE ".tmp");return false;}
 remove(HIDDEN_FILE ".bak");memcpy(hiddenSavedHashes,entries,(size_t)count*sizeof(unsigned));hiddenSavedHashCount=count;return true;
}
static void hiddenPurgeDiskCache(int photo);
static void hiddenRebuildGallery(void);
static bool favoriteSavePending=false;
static int favoriteFilterRefreshPending=0;
static void saveFavorites(void){
 FILE*f=fopen(FAVORITES_FILE ".tmp","wb");if(!f)return;bool ok=true;
 for(int i=0;i<photoCount;i++)if(favorite[i]){unsigned h=photoHash(i);if(fwrite(&h,sizeof h,1,f)!=1)ok=false;}
 if(fclose(f))ok=false;
 if(ok&&access(FAVORITES_FILE,F_OK)==0){remove(FAVORITES_FILE ".bak");if(rename(FAVORITES_FILE,FAVORITES_FILE ".bak"))ok=false;}
 if(ok){if(rename(FAVORITES_FILE ".tmp",FAVORITES_FILE)){if(access(FAVORITES_FILE,F_OK)!=0)rename(FAVORITES_FILE ".bak",FAVORITES_FILE);}else remove(FAVORITES_FILE ".bak");}remove(FAVORITES_FILE ".tmp");
}

/* Photo-color cache is keyed by full source stem; persisted as compact records. */

static void loadGradientCache(void) {
    memset(gradientReady,0,sizeof(gradientReady));
    FILE *f=fopen(SL_CACHE_ROOT "/gallery/gradient_v1.bin","rb");
    if(!f)return;
    static unsigned hashes[MAX_PHOTOS];for(int i=0;i<photoCount;i++)hashes[i]=photoHash(i);
    struct { unsigned hash; unsigned char rgb[3],pad; } entries[128];size_t n;
    while((n=fread(entries,sizeof(entries[0]),128,f))>0)for(size_t j=0;j<n;j++){
        for(int i=0;i<photoCount;i++)if(hashes[i]==entries[j].hash){
            gradientReady[i]=true;memcpy(gradientRGB[i],entries[j].rgb,3);break;
        }
    }
    fclose(f);
}
static void saveGradientColor(int index,unsigned char r,unsigned char g,unsigned char b) {
    if(index<0||index>=photoCount||gradientReady[index])return;
    gradientRGB[index][0]=r;gradientRGB[index][1]=g;gradientRGB[index][2]=b;
    gradientReady[index]=true;
    struct { unsigned hash; unsigned char rgb[3],pad; } entry={photoHash(index),{r,g,b},0};
    FILE *f=fopen(SL_CACHE_ROOT "/gallery/gradient_v1.bin","ab");
    if(f){fwrite(&entry,sizeof(entry),1,f);fclose(f);}
}

