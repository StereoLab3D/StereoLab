/* StereoLab application entry point and screen orchestration. */
/* Six-component canonical wire version; clean public display below. */
#define SL_VERSION "1.6.0.0.0.0"
#define SL_DISPLAY_VERSION "1.6.0"
#include <3ds.h>
#include <citro2d.h>
#include <jpeglib.h>
#include <sys/stat.h>
#include <unistd.h>
#include <setjmp.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <stdbool.h>
#include <dirent.h>
#include <time.h>
#include <math.h>
#include <malloc.h>
#include <sys/socket.h>
#include <sys/select.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <fcntl.h>
#include <errno.h>
#include <limits.h>
#include "qr_share.h"
#include "slstorage_layout.h"
#include "slfactory_defaults.h"
#include "sl_lifecycle.h"
#include "slmemory_trace.h"
static void slwall_releaseForGallery(void);
#include "slbenchmark_hooks.h"

#include "slphoto_catalog.h"
#include "slphoto_zoom.h"
#include "sledit_framing.h"

static void inventoryCancel(void);
static void inventorySave(void);
static bool inventoryNeedsVerify=false;
/* Splash and Gallery are views of the same running application. */
static bool galleryInventoryReady=false;
static void galleryProgress(const char *stage,int done,int total,bool force);
static bool slload_active=false,slload_socialEntry=false;
static void slload_begin(int kind,bool splash);
static void slload_update(const char *stage,const char *info,int done,int total,bool force);
static void slload_end(void);
static void slstatic_draw(bool right,const char *message);
static bool galleryProgressExit=false;
static struct {
    u64 statMs,exifMs,videoMs;
    unsigned statCalls,exifHits,exifReads,videoFiles,skippedStats;
} galleryScanProfile;

#include "slshare_session.h"
static bool badgesChecked[MAX_PHOTOS];
static bool viewSaved[MAX_PHOTOS]={false};
static bool favorite[MAX_PHOTOS]={false};
/* Hidden is StereoLab-only metadata; no DCIM file is modified. */
static bool hiddenPhoto[MAX_PHOTOS]={false};
#include "slgallery_marks.h"

/* Gallery cells: -1 means date divider, otherwise a photo index. */
#define MAX_CELLS (MAX_PHOTOS * 2)
static int galleryCells[MAX_CELLS];
static int cellCount = 0;
static int selectedCell = 0;
static char dividerDates[MAX_CELLS][11];
static bool inGallery = false, prefer3D = true;
static C3D_RenderTarget *topTarget, *topRightTarget, *bottomTarget;
static C2D_TextBuf textBuf;
/* Dedicated storage for the gallery counter: never shared with other labels. */
static C2D_Text textObj;
static u32 navy, blue, cream, white, dark, accent;
static C3D_Tex thumbs[PAGE_SIZE];
static Tex3DS_SubTexture thumbSubs[PAGE_SIZE];
static bool thumbReady[PAGE_SIZE];
static int thumbCell[PAGE_SIZE];
static unsigned thumbAge[PAGE_SIZE];
static unsigned cacheClock = 0;
static bool thumbFailed[PAGE_SIZE];
static C3D_Tex previewTex;
static C3D_Tex rightPreviewTex;
static bool rightPreviewReady = false;
static float stereoShift = 0.0f;
static float viewZoom = 0.0f; /* -1=wide fit, 0=fit-height, 1=cover, 2=overscan */
static bool smoothZoom = false;
/* Feather: 0 all sides (default), 1 horizontal edges, 2 vertical edges. */
static int featherMode = 0;
/* Editor is preview-only: never writes to the original photos. */
static bool editorOpen = false;
static bool stereoAlignmentGuide = false;
/* v1.5.3/1.5.4 editor viewing aids, non-destructive. */
static bool stereoGhostOverlay=false;
static bool dateBlockLeftAligned=false;
static bool dateBlockShowYear=true;
static bool albumStartLeft=false; /* optional first-column album alignment */
static unsigned galleryDecodeFrame=0;
static int galleryScrollSpeed=0; /* 0 brisk (2x), 1 fast, 2 turbo (3x) */
static bool galleryTapSnap=false;
static bool galleryWasMovingAtTouch=false;
static float galleryTapTarget=0.0f, galleryTapVelocity=0.0f;
static bool editorCropPanMode=false;
static bool editorCropVerticalAlignment=false;
static float editorCropPanX=0.0f,editorCropPanY=0.0f;



static int editorCstickRepeat=0;

static float stereoVerticalOffset=0.0f;
/* 0 = symmetric, 1 = left fixed, 2 = right fixed. */
static int stereoEyeMovementMode=0;
static bool editorLUsed=false,editorRUsed=false,editorSelectReset=false;
static float leftVerticalOffset(void) {
    return stereoEyeMovementMode==1 ? 0.0f : (stereoEyeMovementMode==2 ? 2.0f*stereoVerticalOffset : stereoVerticalOffset);
}
static float rightVerticalOffset(void) {
    return stereoEyeMovementMode==2 ? 0.0f : (stereoEyeMovementMode==1 ? -2.0f*stereoVerticalOffset : -stereoVerticalOffset);
}
static bool editorBeforeAfter=false;
static int compareBrightness,compareContrast,compareCrop,compareAdj[10];
static bool editInvert=false,compareInvert=false,editStoredView=false;
static float editStoredZoom=0,editStoredShift=0;
static int exportJpegMode=2,exportZoomMode=0; /* left/right/both/none; stepped/two-stop/free */
static bool exportOriginalTime=true;
static bool compareMirror,compareMirrorV;
static float compareZoom,compareShift,compareVertical,comparePanX,comparePanY;
 /* v1.5.0: editor stereo alignment grid */
static int editCrop = 0; /* 0 original, 1 modest crop, 2 tighter crop */
static bool editMirrorV=false;
static int editContrast=0;
/* 1.2.1: per-eye preview adjustments, not written to source files. */
enum { ADJ_HUE, ADJ_EXPOSURE, ADJ_SHADOWS, ADJ_HIGHLIGHTS,
       ADJ_SATURATION, ADJ_VIBRANCE, ADJ_SHARPEN, ADJ_BLACK,
       ADJ_WHITE, ADJ_GAMMA, ADJ_COUNT };
static int editAdj[ADJ_COUNT]={0};
static int editPage=0;
static int editRefreshDelay=0;


static float clampUnit(float x) { return x<0?0:(x>1?1:x); }
static int clampStep(int x,int lo,int hi) {return x<lo?lo:(x>hi?hi:x);}

static unsigned char *baseLeft = NULL, *baseRight = NULL;
static unsigned char *exportLeft = NULL, *exportRight = NULL;
static bool editMirror = false;

static int editBrightness = 0; /* -2 to +2, preview only */

static C3D_Tex featherTextures[3];
static Tex3DS_SubTexture featherSub;
static bool featherReady[3] = {false,false,false};


static int circleAxis = 0; /* 0=neutral, 1=horizontal, 2=vertical */
static int zoomLatch = 0;
static bool slider3DActive = false;
static u64 pageRepeatAt = 0;
static int pageRepeatDirection = 0;
static Tex3DS_SubTexture previewSub;
static bool previewReady = false;
static int previewSelected = -1;
static bool previewAttempted = false;
static float previewAspect = 4.0f / 3.0f;

static int density = 0, first = 0;
static int idleFrames = 0;
static bool draggingScroll = false; /* Scrollbar only. Gallery gesture has independent state. */
/* Kinetic stylus scrolling, measured in rows (not pixels). */
static float galleryRowsPos=0.0f, galleryRowsVelocity=0.0f;
static bool galleryKinetic=false, galleryTouchCandidate=false, galleryTouchMoved=false;
static int galleryTouchStartY=0, galleryTouchLastY=0, galleryTouchStartX=0;
static int galleryTouchStartCell=-1;
static float galleryTouchStartPos=0.0f;
static int galleryTouchAge=0;
static bool popup = false, settings = false;
static bool uploadPicker=false;
static char uploadPickerNotice[80];static u64 uploadPickerNoticeUntil=0;
static void uploadPickerExit(void);
static void uploadPickerSubmit(void);

/* Filter categories: SL, stereoscopic, 2D, edited with FX, edited without FX.
   Filters combine with OR; a zero mask means show all photos. */
static bool filterOpen=false;
static unsigned filterMask=0;
#define FAVORITE_FILTER_BIT 64u
static unsigned draftFilterMask=0;
/* v1.5.6.0: date selector state. Dates are OR within each group and AND across groups. */
static bool dateSelectorOpen=false, dateYearMode=false;
static unsigned dateMonthMask=0, dateYearMask=0;
static unsigned draftMonthMask=0, draftYearMask=0;
static int dateYearPage=0, filterFocus=0, dateFocus=0;
static int filterHeldSource=0, dateHeldSource=0;
static int filterHeldTarget=-1, dateHeldTarget=-1;
static int dateYearList[32], dateYearCount=0;
static void collectFilterYears(void){
    dateYearCount=0;
    for(int i=0;i<photoCount;i++)if(hiddenAllowed(i) && photos[i].hasDate){
        int y=atoi(photos[i].timestamp);
        if(y<1900 || y>2099)continue;
        bool found=false;
        for(int j=0;j<dateYearCount;j++)if(dateYearList[j]==y){found=true;break;}
        if(!found && dateYearCount<32)dateYearList[dateYearCount++]=y;
    }
    for(int i=0;i<dateYearCount;i++)for(int j=i+1;j<dateYearCount;j++)if(dateYearList[i]<dateYearList[j]){
        int t=dateYearList[i];dateYearList[i]=dateYearList[j];dateYearList[j]=t;
    }
}
static void rebuildCells(void);
static void gallerySyncScroll(void);
static void clearThumbs(void);
static void loadFilterBadges(void);
static void applyFilterAndKeepSelection(void){
    if(!uploadPicker&&(filterMask&(1u|8u|16u)))loadFilterBadges();
    int old=selected;rebuildCells();
    for(int i=0;i<cellCount;i++)if(galleryCells[i]==old){selected=old;selectedCell=i;break;}
    if(cellCount && (selectedCell>=cellCount || galleryCells[selectedCell]<0))
        for(int i=0;i<cellCount;i++)if(galleryCells[i]>=0){selectedCell=i;selected=galleryCells[i];break;}
    gallerySyncScroll();clearThumbs();
}

static bool filterMatch(int i){
    const Photo *p=&photos[i];
    if(uploadPicker && (!p->hasMpo||p->isVideo||hiddenIsListed(i)))return false;
    if(!hiddenAllowed(i))return false;
    if(dateMonthMask || dateYearMask){
        if(!p->hasDate)return false;
        int y=atoi(p->timestamp),m=atoi(p->timestamp+5);
        if(dateMonthMask && (m<1 || m>12 || !(dateMonthMask&(1u<<(m-1)))))return false;
        if(dateYearMask){
            bool match=false;
            for(int k=0;k<dateYearCount && k<32;k++)if(dateYearList[k]==y && (dateYearMask&(1u<<k)))match=true;
            if(!match)return false;
        }
    }
    if((filterMask & FAVORITE_FILTER_BIT) && !((hiddenMode&&!uploadPicker)?hiddenPhoto[i]:favorite[i]))return false;
    unsigned types=filterMask & ~FAVORITE_FILTER_BIT;
    if(uploadPicker)types&=~(4u|32u);
    if(!types)return true;
    unsigned flags=0;
    if(p->slExport)flags|=1u;
    if(p->isVideo)flags|=32u;
    if(p->hasMpo && (uploadPicker||p->mode3D))flags|=2u;
    if(!p->hasMpo || !p->mode3D)flags|=4u;
    if(p->hasSavedEdits)flags|=8u;
    if(viewSaved[i] && !p->hasSavedEdits)flags|=16u;
    return (flags&types)!=0;
}
static void saveFilterMask(void){if(uploadPicker)return;FILE*f=fopen("sdmc:/3ds/StereoLab/data/settings/filter_v1.bin","wb");if(f){fwrite(&filterMask,sizeof(filterMask),1,f);fclose(f);}}
static void loadFilterMask(void){FILE*f=fopen("sdmc:/3ds/StereoLab/data/settings/filter_v1.bin","rb");if(f){if(fread(&filterMask,sizeof(filterMask),1,f)!=1)filterMask=0;fclose(f);filterMask&=95u;}}

static bool heartDragging=false,heartReturning=false;
static bool heartFalling=false,heartRespawning=false;
static float heartAngle=3.14159265f,heartAngularV=0.0f;
static int heartRespawnFrames=0,heartLastTouchX=0,heartLastTouchY=0;
static float heartX=299,heartY=241,heartVX=0,heartVY=0;
static bool heartWideSwing=false,heartSlowStart=false;
static void saveHeartSettings(void){FILE*f=fopen("sdmc:/3ds/StereoLab/data/settings/heart_physics_v1.cfg","wb");if(f){fprintf(f,"%d %d\n",heartWideSwing,heartSlowStart);fclose(f);}}
static void loadHeartSettings(void){FILE*f=fopen("sdmc:/3ds/StereoLab/data/settings/heart_physics_v1.cfg","rb");if(f){int a=0,b=0;if(fscanf(f,"%d %d",&a,&b)==2){heartWideSwing=(a!=0);heartSlowStart=(b!=0);}fclose(f);}}
static int heartAge=0,heartBlipFrames=0;
static float heartBlipX=0,heartBlipY=0,heartGrabDX=0,heartGrabDY=0;
static bool resetConfirm=false;
static bool deleteConfirm=false;
static int exportCropMode=SL_CROP_FLUSH;
static bool exportFeatherCrop=true;
static bool showNames = false, dayFirst = false, time24h = true;
static bool exportJpegPair=true,exportMpo=true,exportCameraMpo=false;
static int exportJpegQuality=88; /* 1..100 */
static int settingsPage=0; /* six gallery settings pages, 0..5 */
static const bool thumbnailPriorityMode=false;
static int galleryPreviewRequest=-1; /* independently committed top-screen photo */
static bool touchQuickPreview=false;
static int previewPlaceholderMode=0; /* D-pad: 0 hold previous until ready, 1 delayed thumbnail; touch always quick thumbnail. */
static int previewSelectionFrames=1000;
static int previewSelectionTracked=-1;
static int cacheRefreshMode=0; /* 0 reuse, 1 all, 2 newest folder */
static char newestDcimFolder[PATH_LEN]="";
static bool cacheBuilding=false;
static int popupX = 0, popupY = 0;
static int popupAnchorX=0,popupAnchorY=0,popupFocus=0,popupAction=0;
static bool popupDrag=false,popupConfirm=false;
static float popupFloatX=0,popupVelocity=0;
static int popupDragTouch=0,popupDragOrigin=0;
static bool popupAbove=false;
static int popupLastX=-1;
static int popupClampX(int x) {
    int minX=4,maxX=320-4-150;
    int anchorMin=popupAnchorX-(150-10-1),anchorMax=popupAnchorX-10;
    if(minX<anchorMin)minX=anchorMin;
    if(maxX>anchorMax)maxX=anchorMax;
    if(minX>maxX)return x<4?4:166;
    return x<minX?minX:(x>maxX?maxX:x);
}

static const int cols[3] = {3,4,5}, rows[3] = {2,3,4};
static void selectCell(int cell, int direction);
static int visibleCount(void);
static float galleryMaxRows(void) {
    int c=cols[density];
    int total=(cellCount+c-1)/c;
    int max=total-rows[density];
    return max>0?(float)max:0.0f;
}
static void gallerySyncScroll(void) {
    galleryRowsPos=(float)(first/cols[density]);
    galleryRowsVelocity=0.0f;
    galleryTapSnap=false;galleryTapVelocity=0;
    galleryKinetic=false;
    galleryTouchCandidate=false;
    galleryTouchMoved=false;
    galleryWasMovingAtTouch=false;
}
static void galleryScrollTick(void) {
    float max=galleryMaxRows();
    if(galleryTapSnap && !galleryTouchCandidate && !draggingScroll) {
        float delta=galleryTapTarget-galleryRowsPos;
        galleryTapVelocity=galleryTapVelocity*0.73f+delta*0.105f;
        galleryRowsPos+=galleryTapVelocity;
        if(fabsf(delta)<0.018f && fabsf(galleryTapVelocity)<0.018f) {
            galleryRowsPos=galleryTapTarget;galleryTapVelocity=0;
            galleryTapSnap=false;galleryKinetic=false;
            first=(int)galleryRowsPos*cols[density];
        }
        return;
    }
    if(!galleryKinetic || galleryTouchCandidate || draggingScroll)return;
    /* iOS-like picker: low inertia, long glide, then a soft spring to a row. */
    float speed=fabsf(galleryRowsVelocity);
    if(speed>0.014f) {
        galleryRowsPos+=galleryRowsVelocity;
        galleryRowsVelocity*=0.945f;
        if(galleryRowsPos<0.0f) {
            galleryRowsPos=0.0f;
            galleryRowsVelocity=0.0f;
        } else if(galleryRowsPos>max) {
            galleryRowsPos=max;
            galleryRowsVelocity=0.0f;
        }
    } else {
        galleryRowsVelocity=0.0f;
        float target=floorf(galleryRowsPos+0.5f);
        if(target<0)target=0;
        if(target>max)target=max;
        galleryRowsPos+=(target-galleryRowsPos)*0.13f;
        if(fabsf(target-galleryRowsPos)<0.009f) {
            galleryRowsPos=target;
            galleryKinetic=false;
            first=(int)target*cols[density];
            if(first>=cellCount)first=cellCount?cellCount-1:0;
            /* Preserve selection if visible; do not jump to top of page. */
            if(selectedCell<first || selectedCell>=first+visibleCount())
                selectCell(first,1);
        }
    }
}

static void printTextZ(const char *s, float x, float y, float z, float scale, u32 color) {
    C2D_TextParse(&textObj, textBuf, s);
    C2D_TextOptimize(&textObj);
    C2D_DrawText(&textObj, C2D_WithColor, x, y, z, scale, scale, color);
}

/* Dedicated 5x9 pixel glyphs for the gallery counter. No Citro2D font atlas.
   Fixed integer pixel geometry prevents fractional rasterization and missing glyphs. */
static void printCounter(const char *s, float rightX, float y, float z, float scale, u32 color) {
    static const unsigned char glyphs[11][9] = {
        {14,17,17,19,21,25,17,17,14}, /* 0 */
        {4,12,20,4,4,4,4,4,31},       /* 1 */
        {14,17,1,1,2,4,8,16,31},      /* 2 */
        {30,1,1,1,14,1,1,1,30},       /* 3 */
        {2,6,10,18,18,31,2,2,2},     /* 4 */
        {31,16,16,16,30,1,1,1,30},   /* 5 */
        {14,17,16,16,30,17,17,17,14},/* 6 */
        {31,1,1,2,2,4,4,8,8},         /* 7 */
        {14,17,17,17,14,17,17,17,14},/* 8 */
        {14,17,17,17,15,1,1,17,14},  /* 9 */
        {1,1,2,2,4,8,8,16,16}        /* / */
    };
    const float pixel=1.0f;
    const float advance=6.0f;
    const size_t n=strlen(s);
    const float x0=floorf(rightX - (n ? ((float)n*advance-1.0f) : 0.0f));
    const float y0=floorf(y);
    for(size_t i=0;i<n;i++) {
        int gi=(s[i]>='0' && s[i]<='9')?s[i]-'0':(s[i]=='/'?10:-1);
        if(gi<0)continue;
        const float gx=x0+(float)i*advance;
        for(int row=0;row<9;row++)
            for(int col=0;col<5;col++)
                if(glyphs[gi][row] & (1u << (4-col)))
                    C2D_DrawRectSolid(gx+(float)col*pixel,y0+(float)row*pixel,z,pixel,pixel,color);
    }
    (void)scale;
}

/* Header date uses the same atlas-free 5px pixel geometry as the counter. */
static void printHeaderDate(const char *s,float x,float y,float z,u32 color){
    static const unsigned char letters[26][7]={
        {14,17,17,31,17,17,17},{30,17,17,30,17,17,30},
        {14,17,16,16,16,17,14},{30,17,17,17,17,17,30},
        {31,16,16,30,16,16,31},{31,16,16,30,16,16,16},
        {14,17,16,23,17,17,14},{17,17,17,31,17,17,17},
        {31,4,4,4,4,4,31},{7,2,2,2,18,18,12},
        {17,18,20,24,20,18,17},{16,16,16,16,16,16,31},
        {17,27,21,21,17,17,17},{17,25,21,19,17,17,17},
        {14,17,17,17,17,17,14},{30,17,17,30,16,16,16},
        {14,17,17,17,21,18,13},{30,17,17,30,20,18,17},
        {15,16,16,14,1,1,30},{31,4,4,4,4,4,4},
        {17,17,17,17,17,17,14},{17,17,17,17,17,10,4},
        {17,17,17,21,21,21,10},{17,17,10,4,10,17,17},
        {17,17,10,4,4,4,4},{31,1,2,4,8,16,31}
    };
    static const unsigned char digits[10][7]={
        {14,17,19,21,25,17,14},{4,12,4,4,4,4,14},
        {14,17,1,2,4,8,31},{30,1,1,14,1,1,30},
        {2,6,10,18,31,2,2},{31,16,30,1,1,17,14},
        {14,16,30,17,17,17,14},{31,1,2,4,8,8,8},
        {14,17,17,14,17,17,14},{14,17,17,15,1,1,14}
    };
    for(int i=0;s[i];i++){
        unsigned char ch=(unsigned char)s[i];const unsigned char *g=NULL;
        if(ch>='A'&&ch<='Z')g=letters[ch-'A'];
        else if(ch>='0'&&ch<='9')g=digits[ch-'0'];
        else if(ch=='+')g=(const unsigned char[]){0,4,4,31,4,4,0};
        else if(ch=='-')g=(const unsigned char[]){0,0,0,31,0,0,0};
        else if(ch=='%')g=(const unsigned char[]){17,18,2,4,8,9,17};
        else if(ch=='.'){C2D_DrawRectSolid(x+i*6+2,y+7,z,1,1,color);continue;}
        if(!g)continue;
        for(int r=0;r<7;r++)for(int c=0;c<5;c++)
            if(g[r]&(1u<<(4-c)))C2D_DrawRectSolid(x+i*6+c,y+r+1,z,1,1,color);
    }
}

static void printText(const char *s, float x, float y, float scale, u32 color) {
    printTextZ(s, x, y, 0.5f, scale, color);
}

static const char *extension(const char *name) {
    const char *p = strrchr(name, '.');
    return p ? p : "";
}

/* Read EXIF DateTimeOriginal (0x9003) or DateTime (0x0132) from JPEG APP1.
   This also works for MPO because its first image is a JPEG. */
static unsigned short ex16(const unsigned char *p, bool le) {
    return le ? (unsigned short)(p[0] | p[1]<<8) : (unsigned short)(p[0]<<8 | p[1]);
}
static unsigned ex32(const unsigned char *p, bool le) {
    return le ? (unsigned)p[0] | (unsigned)p[1]<<8 | (unsigned)p[2]<<16 | (unsigned)p[3]<<24
              : (unsigned)p[0]<<24 | (unsigned)p[1]<<16 | (unsigned)p[2]<<8 | p[3];
}
static bool exifIFD(const unsigned char *t, size_t len, unsigned off,
                    bool le, int depth, char out[20]) {
    if (depth > 2 || off > len || len-off < 2) return false;
    unsigned count=ex16(t+off,le);
    if (count > 200 || (size_t)off+2+(size_t)count*12 > len) return false;
    unsigned exifOff=0;
    for (unsigned i=0;i<count;i++) {
        const unsigned char *e=t+off+2+i*12;
        unsigned tag=ex16(e,le), type=ex16(e+2,le);
        unsigned n=ex32(e+4,le), value=ex32(e+8,le);
        if (tag==0x8769 && type==4 && n==1) exifOff=value;
        if ((tag==0x9003 || tag==0x0132) && type==2 && n>=19 && n<=32 && value<=len && n<=len-value) {
            const unsigned char *v=t+value;
            if (v[4]==':' && v[7]==':' && v[10]==' ' && v[13]==':' && v[16]==':') {
                memcpy(out,v,19); out[19]=0;
                return true;
            }
        }
    }
    if (exifOff) return exifIFD(t,len,exifOff,le,depth+1,out);
    return false;
}
static bool readExifDate(const char *path, char out[20]) {
    FILE *f=fopen(path,"rb");
    if (!f) return false;
    bool found=false;
    unsigned char head[2];
    if (fread(head,1,2,f)!=2 || head[0]!=0xff || head[1]!=0xd8) goto done;
    for (int segments=0;segments<40;segments++) {
        if (fread(head,1,2,f)!=2 || head[0]!=0xff) break;
        unsigned marker=head[1];
        if (marker==0xda || marker==0xd9) break;
        if (fread(head,1,2,f)!=2) break;
        unsigned length=((unsigned)head[0]<<8)|head[1];
        if (length<2) break;
        unsigned payload=length-2;
        if (marker==0xe1 && payload>=14 && payload<=65533) {
            unsigned char *buf=malloc(payload);
            if (!buf) break;
            if (fread(buf,1,payload,f)!=payload) {free(buf);break;}
            if (!memcmp(buf,"Exif\0\0",6)) {
                const unsigned char *t=buf+6;
                size_t len=payload-6;
                bool le=len>=8 && t[0]=='I' && t[1]=='I';
                bool be=len>=8 && t[0]=='M' && t[1]=='M';
                if ((le||be) && ex16(t+2,le)==42)
                    found=exifIFD(t,len,ex32(t+4,le),le,0,out);
            }
            free(buf);
            if (found) break;
        } else if (fseek(f,(long)payload,SEEK_CUR)!=0) break;
    }
done:
    fclose(f);
    return found;
}
static void dateLabel(const Photo *p, char *out, size_t cap) {
    if (showNames) {snprintf(out,cap,"%.22s",p->name);return;}
    if (!p->hasDate) {snprintf(out,cap,"DATE UNKNOWN");return;}
    int y=0,m=0,d=0,h=0,min=0;
    if (sscanf(p->timestamp,"%4d:%2d:%2d %2d:%2d",&y,&m,&d,&h,&min)!=5) {
        snprintf(out,cap,"DATE UNKNOWN");return;
    }
    char clock[12];
    if(time24h) snprintf(clock,sizeof(clock),"%02d:%02d",h,min);
    else snprintf(clock,sizeof(clock),"%d:%02d %s",h%12?h%12:12,min,h>=12?"PM":"AM");
    if (dayFirst) snprintf(out,cap,"%02d/%02d/%04d %.11s",d,m,y,clock);
    else snprintf(out,cap,"%02d/%02d/%04d %.11s",m,d,y,clock);
}

/* Short date labels for compact grids; settings still control day/month order. */
static void compactDateLabel(const Photo *p, char *out, size_t cap) {
    if (showNames || density == 0 || !p->hasDate) {
        dateLabel(p, out, cap);
        return;
    }
    int y=0,m=0,d=0,h=0,mi=0;
    if (sscanf(p->timestamp,"%4d:%2d:%2d %2d:%2d",&y,&m,&d,&h,&mi)!=5) {
        snprintf(out,cap,"UNKNOWN");
        return;
    }
    char clock[12];
    if(density==2){
        if(time24h)snprintf(clock,sizeof(clock),"%02d",h);
        else snprintf(clock,sizeof(clock),"%d%s",h%12?h%12:12,h>=12?"p":"a");
    }else if(time24h) snprintf(clock,sizeof(clock),"%02d:%02d",h,mi);
    else snprintf(clock,sizeof(clock),"%d:%02d%s",h%12?h%12:12,mi,h>=12?"p":"a");
    if (dayFirst) snprintf(out,cap,"%02d/%02d %.11s",d,m,clock);
    else snprintf(out,cap,"%02d/%02d %.11s",m,d,clock);
}

/* Center text using the width measured by Citro2D. */
static void printCentered(const char *s, float centerX, float y, float z,
                          float scale, u32 color) {
    C2D_TextParse(&textObj,textBuf,s);
    C2D_TextOptimize(&textObj);
    float width=0, height=0;
    C2D_TextGetDimensions(&textObj,scale,scale,&width,&height);
    C2D_DrawText(&textObj,C2D_WithColor,centerX-width/2,y,z,scale,scale,color);
}

#include "slgallery_dates.h"
#include "slvideo_playback.h"
#include "slgallery_scan.h"
#include "slgallery_selection.h"
#include "sledit_pixels.h"

/* Viewing settings are separate from color/crop edits and originals. */
static bool viewLocked[MAX_PHOTOS]={false};
/* Press/release input: no action is performed on initial contact. */
static int popupHeldTarget=-1; /* 0..3 options, 4 X, 5 lock, 6 YES, 7 NO, 8 set view, 9 trash */
static int popupHeldSource=0; /* 1 touch, 2 A */
static bool popupCancelHeld=false;
static int popupOptionFocusBeforeConfirm=0;
static int popupConfirmFocus=1;
static int popupConfirmX(void);
static int popupOptionButtonX(int i){return popupX+3+(i%2)*74+((i%2)?-5:1);}
static int popupConfirmButtonX(int i){return popupConfirmX()+5+i*74+(i==0?-1:-7);}
static int popupConfirmX(void) {
    int target=popupX+3+(popupAction%2)*74+35;
    int x=target-75;
    if(x<4)x=4;
    if(x>166)x=166;
    return x;
}
static void popupFileSize(const char *path,char *out,size_t cap){
    struct stat st;if(!path||stat(path,&st)!=0){snprintf(out,cap,"?KB");return;}
    double bytes=(double)st.st_size;
    if(bytes>=1000000.0)snprintf(out,cap,"%.1fMB",bytes/1000000.0);
    else snprintf(out,cap,"%.0fKB",ceil(bytes/1000.0));
}
static unsigned popupAviDuration(const char *path){
    FILE*f=fopen(path,"rb");if(!f)return 0;
    unsigned char b[8],h[40];unsigned seconds=0;
    /* AVI main header is inside LIST hdrl; do not scan the movie payload. */
    if(fread(h,1,12,f)==12&&!memcmp(h,"RIFF",4)&&!memcmp(h+8,"AVI ",4)){
        while(ftell(f)>=0&&ftell(f)<65536&&fread(b,1,8,f)==8){
            unsigned n=aviLE32(b+4);long pos=ftell(f);
            if(!memcmp(b,"LIST",4)&&n>=4){if(fread(h,1,4,f)!=4)break;if(!memcmp(h,"hdrl",4))continue;}
            if(!memcmp(b,"avih",4)&&n>=40&&fread(h,1,40,f)==40){double v=(double)aviLE32(h)*(double)aviLE32(h+16)/1000000.0;if(v>0&&v<864000)seconds=(unsigned)(v+.5);break;}
            if(n>65536||fseek(f,pos+(long)n+(n&1),SEEK_SET)!=0)break;
        }
    }fclose(f);return seconds;
}
static void popupMediaInfo(char *out,size_t cap){
    static int last=-1;static char lastPath[PATH_LEN],cached[64];
    const Photo*p=&photos[selected];const char*path=p->isVideo?p->avi:p->hasMpo?p->mpo:p->jpg;
    if(last!=selected||strcmp(lastPath,path)){char size[24];popupFileSize(path,size,sizeof(size));
        if(p->isVideo){unsigned sec=popupAviDuration(path);if(sec>=60)snprintf(cached,sizeof(cached),"%um%02us %s",sec/60,sec%60,size);else snprintf(cached,sizeof(cached),"%us %s",sec,size);}
        else snprintf(cached,sizeof(cached),"%s %s",p->hasMpo?"MPO":"JPEG",size);
        last=selected;snprintf(lastPath,sizeof(lastPath),"%s",path);
    }snprintf(out,cap,"%s",cached);
}
static int popupConfirmY(void) {
    int y=popupY+100;
    /* Keep the complete 75px confirmation within the 240px display. */
    if(y+75>236)y=popupY-79;
    if(y<4)y=4;
    return y;
}
static bool popupOptionDisabled(int action) {
    if(action<0||action>3)return true;
    if(photos[selected].isVideo)return action==3||(action==2&&viewLocked[selected]);
    return action==1||(action==2&&viewLocked[selected]);
}
static bool popupCanDelete(void){return !viewLocked[selected]&&photos[selected].slExport&&photos[selected].hasMpo&&!photos[selected].hasJpg;}
static int popupHit(int x,int y) {
    if(uploadPicker){if(x>=popupX+129&&x<popupX+150&&y>=popupY&&y<popupY+20)return 4;for(int i=0;i<2;i++){int bx=popupOptionButtonX(i);if(x>=bx&&x<bx+70&&y>=popupY+44&&y<popupY+74)return 6+i;}return -1;}
    if(popupConfirm) {
        int cy=popupConfirmY();
        for(int i=0;i<2;i++) {
            int bx=popupConfirmButtonX(i);
            if(x>=bx&&x<bx+70&&y>=cy+42&&y<cy+69)return 6+i;
        }
        return -1;
    }
    if(x>=popupX+129&&x<popupX+150&&y>=popupY&&y<popupY+20)return 4;
    if(x>=popupX+96&&x<popupX+146&&y>=popupY+23&&y<popupY+46){int k=(x-popupX-96)/16;return k==0?8:k==1?9:5;}
    for(int i=0;i<4;i++) {
        int bx=popupOptionButtonX(i),by=popupY+47+(i/2)*22;
        if(x>=bx&&x<bx+70&&y>=by-3&&y<by+27)return i;
    }
    return -1;
}


static float viewSavedZoom[MAX_PHOTOS]={0},viewSavedShift[MAX_PHOTOS]={0};
static void viewSidecarPath(int index,char *out,size_t cap) {
    const unsigned char *p=(const unsigned char*)photos[index].stem;
    unsigned hash=2166136261u;
    while(*p){hash^=*p++;hash*=16777619u;}
    snprintf(out,cap,"sdmc:/3ds/StereoLab/data/edits/%08lX.view",(unsigned long)hash);
}
static void loadViewForPhoto(int index) {
    if(index<0||index>=photoCount)return;
    char path[160];viewSidecarPath(index,path,sizeof(path));
    FILE *f=fopen(path,"rb");
    if(!f){viewSaved[index]=false;viewLocked[index]=false;return;}
    unsigned magic=0;int lock=0;float zoom=0,shift=0;
    int explicitView=0;
    int fields=fscanf(f,"%u %d %f %f %d",&magic,&lock,&zoom,&shift,&explicitView);
    bool ok=fields>=4 && magic==0x534C5657u && isfinite(zoom) && isfinite(shift);
    fclose(f);
    viewSaved[index]=ok && (fields==5 ? explicitView==1 :
        (fabsf(zoom)>0.0001f || fabsf(shift)>0.0001f));
    viewLocked[index]=ok && lock!=0;
    if(ok) {
        viewSavedZoom[index]=fminf(2,fmaxf(-1,zoom));
        viewSavedShift[index]=fminf(18,fmaxf(-18,shift));
    }
}
static void saveViewForPhoto(int index) {
    if(index<0||index>=photoCount)return;
    ensureEditDir();char path[160];viewSidecarPath(index,path,sizeof(path));
    FILE *f=fopen(path,"wb");if(!f)return;
    fprintf(f,"%u %d %.4f %.4f %d\n",0x534C5657u,viewLocked[index]?1:0,
        viewSavedZoom[index],viewSavedShift[index],viewSaved[index]?1:0);
    fclose(f);
}
static void applySavedView(int index) {
    if(index<0||index>=photoCount)return;
    loadViewForPhoto(index);
    if(viewSaved[index]){viewZoom=viewSavedZoom[index];stereoShift=viewSavedShift[index];}
    else if(editStoredView){viewZoom=editStoredZoom;stereoShift=editStoredShift;}
    else{viewZoom=slphoto_default_zoom(previewAspect,photos[index].isVideo);stereoShift=0;}
}
static void saveTimePreference(void) {
    mkdir("sdmc:/3ds",0777);
    mkdir("sdmc:/3ds/StereoLab",0777);
    FILE *f=fopen("sdmc:/3ds/StereoLab/data/settings/timeformat.cfg","wb");
    if(f){fputc(time24h?'2':'1',f);fclose(f);}
}
static void loadTimePreference(void) {
    FILE *f=fopen("sdmc:/3ds/StereoLab/data/settings/timeformat.cfg","rb");
    if(f){int c=fgetc(f);if(c=='1'||c=='2')time24h=c=='2';fclose(f);}
}
static void saveExportPreferences(void) {
    mkdir("sdmc:/3ds",0777);
    mkdir("sdmc:/3ds/StereoLab",0777);
    FILE *f=fopen("sdmc:/3ds/StereoLab/data/settings/export.cfg","wb");
    if(f) {fprintf(f,"%d %d %d %d %d %d %d %d %d %d\n",exportJpegPair,exportMpo,exportCameraMpo,sledit_cropToDisk(exportCropMode),exportJpegQuality,exportFeatherCrop,exportJpegMode,exportZoomMode,exportOriginalTime,featherMode);fclose(f);}
}
static void loadExportPreferences(void) {
    FILE *f=fopen("sdmc:/3ds/StereoLab/data/settings/export.cfg","rb");
    if(f) {int a,b,c,d=0,q=88,fc=1,j=2,z=0,t=1,e=0;int read=fscanf(f,"%d %d %d %d %d %d %d %d %d %d",&a,&b,&c,&d,&q,&fc,&j,&z,&t,&e);if(read>=3) {
        exportJpegPair=a!=0;exportMpo=b!=0;exportCameraMpo=c!=0;exportCropMode=sledit_cropFromDisk(d);
        if(read>=5 && q>=1 && q<=100)exportJpegQuality=q;
        if(read>=6)exportFeatherCrop=fc!=0;
        exportJpegMode=read>=7?clampStep(j,0,3):(a?2:3);exportZoomMode=read>=8?clampStep(z,0,2):0;exportOriginalTime=read>=9?t!=0:true;featherMode=read>=10?clampStep(e,0,3):0;smoothZoom=exportZoomMode==2;
    }fclose(f);}
}
#include "sledit_export.h"
#include "sledit_preview.h"
#include "slgallery_preview.h"
#include "slgallery_thumbs.h"
#include "slgallery_navigation.h"
#include "slgallery_badges.h"
#include "slgallery_inventory.h"
static void moveSelection(int delta) {
    if (!photoCount || cellCount<=0) return;
    int candidate = selectedCell;
    do {
        candidate += delta;
        if (candidate < 0) candidate = cellCount - 1;
        if (candidate >= cellCount) candidate = 0;
    } while (galleryCells[candidate] < 0 && candidate != selectedCell);
    selectCell(candidate, delta);
    ensureVisible();
    gallerySyncScroll();
}

#include "slgallery_top.h"
#include "slgallery_art.h"
#include "slvideo_controls.h"
#include "slgallery_bottom.h"

/* Keep crop pan within the image's actual scaled overscan on the top screen.
   Convergence is a separate per-eye offset and is not included in the crop pan. */
static void clampEditorCropPan(void){
    if(editCrop<=0){editorCropPanX=0;editorCropPanY=0;return;}
    float aspect=previewAspect>0.1f?previewAspect:(4.0f/3.0f);
    float w=240.0f*aspect,h=240.0f;
    float zoomScale=slphoto_scale(aspect,viewZoom,false);
    float cropScale=1.0f/fmaxf(0.10f,1.0f-editCrop*0.0001f);
    float limitX=fmaxf(0.0f,(w*zoomScale*cropScale-400.0f)*0.5f);
    float limitY=fmaxf(0.0f,(h*zoomScale*cropScale-240.0f)*0.5f);
    if(editorCropPanX>limitX)editorCropPanX=limitX;
    if(editorCropPanX< -limitX)editorCropPanX=-limitX;
    if(editorCropPanY>limitY)editorCropPanY=limitY;
    if(editorCropPanY< -limitY)editorCropPanY=-limitY;
}


#include "splash3d_mesh.h"
#include "splash_gpu_vsh_shbin.h"
/* linearAlloc/linearFree are declared by libctru through 3ds.h. */
#include <3ds/gpu/gpu.h>
static float sl3d_pos[4][3]={{0,0,0},{0,0,0},{0,0,0},{0,0,0}};
static float sl3d_rot[4][3]={{0}}; /* degrees */
static float sl3d_scale[4][3]={{1,1,1},{1,1,1},{1,1,1},{1,1,1}};
static int sl3d_editMode=0; /* 0 move, 1 rotate, 2 scale */
static const char *sl3d_modeNames[]={"MOVE","ROTATE","SCALE"};
static void sl3dTransform(int group,float *x,float *y,float *z){
 float a=*x*sl3d_scale[group][0],b=*y*sl3d_scale[group][1],c=*z*sl3d_scale[group][2];
 float rx=sl3d_rot[group][0]*.01745329252f,ry=sl3d_rot[group][1]*.01745329252f,rz=sl3d_rot[group][2]*.01745329252f;
 float cs=cosf(rx),sn=sinf(rx),v=b*cs-c*sn;c=b*sn+c*cs;b=v;
 cs=cosf(ry);sn=sinf(ry);v=a*cs+c*sn;c=-a*sn+c*cs;a=v;
 cs=cosf(rz);sn=sinf(rz);v=a*cs-b*sn;b=a*sn+b*cs;a=v;
 *x=a+sl3d_pos[group][0];*y=b+sl3d_pos[group][1];*z=c+sl3d_pos[group][2];
}
static int sl3d_group=2;
static bool sl3d_paused=false;
static float sl3d_spin=0,sl3d_scrub=1.f;
/* Cache the editor's cylinder-group transform once per frame.
   Recomputing six trig functions per vertex would overwhelm 3DS CPU once
   the forest/jungle meshes and particles are active. */
static float sl3d_fast2[3][3],sl3d_fast2spin[3][3],sl3d_fast2pos[3];
static float sl3d_spinCos=1.f,sl3d_spinSin=0.f;
static void sl3d_cacheGroup2(void){
 const int group=2;
 float rx=sl3d_rot[group][0]*.01745329252f,ry=sl3d_rot[group][1]*.01745329252f,rz=sl3d_rot[group][2]*.01745329252f;
 float sx=sinf(rx),cx=cosf(rx),sy=sinf(ry),cy=cosf(ry),sz=sinf(rz),cz=cosf(rz);
 for(int j=0;j<3;j++){
  float a=(j==0)?sl3d_scale[group][0]:0.f;
  float b=(j==1)?sl3d_scale[group][1]:0.f;
  float c=(j==2)?sl3d_scale[group][2]:0.f;
  float u=b*cx-c*sx;c=b*sx+c*cx;b=u;
  u=a*cy+c*sy;c=-a*sy+c*cy;a=u;
  u=a*cz-b*sz;b=a*sz+b*cz;a=u;
  sl3d_fast2[0][j]=a;sl3d_fast2[1][j]=b;sl3d_fast2[2][j]=c;
 }
 for(int i=0;i<3;i++)sl3d_fast2pos[i]=sl3d_pos[2][i];
 sl3d_spinCos=cosf(sl3d_spin);sl3d_spinSin=sinf(sl3d_spin);
 /* Fuse cylinder spin with editor transform ONCE per frame. The scenery
    and background that are already in world coordinates still use fast2. */
 for(int row=0;row<3;row++){
  sl3d_fast2spin[row][0]=sl3d_fast2[row][0];
  sl3d_fast2spin[row][1]=sl3d_fast2[row][1]*sl3d_spinCos+sl3d_fast2[row][2]*sl3d_spinSin;
  sl3d_fast2spin[row][2]=sl3d_fast2[row][2]*sl3d_spinCos-sl3d_fast2[row][1]*sl3d_spinSin;
 }
}
static void sl3d_transformFast2(float *x,float *y,float *z){
 float a=*x,b=*y,c=*z;
 *x=sl3d_fast2[0][0]*a+sl3d_fast2[0][1]*b+sl3d_fast2[0][2]*c+sl3d_fast2pos[0];
 *y=sl3d_fast2[1][0]*a+sl3d_fast2[1][1]*b+sl3d_fast2[1][2]*c+sl3d_fast2pos[1];
 *z=sl3d_fast2[2][0]*a+sl3d_fast2[2][1]*b+sl3d_fast2[2][2]*c+sl3d_fast2pos[2];
}

static int sl3d_frames=0;
static int sl3d_last_drawn=0;
static bool sl3d_load_done=false;
static const char *sl3d_names[]={"UNUSED","UNUSED","CYLINDER + PLANES","BACKGROUND"};
static void sl3dLoad(void){
 if (sl3d_load_done) return;
 sl3d_load_done=true;
 FILE *f=fopen("sdmc:/3ds/StereoLab/data/settings/splash_transforms.txt","r");if(!f)return;
 for(int i=0;i<4;i++){
  char s[96];if(!fgets(s,sizeof(s),f))break;
  int id;float x,y,z,rx,ry,rz,sx,sy,sz;
  int count=sscanf(s,"%d %f %f %f %f %f %f %f %f %f",&id,&x,&y,&z,&rx,&ry,&rz,&sx,&sy,&sz);
  if(count>=4 && id>=0 && id<4){
   sl3d_pos[id][0]=x;sl3d_pos[id][1]=y;sl3d_pos[id][2]=z;
   if(count==10){sl3d_rot[id][0]=rx;sl3d_rot[id][1]=ry;sl3d_rot[id][2]=rz;
    sl3d_scale[id][0]=sx;sl3d_scale[id][1]=sy;sl3d_scale[id][2]=sz;}
  }
 }
 fclose(f);
}
static void sl3dSave(void){
 mkdir("sdmc:/3ds",0777);mkdir("sdmc:/3ds/StereoLab",0777);
 FILE *f=fopen("sdmc:/3ds/StereoLab/data/settings/splash_transforms.txt","w");if(!f)return;
 for(int i=0;i<4;i++)fprintf(f,"%d %.5f %.5f %.5f %.5f %.5f %.5f %.5f %.5f %.5f\n",i,
 sl3d_pos[i][0],sl3d_pos[i][1],sl3d_pos[i][2],sl3d_rot[i][0],sl3d_rot[i][1],sl3d_rot[i][2],
 sl3d_scale[i][0],sl3d_scale[i][1],sl3d_scale[i][2]);
 fclose(f);
}
/* v1.5.9.3.15 terrain tuning; stored separately from object transforms. */
static void slterrainInvalidate(void);
static bool slterrain_menu=false;
static int slterrain_selected=0;
static float slterrain_minHeight=.075f,slterrain_maxHeight=.45f;
static float slterrain_roughness=1.f,slterrain_roadWidth=.25f;
static float slterrain_falloff=.15f,slterrain_cylinderBlend=.5f;
static float slterrain_baseShadow=.60f; /* 0=off, 1=darkest base; primary sheets only */
static bool slterrain_enabled=true,slterrain_settingsLoaded=false;

/* v1.5.9.3.17 scenery: disabled at startup for safe GPU testing. */
static bool slsc_enabled=true,slsc_cliffs=true;
static float slsc_chance[3]={.75f,.40f,.20f}; /* rocks, shrubs, cactus */
static float slsc_size[4]={1.f,1.f,1.f,1.f};
static float slsc_winding=.35f;
static int slsc_detail=3;
/* v1.5.9.3.18: geometry mode, cliff color/offset and performance display. */
static bool slsc_mode32=true,slsc_showFps=true;
static float slsc_cliffRed=.5f,slsc_cliffOut=.35f;
static float slsc_cliffHeight=1.5f,slsc_cliff3Size=.65f,slsc_cliff2Size=.80f,slsc_embed=.05f;
static float slsc_letterShade=.65f;
/* The old 3D logo and letters have been replaced by stereo PNG overlays. */
static bool slsc_showLogo=true,slsc_showLetters=true; /* compatibility with old scenery_settings.txt only */
static bool slsc_quarterArc=true;
static int slsc_planeCount=32; /* New biome default: 32 quarter-arc planes, user settings override. */
/* Retired legacy values retained solely to read/write old scenery settings. */
static float slsc_distantBoost=.60f,slsc_convergence=.65f,slsc_horizonOpening=.35f;
static float slsc_cliffCoverage=1.f; /* fraction of eligible cliff pairs */
static float slsc_fps=0.f;
static u64 slsc_fpsStart=0;
static int slsc_fpsFrames=0;
static void slsc_tickFps(void){
 u64 now=osGetTime();
 if(!slsc_fpsStart)slsc_fpsStart=now;
 ++slsc_fpsFrames;
 if(now-slsc_fpsStart>=1000){slsc_fps=(float)slsc_fpsFrames*1000.f/(float)(now-slsc_fpsStart);slsc_fpsFrames=0;slsc_fpsStart=now;}
}

static bool slsc_loaded=false;
static void slsc_load(void){
 if(slsc_loaded)return;
 slsc_loaded=true;
 FILE *f=fopen("sdmc:/3ds/StereoLab/data/settings/scenery_settings.txt","r");if(!f)return;
 int en,cl,detail;
 float a,b,c,d,e,g,h,w;
 if(fscanf(f,"%d %d %d %f %f %f %f %f %f %f %f",&en,&cl,&detail,&a,&b,&c,&d,&e,&g,&h,&w)==11){
  slsc_enabled=en!=0;slsc_cliffs=cl!=0;
  if(detail>=1&&detail<=3)slsc_detail=detail;
  float v[8]={a,b,c,d,e,g,h,w};
  for(int i=0;i<3;i++)if(v[i]>=0.f&&v[i]<=1.f)slsc_chance[i]=v[i];
  for(int i=0;i<4;i++)if(v[3+i]>=.25f&&v[3+i]<=3.f)slsc_size[i]=v[3+i];
  if(v[7]>=0.f&&v[7]<=1.f)slsc_winding=v[7];
 }
 /* Older 11-field scenery settings remain valid. */
 int mode,fps;
 float red,out;
 if(fscanf(f," %d %f %f %d",&mode,&red,&out,&fps)==4){
  slsc_mode32=mode!=0;slsc_cliffRed=red>=0.f&&red<=1.f?red:.5f;
  slsc_cliffOut=out>=0.f&&out<=2.f?out:.35f;slsc_showFps=fps!=0;
 }
 float ch,c3,em,ls;
 if(fscanf(f," %f %f %f %f",&ch,&c3,&em,&ls)==4){
  if(ch>=.5f&&ch<=3.f)slsc_cliffHeight=ch;
  if(c3>=.25f&&c3<=1.5f)slsc_cliff3Size=c3;
  if(em>=0.f&&em<=.3f)slsc_embed=em;
  if(ls>=0.f&&ls<=1.f)slsc_letterShade=ls;
 }
 float coverage;
 if(fscanf(f," %f",&coverage)==1 && coverage>=0.f && coverage<=1.f)slsc_cliffCoverage=coverage;
 int showLogo,showLetters;
 if(fscanf(f," %d %d",&showLogo,&showLetters)==2){slsc_showLogo=showLogo!=0;slsc_showLetters=showLetters!=0;}
 int quarter,planes;
 if(fscanf(f," %d %d",&quarter,&planes)==2){
  slsc_quarterArc=quarter!=0;
  if(planes==0||(planes>=16&&planes<=64&&planes%8==0))slsc_planeCount=planes;
 }
 float distant,convergence,opening;
 if(fscanf(f," %f %f %f",&distant,&convergence,&opening)==3){
  if(distant>=0.f&&distant<=1.f)slsc_distantBoost=distant;
  if(convergence>=0.f&&convergence<=1.f)slsc_convergence=convergence;
  if(opening>=.1f&&opening<=1.f)slsc_horizonOpening=opening;
 }
 float cf2; if(fscanf(f," %f",&cf2)==1 && cf2>=.3f && cf2<=1.4f)slsc_cliff2Size=cf2;
 fclose(f);
}
static void slsc_save(void){
 mkdir("sdmc:/3ds",0777);mkdir("sdmc:/3ds/StereoLab",0777);
 FILE *f=fopen("sdmc:/3ds/StereoLab/data/settings/scenery_settings.txt","w");if(!f)return;
 fprintf(f,"%d %d %d %.4f %.4f %.4f %.4f %.4f %.4f %.4f %.4f\n",slsc_enabled,slsc_cliffs,slsc_detail,slsc_chance[0],slsc_chance[1],slsc_chance[2],slsc_size[0],slsc_size[1],slsc_size[2],slsc_size[3],slsc_winding);
 fprintf(f,"%d %.4f %.4f %d\n",slsc_mode32?1:0,slsc_cliffRed,slsc_cliffOut,slsc_showFps?1:0);
 fprintf(f,"%.4f %.4f %.4f %.4f\n",slsc_cliffHeight,slsc_cliff3Size,slsc_embed,slsc_letterShade);
 fprintf(f,"%.4f\n",slsc_cliffCoverage);
 fprintf(f,"%d %d\n",slsc_showLogo?1:0,slsc_showLetters?1:0);
 fprintf(f,"%d %d\n",slsc_quarterArc?1:0,slsc_planeCount);
 fprintf(f,"%.4f %.4f %.4f\n",slsc_distantBoost,slsc_convergence,slsc_horizonOpening);
 fprintf(f,"%.4f\n",slsc_cliff2Size);
 fclose(f);
}
static int slsc_page=0,slsc_selected=0;
/* v1.5.9.3.33: independent stereoscopic PNG overlays + scene convergence.
   Config is separate so older biome/debug settings stay intact. */
static bool slpng_showLogo=true,slpng_showFrame=true;
/* Experimental A/B switch: skips rasterization behind the authored border.
   Off allows full-scene rendering for comparison. No geometry is deleted. */
static bool slpng_offscreenClip=true;
static void slpng_loadClip(void){
 FILE *f=fopen("sdmc:/3ds/StereoLab/data/settings/splash_clip_v1.cfg","r");
 if(f){int on=1;if(fscanf(f,"%d",&on)==1)slpng_offscreenClip=on!=0;fclose(f);}
}
static void slpng_saveClip(void){
 FILE *f=fopen("sdmc:/3ds/StereoLab/data/settings/splash_clip_v1.cfg","w");
 if(f){fprintf(f,"%d\n",slpng_offscreenClip?1:0);fclose(f);}
}
/* v1.5.9.3.35.6: user-authored 400x240 border. Render scene only within
   (x=20..379,y=20..206) when the border is enabled. The scissor is
   specified in rotated 240x400 GPU framebuffer coordinates, because
   Mtx_PerspTilt rotates the top-eye render by 90 degrees. */
#define SLPNG_SCISSOR_GPU_LEFT 33  /* 240 - screen bottom (207) */
#define SLPNG_SCISSOR_GPU_TOP 20   /* screen left */
#define SLPNG_SCISSOR_GPU_RIGHT 220 /* 240 - screen top (20) */
#define SLPNG_SCISSOR_GPU_BOTTOM 380 /* screen right */

static float slsocial_flatten=1.f,slsocial_frameZoom=1.f,slsocial_frameAlpha=1.f;
static float slpng_logoDepth=3.0f; /* total physical pixel disparity */
static float slpng_logoScale=1.0f,slpng_logoX=65.f,slpng_logoY=32.f;
static float slpng_logoFadeSeconds=4.f;
static float slpng_stereoPosition=0.f,slpng_depthStrength=1.f;
static int slpng_selected=0;
static bool slpng_loaded=false;
static void slpng_loadSettings(void){
 if(slpng_loaded)return;
 slpng_loaded=true;
 FILE *f=fopen("sdmc:/3ds/StereoLab/data/settings/splash_v33_settings.txt","r");if(!f)return;
 int logo,frame;float d,sc,x,y,fade,pos,str;
 if(fscanf(f,"%d %d %f %f %f %f %f %f %f",&logo,&frame,&d,&sc,&x,&y,&fade,&pos,&str)==9){
  slpng_showLogo=logo!=0;slpng_showFrame=frame!=0;
  if(d>=-12.f&&d<=12.f)slpng_logoDepth=d;
  if(sc>=.25f&&sc<=3.f)slpng_logoScale=sc;
  if(x>=-400.f&&x<=400.f)slpng_logoX=x;
  if(y>=-240.f&&y<=240.f)slpng_logoY=y;
  if(fade>=.1f&&fade<=30.f)slpng_logoFadeSeconds=fade;
  if(pos>=-.06f&&pos<=.06f)slpng_stereoPosition=pos;
  if(str>=0.f&&str<=2.f)slpng_depthStrength=str;
 }
 fclose(f);
}
static void slpng_saveSettings(void){
 mkdir("sdmc:/3ds",0777);mkdir("sdmc:/3ds/StereoLab",0777);
 FILE *f=fopen("sdmc:/3ds/StereoLab/data/settings/splash_v33_settings.txt","w");if(!f)return;
 fprintf(f,"%d %d %.5f %.5f %.5f %.5f %.5f %.5f %.5f\n",slpng_showLogo,slpng_showFrame,
  slpng_logoDepth,slpng_logoScale,slpng_logoX,slpng_logoY,slpng_logoFadeSeconds,slpng_stereoPosition,slpng_depthStrength);
 fclose(f);
}
/* Files store cropped, already swizzled ABGR pixels (no PNG decoder needed on the 3DS).
   All seven logo variants retain original screen x=65 y=32 positions. */
#define SLPNG_LOGOS 7
static const char *slpng_paths[9]={
 "romfs:/splash/splash_logo-purple.bin", "romfs:/splash/splash_logo-pink.bin",
 "romfs:/splash/splash_logo-red.bin", "romfs:/splash/splash_logo-orange.bin",
 "romfs:/splash/splash_logo-yellow.bin", "romfs:/splash/splash_logo-green.bin",
 "romfs:/splash/splash_logo-blue.bin", "romfs:/splash/splash_border.bin",
 "romfs:/splash/splash_border_right.bin"};
static C3D_Tex slpng_tex[9];
static Tex3DS_SubTexture slpng_sub[9];
static bool slpng_ready[9]={false};
static bool slpng_initialized=false;
static C3D_Tex slpng_mixTex;static bool slpng_mixReady=false;static int slpng_mixA=-1,slpng_mixB=-1,slpng_mixStep=-1;
static bool slpng_loadTexture(int i){
 int tw=512,th=i>=7?256:128;
 int w=i>=7?400:270,h=i>=7?240:94;
 FILE *f=fopen(slpng_paths[i],"rb");if(!f)return false;
 size_t len=(size_t)tw*th*4;
 void *data=linearAlloc(len);
 if(!data){fclose(f);return false;}
 bool ok=fread(data,1,len,f)==len;fclose(f);
 if(ok)ok=C3D_TexInit(&slpng_tex[i],tw,th,GPU_RGBA8);
 if(ok){C3D_TexUpload(&slpng_tex[i],data);
  /* Preserve hand-authored 1px scanlines in the new border. */
  C3D_TexSetFilter(&slpng_tex[i],i>=7?GPU_NEAREST:GPU_LINEAR,i>=7?GPU_NEAREST:GPU_LINEAR);
  slpng_sub[i]=(Tex3DS_SubTexture){(u16)w,(u16)h,0.f,1.f,(float)w/tw,1.f-(float)h/th};
  slpng_ready[i]=true;
 }
 linearFree(data);return ok;
}
static void slpng_initialize(void){
 if(slpng_initialized)return;
 slpng_initialized=true;
 slpng_loadSettings();slpng_loadClip();
 for(int i=0;i<9;i++)slpng_loadTexture(i);
}
static void slpng_drawOne(int i,float x,float y,float alpha,float scale){
 if(!slpng_ready[i]||alpha<=0.f)return;
 C2D_Image im={&slpng_tex[i],&slpng_sub[i]};
 C2D_ImageTint tint;
 C2D_PlainImageTint(&tint,C2D_Color32(255,255,255,(u8)(255.f*fminf(1.f,alpha))),0);
 C2D_DrawImageAt(im,x,y,i>=7?.990f:.995f,&tint,scale,scale);
}



/* All seven authored logos have the same alpha mask. Blend their ABGR
 * colors once, then composite once per eye so translucent details survive. */
static void slpng_drawMixed(int a,int b,float fade,float x,float y,float scale){
 int step=(int)lroundf(fade*32.f);if(step<=0||a==b||!slpng_ready[b]){slpng_drawOne(a,x,y,1,scale);return;}if(step>=32||!slpng_ready[a]){slpng_drawOne(b,x,y,1,scale);return;}
 if(!slpng_mixReady){slpng_mixReady=C3D_TexInit(&slpng_mixTex,512,128,GPU_RGBA8);if(slpng_mixReady)C3D_TexSetFilter(&slpng_mixTex,GPU_LINEAR,GPU_LINEAR);}
 if(!slpng_mixReady){slpng_drawOne(step<16?a:b,x,y,1,scale);return;}
 if(a!=slpng_mixA||b!=slpng_mixB||step!=slpng_mixStep){const uint32_t *src=slpng_tex[a].data,*dst=slpng_tex[b].data;uint32_t*out=slpng_mixTex.data;
  /* Two independent 16-bit lanes per multiply; exact original 5-bit blend.
     Keep authored alpha byte, including partially transparent border detail. */
  const uint32_t mask=0x00ff00ffu,round=0x00100010u,wa=32u-(unsigned)step,wb=(unsigned)step;
  for(unsigned i=0;i<512u*128u;i++){
   uint32_t v=src[i],w=dst[i];
   uint32_t even=(((v&mask)*wa+(w&mask)*wb+round)>>5)&mask;
   uint32_t odd=(((((v>>8)&mask)*wa+((w>>8)&mask)*wb+round)>>5)&mask)<<8;
   out[i]=(even&0xffffff00u)|odd|(v&255u);
  }C3D_TexFlush(&slpng_mixTex);slpng_mixA=a;slpng_mixB=b;slpng_mixStep=step;}
 C2D_Image im={&slpng_mixTex,&slpng_sub[a]};C2D_DrawImageAt(im,x,y,.995f,NULL,scale,scale);
}

static void slterrainLoadSettings(void){
 if(slterrain_settingsLoaded)return;
 slterrain_settingsLoaded=true;
 FILE *f=fopen("sdmc:/3ds/StereoLab/data/settings/terrain_settings.txt","r");
 if(!f)return;
 float a,b,c,d,e,g;int on;
 if(fscanf(f,"%f %f %f %f %f %f %d",&a,&b,&c,&d,&e,&g,&on)==7){
  if(a>=0.f && a<=1.f)slterrain_minHeight=a;
  if(b>=.01f && b<=1.f)slterrain_maxHeight=b;
  if(c>=0.f && c<=1.f)slterrain_roughness=c;
  if(d>=.1f && d<=.5f)slterrain_roadWidth=d;
  if(e>=0.f && e<=.4f)slterrain_falloff=e;
  if(g>=0.f && g<=1.f)slterrain_cylinderBlend=g;
  slterrain_enabled=on!=0;
  float shadow;
  if(fscanf(f,"%f",&shadow)==1 && shadow>=0.f && shadow<=1.f)slterrain_baseShadow=shadow;
 }
 fclose(f);
}
static void slterrainSaveSettings(void){
 mkdir("sdmc:/3ds",0777);mkdir("sdmc:/3ds/StereoLab",0777);
 FILE *f=fopen("sdmc:/3ds/StereoLab/data/settings/terrain_settings.txt","w");if(!f)return;
 fprintf(f,"%.5f %.5f %.5f %.5f %.5f %.5f %d\n",slterrain_minHeight,slterrain_maxHeight,slterrain_roughness,slterrain_roadWidth,slterrain_falloff,slterrain_cylinderBlend,slterrain_enabled?1:0);
 fprintf(f,"%.5f\n",slterrain_baseShadow);
 fclose(f);
}
static float slterrain_clamp(float v,float a,float b){return v<a?a:(v>b?b:v);}
#include "sl_biome_state.h"
#include "slswirl.h"
/* The PNG logo uses the effective biome palette, declared in sl_biome_state.h. */
static void slpng_drawLogo(bool right){
 if(slpng_showLogo){
  /* Choose logo color from EFFECTIVE palette, not a separate rainbow clock.
     A random 20%% recolor is therefore reflected in the logo. */
  static const int logoForPalette[11]={2,3,3,4,5,5,5,6,6,1,0};
  int a=logoForPalette[slbm_fromPal%11];
  int next=logoForPalette[slbm_toPal%11];
  float phase=slterrain_clamp(slbm_mix*slbm_transitionSeconds/fmaxf(.25f,slpng_logoFadeSeconds),0.f,1.f);
  float fade=phase*phase*(3.f-2.f*phase);
  if(sw_static||sw_datamosh){a=next=6;fade=0.f;}
 else if(sw_observatory){a=next=logoForPalette[ob_effectivePalette];fade=0.f;}
 else if(sw_lattice&&lf_palette>=0){a=next=logoForPalette[lf_palette];fade=0.f;}
  else if(sw_flake||sw_bubbles){a=sw_palette;next=sw_next;fade=sw_mixPalette;}
  else if(sw_enabled){a=sw_published?sw_drawPalette:sw_palette;next=sw_published?sw_drawNext:sw_next;fade=sw_published?sw_drawMix:sw_mixPalette;}
  float shift=(right?-.5f:.5f)*slpng_logoDepth*osGet3DSliderState()*slsocial_flatten;
  float x=200.f+(slpng_logoX+shift-200.f)*slsocial_frameZoom,y=120.f+(slpng_logoY-120.f)*slsocial_frameZoom;
  slpng_drawMixed(a,next,fade,x,y,slpng_logoScale*slsocial_frameZoom);
 }
}
static void slpng_drawFrame(bool right){
 /* The authored 800x240 SBS image contains two aligned 400x240 eye views.
    Preserve the authored disparity when 3D is enabled; show the left
    panel in both eyes in 2D mode. */
 if(slpng_showFrame){
  bool stereo=osGet3DSliderState()>0.f && slsocial_flatten>.5f;
  int frameIndex=(right&&stereo&&slpng_ready[8])?8:7;
  slpng_drawOne(frameIndex,200.f*(1-slsocial_frameZoom),120.f*(1-slsocial_frameZoom),slsocial_frameAlpha,slsocial_frameZoom);
  /* 7px date-font ink ends at y200, leaving six clear pixels before y207. */
  float disparity=(right?-.5f:.5f)*slpng_logoDepth*osGet3DSliderState()*slsocial_flatten;
  float vx=roundf(200.f-((strlen(SL_DISPLAY_VERSION)*6.f-1.f)*.5f)+disparity*slsocial_frameZoom);
  float vy=roundf(120.f+(193.f-120.f)*slsocial_frameZoom);
  printHeaderDate(SL_DISPLAY_VERSION,vx,vy,.998f,C2D_Color32(255,255,255,(u8)(255*slsocial_frameAlpha)));
 }
}
static void slpng_drawEye(bool right){
 slpng_initialize();
 if(sw_bubbles){slpng_drawFrame(right);bl_drawPass(right,1);slpng_drawLogo(right);bl_drawPass(right,2);}
 else {slpng_drawFrame(right);slpng_drawLogo(right);}
}
static void slterrainAdjust(int dir){
 float *v=NULL,step=.025f,lo=0.f,hi=1.f;
 switch(slterrain_selected){
  case 0:slterrain_enabled=!slterrain_enabled;return;
  case 1:v=&slbm_preset[slbm_current].minHeight;break;
  case 2:v=&slbm_preset[slbm_current].maxHeight;break;
  case 3:v=&slbm_preset[slbm_current].roughness;step=.05f;break;
  case 4:v=&slterrain_roadWidth;lo=.1f;hi=.5f;break;
  case 5:v=&slbm_preset[slbm_current].falloff;hi=.4f;break;
  case 6:v=&slterrain_cylinderBlend;step=.05f;break;
  case 7:v=&slterrain_baseShadow;step=.05f;break;
 }
 if(v)*v=slterrain_clamp(*v+step*dir,lo,hi);
 if(slbm_preset[slbm_current].minHeight>slbm_preset[slbm_current].maxHeight)slbm_preset[slbm_current].minHeight=slbm_preset[slbm_current].maxHeight;
 slterrainInvalidate();
}
static int slgpu_diag_mode=3; /* verified orientation correction + diagnostics */
/* Global scenic controls vs. Desert-only legacy geometry controls. */
static const int slsc_globalItems[]={0,2,10,11,14,22,23};
static const int slsc_desertItems[]={1,3,4,5,6,7,8,9,12,13,15,16,17,19,27};
static void slscAdjustByIndex(int index,int dir){
    if(index==0)slsc_enabled=!slsc_enabled;
    else if(index==1)slsc_cliffs=!slsc_cliffs;
    else if(index==2){slsc_detail+=dir;if(slsc_detail<1)slsc_detail=1;if(slsc_detail>3)slsc_detail=3;}
    else if(index<=5){float *v=&slsc_chance[index-3];*v=slterrain_clamp(*v+.05f*dir,0.f,1.f);}
    else if(index<=9){float *v=&slsc_size[index-6];*v=slterrain_clamp(*v+.1f*dir,.25f,3.f);}
    else if(index==10)slsc_winding=slterrain_clamp(slsc_winding+.05f*dir,0.f,1.f);
    else if(index==11){slsc_mode32=!slsc_mode32;if(slsc_mode32&&slsc_planeCount>32)slsc_planeCount=32;slterrainInvalidate();}
    else if(index==12)slsc_cliffRed=slterrain_clamp(slsc_cliffRed+.05f*dir,0.f,1.f);
    else if(index==13)slsc_cliffOut=slterrain_clamp(slsc_cliffOut+.05f*dir,0.f,2.f);
    else if(index==14)slsc_showFps=!slsc_showFps;
    else if(index==15)slsc_cliffHeight=slterrain_clamp(slsc_cliffHeight+.1f*dir,.5f,3.f);
    else if(index==16)slsc_cliff3Size=slterrain_clamp(slsc_cliff3Size+.05f*dir,.25f,1.5f);
    else if(index==17)slsc_embed=slterrain_clamp(slsc_embed+.01f*dir,0.f,.3f);
    else if(index==18)slsc_letterShade=slterrain_clamp(slsc_letterShade+.05f*dir,0.f,1.f);
    else if(index==19)slsc_cliffCoverage=slterrain_clamp(slsc_cliffCoverage+.05f*dir,0.f,1.f);
    else if(index==22){slsc_quarterArc=!slsc_quarterArc;slterrainInvalidate();}
    else if(index==23){
     int count=slbm_planeCount[slbm_current];
     count+=dir*8;
     int maxCount=64;
     if(count<16)count=maxCount;
     if(count>maxCount)count=16;
     slbm_planeCount[slbm_current]=count;slsc_planeCount=count;slterrainInvalidate();
    }
    else if(index==27)slsc_cliff2Size=slterrain_clamp(slsc_cliff2Size+.05f*dir,.3f,1.4f);
}
static int slbm_emitterSelected=0;
static void sl3dInput(u32 down,u32 held){
 /* Hold to repeat D-pad choices. Initial key-down remains a single step.
    300ms lead-in, then at most one additional step per 75ms. */
 static u32 lastDir=0;static u64 firstMs=0,lastMs=0;
 u32 dirs=held&(KEY_DUP|KEY_DDOWN|KEY_DLEFT|KEY_DRIGHT);
 u64 now=osGetTime();
 if(!dirs){lastDir=0;firstMs=lastMs=0;}
 else if(dirs!=lastDir){lastDir=dirs;firstMs=lastMs=now;}
 else if(slterrain_menu && now-firstMs>=300 && now-lastMs>=75){
  down |= dirs;lastMs=now;
 }

 sl3dLoad();slterrainLoadSettings();slsc_load();slbm_v30Defaults();slpng_loadSettings();
 if(down&KEY_SELECT){slterrain_menu=!slterrain_menu;return;}
 if(slterrain_menu){
  if(down&KEY_B){slterrain_menu=false;return;}
  if(down&KEY_X){
   slsc_page=(slsc_page+1)%19;
   if(slsc_page==5){
    if(slbm_current==SLBM_DESERT){
     /* Legacy Desert has seven REAL meshes, indexed 0..6. */
     if(slbm_meshEditorMesh<0||slbm_meshEditorMesh>6)slbm_meshEditorMesh=6;
    }else{
    bool city=slbm_current==SLBM_CITY||slbm_current==SLBM_CITY2;
    bool present=city && slbm_meshEditorMesh>=SLBM_MESH_COUNT && slbm_meshEditorMesh<SLBM_MESH_COUNT+SLNEW_CITY_EDIT_COUNT;
    for(int t=0;t<SLBM_CLASSES;t++)for(int j=0;j<SLBM_POOL_SLOTS;j++)if(slbm_pools[slbm_current][t][j]==slbm_meshEditorMesh)present=true;
    if(!present){
     slbm_meshEditorMesh=city?SLBM_MESH_COUNT:0;
     if(!city)for(int t=0;t<SLBM_CLASSES;t++){
      if(slbm_pools[slbm_current][t][0]>=0){slbm_meshEditorMesh=slbm_pools[slbm_current][t][0];break;}
     }
    }
    }
   }
   return;
  }
  if(!slsc_page){
   if(down&KEY_DUP)slterrain_selected=(slterrain_selected+8)%9;
   if(down&KEY_DDOWN)slterrain_selected=(slterrain_selected+1)%9;
   if(down&KEY_DLEFT){if(slterrain_selected==8)slbm_centerMatch[slbm_current]=!slbm_centerMatch[slbm_current];else slterrainAdjust(-1);}
   if(down&KEY_DRIGHT){if(slterrain_selected==8)slbm_centerMatch[slbm_current]=!slbm_centerMatch[slbm_current];else slterrainAdjust(1);}
  }else if(slsc_page==1){
   const int count=(int)(sizeof(slsc_globalItems)/sizeof(slsc_globalItems[0]));
   if(down&KEY_DUP)slsc_selected=(slsc_selected+count-1)%count;
   if(down&KEY_DDOWN)slsc_selected=(slsc_selected+1)%count;
   int dir=(down&KEY_DRIGHT)?1:((down&KEY_DLEFT)?-1:0);
   if(dir)slscAdjustByIndex(slsc_globalItems[slsc_selected],dir);
  }else if(slsc_page==2){
   if(down&KEY_DUP)slbm_selected=(slbm_selected+13)%14;
   if(down&KEY_DDOWN)slbm_selected=(slbm_selected+1)%14;
   int dir=(down&KEY_DRIGHT)?1:((down&KEY_DLEFT)?-1:0);
   if(dir){
    SLBiomePreset *p=&slbm_preset[slbm_current];
    switch(slbm_selected){
     case 0:slbm_auto=false;slbm_select((slbm_current+SLBM_COUNT+dir)%SLBM_COUNT);break;
     case 1:slbm_auto=!slbm_auto;break;
     case 2:slbm_cycleSeconds=slterrain_clamp(slbm_cycleSeconds+5.f*dir,10.f,300.f);break;
     case 3:slbm_transitions=!slbm_transitions;break;
     case 4:slbm_transitionSeconds=slterrain_clamp(slbm_transitionSeconds+1.f*dir,1.f,120.f);break;
     case 5:slbm_force();break;
     case 6:slbm_altColors=!slbm_altColors;break;
     case 7:slbm_altChance=slterrain_clamp(slbm_altChance+.05f*dir,0.f,1.f);break;
     case 8:slbm_reverseGradient=!slbm_reverseGradient;break;
     case 9:p->roadChance=slterrain_clamp(p->roadChance+.05f*dir,0.f,1.f);slbm_currentRoad=slbm_rand()<p->roadChance;break;
     case 10:p->centerWidth=slterrain_clamp(p->centerWidth+.05f*dir,0.f,2.f);break;
     case 11:p->widthNoise=slterrain_clamp(p->widthNoise+.05f*dir,0.f,1.f);break;
     case 12:p->centerType=(p->centerType+3+dir)%3;break;
     case 13:p->rainChance=slterrain_clamp(p->rainChance+.05f*dir,0.f,1.f);slbm_rainActive=slbm_rand()<p->rainChance;break;
    }
   }
  }else if(slsc_page==3){
   if(down&KEY_DUP)slbm_objSelected=(slbm_objSelected+16)%17;
   if(down&KEY_DDOWN)slbm_objSelected=(slbm_objSelected+1)%17;
   int dir=(down&KEY_DRIGHT)?1:((down&KEY_DLEFT)?-1:0);
   if(dir){
    int k=slbm_objSelected/2;
    SLBiomePreset *p=&slbm_preset[slbm_current];
    if(slbm_objSelected==12){slbm_vertexLimit+=dir*500;if(slbm_vertexLimit<4000)slbm_vertexLimit=4000;if(slbm_vertexLimit>28000)slbm_vertexLimit=28000;}
    else if(slbm_objSelected==13)slbm_autoMeshSize=!slbm_autoMeshSize;
    else if(slbm_objSelected==14)slbm_extendedScale=!slbm_extendedScale;
    else if(slbm_objSelected==15)slbm_fishHeight=slterrain_clamp(slbm_fishHeight+dir*.05f,.01f,2.f);
    else if(slbm_objSelected==16)slbm_jellyHeight=slterrain_clamp(slbm_jellyHeight+dir*.05f,.01f,2.f);
    else if((slbm_objSelected&1)==0)p->chance[k]=slterrain_clamp(p->chance[k]+.10f*dir,0.f,5.f);
    else p->scale[k]=slterrain_clamp(p->scale[k]+(slbm_extendedScale?.10f:.01f)*dir,.01f,100000.f);
   }
  }else if(slsc_page==4){
   if(down&KEY_DUP)slbm_weatherSelected=(slbm_weatherSelected+18)%19;
   if(down&KEY_DDOWN)slbm_weatherSelected=(slbm_weatherSelected+1)%19;
   int dir=(down&KEY_DRIGHT)?1:((down&KEY_DLEFT)?-1:0);
   if(dir){
    int i=slbm_weatherSelected;
    if(i<6){float *r=&slbm_preset[slbm_current].weather[i];*r=slterrain_clamp(*r+.1f*dir,0.f,4.f);}
    else if(i==6){slbm_maxParticles+=dir;if(slbm_maxParticles<4)slbm_maxParticles=4;if(slbm_maxParticles>150)slbm_maxParticles=150;}
    else if(i==7)slbm_wind=slterrain_clamp(slbm_wind+.05f*dir,-1.f,1.f);
    else if(i==8)slbm_turbulence=slterrain_clamp(slbm_turbulence+.05f*dir,0.f,1.f);
    else if(i==9)slbm_rainMode[slbm_current]=(slbm_rainMode[slbm_current]+3+dir)%3;
    else if(i==10)slbm_targetVisible=(slbm_targetVisible+151+dir)%151;
    else if(i==11)slbm_depthGradient=!slbm_depthGradient;
    else if(i==12)slbm_particleBoxBottom=slterrain_clamp(slbm_particleBoxBottom+.05f*dir,.15f,slbm_particleBoxTop-.1f);
    else if(i==13)slbm_particleBoxTop=slterrain_clamp(slbm_particleBoxTop+.05f*dir,slbm_particleBoxBottom+.1f,2.5f);
    else if(i==14)slbm_particleBoxHalfWidth=slterrain_clamp(slbm_particleBoxHalfWidth+.05f*dir,.25f,1.2f);
    else if(i==15)slbm_particleBoxNear=slterrain_clamp(slbm_particleBoxNear+.01f*dir,0.f,slbm_particleBoxFar-.05f);
    else if(i==16)slbm_particleBoxFar=slterrain_clamp(slbm_particleBoxFar+.05f*dir,slbm_particleBoxNear+.05f,1.5f);
    else if(i==17)slbm_wireBox=!slbm_wireBox;
    else if(i==18)slbm_particleBoxCameraOffset=slterrain_clamp(slbm_particleBoxCameraOffset+.05f*dir,-1.5f,1.5f);
   }
  }else if(slsc_page==5){
   if(down&KEY_DUP)slbm_meshEditorSelected=(slbm_meshEditorSelected+5)%6;
   if(down&KEY_DDOWN)slbm_meshEditorSelected=(slbm_meshEditorSelected+1)%6;
   int dir=(down&KEY_DRIGHT)?1:((down&KEY_DLEFT)?-1:0);
   if(dir){
    int b=slbm_current,mesh=slbm_meshEditorMesh;
    if(slbm_meshEditorSelected==0 && b==SLBM_DESERT){
     slbm_meshEditorMesh=(mesh+7+dir)%7;
    }else if(slbm_meshEditorSelected==0){
     /* City editor includes both regular scenery and the 13 imported city meshes. */
     bool city=b==SLBM_CITY||b==SLBM_CITY2;
     int total=city?SLBM_MESH_COUNT+SLNEW_CITY_EDIT_COUNT:SLBM_MESH_COUNT;
     for(int k=0;k<total;k++){
      mesh=(mesh+total+dir)%total;
      bool found=city && mesh>=SLBM_MESH_COUNT;
      if(mesh<SLBM_MESH_COUNT)
       for(int t=0;t<SLBM_CLASSES;t++)for(int i=0;i<SLBM_POOL_SLOTS;i++)if(slbm_pools[b][t][i]==mesh)found=true;
      if(found)break;
     }
     slbm_meshEditorMesh=mesh;
    }else{
     bool imported=(b==SLBM_CITY||b==SLBM_CITY2)&&mesh>=SLBM_MESH_COUNT;
     int id=mesh-SLBM_MESH_COUNT;
     float *v=imported?(slbm_meshEditorSelected==1?&slbm_cityMeshRate[b][id]:
      slbm_meshEditorSelected==2?&slbm_cityMeshWidth[b][id]:
      slbm_meshEditorSelected==3?&slbm_cityMeshHeight[b][id]:
      slbm_meshEditorSelected==4?&slbm_cityMeshEmbed[b][id]:&slbm_cityMeshOffset[b][id]):
      (slbm_meshEditorSelected==1?&slbm_meshRate[b][mesh]:
      slbm_meshEditorSelected==2?&slbm_meshWidthScale[b][mesh]:
      slbm_meshEditorSelected==3?&slbm_meshHeightScale[b][mesh]:
      slbm_meshEditorSelected==4?&slbm_meshEmbed[b][mesh]:&slbm_meshOffset[b][mesh]);
     float step=slbm_meshEditorSelected==1?.10f:
      (slbm_meshEditorSelected>=4?.01f:(slbm_extendedScale?.10f:.01f));
     float lo=slbm_meshEditorSelected==1?0.f:slbm_meshEditorSelected>=4?-2.f:.01f;
     float hi=slbm_meshEditorSelected==1?20.f:slbm_meshEditorSelected>=4?2.f:100000.f;
     *v=slterrain_clamp(*v+step*dir,lo,hi);
    }
   }
  }else if(slsc_page==6){
   if(down&KEY_DUP)slbm_biomeEditorSelected=(slbm_biomeEditorSelected+5)%6;
   if(down&KEY_DDOWN)slbm_biomeEditorSelected=(slbm_biomeEditorSelected+1)%6;
   int dir=(down&KEY_DRIGHT)?1:((down&KEY_DLEFT)?-1:0);
   if(dir){int b=slbm_current;
    if(slbm_biomeEditorSelected==0)slbm_biomeDensity[b]=slterrain_clamp(slbm_biomeDensity[b]+.1f*dir,0.f,10.f);
    if(slbm_biomeEditorSelected==1)slbm_biomeCliffOffset[b]=slterrain_clamp(slbm_biomeCliffOffset[b]+.05f*dir,0.f,3.f);
    if(slbm_biomeEditorSelected==2)slbm_biomeEmbed[b]=slterrain_clamp(slbm_biomeEmbed[b]+.01f*dir,-1.f,1.f);
    if(slbm_biomeEditorSelected==3)slbm_centerMatch[b]=!slbm_centerMatch[b];
    if(slbm_biomeEditorSelected==4)slbm_bankFollow[b]=!slbm_bankFollow[b];
    if(slbm_biomeEditorSelected==5){
     int count=slbm_planeCount[b]+dir*8;
     if(count<16)count=64;
     if(count>64)count=16;
     slbm_planeCount[b]=count;slterrainInvalidate();
    }
   }
  }else if(slsc_page==10){
   if(down&KEY_DUP)slbm_edgeSelected=(slbm_edgeSelected+7)%8;
   if(down&KEY_DDOWN)slbm_edgeSelected=(slbm_edgeSelected+1)%8;
   int dir=(down&KEY_DRIGHT)?1:((down&KEY_DLEFT)?-1:0);
   if(dir){int b=slbm_current;
    switch(slbm_edgeSelected){
     case 0:slbm_edgeEnabled[b]=!slbm_edgeEnabled[b];break;
     case 1:slbm_edgeWidth[b]=slterrain_clamp(slbm_edgeWidth[b]+dir*(slbm_extendedScale?.10f:.01f),.01f,1000.f);break;
     case 2:slbm_edgeHeight[b]=slterrain_clamp(slbm_edgeHeight[b]+dir*(slbm_extendedScale?.10f:.01f),.01f,1000.f);break;
     case 3:slbm_edgeX[b]=slterrain_clamp(slbm_edgeX[b]+dir*.01f,-4.f,4.f);break;
     case 4:slbm_edgeY[b]=slterrain_clamp(slbm_edgeY[b]+dir*.01f,-4.f,4.f);break;
     case 5:slbm_edgeEmbed[b]=slterrain_clamp(slbm_edgeEmbed[b]+dir*.01f,-4.f,4.f);break;
     case 6:slbm_edgeCoverage[b]=slterrain_clamp(slbm_edgeCoverage[b]+dir*.05f,0.f,1.f);break;
     case 7:slbm_edgeMirror[b]=!slbm_edgeMirror[b];break;
    }
   }
  }else if(slsc_page==9){
   int emitterSelected=slbm_emitterSelected;
   if(down&KEY_DUP)emitterSelected=(emitterSelected+21)%22;
   if(down&KEY_DDOWN)emitterSelected=(emitterSelected+1)%22;
   slbm_emitterSelected=emitterSelected;
   int dir=(down&KEY_DRIGHT)?1:((down&KEY_DLEFT)?-1:0);
   if(dir){
    if(emitterSelected<18){
     int kind=emitterSelected/3,mode=emitterSelected%3,b=slbm_current;
     if(mode==0){int *n=&slbm_spawnCount[b][kind];*n+=dir;if(*n<0)*n=0;if(*n>30)*n=30;}
     else if(mode==1){float *every=&slbm_spawnEvery[b][kind];*every=slterrain_clamp(*every+.02f*dir,.02f,30.f);}
     else{float *life=&slbm_lifeSeconds[b][kind];*life=slterrain_clamp(*life+.25f*dir,.1f,60.f);}
    }else if(emitterSelected==18)slbm_fishSize=slterrain_clamp(slbm_fishSize+.1f*dir,.1f,30.f);
    else if(emitterSelected==19)slbm_fishDensity=slterrain_clamp(slbm_fishDensity+.1f*dir,0.f,10.f);
    else if(emitterSelected==20)slbm_wireBox=!slbm_wireBox;
    else slbm_planeFadeSeconds=slterrain_clamp(slbm_planeFadeSeconds+.25f*dir,0.f,5.f);
   }
  }else if(slsc_page==11){
   if(down&KEY_DUP)slbm_effectSelected=(slbm_effectSelected+8)%9;
   if(down&KEY_DDOWN)slbm_effectSelected=(slbm_effectSelected+1)%9;
   int dir=(down&KEY_DRIGHT)?1:((down&KEY_DLEFT)?-1:0);
   if(dir){int b=slbm_current,i=slbm_effectSelected;
    float *v=i<6?&slbm_weatherScale[b][i]:i==6?&slbm_fishBiomeScale[b]:i==7?&slbm_jellyBiomeScale[b]:&slbm_fishBiomeDensity[b];
    *v=slterrain_clamp(*v+dir*(slbm_extendedScale?.10f:.05f),0.f,50.f);
   }
  }else if(slsc_page==12){
   if(down&KEY_DUP)slbm_roadSelected=(slbm_roadSelected+3)%4;
   if(down&KEY_DDOWN)slbm_roadSelected=(slbm_roadSelected+1)%4;
   int dir=(down&KEY_DRIGHT)?1:((down&KEY_DLEFT)?-1:0);
   if(dir){int b=slbm_current;
    if(slbm_roadSelected==0)slbm_roadStyle[b]=1-slbm_roadStyle[b];
    else if(slbm_roadSelected==1)slbm_roadLineWidth[b]=slterrain_clamp(slbm_roadLineWidth[b]+.005f*dir,0.f,.15f);
    else if(slbm_roadSelected==2)slbm_roadDash[b]=slterrain_clamp(slbm_roadDash[b]+.02f*dir,.01f,2.f);
    else slbm_roadGap[b]=slterrain_clamp(slbm_roadGap[b]+.02f*dir,.01f,2.f);
   }
  }else if(slsc_page==13){
   if(down&KEY_DUP)slbm_eventSelected=(slbm_eventSelected+1)%2;
   if(down&KEY_DDOWN)slbm_eventSelected=(slbm_eventSelected+1)%2;
   int dir=(down&KEY_DRIGHT)?1:((down&KEY_DLEFT)?-1:0);
   if(dir&&slbm_eventSelected==0)slbm_tumbleChance[SLBM_DESERT]=slterrain_clamp(slbm_tumbleChance[SLBM_DESERT]+.05f*dir,0.f,1.f);
   if((down&KEY_A)&&slbm_eventSelected==1)slbm_tumbleTestRequested=true;
  }else if(slsc_page==14){
   if(down&KEY_DUP)slbm_shapePageSelected=(slbm_shapePageSelected+2)%3;
   if(down&KEY_DDOWN)slbm_shapePageSelected=(slbm_shapePageSelected+1)%3;
   int dir=(down&KEY_DRIGHT)?1:((down&KEY_DLEFT)?-1:0);
   if(dir){int b=slbm_current;
    if(slbm_shapePageSelected==0)slbm_cylinderWidth[b]=slterrain_clamp(slbm_cylinderWidth[b]+.05f*dir,.80f,2.50f);
    else if(slbm_shapePageSelected==1)slbm_outerFalloff[b]=slterrain_clamp(slbm_outerFalloff[b]+.05f*dir,0.f,1.f);
    else slbm_edgeMargin[b]=slterrain_clamp(slbm_edgeMargin[b]+.01f*dir,0.f,.50f);
    slterrainInvalidate();
   }
  }else if(slsc_page==15){
   const int total=10;
   if(down&KEY_DUP)slbm_bgPageSelected=(slbm_bgPageSelected+total-1)%total;
   if(down&KEY_DDOWN)slbm_bgPageSelected=(slbm_bgPageSelected+1)%total;
   int dir=(down&KEY_DRIGHT)?1:((down&KEY_DLEFT)?-1:0);
   if(dir){int b=slbm_current,l=slbm_bgLayerSelected;
    switch(slbm_bgPageSelected){
     case 0:slbm_bgEnabled[b]=!slbm_bgEnabled[b];break;
     case 1:slbm_bgScale[b]=slterrain_clamp(slbm_bgScale[b]+.05f*dir,.25f,4.f);break;
     case 2:slbm_bgShift[b]=slterrain_clamp(slbm_bgShift[b]+.05f*dir,-2.f,2.f);break;
     case 3:slbm_bgLayerSelected=(slbm_bgLayerSelected+SLNEW_LAYER_COUNT+dir)%SLNEW_LAYER_COUNT;break;
     case 4:slbm_bgLayerWidth[b][l]=slterrain_clamp(slbm_bgLayerWidth[b][l]+.05f*dir,.05f,8.f);break;
     case 5:slbm_bgLayerHeight[b][l]=slterrain_clamp(slbm_bgLayerHeight[b][l]+.05f*dir,.05f,8.f);break;
     case 6:slbm_cloudEnabled[b]=!slbm_cloudEnabled[b];break;
     case 7:slbm_cloudHeight[b]=slterrain_clamp(slbm_cloudHeight[b]+.05f*dir,.35f,2.5f);break;
     case 8:slbm_cloudHeightRandom[b]=slterrain_clamp(slbm_cloudHeightRandom[b]+.05f*dir,0.f,1.5f);break;
     case 9:slbm_globalCloudScale=slterrain_clamp(slbm_globalCloudScale+.05f*dir,.10f,5.f);break;
    }
   }
  }else if(slsc_page==16){
   const int total=2;
   if(down&KEY_DUP)slbm_cityPageSelected=(slbm_cityPageSelected+total-1)%total;
   if(down&KEY_DDOWN)slbm_cityPageSelected=(slbm_cityPageSelected+1)%total;
   int dir=(down&KEY_DRIGHT)?1:((down&KEY_DLEFT)?-1:0);
   if(dir){int b=slbm_current;
    if(slbm_cityPageSelected==0)slbm_cityCrossChance[b]=slterrain_clamp(slbm_cityCrossChance[b]+.05f*dir,0.f,1.f);
    else if(slbm_cityPageSelected==1)slbm_cityDensity[b]=slterrain_clamp(slbm_cityDensity[b]+.05f*dir,0.f,2.f);
    
   }
  }else if(slsc_page==17){
   const int total=2;
   if(down&KEY_DUP)slbm_v350Selected=(slbm_v350Selected+total-1)%total;
   if(down&KEY_DDOWN)slbm_v350Selected=(slbm_v350Selected+1)%total;
   int dir=(down&KEY_DRIGHT)?1:((down&KEY_DLEFT)?-1:0);
   if(dir){int b=slbm_current;
    if(slbm_v350Selected==0){slbm_cloudCount[b]+=dir;
     if(slbm_cloudCount[b]<0)slbm_cloudCount[b]=0;
     if(slbm_cloudCount[b]>10)slbm_cloudCount[b]=10;
    }else slbm_backgroundDepth=slterrain_clamp(slbm_backgroundDepth+.0025f*dir,-.15f,.15f);
   }
  }else if(slsc_page==18){
   const int total=6;
   if(down&KEY_DUP)slbm_celestialSelected=(slbm_celestialSelected+total-1)%total;
   if(down&KEY_DDOWN)slbm_celestialSelected=(slbm_celestialSelected+1)%total;
   int dir=(down&KEY_DRIGHT)?1:((down&KEY_DLEFT)?-1:0);
   if(dir){int b=slbm_current;
    switch(slbm_celestialSelected){
     case 0:slbm_celestialChoice[b]=(slbm_celestialChoice[b]+4+dir)%4;break;
     case 1:slbm_previewHour=(slbm_previewHour+1+25+dir)%25-1;break; /* REAL / 00..23 */
     case 2:slbm_celestialBottom[b]=slterrain_clamp(slbm_celestialBottom[b]+.05f*dir,-2.f,3.f);break;
     case 3:slbm_celestialTop[b]=slterrain_clamp(slbm_celestialTop[b]+.05f*dir,-2.f,4.f);break;
     case 4:slbm_globalSunMoonScale=slterrain_clamp(slbm_globalSunMoonScale+.05f*dir,.10f,5.f);break;
     case 5:slbm_celestialSkip[b]=slterrain_clamp(slbm_celestialSkip[b]+.05f*dir,0.f,1.f);break;
    }
   }
  }else if(slsc_page==8){
   if(down&KEY_DUP)slpng_selected=(slpng_selected+9)%10;
   if(down&KEY_DDOWN)slpng_selected=(slpng_selected+1)%10;
   int dir=(down&KEY_DRIGHT)?1:((down&KEY_DLEFT)?-1:0);
   if(dir){switch(slpng_selected){
    case 0:slpng_showLogo=!slpng_showLogo;break;
    case 1:slpng_showFrame=!slpng_showFrame;break;
    case 2:slpng_logoDepth=slterrain_clamp(slpng_logoDepth+dir*.25f,-12.f,12.f);break;
    case 3:slpng_logoScale=slterrain_clamp(slpng_logoScale+dir*.025f,.25f,3.f);break;
    case 4:slpng_logoX=slterrain_clamp(slpng_logoX+dir*1.f,-400.f,400.f);break;
    case 5:slpng_logoY=slterrain_clamp(slpng_logoY+dir*1.f,-240.f,240.f);break;
    case 6:slpng_logoFadeSeconds=slterrain_clamp(slpng_logoFadeSeconds+dir*.25f,.25f,30.f);break;
    case 7:slpng_stereoPosition=slterrain_clamp(slpng_stereoPosition+dir*.001f,-.06f,.06f);break;
    case 8:slpng_depthStrength=slterrain_clamp(slpng_depthStrength+dir*.05f,0.f,2.f);break;
    case 9:slpng_offscreenClip=!slpng_offscreenClip;break;
   }}
  }else if(slsc_page==7){
   if(slbm_current!=SLBM_DESERT)return;
   const int count=(int)(sizeof(slsc_desertItems)/sizeof(slsc_desertItems[0]));
   if(down&KEY_DUP)slbm_desertEditorSelected=(slbm_desertEditorSelected+count-1)%count;
   if(down&KEY_DDOWN)slbm_desertEditorSelected=(slbm_desertEditorSelected+1)%count;
   int dir=(down&KEY_DRIGHT)?1:((down&KEY_DLEFT)?-1:0);
   if(dir)slscAdjustByIndex(slsc_desertItems[slbm_desertEditorSelected],dir);
  }
  if(down&KEY_Y){slterrainSaveSettings();slsc_save();slbm_save();slpng_saveSettings();slpng_saveClip();}
  return;
 }
 if(down&KEY_X)sl3d_paused=!sl3d_paused;
 circlePosition cp;hidCircleRead(&cp);
 static int axisLatch=0;
 int axis=(cp.dx>85)?1:(cp.dx< -85?-1:0);
 if(!axis)axisLatch=0;
 if(axis && !axisLatch){sl3d_group=(sl3d_group==2?3:2);axisLatch=axis;}
 if(down&KEY_DUP)sl3d_editMode=(sl3d_editMode+1)%3;
 if(down&KEY_DDOWN)sl3d_editMode=(sl3d_editMode+2)%3;
 int dir=(down&KEY_DRIGHT)?1:((down&KEY_DLEFT)?-1:0);
 if(dir){
  bool fine=(held&KEY_L)&&(held&KEY_R);
  int idx=(held&KEY_R)?2:((held&KEY_L)?1:0);
  if(sl3d_editMode==0)sl3d_pos[sl3d_group][idx]+=(fine?.002f:.02f)*dir;
  else if(sl3d_editMode==1)sl3d_rot[sl3d_group][idx]+=(fine?.25f:2.f)*dir;
  else {
   float *v=&sl3d_scale[sl3d_group][idx];
   *v+=(fine?.005f:.05f)*dir;
   if(*v<.05f)*v=.05f;
   if(*v>8.f)*v=8.f;
  }
 }
 if(down&KEY_Y)sl3dSave();
}
/* Continuous four-stop positional gradient for GPU terrain. */
static u32 sl3dGradient(float y,float z){
 float c=cosf(sl3d_spin),ss=sinf(sl3d_spin);
 float rotatedZ=y*ss+z*c;
 float t=slterrain_clamp((rotatedZ+.55f)/1.10f,0.f,1.f);
 /* Four swatches dark -> bright. Normal = bright near / dark far.
    Reverse changes terrain only; the fifth sky swatch is untouched. */
 if(!slbm_reverseGradient)t=1.f-t;
 float k=t*3.f;int ix=(int)k;if(ix>2)ix=2;
 float q=k-ix;
 float r0,g0,b0,r1,g1,b1;
 slbm_rgbAt(ix,&r0,&g0,&b0);slbm_rgbAt(ix+1,&r1,&g1,&b1);
 return C2D_Color32((int)slbm_lerp(r0,r1,q),(int)slbm_lerp(g0,g1,q),(int)slbm_lerp(b0,b1,q),255);
}
/* v1.5.9.3.8 GPU migration: GPU projection, rasterization and Z-buffer.
   Vertices are transformed on CPU for editor motion and gradient only.
   GPU performs projection, triangle rasterization and depth testing.
   No texture atlas/alpha pass yet; see README. */
typedef struct { float x,y,z,r,g,b,a; } SLGpuVertex;
static SLGpuVertex *slgpu_vtx=NULL;
static DVLB_s *slgpu_dvlb=NULL;
static shaderProgram_s slgpu_program;
static int slgpu_projLoc=-1;
static bool slgpu_ready=false,slgpu_programReady=false;
/* SELECT cycles four isolated diagnostic modes; mode 0 is v1.5.9.3.8 baseline. */

/* v1.5.9.3.13: 64 untextured terrain sectors, regenerated at 6 o'clock.
   Odd sectors are recessed filler, and only even sectors are object-ready. */
#define SL_TERRAIN_SECTORS 64
#define SL_TERRAIN_STEPS 36
#include "sl_scenery_meshes.h"
#define SL_SCENERY_MAX_VERTS 35000
#define SL_TERRAIN_MAX_VERTS (SL_TERRAIN_SECTORS * 2 * SL_TERRAIN_STEPS * 6 + SL_TERRAIN_SECTORS * 6)
static float slterrain_heights[SL_TERRAIN_SECTORS][2][SL_TERRAIN_STEPS+1];
static unsigned slterrain_generation[SL_TERRAIN_SECTORS];
static u64 slterrain_birth[SL_TERRAIN_SECTORS]={0};
static bool slterrain_reverseBirth[SL_TERRAIN_SECTORS];
static void slterrain_darkColor(float *r,float *g,float *b){
 /* Pick the darkest stop in each endpoint palette, then blend them to
    avoid a discontinuity while the biome palette is transitioning. */
 int p[2]={slbm_fromPal,slbm_toPal},dark[2]={0,0};
 for(int i=0;i<2;i++){
  int best=3000000;for(int k=0;k<5;k++){const unsigned char *c=slbm_palettes[p[i]][k];int l=2126*c[0]+7152*c[1]+722*c[2];if(l<best){best=l;dark[i]=k;}}
 }
 *r=slbm_lerp(slbm_palettes[p[0]][dark[0]][0],slbm_palettes[p[1]][dark[1]][0],slbm_mix)/255.f;
 *g=slbm_lerp(slbm_palettes[p[0]][dark[0]][1],slbm_palettes[p[1]][dark[1]][1],slbm_mix)/255.f;
 *b=slbm_lerp(slbm_palettes[p[0]][dark[0]][2],slbm_palettes[p[1]][dark[1]][2],slbm_mix)/255.f;
}
static float slterrain_sectorFade(int slot){
 if(slot<0||slot>=SL_TERRAIN_SECTORS||slbm_planeFadeSeconds<.01f)return 1.f;
 float elapsed=(float)(osGetTime()-slterrain_birth[slot])*.001f;
 float a=slterrain_clamp(elapsed/slbm_planeFadeSeconds,0.f,1.f);
 return a*a*(3.f-2.f*a);
}
static void slterrain_blendSky(int slot,float *r,float *g,float *b){
 float a=slterrain_sectorFade(slot),sr,sg,sb;
 if(a>=.9999f)return;
 if(slterrain_reverseBirth[slot]){slterrain_darkColor(&sr,&sg,&sb);}else{slbm_rgbAt(4,&sr,&sg,&sb);sr/=255.f;sg/=255.f;sb/=255.f;}
 *r=sr*(1.f-a)+(*r)*a;
 *g=sg*(1.f-a)+(*g)*a;
 *b=sb*(1.f-a)+(*b)*a;
}

static bool slterrain_ready=false;
static void slterrainInvalidate(void){slterrain_ready=false;}
static float slterrain_previousSpin=0.f;
static unsigned slterrain_slotTravel[SL_TERRAIN_SECTORS]={0};
static float slterrain_shapeWidth(void){return slbm_param(slbm_cylinderWidth[slbm_from],slbm_cylinderWidth[slbm_to]);}
static float slterrain_shapeMargin(void){return slbm_param(slbm_edgeMargin[slbm_from],slbm_edgeMargin[slbm_to]);}
static float slterrain_shapeOuter(void){return slbm_param(slbm_outerFalloff[slbm_from],slbm_outerFalloff[slbm_to]);}
static float slterrain_cityFlatWeight(void){
 return slbm_param((slbm_from==SLBM_CITY||slbm_from==SLBM_CITY2)?1.f:0.f,
  (slbm_to==SLBM_CITY||slbm_to==SLBM_CITY2)?1.f:0.f);
}
static float slterrain_cityHeightAtTravel(float travel){
 /* Unwrapped longitudinal coordinate: no sector-ID or regeneration pops.
    Independent of X, so City terrain is level sideways but hilly lengthwise. */
 float wave=.5f+.34f*sinf(travel*.19f)+.16f*sinf(travel*.39f+1.3f);
 return .505f+slbm_minHeight()+(slbm_maxHeight()-slbm_minHeight())*slterrain_clamp(wave,0.f,1.f);
}

static unsigned slterrain_hash(unsigned x){
 x^=x>>16; x*=0x7feb352du; x^=x>>15; x*=0x846ca68bu; return x^(x>>16);
}
static void slterrain_regenerate(int sector){
 unsigned epoch=++slterrain_generation[sector];
 slterrain_birth[sector]=osGetTime();slterrain_reverseBirth[sector]=false;
 for(int side=0;side<2;side++)for(int k=0;k<=SL_TERRAIN_STEPS;k++){
  unsigned h=slterrain_hash((unsigned)(sector*101+side*37+k*17)+epoch*977u);
  slterrain_heights[sector][side][k]=(float)(h&65535u)/65535.f;
 }
}
/* Stable per-slot noise; biome terrain parameters interpolate every frame. */
static float slterrain_heightAt(int sector,int side,int k){
 float t=(float)k/SL_TERRAIN_STEPS;
 float fall=slbm_falloff();
 float envelope=(fall<.001f||slbm_centerWidth()<.0001f)?1.f:slterrain_clamp(t/fall,0.f,1.f);
 envelope=envelope*envelope*(3.f-2.f*envelope);
 /* A closing road must release its bank falloff BEFORE the width reaches
    zero, otherwise the two formerly separate sides briefly form a notch. */
 float roadBlend=slbm_smooth(slterrain_clamp(slbm_centerWidth()/.12f,0.f,1.f));
 envelope=slbm_lerp(1.f,envelope,roadBlend);
 envelope=slbm_lerp(envelope,1.f,slterrain_cityFlatWeight());
 float low=.5f+.5f*sinf(t*8.f+sector*.71f+side*1.9f+slterrain_generation[sector]*.33f);
 if(slbm_centerMatch[slbm_current] || slbm_centerWidth()<.0001f){
  /* Equalize independent center endpoints and gently blend through first 1/3. */
  float blend=1.f-slbm_smooth(t/.32f);
  float shared=.5f+.5f*sinf(sector*.71f+slterrain_generation[sector]*.33f);
  low=slbm_lerp(low,shared,blend);
 }
 float rough=slbm_roughness();
 float noise=slterrain_heights[sector][side][k];
 if(slbm_centerMatch[slbm_current] || slbm_centerWidth()<.0001f){
  float shared=.5f*(slterrain_heights[sector][0][0]+slterrain_heights[sector][1][0]);
  noise=slbm_lerp(noise,shared,1.f-slbm_smooth(t/.32f));
 }
 float mixed=(1.f-rough)*low+rough*(.25f*low+.75f*noise);
 float height=slbm_minHeight()+(slbm_maxHeight()-slbm_minHeight())*mixed;
 if(slterrain_cityFlatWeight()>.00001f){
  /* City height blends into the previous biome rather than snapping. */
  float city=slterrain_cityHeightAtTravel((float)slterrain_slotTravel[sector])-.505f;
  height=slbm_lerp(height,city,slterrain_cityFlatWeight());
 }
 /* Savannah has no edge cliffs: very low, tapered outer silhouette. */
 float sav=slbm_param(slbm_from==SLBM_SAVANNA?1.f:0.f,slbm_to==SLBM_SAVANNA?1.f:0.f);
 if(sav>.00001f){float fade=slbm_smooth((1.f-t)/.18f);height*=slbm_lerp(1.f,.30f+.70f*fade,sav);}
 float outer=slterrain_shapeOuter()*slbm_smooth((t-.68f)/.32f);
 float city=slterrain_cityFlatWeight();
 return .505f+height*envelope*(1.f-outer)-(1.f-city)*((sector&1)?.012f:0.f);
}
/* Sample the same continuous terrain geometry as the visible sector.
   Avoid quantized floor jumps when scenery shifts horizontally. */
static float slterrain_heightSample(int sector,int side,float normalized){
 float x=slterrain_clamp(normalized,0.f,1.f)*SL_TERRAIN_STEPS;
 int i=(int)x;if(i>=SL_TERRAIN_STEPS)return slterrain_heightAt(sector,side,SL_TERRAIN_STEPS);
 float frac=x-i;
 return slbm_lerp(slterrain_heightAt(sector,side,i),slterrain_heightAt(sector,side,i+1),frac);
}
/* Upper semicircle only. Logical slots circulate through the visible arc;
   the slot leaving at 3 o'clock is regenerated and reused at 9 o'clock. */
static unsigned slhemi_cycle=0;
static float slhemi_phase=0.f;
static int slhemi_count(void){
 int count=slbm_planeCount[slbm_current];
 if(count<16||count>64)count=32;
 return count;
}
static float slhemi_span(void){return slsc_quarterArc?1.57079632679f:3.14159265359f;}
static float slhemi_step(void){return slhemi_span()/(float)slhemi_count();}
static int slhemi_slot(int visible){
 int count=slhemi_count();
 int logical=(visible+(int)(slhemi_cycle%(unsigned)count))%count;
 return (slsc_mode32&&count<=32)?logical*2:logical;
}
static float slhemi_angle(int visible){
 /* The phase must be subtracted: when it wraps, the old slot at v
    moves to v-1 as the ring index advances. Adding phase caused the
    entire terrain to jump by a slot on every recycle. */
 return -.5f*slhemi_span()+(visible+.5f)*slhemi_step()-slhemi_phase-sl3d_spin;
}
/* v31: A sector retains its longitudinal coordinate as it crosses the arc.
   When the first visible slot is recycled to the end, slhemi_cycle increments
   and that slot receives the next unwrapped coordinate.  This is the same
   recycling identity that the terrain and the scenery use. */
static float slterrain_bankAt(float travel,float angle){
 if(!slbm_bankFollow[slbm_current])return slbm_edgeAt(angle);
 float w=slterrain_roadWidth*slbm_centerWidth();
 float noise=slbm_widthNoise();
 if(noise>0.f){
  /* Fixed spatial variation; never evaluate from camera-relative angle. */
  float x=travel*slhemi_step()*6.f;
  float shaped=.65f*sinf(x)+.35f*sinf(x*2.3f+1.8f);
  w*=fmaxf(.03f,1.f+shaped*noise);
 }
 return slterrain_clamp(w,0.f,.75f);
}
static float slterrain_bankMid(int visible){
 return slterrain_bankAt((float)slhemi_cycle+visible+.5f,slhemi_angle(visible));
}
static void slterrain_update(void){
 if(!slterrain_ready){
  for(int i=0;i<SL_TERRAIN_SECTORS;i++)slterrain_regenerate(i);
  slterrain_ready=true;slterrain_previousSpin=sl3d_spin;
  slhemi_cycle=0;slhemi_phase=0.f;
  for(int v=0;v<slhemi_count();v++)slterrain_slotTravel[slhemi_slot(v)]=(unsigned)v;
  return;
 }
 float delta=sl3d_spin-slterrain_previousSpin;
 if(delta< -3.14159265f)delta+=6.28318530718f;
 if(delta>3.14159265f)delta-=6.28318530718f;
 if(delta!=0.f){
  slhemi_phase+=delta;
  while(slhemi_phase>=slhemi_step()){
   slhemi_phase-=slhemi_step();
   int leaving=slhemi_slot(0);
   slterrain_regenerate(leaving);
   slterrain_slotTravel[leaving]=slhemi_cycle+(unsigned)slhemi_count();
   slhemi_cycle++;
  }
  while(slhemi_phase<0.f&&slhemi_cycle>0){slhemi_phase+=slhemi_step();slhemi_cycle--;int entering=slhemi_slot(0);slterrain_regenerate(entering);slterrain_reverseBirth[entering]=true;slterrain_slotTravel[entering]=slhemi_cycle;}
  if(slhemi_phase<0)slhemi_phase=0;
 }
 slterrain_previousSpin=sl3d_spin;
}
static void slterrain_push(float x,float y,float z,float r,float g,float b,int *n){
 /* Precomposed cylinder-spin and group-2 transform. Same world-space
    math, fewer per-vertex operations and no per-vertex trig. */
 float xx=sl3d_fast2spin[0][0]*x+sl3d_fast2spin[0][1]*y+sl3d_fast2spin[0][2]*z+sl3d_fast2pos[0];
 float yy=sl3d_fast2spin[1][0]*x+sl3d_fast2spin[1][1]*y+sl3d_fast2spin[1][2]*z+sl3d_fast2pos[1];
 float zz=sl3d_fast2spin[2][0]*x+sl3d_fast2spin[2][1]*y+sl3d_fast2spin[2][2]*z+sl3d_fast2pos[2];
 slgpu_vtx[(*n)++]=(SLGpuVertex){-xx,yy-.55f,-zz-2.9f,r,g,b,1.f};
}
static void slterrain_triangle(float a[3],float b[3],float c[3],float r,float g,float blue,int *n){
 slterrain_push(a[0],a[1],a[2],r,g,blue,n);
 slterrain_push(b[0],b[1],b[2],r,g,blue,n);
 slterrain_push(c[0],c[1],c[2],r,g,blue,n);
}
/* City 1/2 side-road scheduling. A group's presence is decided just once,
   when one of its sectors first appears; never toggle an on-screen road off
   when the outro approaches. The remaining travel time includes the ENTIRE
   trailing sector and an FPS safety margin. */
#define SL_CITY_CROSS_CACHE 128
static unsigned slcity_groupId[SL_CITY_CROSS_CACHE];
static unsigned slcity_generation[SL_CITY_CROSS_CACHE];
static unsigned char slcity_decision[SL_CITY_CROSS_CACHE];
static bool slcity_crossGroup(unsigned group,int visible){
 int b=slbm_current;
 if((b!=SLBM_CITY&&b!=SLBM_CITY2)||!slbm_currentRoad)return false;
 unsigned key=slterrain_hash(group*1297u+(unsigned)b*37u);
 if((float)(key&65535u)/65536.f >= slbm_cityCrossChance[b])return false;
 unsigned bucket=group%SL_CITY_CROSS_CACHE;
 if(slcity_generation[bucket]!=slbm_bgCycleSeed || slcity_groupId[bucket]!=group){
  bool allow=true;
  if(slbm_transitions){
   float transition=fminf(slbm_transitionSeconds,slbm_cycleSeconds*.45f);
   /* Do not spawn roads during the incoming fade. */
   if(slbm_elapsed<transition)allow=false;
   if(allow && (slbm_auto || slbm_future>=0)){
    /* 5-sector crossing: within 3..7, trailing sector is within 7.
       Travel IDs are unwrapped and visible index decreases as it moves.
       Estimate the minimum clear-time at 40 FPS (conservative vs 55-60).
       The trailing sector must be off-screen before the outro starts. */
    float trailingV=(float)(group*11u+7u)-(float)slhemi_cycle;
    float remainingSectors=fmaxf(0.f,trailingV+1.f);
    float secondsToClear=remainingSectors*slhemi_step()/(.0025f*40.f)+1.5f;
    if(slbm_elapsed+secondsToClear>=slbm_cycleSeconds-transition)allow=false;
   }
  }
  slcity_groupId[bucket]=group;
  slcity_generation[bucket]=slbm_bgCycleSeed;
  slcity_decision[bucket]=allow?1:0;
 }
 (void)visible;
 return slcity_decision[bucket]!=0;
}
static bool slnew_cityIntersection(int visible){
 int b=slbm_current;
 if((b!=SLBM_CITY&&b!=SLBM_CITY2)||!slbm_currentRoad || slbm_from!=b || slbm_to!=b || slbm_mix>.0001f || slbm_objects<.999f)return false;
 unsigned travel=slhemi_cycle+(unsigned)visible;
 unsigned within=travel%11u;
 return within>=3u && within<=7u && slcity_crossGroup(travel/11u,visible);
}
/* Intersections replace (not overlay) the five affected radial terrain sheets.
   All points are on the continuous cylinder road surface, avoiding diagonal
   patches across an upright terrain face and preventing terrain poking through. */
static void slnew_drawCityCross(int visible,int slot,float angle0,float angle1,int *n){
 if(!slnew_cityIntersection(visible))return;
 int b=slbm_current;
 float farX=fmaxf(.25f,slterrain_shapeWidth()-slterrain_shapeMargin());
 float radius0=slterrain_cityHeightAtTravel((float)slhemi_cycle+visible-.5f)+.0025f;
 float radius1=slterrain_cityHeightAtTravel((float)slhemi_cycle+visible+.5f)+.0025f;
 float rr=.51f,gg=.50f,bb=.48f;
 if(slbm_roadStyle[b]==1){
  float ar,ag,ab;slbm_rgbAt(1,&ar,&ag,&ab);
  rr=.48f*(ar/255.f)+.52f*.43f;
  gg=.40f*(ag/255.f)+.60f*.31f;
  bb=.30f*(ab/255.f)+.70f*.20f;
 }
 /* Same sky transition as the main road; no hard crossing-to-terrain jump. */
 slterrain_blendSky(slot,&rr,&gg,&bb);
 float a[3]={-farX,radius0*cosf(angle0),radius0*sinf(angle0)};
 float c[3]={-farX,radius1*cosf(angle1),radius1*sinf(angle1)};
 float bb0[3]={farX,radius0*cosf(angle0),radius0*sinf(angle0)};
 float d[3]={farX,radius1*cosf(angle1),radius1*sinf(angle1)};
 slterrain_triangle(a,bb0,c,rr,gg,bb,n);slterrain_triangle(bb0,d,c,rr,gg,bb,n);
 /* One dashed centerline runs across X in the middle of the crossroad.
    It is absent from the main-road intersection, on BOTH road approaches.
    Wider D A S H E S (not a wider road): 1.5x length vs .35.2. */
 unsigned crossWithin=(slhemi_cycle+(unsigned)visible)%11u;
 float centerHalf=slterrain_bankMid(visible)+.052f;
 if(crossWithin==5u && slbm_roadStyle[b]==0 && slbm_roadLineWidth[b]>.0001f){
  float aMid=(angle0+angle1)*.5f;
  float radiusMid=(radius0+radius1)*.5f+.006f;
  float radHalf=.0035f*2.5f;
  for(int side=0;side<2;side++){
   float begin=side?centerHalf:-farX;
   float end=side?farX:-centerHalf;
   if(end<=begin)continue;
   for(int seg=0;seg<4;seg++){
    float x0=begin+(end-begin)*(seg+.10f)/4.f;
    float x1=begin+(end-begin)*fminf((seg+.91f)/4.f,1.f);
    float p0[3]={x0,radiusMid*cosf(aMid-radHalf),radiusMid*sinf(aMid-radHalf)};
    float p1[3]={x1,radiusMid*cosf(aMid-radHalf),radiusMid*sinf(aMid-radHalf)};
    float p2[3]={x0,radiusMid*cosf(aMid+radHalf),radiusMid*sinf(aMid+radHalf)};
    float p3[3]={x1,radiusMid*cosf(aMid+radHalf),radiusMid*sinf(aMid+radHalf)};
    slterrain_triangle(p0,p1,p2,.96f,.79f,.24f,n);
    slterrain_triangle(p1,p3,p2,.96f,.79f,.24f,n);
   }
  }
 }
 /* Sidewalks on crossroad edges, and only outside the actual junction. */
 if(crossWithin==3u||crossWithin==7u){
  float edgeAngle=crossWithin==3u?angle0:angle1;
  float rad=slterrain_cityHeightAtTravel((float)slhemi_cycle+visible)+.009f;
  float halfAngular=.011f;
  float sr,sg,sb;slbm_rgbAt(3,&sr,&sg,&sb);
  sr/=255.f;sg/=255.f;sb/=255.f;
  for(int side=0;side<2;side++){
   float x0=side?centerHalf:-farX;
   float x1=side?farX:-centerHalf;
   if(x1<=x0)continue;
   float t0[3]={x0,rad*cosf(edgeAngle-halfAngular),rad*sinf(edgeAngle-halfAngular)};
   float t1[3]={x1,rad*cosf(edgeAngle-halfAngular),rad*sinf(edgeAngle-halfAngular)};
   float t2[3]={x0,rad*cosf(edgeAngle+halfAngular),rad*sinf(edgeAngle+halfAngular)};
   float t3[3]={x1,rad*cosf(edgeAngle+halfAngular),rad*sinf(edgeAngle+halfAngular)};
   slterrain_triangle(t0,t1,t2,sr,sg,sb,n);
   slterrain_triangle(t1,t3,t2,sr,sg,sb,n);
  }
 }
 /* Main road center dashes and main road sidewalks are independently
    suppressed on every crossing sector by slnew_cityIntersection(). */
 (void)slot;
}
static void slterrain_append(int *n){
 if(!slterrain_enabled)return;
 for(int visible=0;visible<slhemi_count();visible++){
  int i=slhemi_slot(visible);
  float middle=slhemi_angle(visible);
  float angle0=middle-.5f*slhemi_step();
  float angle1=middle+.5f*slhemi_step();
  u32 tint=sl3dGradient(cosf(middle)*.5f,sinf(middle)*.5f);
  float r=(float)(tint&255)/255.f,g=(float)((tint>>8)&255)/255.f,blue=(float)((tint>>16)&255)/255.f;
  if((i&1) && !slsc_mode32){float pr,pg,pb;slbm_rgbAt(0,&pr,&pg,&pb);float blend=slterrain_cylinderBlend;r=r*(1.f-blend)+pr/255.f*blend;g=g*(1.f-blend)+pg/255.f*blend;blue=blue*(1.f-blend)+pb/255.f*blend;}
  slterrain_blendSky(i,&r,&g,&blue);
  /* Upright radial sheets: their bottom edge rests on the cylinder,
     and their upper silhouette rises outward. Each sheet has two sides
     of the road; the odd sheets sit slightly lower. */
  int stride=slsc_mode32?1:(slsc_detail==1?6:slsc_detail==2?3:2);
  bool cityCross=slnew_cityIntersection(visible);
  for(int side=0;side<2 && !cityCross;side++)for(int k=0;k<SL_TERRAIN_STEPS;k+=stride){
   float edge=slterrain_bankMid(visible);
   float farX=fmaxf(edge+.03f,slterrain_shapeWidth()-slterrain_shapeMargin());
   float x0=edge+(farX-edge)*k/SL_TERRAIN_STEPS;
   int next=k+stride;
   float x1=edge+(farX-edge)*next/SL_TERRAIN_STEPS;
   if(side==0){x0=-x0;x1=-x1;}
   float base=.505f-((i&1)?.012f:0.f);
   float h0=slterrain_heightAt(i,side,k),h1=slterrain_heightAt(i,side,next);
   /* The plane is fixed at its sector angle, not laid across angle0/angle1. */
   float a[3]={x0,base*cosf(middle),base*sinf(middle)};
   float b[3]={x1,base*cosf(middle),base*sinf(middle)};
   float c[3]={x0,h0*cosf(middle),h0*sinf(middle)};
   float d[3]={x1,h1*cosf(middle),h1*sinf(middle)};
   /* Per-vertex base shading. The cylinder-edge vertices are darkened,
      while the irregular outer edge retains its existing angular gradient.
      Recessed secondary sheets keep their independent red-blended color. */
   if((i&1) && !slsc_mode32){
    slterrain_triangle(a,b,c,r,g,blue,n);
    slterrain_triangle(b,d,c,r,g,blue,n);
   }else{
    float factor=1.f-.70f*slterrain_baseShadow;
    slterrain_push(a[0],a[1],a[2],r*factor,g*factor,blue*factor,n);
    slterrain_push(b[0],b[1],b[2],r*factor,g*factor,blue*factor,n);
    slterrain_push(c[0],c[1],c[2],r,g,blue,n);
    slterrain_push(b[0],b[1],b[2],r*factor,g*factor,blue*factor,n);
    slterrain_push(d[0],d[1],d[2],r,g,blue,n);
    slterrain_push(c[0],c[1],c[2],r,g,blue,n);
   }
  }
  slnew_drawCityCross(visible,i,angle0,angle1,n);
  /* Center surface morphs between a road, river, ice and closed ground.
     Segment boundaries share the width function for crack-free adjoining quads. */
  float w0=slterrain_bankAt((float)slhemi_cycle+visible,angle0);
  float w1=slterrain_bankAt((float)slhemi_cycle+visible+1.f,angle1);
  if(w0>.0005f||w1>.0005f){
   float cityBlend=slterrain_cityFlatWeight();
   float radius0=slbm_lerp(.5055f,slterrain_cityHeightAtTravel((float)slhemi_cycle+visible-.5f)+.0015f,cityBlend);
   float radius1=slbm_lerp(.5055f,slterrain_cityHeightAtTravel((float)slhemi_cycle+visible+.5f)+.0015f,cityBlend);
   float a[3]={-w0,radius0*cosf(angle0),radius0*sinf(angle0)};
   float b[3]={ w0,radius0*cosf(angle0),radius0*sinf(angle0)};
   float c[3]={-w1,radius1*cosf(angle1),radius1*sinf(angle1)};
   float d[3]={ w1,radius1*cosf(angle1),radius1*sinf(angle1)};
   float cr=.51f,cg=.50f,cb=.48f;
   int fm=slbm_preset[slbm_from].centerType,tm=slbm_preset[slbm_to].centerType;
   static const float surf[3][3]={{.51f,.50f,.48f},{.27f,.66f,.69f},{.69f,.93f,.98f}};
   cr=slbm_param(surf[fm][0],surf[tm][0]);cg=slbm_param(surf[fm][1],surf[tm][1]);cb=slbm_param(surf[fm][2],surf[tm][2]);
   /* When closing entirely, blend the shrinking channel into the terrain. */
   float fade=slterrain_clamp(fmaxf(w0,w1)/.04f,0.f,1.f);
   cr=cr*fade+r*(1.f-fade);cg=cg*fade+g*(1.f-fade);cb=cb*fade+blue*(1.f-fade);
   float dirtBlend=slbm_param((fm==SLBM_ROAD&&slbm_roadStyle[slbm_from]==1)?1.f:0.f,
     (tm==SLBM_ROAD&&slbm_roadStyle[slbm_to]==1)?1.f:0.f);
   if(dirtBlend>.0001f){
    float ar,ag,ab;slbm_rgbAt(1,&ar,&ag,&ab);
    cr=slbm_lerp(cr,.48f*(ar/255.f)+.52f*.43f,dirtBlend);
    cg=slbm_lerp(cg,.40f*(ag/255.f)+.60f*.31f,dirtBlend);
    cb=slbm_lerp(cb,.30f*(ab/255.f)+.70f*.20f,dirtBlend);
   }
   slterrain_blendSky(i,&cr,&cg,&cb);
   slterrain_triangle(a,b,c,cr,cg,cb,n);slterrain_triangle(b,d,c,cr,cg,cb,n);
   /* Continuous main-road sidewalks. Never bisect side-street intersections. */
   if(cityBlend>.001f && !cityCross && slbm_currentRoad){
    float sr,sg,sb;slbm_rgbAt(3,&sr,&sg,&sb);
    sr=slbm_lerp(cr,sr/255.f,cityBlend);
    sg=slbm_lerp(cg,sg/255.f,cityBlend);
    sb=slbm_lerp(cb,sb/255.f,cityBlend);
    for(int side=0;side<2;side++){
     float sign=side?1.f:-1.f;
     float near0=sign*w0,far0=sign*(w0+.035f);
     float near1=sign*w1,far1=sign*(w1+.035f);
     float t0[3]={near0,(radius0+.003f)*cosf(angle0),(radius0+.003f)*sinf(angle0)};
     float t1[3]={far0,(radius0+.003f)*cosf(angle0),(radius0+.003f)*sinf(angle0)};
     float t2[3]={near1,(radius1+.003f)*cosf(angle1),(radius1+.003f)*sinf(angle1)};
     float t3[3]={far1,(radius1+.003f)*cosf(angle1),(radius1+.003f)*sinf(angle1)};
     slterrain_triangle(t0,t1,t2,sr,sg,sb,n);slterrain_triangle(t1,t3,t2,sr,sg,sb,n);
    }
   }

   /* Palette-aware yellow lane dashes, continuously tiled around the cylinder.
      Each segment is independently clipped to the sector ends. */
   float linesBlend=slbm_param((fm==SLBM_ROAD&&slbm_roadStyle[slbm_from]==0)?1.f:0.f,
     (tm==SLBM_ROAD&&slbm_roadStyle[slbm_to]==0)?1.f:0.f);
   if(linesBlend>.01f && !slnew_cityIntersection(visible) && slbm_roadLineWidth[slbm_current]>.0001f){
    float dash=slbm_roadDash[slbm_current],gap=slbm_roadGap[slbm_current];
    float cycle=fmaxf(.02f,dash+gap);
    float sectorBegin=(float)slhemi_cycle+(float)visible;
    float phase=fmodf(sectorBegin*.14f,cycle);
    /* Split into 4 short pieces to keep visible dotted lane stripes. */
    for(int stripe=0;stripe<4;stripe++){
     float t0=(float)stripe*.25f,t1=t0+.25f;
     float center=(t0+t1)*.5f;
     if(fmodf(phase+center*.14f,cycle)>=dash)continue;
     float angA=angle0+(angle1-angle0)*t0;
     float angB=angle0+(angle1-angle0)*t1;
     float half=fminf(.14f,slbm_roadLineWidth[slbm_current])*.5f;
     float radiusLine0=radius0+.004f,radiusLine1=radius1+.004f;
     float radA=slbm_lerp(radiusLine0,radiusLine1,t0),radB=slbm_lerp(radiusLine0,radiusLine1,t1);
     float aa[3]={-half,radA*cosf(angA),radA*sinf(angA)};
     float bb0[3]={half,radA*cosf(angA),radA*sinf(angA)};
     float cc0[3]={-half,radB*cosf(angB),radB*sinf(angB)};
     float dd[3]={half,radB*cosf(angB),radB*sinf(angB)};
     float lr=slbm_lerp(cr,.96f,linesBlend),lg=slbm_lerp(cg,.79f,linesBlend),lb=slbm_lerp(cb,.24f,linesBlend);
     slterrain_triangle(aa,bb0,cc0,lr,lg,lb,n);
     slterrain_triangle(bb0,dd,cc0,lr,lg,lb,n);
    }
   }
   if(slbm_bankFollow[slbm_current]){
    /* The upright dirt sheets are centered at middle while the water spans
       angle0..angle1. Fill the intervening radial bank wedge using exactly
       the same endpoints and central edge as those two surfaces. This
       avoids a drifting visible slit when river width varies. */
    float midWidth=slterrain_bankMid(visible);
    float base=.505f-((i&1)?.012f:0.f);
    for(int side=0;side<2;side++){
     float sign=side?1.f:-1.f;
     float p0[3]={sign*w0,base*cosf(angle0),base*sinf(angle0)};
     float pm[3]={sign*midWidth,base*cosf(middle),base*sinf(middle)};
     float p1[3]={sign*w1,base*cosf(angle1),base*sinf(angle1)};
     /* Two edge ribbons meet at the mid-sector terrain plane. */
     float midRadius=(radius0+radius1)*.5f;
     float q0[3]={sign*w0,radius0*cosf(angle0),radius0*sinf(angle0)};
     float qm[3]={sign*midWidth,midRadius*cosf(middle),midRadius*sinf(middle)};
     float q1[3]={sign*w1,radius1*cosf(angle1),radius1*sinf(angle1)};
     slterrain_triangle(p0,q0,pm,r,g,blue,n);
     slterrain_triangle(q0,qm,pm,r,g,blue,n);
     slterrain_triangle(pm,qm,p1,r,g,blue,n);
     slterrain_triangle(qm,q1,p1,r,g,blue,n);
    }
   }
  }

 }
}
/* The original glTF meshes are XY silhouettes with their own local origins.
   Local Y points radially outward; local X runs along the cylinder axis.
   The scene is intentionally bounded to keep CPU work predictable. */
static float slsc_rand(unsigned seed){return (float)(slterrain_hash(seed)&65535u)/65535.f;}
static void slsc_drawMesh(int mesh,float x,float angle,float radius,float size,float tintR,float tintG,float tintB,bool mirror,float heightScale,float widthScale,int *n){
 const SLScMesh *m=&slsc_meshes[mesh];
 /* Desert uses the same saved individual-mesh controls as other biomes.
    The legacy meshes (0..6) are separate from imported glTF mesh IDs. */
 if(mesh>=0&&mesh<7){
  if(slterrain_menu&&slsc_page==5&&slbm_current==SLBM_DESERT&&slbm_meshEditorMesh==mesh){
   float hr,hg,hb;slbm_rgbAt(3,&hr,&hg,&hb);
   tintR=hr/255.f;tintG=hg/255.f;tintB=hb/255.f;
  }
  x+=slbm_meshOffset[SLBM_DESERT][mesh];
  radius-=slbm_meshEmbed[SLBM_DESERT][mesh];
  widthScale*=slbm_meshWidthScale[SLBM_DESERT][mesh];
  heightScale*=slbm_meshHeightScale[SLBM_DESERT][mesh];
 }
 float ca=cosf(angle),sa=sinf(angle);
 for(int j=0;j<m->count;j++){
  if(*n>=SL_SCENERY_MAX_VERTS+SL_TERRAIN_MAX_VERTS+(int)(sizeof(sl3d_xyz)/sizeof(sl3d_xyz[0])/9)*3)return;
  int ix=(m->first+j)*3;
  float xx=x+(mirror?-1.f:1.f)*slsc_mesh_xyz[ix]*size*widthScale;
  float yy=radius+slsc_mesh_xyz[ix+1]*size*heightScale;
  float zz=slsc_mesh_xyz[ix+2]*size;
  float y=yy*ca-zz*sa,z=yy*sa+zz*ca;
  slterrain_push(xx,y,z,tintR,tintG,tintB,n);
 }
}
static void slnew_frontColor(float *r,float *g,float *b);
static void slsc_append(int *n){
 if(!slsc_enabled||slbm_current!=SLBM_DESERT||slbm_objects<.001f)return;
 /* Every primary sector gets a mirrored cliff pair; variants are uncommon.
    A shared smooth offset makes the canyon wander without disconnected jumps. */
 if(slsc_cliffs&&slbm_edgeEnabled[SLBM_DESERT])for(int v=0;v<slhemi_count();v++){
  int sector=slhemi_slot(v);
  /* Primary identity belongs to the recycled terrain slot, not the visible
     screen index. On odd recycle cycles, even screen indices contain odd
     (recessed) slots; stepping v by two made all scenery swap suddenly. */
  /* Do not skip odd sectors: every visible plane may host scenery. */
  /* Stable coverage for a recycled terrain section; a pair is either
     present on both sides or absent on both sides. */
  if(slsc_rand((unsigned)sector*157u+slterrain_generation[sector]*7919u+41u)>=slsc_cliffCoverage*slbm_edgeCoverage[SLBM_DESERT]*slbm_objects)continue;
  float angle=slhemi_angle(v);
  float drift=slsc_winding*(.18f*sinf(angle*2.f+.8f)+.08f*sinf(angle*3.f+1.7f));
  float choice=slsc_rand(sector*91u+slterrain_generation[sector]*13u);
  int variant=choice<.80f?0:(choice<.92f?1:2);
  float meshRate=slbm_meshRate[SLBM_DESERT][variant]*slbm_biomeDensity[SLBM_DESERT];
  if(meshRate<=0.f)continue;
  float distance=1.f+.16f*cosf(angle);
  u32 tint=sl3dGradient(.5f*cosf(angle),.5f*sinf(angle));
  float blend=slsc_cliffRed;
  float cr=((tint&255)/255.f)*(1.f-blend)+(139.f/255.f)*blend;
  float cg=(((tint>>8)&255)/255.f)*(1.f-blend)+(44.f/255.f)*blend;
  float cb=(((tint>>16)&255)/255.f)*(1.f-blend)+(38.f/255.f)*blend;
  /* Fade recycled desert cliffs at birth and both ends of the visible arc. */
  float sf=slterrain_sectorFade(sector);
  sf*=slbm_smooth(slterrain_clamp(fminf((float)(v+1),(float)(slhemi_count()-v))*.40f,0.f,1.f));
  float sr,sg,sb;if(slterrain_reverseBirth[sector])slterrain_darkColor(&sr,&sg,&sb);
  else if(slbm_bgEnabled[SLBM_DESERT])slnew_frontColor(&sr,&sg,&sb);
  else{slbm_rgbAt(4,&sr,&sg,&sb);sr/=255.f;sg/=255.f;sb/=255.f;}
  cr=slbm_lerp(sr,cr,sf);cg=slbm_lerp(sg,cg,sf);cb=slbm_lerp(sb,cb,sf);
  const SLScMesh *m=&slsc_meshes[variant];
  float minx=1e9f,maxx=-1e9f,miny=1e9f;
  for(int j=0;j<m->count;j++){
   int ix=(m->first+j)*3;
   float xx=slsc_mesh_xyz[ix],yy=slsc_mesh_xyz[ix+1];
   if(xx<minx)minx=xx;
   if(xx>maxx)maxx=xx;
   if(yy<miny)miny=yy;
  }
  float scale=slsc_size[3]*distance*(variant==2?slsc_cliff3Size:(variant==1?slsc_cliff2Size:1.f));
  for(int side=0;side<2;side++){
   float sign=side?1.f:-1.f;
   /* Bound-based placement: nearest mesh edge starts beyond dirt's outer edge.
      Original mesh pivot is preserved; only the instance translation changes. */
   /* Center each mesh by its true X bounding-box midpoint.
      Both cliff centers then lie at exactly +/- the same distance. */
   float centerX=.5f*(minx+maxx);
   /* Keep a safe gap while using user-controlled edge position only. */
   float desired=(1.f+slsc_cliffOut+slbm_edgeX[SLBM_DESERT]+drift);
   float halfWidth=.5f*(maxx-minx)*scale*slbm_edgeWidth[SLBM_DESERT];
   float minimum=halfWidth+slterrain_roadWidth*.35f;
   float x=sign*fmaxf(desired,minimum)-centerX*scale*slbm_edgeWidth[SLBM_DESERT];
   float rise=slsc_cliffHeight*slbm_objects*slbm_edgeHeight[SLBM_DESERT];
   float radius=.505f-miny*scale*rise*slbm_meshHeightScale[SLBM_DESERT][variant]-slsc_embed+slbm_edgeY[SLBM_DESERT]-slbm_edgeEmbed[SLBM_DESERT];
   /* The original Desert renderer scales both axes together; edge width requires
      a dedicated X multiplier in slsc_drawMesh while leaving interior scenery alone. */
   int copies=(int)ceilf(fminf(meshRate,5.f));
   for(int copy=0;copy<copies;copy++){
    float fraction=meshRate-(float)copy;
    if(fraction<=0.f||slsc_rand((unsigned)sector*457u+slterrain_generation[sector]*143u+(unsigned)copy*71u) > fminf(1.f,fraction))continue;
    /* Offset additional copies within the local sector, never change the
       primary pair's terrain identity or its base size. */
    float a=angle+(copy==0?0.f:(copy%2?1.f:-1.f)*((copy+1)/2)*slhemi_step()*.22f);
    slsc_drawMesh(variant,x,a,radius,scale,cr,cg,cb,slbm_edgeMirror[SLBM_DESERT]&&(slsc_rand((unsigned)sector*1537u+side*61u+slterrain_generation[sector]+copy*23u)>.5f),rise,slbm_edgeWidth[SLBM_DESERT],n);
   }
  }
 }
 /* Scenery only on the 32 primary (even) sectors, fixed until regeneration. */
 for(int v=0;v<slhemi_count();v++){
  int i=slhemi_slot(v);
  /* All 16-64 planes are eligible for scenery. */
  unsigned epoch=slterrain_generation[i];
  float angle=slhemi_angle(v);
  for(int type=0;type<3;type++){
   unsigned seed=(unsigned)(i*109+type*3109)+epoch*7919u;
   if(slsc_rand(seed)>slsc_chance[type]*slbm_objects)continue;
   float r=slsc_rand(seed+7),side=(slsc_rand(seed+11)>.5f)?1.f:-1.f;
   float edge=slterrain_bankMid(v);
   float x=side*(edge+.09f+(.73f-edge)*r);
   /* Sample the actual horizontal position rather than the random fraction:
      the radial sheets are sampled from road edge to outer edge. */
   /* Base radius follows the actual terrain sheet radial parameter. */
   int mesh=type==0?(slsc_rand(seed+19)>.5f?3:4):type==1?5:6;
   float meshRate=slbm_meshRate[SLBM_DESERT][mesh]*slbm_biomeDensity[SLBM_DESERT];
   if(meshRate<=0.f)continue;
    float size=slsc_size[type]*(.8f+.4f*slsc_rand(seed+23));
   size*=slbm_objects;
   /* Keep props at their terrain positions; no automatic distant convergence. */
   float sign=x<0.f?-1.f:1.f;
   float absx=fabsf(x);
   x=sign*fmaxf(absx,slterrain_bankMid(v)+.04f);
   float bank=slterrain_bankMid(v);
   float at=(fabsf(x)-bank)/fmaxf(.0001f,1.f-bank);
   float rad=slterrain_heightSample(i,side>0.f?1:0,at);
   /* Props inherit the exact primary terrain angular tint. */
   u32 tint=sl3dGradient(.5f*cosf(angle),.5f*sinf(angle));
   float cr=(tint&255)/255.f,cg=((tint>>8)&255)/255.f,cb=((tint>>16)&255)/255.f;
   /* Desert interior scenery must use the SAME foreground-skyline fade
      as other biomes, not the old solid sky swatch. */
   float age=(float)(osGetTime()-slterrain_birth[i])/1000.f;
   float reveal=slbm_smooth(slterrain_clamp(age/fmaxf(.15f,slbm_planeFadeSeconds),0.f,1.f));
   float fr,fg,fb;
   if(slterrain_reverseBirth[i])slterrain_darkColor(&fr,&fg,&fb);
   else if(slbm_bgEnabled[SLBM_DESERT])slnew_frontColor(&fr,&fg,&fb);
   else{slbm_rgbAt(4,&fr,&fg,&fb);fr/=255.f;fg/=255.f;fb/=255.f;}
   cr=slbm_lerp(fr,cr,reveal);cg=slbm_lerp(fg,cg,reveal);cb=slbm_lerp(fb,cb,reveal);
   bool mirror=slsc_rand(seed+31u)>.5f;
   /* Align mesh bottom to terrain surface, preserving authored horizontal pivot. */
   const SLScMesh *m=&slsc_meshes[mesh];
   float miny=1e9f;
   for(int j=0;j<m->count;j++){
    float yy=slsc_mesh_xyz[(m->first+j)*3+1];if(yy<miny)miny=yy;
   }
   /* Each mesh rate above 100% produces additional stable instances instead of
      being silently capped at one object per sector. */
   int copies=(int)ceilf(fminf(10.f,meshRate));
   for(int copy=0;copy<copies;copy++){
    float fraction=meshRate-(float)copy;
    if(fraction<=0.f||slsc_rand(seed+551u+(unsigned)copy*309u)>fminf(1.f,fraction))continue;
    float px=x,prad=rad;
    if(copy>0){
     float jitter=(slsc_rand(seed+701u+(unsigned)copy*31u)-.5f)*.55f;
     float bx=slterrain_bankMid(v);
     float signedX=x<0.f?-1.f:1.f;
     px=signedX*slterrain_clamp(fabsf(x)+jitter,bx+.045f,.96f);
     float pos=slterrain_clamp((fabsf(px)-bx)/fmaxf(.0001f,1.f-bx),0.f,1.f);
     prad=slterrain_heightSample(i,side>0.f?1:0,pos);
    }
    slsc_drawMesh(mesh,px,angle,prad-miny*size*slbm_meshHeightScale[SLBM_DESERT][mesh]-slsc_embed,size,cr,cg,cb,mirror,1.f,1.f,n);
   }
  }
 }
}
#include "sl_biome_meshes.h"
/* Shared front-layer color is used when scenery fades into the background. */
static void slnew_frontColor(float *r,float *g,float *b);
#include "sl_biome_render.h"
#include "sl_biome_background.h"
static int slgpu_count=0,slgpu_bgStart=0,slgpu_bgEnd=0,slgpu_cityEnd=0,slgpu_cloudStart=0,slgpu_cloudEnd=0;
/* GPU pass isolation for A/B testing. 15 is full-quality default.
   To test on device, rebuild with individual bits cleared:
   1=main scene, 2=background, 4=city, 8=clouds.
   Never disable a pass in a user-facing release build. */
#ifndef SLGPU_DIAG_PASS_MASK
#define SLGPU_DIAG_PASS_MASK 15
#endif
static int slgpu_eyeCalls=0,slgpu_drawCallsL=0,slgpu_drawCallsR=0;
static void slgpu_drawRange(int first,int count){
 if(count>0){C3D_DrawArrays(GPU_TRIANGLES,first,count);slgpu_eyeCalls++;}
}
/* CPU-side timings only. GPU completion is asynchronous and is NOT
   measured here; no framebuffer readbacks or synchronization introduced. */
static float slprof_simMs=0.f,slprof_fillMs=0.f,slprof_leftMs=0.f,slprof_rightMs=0.f;
/* FrameBegin SYNCDRAW can block waiting for GPU/3DS pipeline; this is a
   CPU-observed wait, not a hardware GPU execution timestamp. */
static float slprof_syncWaitMs=0.f,slprof_syncWaitSum=0.f;
static float slprof_frameEndMs=0.f,slprof_frameEndSum=0.f;
/* Breakdown of FILL: fixed mesh, terrain, legacy scenery, biome,
   background, city, clouds, and cache flush. CPU-only, averaged in ms. */
enum {SLPROF_FIXED,SLPROF_TERRAIN,SLPROF_SCENERY,SLPROF_BIOME,
      SLPROF_BG,SLPROF_CITY,SLPROF_CLOUD,SLPROF_FLUSH,SLPROF_FILL_PARTS};
static float slprof_partMs[SLPROF_FILL_PARTS]={0};
static float slprof_partSum[SLPROF_FILL_PARTS]={0};
static inline void slprof_part(int stage,u64 since){
 if(slsc_showFps)slprof_partSum[stage]+=(float)(osGetTime()-since);
}
static float slprof_simSum=0.f,slprof_fillSum=0.f,slprof_leftSum=0.f,slprof_rightSum=0.f;
static int slprof_frames=0,slprof_triangles=0;
static u64 slprof_start=0;
static void slprof_frameDone(void){
 if(!slsc_showFps){
  slprof_simSum=slprof_fillSum=slprof_leftSum=slprof_rightSum=0.f;
  slprof_syncWaitSum=slprof_frameEndSum=0.f;
  for(int i=0;i<SLPROF_FILL_PARTS;i++)slprof_partSum[i]=0.f;
  slprof_frames=0;slprof_start=0;return;
 }
 slprof_frames++;
 u64 now=osGetTime();
 if(!slprof_start)slprof_start=now;
 if(now-slprof_start>=1000 && slprof_frames>0){
  float inv=1.f/(float)slprof_frames;
  slprof_simMs=slprof_simSum*inv;slprof_fillMs=slprof_fillSum*inv;
  slprof_leftMs=slprof_leftSum*inv;slprof_rightMs=slprof_rightSum*inv;
  slprof_syncWaitMs=slprof_syncWaitSum*inv;slprof_frameEndMs=slprof_frameEndSum*inv;
  for(int i=0;i<SLPROF_FILL_PARTS;i++){
   slprof_partMs[i]=slprof_partSum[i]*inv;slprof_partSum[i]=0.f;
  }
  slprof_simSum=slprof_fillSum=slprof_leftSum=slprof_rightSum=0.f;
  slprof_syncWaitSum=slprof_frameEndSum=0.f;
  slprof_frames=0;slprof_start=now;
 }
}

static void slgpuClose(void){
 if(slgpu_vtx){linearFree(slgpu_vtx);slgpu_vtx=NULL;}
 if(slgpu_programReady){shaderProgramFree(&slgpu_program);slgpu_programReady=false;}
 slgpu_ready=false;slgpu_count=0;
 free(slbm_meshFloat);slbm_meshFloat=NULL;
 if(slgpu_dvlb){DVLB_Free(slgpu_dvlb);slgpu_dvlb=NULL;}
}
static bool slgpuInit(void){
 if(slgpu_ready)return true;
 slgpu_dvlb=DVLB_ParseFile((u32*)splash_gpu_vsh_shbin,splash_gpu_vsh_shbin_size);
 if(!slgpu_dvlb)return false;
 shaderProgramInit(&slgpu_program);slgpu_programReady=true;
 shaderProgramSetVsh(&slgpu_program,&slgpu_dvlb->DVLE[0]);
 slgpu_projLoc=shaderInstanceGetUniformLocation(slgpu_program.vertexShader,"projection");
 if(slgpu_projLoc<0){slgpuClose();return false;}
 slgpu_vtx=(SLGpuVertex*)linearAlloc(sizeof(SLGpuVertex)*((sizeof(sl3d_xyz)/sizeof(sl3d_xyz[0])/9)*3+SL_TERRAIN_MAX_VERTS+SL_SCENERY_MAX_VERTS));
 if(!slgpu_vtx){slgpuClose();return false;}
 slgpu_ready=true;
 slbm_initMeshFloat();
 return true;
}
static void slgpuColor(int group,const char *name,float y,float z,float *r,float *g,float *b){
 u32 c=group==0?C2D_Color32(255,255,255,255):group==1?C2D_Color32(210,40,27,255):C2D_Color32(209,72,24,255);
 if(!strncmp(name,"Cylinder",8)){
  u32 grad=sl3dGradient(y,z);
  float blend=slterrain_cylinderBlend;
  float br,bg,bbv;slbm_rgbAt(0,&br,&bg,&bbv);
  int rr=(int)((grad&255)*(1.f-blend)+br*blend);
  int gg=(int)(((grad>>8)&255)*(1.f-blend)+bg*blend);
  int bb=(int)(((grad>>16)&255)*(1.f-blend)+bbv*blend);
  c=C2D_Color32(rr,gg,bb,255);
 }
 if(!strncmp(name,"Plane_",6))c=sl3dGradient(y,z);
 *r=(float)(c&255)/255.f;*g=(float)((c>>8)&255)/255.f;*b=(float)((c>>16)&255)/255.f;
}
static void slgpuFill(void){
 int n=0;
 u64 phaseStart=slsc_showFps?osGetTime():0;
 sl3d_cacheGroup2();
 const float spinCos=cosf(sl3d_spin),spinSin=sinf(sl3d_spin);
 const float terrainWidth=slterrain_shapeWidth();
 for(int m=0;m<SL3D_MESH_COUNT;m++){
  const SLMesh *mesh=&sl3d_meshes[m];
  if(mesh->group==3 || !strncmp(mesh->name,"Plane_",6))continue;
  const bool cylinder=mesh->group==2&&!strncmp(mesh->name,"Cylinder",8);
  for(int j=0;j<mesh->triangles;j++){
   int t=mesh->first+j;
    for(int v=0;v<3;v++){
    int at=t*9+v*3;
    float x=sl3d_xyz[at]*.0001f,y=sl3d_xyz[at+1]*.0001f,z=sl3d_xyz[at+2]*.0001f;
    float r,g,b;slgpuColor(mesh->group,mesh->name,y,z,&r,&g,&b);
    if(cylinder)x*=terrainWidth;
    if(mesh->group==2){float yy=y*spinCos-z*spinSin;z=y*spinSin+z*spinCos;y=yy;}
    if(mesh->group==2)sl3d_transformFast2(&x,&y,&z);
    else sl3dTransform(mesh->group,&x,&y,&z);
    /* Camera faces -Z; keep the original experimental camera framing. */
    slgpu_vtx[n++]=(SLGpuVertex){(slgpu_diag_mode==1 || slgpu_diag_mode==3)?-x:x,y-.55f,-z-2.9f,r,g,b,1.f};
   }
  }
 }
 slprof_part(SLPROF_FIXED,phaseStart);
 phaseStart=slsc_showFps?osGetTime():0;
 slterrain_append(&n);
 slprof_part(SLPROF_TERRAIN,phaseStart);
 phaseStart=slsc_showFps?osGetTime():0;
 slsc_append(&n);
 slprof_part(SLPROF_SCENERY,phaseStart);
 phaseStart=slsc_showFps?osGetTime():0;
 slbm_showProfile=slsc_showFps;
 slbm_renderAll(&n);
 slprof_part(SLPROF_BIOME,phaseStart);
 phaseStart=slsc_showFps?osGetTime():0;
 slgpu_bgStart=n;
 /* Guard the biome index before the background renderer indexes per-biome arrays. */
 if(slbm_current>=0 && slbm_current<SLBM_COUNT) {
  slnew_background(&n);
 }
 slgpu_bgEnd=n;
 slprof_part(SLPROF_BG,phaseStart);
 phaseStart=slsc_showFps?osGetTime():0;
 slnew_city(&n);
 slgpu_cityEnd=n;
 slprof_part(SLPROF_CITY,phaseStart);
 phaseStart=slsc_showFps?osGetTime():0;
 slgpu_cloudStart=n;
 slnew_frameVerts=0;
 slnew_clouds(&n);
 slgpu_cloudEnd=n;
 slprof_part(SLPROF_CLOUD,phaseStart);
 phaseStart=slsc_showFps?osGetTime():0;
 slgpu_count=n;
 slprof_triangles=n/3;
 GSPGPU_FlushDataCache(slgpu_vtx,n*sizeof(SLGpuVertex));
 slprof_part(SLPROF_FLUSH,phaseStart);
}
static void slgpuDraw(bool right){
 if(!slgpu_ready)return;
 C3D_RenderTarget *target=right?topRightTarget:topTarget;
 slgpu_eyeCalls=0;
 C3D_FrameDrawOn(target);
 /* Scissor only the expensive 3D scene; never clip 2D border/logo/UI.
    Turning FRAME off returns the full 400x240 scene immediately. */
 if(slpng_showFrame && slpng_offscreenClip && slsocial_frameZoom<=1.001f)
  C3D_SetScissor(GPU_SCISSOR_NORMAL,SLPNG_SCISSOR_GPU_LEFT,SLPNG_SCISSOR_GPU_TOP,
                 SLPNG_SCISSOR_GPU_RIGHT,SLPNG_SCISSOR_GPU_BOTTOM);
 else C3D_SetScissor(GPU_SCISSOR_DISABLE,0,0,0,0);
 C3D_DepthTest(true,GPU_GEQUAL,GPU_WRITE_ALL);
 C3D_AlphaBlend(GPU_BLEND_ADD,GPU_BLEND_ADD,GPU_ONE,GPU_ZERO,GPU_ONE,GPU_ZERO);
 C3D_CullFace(GPU_CULL_NONE);
 C3D_BindProgram(&slgpu_program);
 C3D_Mtx proj;
 float fov=2.f*atanf(tanf(C3D_AngleFromDegrees(55.0f)*.5f)/slsocial_frameZoom);
 Mtx_PerspTilt(&proj,fov,C3D_AspectRatioTop,0.1f,30.f,false);
 /* Separate projection centers provide stereo parallax. */
 if(slgpu_diag_mode==1 || slgpu_diag_mode==3)
  proj.r[1].w+=(right?1.f:-1.f)*osGet3DSliderState()*slsocial_flatten*(0.025f*slpng_depthStrength+slpng_stereoPosition);
 else
  proj.r[0].w+=(right?-1.f:1.f)*osGet3DSliderState()*slsocial_flatten*(0.025f*slpng_depthStrength+slpng_stereoPosition);
 C3D_FVUnifMtx4x4(GPU_VERTEX_SHADER,slgpu_projLoc,&proj);
 C3D_AttrInfo *attr=C3D_GetAttrInfo();
 AttrInfo_Init(attr);
 AttrInfo_AddLoader(attr,0,GPU_FLOAT,3);
 AttrInfo_AddLoader(attr,1,GPU_FLOAT,4);
 C3D_BufInfo *buf=C3D_GetBufInfo();
 BufInfo_Init(buf);
 BufInfo_Add(buf,slgpu_vtx,sizeof(SLGpuVertex),2,0x10);
 C3D_TexEnv *env=C3D_GetTexEnv(0);
 C3D_TexEnvInit(env);
 C3D_TexEnvSrc(env,C3D_Both,GPU_PRIMARY_COLOR,GPU_PRIMARY_COLOR,GPU_PRIMARY_COLOR);
 C3D_TexEnvFunc(env,C3D_Both,GPU_REPLACE);
 /* Preserve the existing projection for foreground and City meshes.
    Change ONLY the eye-dependent projection center for the background
    segment. This changes disparity without changing size, world-space
    position, horizon height, or perspective distance. */
 if((SLGPU_DIAG_PASS_MASK&1) && slgpu_bgStart>0)slgpu_drawRange(0,slgpu_bgStart);
 if((SLGPU_DIAG_PASS_MASK&2) && slgpu_bgEnd>slgpu_bgStart){
  int drawn=slgpu_bgStart;
  for(int layer=0;layer<slnew_depthCount;layer++){
   int first=slnew_depthStart[layer],last=slnew_depthEnd[layer];
   if(first<drawn||last>slgpu_bgEnd)continue;
   if(first>drawn)slgpu_drawRange(drawn,first-drawn);
   C3D_Mtx bgProj=proj;
   float disparity=slbm_backgroundDepth*slnew_depthWeight[layer]*osGet3DSliderState()*slsocial_flatten;
   if(disparity!=0.f){
    if(slgpu_diag_mode==1||slgpu_diag_mode==3)
     bgProj.r[1].w+=(right?1.f:-1.f)*disparity;
    else bgProj.r[0].w+=(right?-1.f:1.f)*disparity;
    C3D_FVUnifMtx4x4(GPU_VERTEX_SHADER,slgpu_projLoc,&bgProj);
   }
   bool celestialPass=(first==slnew_celestialFirst && last==slnew_celestialLast);
   if(celestialPass){
    C3D_AlphaBlend(GPU_BLEND_ADD,GPU_BLEND_ADD,GPU_SRC_ALPHA,GPU_ONE_MINUS_SRC_ALPHA,GPU_ONE,GPU_ONE_MINUS_SRC_ALPHA);
    C3D_DepthTest(true,GPU_GEQUAL,GPU_WRITE_COLOR);
   }
   slgpu_drawRange(first,last-first);
   if(celestialPass){
    C3D_AlphaBlend(GPU_BLEND_ADD,GPU_BLEND_ADD,GPU_ONE,GPU_ZERO,GPU_ONE,GPU_ZERO);
    C3D_DepthTest(true,GPU_GEQUAL,GPU_WRITE_ALL);
   }
   if(disparity!=0.f)C3D_FVUnifMtx4x4(GPU_VERTEX_SHADER,slgpu_projLoc,&proj);
   drawn=last;
  }
  if(drawn<slgpu_bgEnd)slgpu_drawRange(drawn,slgpu_bgEnd-drawn);
 }
 if((SLGPU_DIAG_PASS_MASK&4) && slgpu_cityEnd>slgpu_bgEnd)
  slgpu_drawRange(slgpu_bgEnd,slgpu_cityEnd-slgpu_bgEnd);
 if((SLGPU_DIAG_PASS_MASK&8) && slgpu_cloudEnd>slgpu_cloudStart){
  /* Source alpha is real: 0..50%, including the complete exit fade.
     Do not write depth for translucent clouds so they cannot punch holes
     into the skyline, roads or buildings behind them. */
  C3D_AlphaBlend(GPU_BLEND_ADD,GPU_BLEND_ADD,GPU_SRC_ALPHA,GPU_ONE_MINUS_SRC_ALPHA,GPU_ONE,GPU_ONE_MINUS_SRC_ALPHA);
  C3D_DepthTest(true,GPU_GEQUAL,GPU_WRITE_COLOR);
  C3D_Mtx cloudProj=proj;
  float offset=slbm_backgroundDepth*osGet3DSliderState()*slsocial_flatten;
  if(offset!=0.f){
   if(slgpu_diag_mode==1 || slgpu_diag_mode==3)
    cloudProj.r[1].w+=(right?1.f:-1.f)*offset;
   else cloudProj.r[0].w+=(right?-1.f:1.f)*offset;
   C3D_FVUnifMtx4x4(GPU_VERTEX_SHADER,slgpu_projLoc,&cloudProj);
  }
  slgpu_drawRange(slgpu_cloudStart,slgpu_cloudEnd-slgpu_cloudStart);
  C3D_AlphaBlend(GPU_BLEND_ADD,GPU_BLEND_ADD,GPU_SRC_ALPHA,GPU_ONE_MINUS_SRC_ALPHA,GPU_ONE,GPU_ONE_MINUS_SRC_ALPHA);
  C3D_DepthTest(true,GPU_GEQUAL,GPU_WRITE_ALL);
 }
 /* Restore full-screen clipping BEFORE the logo and authored border art.
    Scissor restricts GPU rasterization; vertex generation still runs. */
 if(!right)slgpu_drawCallsL=slgpu_eyeCalls;else slgpu_drawCallsR=slgpu_eyeCalls;
 C3D_SetScissor(GPU_SCISSOR_DISABLE,0,0,0,0);
 /* IMPORTANT: leave Citro3D in Citro2D-compatible alpha-blend mode.
    Otherwise font glyph transparency becomes opaque boxes, and transparent
    gallery controls/sprites lose their appearance after the splash pass. */
 C3D_AlphaBlend(GPU_BLEND_ADD,GPU_BLEND_ADD,GPU_SRC_ALPHA,GPU_ONE_MINUS_SRC_ALPHA,GPU_ONE,GPU_ONE_MINUS_SRC_ALPHA);
}
static void sl3dDraw(bool right){
 if(!sl3d_paused && !right){float step=.0025f*sl3d_scrub;if(step<0&&slterrain_ready&&slhemi_cycle==0)step=fmaxf(step,-slhemi_phase);sl3d_spin+=step;if(sl3d_spin>6.2831853f)sl3d_spin-=6.2831853f;if(sl3d_spin<0)sl3d_spin+=6.2831853f;sl3d_frames++;}
 if(!slgpu_ready && !slgpuInit())return;
 u64 start=osGetTime();
 if(!right){
  SLBENCH_CALL(slterrain_update,slterrain_update());
  u64 prepared=osGetTime();
  slprof_simSum+=(float)(prepared-start);
  SLBENCH_CALL(slgpuFill,slgpuFill());
  u64 filled=osGetTime();
  slprof_fillSum+=(float)(filled-prepared);
  start=filled;
 }
 SLBENCH_CALL(slgpuDraw,slgpuDraw(right));
 if(!right)slprof_leftSum+=(float)(osGetTime()-start);
 else slprof_rightSum+=(float)(osGetTime()-start);
 if(!right)sl3d_last_drawn=slgpu_count/3;
}
static const char *slsc_settingNames[]={"OBJECTS","CLIFFS","DETAIL","ROCK RATE","SHRUB RATE","CACTUS RATE","ROCK SCALE","SHRUB SCALE","CACTUS SCALE","CLIFF SCALE","LEGACY (UNUSED)","32 PLANE 6X","CLIFF RED BLEND","CLIFF OFFSET","SHOW FPS","CLIFF HEIGHT","CLIFF3 SIZE","GROUND EMBED","LEGACY SHADE","CLIFF COVERAGE","RETIRED","RETIRED","QUARTER ARC","PLANE COUNT","RETIRED","RETIRED","RETIRED","CLIFF 2 SIZE"};
static void sl3dBottom(void){
 if(slterrain_menu && slsc_page==8){
  const u32 ink=C2D_Color32(38,53,68,255),white=C2D_Color32(255,255,255,255);
  C2D_DrawRectSolid(0,0,.5f,320,240,C2D_Color32(239,235,214,255));
  C2D_DrawRectSolid(8,8,.5f,304,27,ink);
  printTextZ("SPLASH PNG + STEREO / GLOBAL",12,14,.85f,.34f,white);
  char line[120];
  for(int i=0;i<10;i++){
   switch(i){
    case 0:snprintf(line,sizeof(line),"LOGO: %s",slpng_showLogo?"ON":"OFF");break;
    case 1:snprintf(line,sizeof(line),"FRAME: %s",slpng_showFrame?"ON":"OFF");break;
    case 2:snprintf(line,sizeof(line),"LOGO POP: %.2f PX",slpng_logoDepth);break;
    case 3:snprintf(line,sizeof(line),"LOGO SIZE: %.0f%%",slpng_logoScale*100.f);break;
    case 4:snprintf(line,sizeof(line),"LOGO X: %.0f",slpng_logoX);break;
    case 5:snprintf(line,sizeof(line),"LOGO Y: %.0f",slpng_logoY);break;
    case 6:snprintf(line,sizeof(line),"COLOR FADE: %.2f S",slpng_logoFadeSeconds);break;
    case 7:snprintf(line,sizeof(line),"SCENE STEREO SHIFT: %.3f",slpng_stereoPosition);break;
    case 8:snprintf(line,sizeof(line),"SCENE DEPTH: %.0f%%",slpng_depthStrength*100.f);break;
    default:snprintf(line,sizeof(line),"OFFSCREEN CLIP: %s",slpng_offscreenClip?"ON":"OFF");break;
   }
   char selected[128];snprintf(selected,sizeof(selected),"%c %s",i==slpng_selected?'>':' ',line);
   printTextZ(selected,12,39+i*17,.85f,.33f,ink);
  }
  printTextZ("Y SAVE / X NEXT / SELECT CLOSE",10,215,.85f,.30f,ink);
  return;
 }

 if(slterrain_menu && slsc_page==1){
  const u32 ink=C2D_Color32(38,53,68,255);
  C2D_DrawRectSolid(0,0,.5f,320,240,C2D_Color32(239,235,214,255));
  C2D_DrawRectSolid(8,8,.5f,304,24,ink);
  printTextZ("SCENERY GLOBAL  /  X NEXT",12,14,.85f,.36f,C2D_Color32(255,255,255,255));
  float vals[]={slsc_enabled?1.f:0.f,slsc_cliffs?1.f:0.f,(float)slsc_detail,slsc_chance[0]*100.f,slsc_chance[1]*100.f,slsc_chance[2]*100.f,slsc_size[0]*100.f,slsc_size[1]*100.f,slsc_size[2]*100.f,slsc_size[3]*100.f,slsc_winding*100.f,slsc_mode32?1.f:0.f,slsc_cliffRed*100.f,slsc_cliffOut*100.f,slsc_showFps?1.f:0.f,slsc_cliffHeight*100.f,slsc_cliff3Size*100.f,slsc_embed*100.f,slsc_letterShade*100.f,slsc_cliffCoverage*100.f,slsc_showLogo?1.f:0.f,slsc_showLetters?1.f:0.f,slsc_quarterArc?1.f:0.f,(float)slhemi_count(),slsc_distantBoost*100.f,slsc_convergence*100.f,slsc_horizonOpening*100.f,slsc_cliff2Size*100.f};
  char line[100];
  int total=(int)(sizeof(slsc_globalItems)/sizeof(slsc_globalItems[0]));
  int first=slsc_selected-5;if(first<0)first=0;if(first>total-11)first=total>11?total-11:0;
  for(int k=first;k<first+11&&k<total;k++){
   int i=slsc_globalItems[k];
   if(i==0||i==11||i==14||i==20||i==21||i==22)snprintf(line,sizeof(line),"%c %s: %s",k==slsc_selected?'>':' ',slsc_settingNames[i],vals[i]>0.f?"ON":"OFF");
   else if(i==23)snprintf(line,sizeof(line),"%c %s: %.0f",k==slsc_selected?'>':' ',slsc_settingNames[i],vals[i]);
   else if(i==2)snprintf(line,sizeof(line),"%c %s: %.0fx",k==slsc_selected?'>':' ',slsc_settingNames[i],vals[i]);
   else snprintf(line,sizeof(line),"%c %s: %.0f%%",k==slsc_selected?'>':' ',slsc_settingNames[i],vals[i]);
   printTextZ(line,12,35+(k-first)*16,.85f,.34f,ink);
  }
  printTextZ("DESERT CONTROLS: X THROUGH TO DESERT",10,216,.85f,.28f,ink);
  return;
 }
 if(slterrain_menu && (slsc_page>=14 && slsc_page<=18)){
  const u32 ink=C2D_Color32(38,53,68,255),white=C2D_Color32(255,255,255,255);
  C2D_DrawRectSolid(0,0,.5f,320,240,C2D_Color32(239,235,214,255));
  C2D_DrawRectSolid(8,8,.5f,304,27,ink);
  char title[90],line[128];int b=slbm_current;
  const char *section=slsc_page==14?"CYLINDER SHAPE":slsc_page==15?"RISING BACKGROUND":
   slsc_page==16?"CITY CONTROLS":slsc_page==17?"ATMOSPHERE / DEPTH":"SUN / MOON";
  snprintf(title,sizeof(title),"%s / %s",section,slbm_names[b]);
  printTextZ(title,12,14,.85f,.35f,white);
  int selected=slsc_page==14?slbm_shapePageSelected:slsc_page==15?slbm_bgPageSelected:
   slsc_page==16?slbm_cityPageSelected:slsc_page==17?slbm_v350Selected:slbm_celestialSelected;
  int count=slsc_page==14?3:slsc_page==15?10:slsc_page==16?2:slsc_page==17?2:6;
  int first=selected-7;if(first<0)first=0;if(first>count-9)first=count>9?count-9:0;
  for(int i=first;i<count&&i<first+10;i++){
   if(slsc_page==14){
    if(i==0)snprintf(line,sizeof(line),"CYLINDER WIDTH: %.0f%%",slbm_cylinderWidth[b]*100.f);
    else if(i==1)snprintf(line,sizeof(line),"OUTER FALLOFF: %.0f%%",slbm_outerFalloff[b]*100.f);
    else snprintf(line,sizeof(line),"EDGE MARGIN: %.2f",slbm_edgeMargin[b]);
   }else if(slsc_page==15){
    int j=slbm_bgLayerSelected;
    switch(i){
     case 0:snprintf(line,sizeof(line),"BACKGROUND: %s",slbm_bgEnabled[b]?"ON":"OFF");break;
     case 1:snprintf(line,sizeof(line),"BG GENERAL SCALE: %.0f%%",slbm_bgScale[b]*100.f);break;
     case 2:snprintf(line,sizeof(line),"BG Y SHIFT: %+.2f",slbm_bgShift[b]);break;
     case 3:snprintf(line,sizeof(line),"EDIT LAYER: %d",j+1);break;
     case 4:snprintf(line,sizeof(line),"LAYER %d WIDTH: %.0f%%",j+1,slbm_bgLayerWidth[b][j]*100.f);break;
     case 5:snprintf(line,sizeof(line),"LAYER %d HEIGHT: %.0f%%",j+1,slbm_bgLayerHeight[b][j]*100.f);break;
     case 6:snprintf(line,sizeof(line),"CLOUDS: %s",slbm_cloudEnabled[b]?"ON":"OFF");break;
     case 7:snprintf(line,sizeof(line),"CLOUD HEIGHT: %.2f",slbm_cloudHeight[b]);break;
     case 8:snprintf(line,sizeof(line),"CLOUD HEIGHT JITTER: %.2f",slbm_cloudHeightRandom[b]);break;
     default:snprintf(line,sizeof(line),"CLOUD SCALE (GLOBAL): %.0f%%",slbm_globalCloudScale*100.f);break;
    }
   }else if(slsc_page==16){
    if(i==0)snprintf(line,sizeof(line),"INTERSECTION CHANCE: %.0f%%",slbm_cityCrossChance[b]*100.f);
    else if(i==1)snprintf(line,sizeof(line),"BUILDING DENSITY: %.0f%%",slbm_cityDensity[b]*100.f);
    
   }else if(slsc_page==17){
    if(i==0)snprintf(line,sizeof(line),"CLOUD COUNT: %d / 10",slbm_cloudCount[b]);
    else snprintf(line,sizeof(line),"BACKGROUND STEREO: %+.3f",slbm_backgroundDepth);
   }else{
    static const char *modes[]={"NONE","SUN","MOON","CLOCK"};
    if(i==0)snprintf(line,sizeof(line),"CELESTIAL: %s",modes[slbm_celestialChoice[b]]);
    else if(i==1){
     if(slbm_previewHour<0)snprintf(line,sizeof(line),"PREVIEW HOUR: REAL CLOCK");
     else snprintf(line,sizeof(line),"PREVIEW HOUR: %02d:00",slbm_previewHour);
    }else if(i==2)snprintf(line,sizeof(line),"BOTTOM / HORIZON Y: %+.2f",slbm_celestialBottom[b]);
    else if(i==3)snprintf(line,sizeof(line),"TOP / APEX Y: %+.2f",slbm_celestialTop[b]);
    else if(i==4)snprintf(line,sizeof(line),"SUN/MOON SCALE GLOBAL: %.0f%%",slbm_globalSunMoonScale*100.f);
    else snprintf(line,sizeof(line),"CELESTIAL SKIP CHANCE: %.0f%%",slbm_celestialSkip[b]*100.f);
   }
   char fmt[144];snprintf(fmt,sizeof(fmt),"%c[B] %s",selected==i?'>':' ',line);
   printTextZ(fmt,11,44+(i-first)*19,.85f,.33f,ink);
  }
  printTextZ("D-PAD ADJUST / Y SAVE / X NEXT",10,216,.85f,.29f,ink);return;
 }
 if(slterrain_menu && (slsc_page==11||slsc_page==12||slsc_page==13)){
  const u32 ink=C2D_Color32(38,53,68,255),white=C2D_Color32(255,255,255,255);
  C2D_DrawRectSolid(0,0,.5f,320,240,C2D_Color32(239,235,214,255));
  C2D_DrawRectSolid(8,8,.5f,304,25,ink);
  int b=slbm_current;char line[144];
  const char *title=slsc_page==11?"PARTICLE SIZE / PER BIOME":slsc_page==12?"ROAD STYLE / PER BIOME":"TUMBLEWEED / DESERT";
  printTextZ(title,12,15,.85f,.35f,white);
  int total=slsc_page==11?9:slsc_page==12?4:2;
  int chosen=slsc_page==11?slbm_effectSelected:slsc_page==12?slbm_roadSelected:slbm_eventSelected;
  for(int i=0;i<total;i++){
   if(slsc_page==11){
    float v=i<6?slbm_weatherScale[b][i]:i==6?slbm_fishBiomeScale[b]:i==7?slbm_jellyBiomeScale[b]:slbm_fishBiomeDensity[b];
    snprintf(line,sizeof(line),"%c [B] %s: %.0f%%",chosen==i?'>':' ',i<6?slbm_weatherNames[i]:i==6?"FISH SIZE":i==7?"JELLYFISH SIZE":"FISH DENSITY",v*100.f);
   }else if(slsc_page==12){
    if(i==0)snprintf(line,sizeof(line),"%c [B] ROAD: %s",chosen==i?'>':' ',slbm_roadStyle[b]?"DIRT":"PAVED + LINES");
    else snprintf(line,sizeof(line),"%c [B] %s: %.3f",chosen==i?'>':' ',i==1?"LINE WIDTH":i==2?"DASH LENGTH":"GAP LENGTH",i==1?slbm_roadLineWidth[b]:i==2?slbm_roadDash[b]:slbm_roadGap[b]);
   }else{
    if(i==0)snprintf(line,sizeof(line),"%c [DESERT] TUMBLE CHANCE: %.0f%%",chosen==i?'>':' ',slbm_tumbleChance[SLBM_DESERT]*100.f);
    else snprintf(line,sizeof(line),"%c [DESERT] TEST TUMBLE: PRESS A",chosen==i?'>':' ');
   }
   printTextZ(line,10,41+i*19,.85f,.32f,ink);
  }
  printTextZ("D-PAD ADJUST / A TEST / Y SAVE / X NEXT",10,217,.85f,.28f,ink);
  return;
 }
 if(slterrain_menu && slsc_page==9){
  const u32 ink=C2D_Color32(38,53,68,255);
  C2D_DrawRectSolid(0,0,.5f,320,240,C2D_Color32(239,235,214,255));
  C2D_DrawRectSolid(8,8,.5f,304,25,ink);
  printTextZ("WEATHER EMITTERS / PER BIOME",12,15,.85f,.35f,C2D_Color32(255,255,255,255));
  int first=slbm_emitterSelected-5;if(first<0)first=0;if(first>11)first=11;
  for(int i=first;i<first+11&&i<22;i++){
   char line[128];int b=slbm_current;
   if(i<18){int k=i/3,mode=i%3;
    if(mode==0)snprintf(line,sizeof(line),"%s SPAWN X: %d",slbm_weatherNames[k],slbm_spawnCount[b][k]);
    else if(mode==1)snprintf(line,sizeof(line),"%s EVERY: %.2f S",slbm_weatherNames[k],slbm_spawnEvery[b][k]);
    else snprintf(line,sizeof(line),"%s LIFE: %.2f S",slbm_weatherNames[k],slbm_lifeSeconds[b][k]);
   }else if(i==18)snprintf(line,sizeof(line),"FISH SIZE: %.0f%%",slbm_fishSize*100.f);
   else if(i==19)snprintf(line,sizeof(line),"FISH DENSITY: %.0f%%",slbm_fishDensity*100.f);
   else if(i==20)snprintf(line,sizeof(line),"SHOW SPAWN BOX: %s",slbm_wireBox?"ON":"OFF");
   else snprintf(line,sizeof(line),"PLANE FADE: %.2f SEC",slbm_planeFadeSeconds);
   char display[150];snprintf(display,sizeof(display),"%c[%c] %s",i==slbm_emitterSelected?'>':' ',i==20||i==18||i==19||i==21?'G':'B',line);
   printTextZ(display,10,36+(i-first)*16,.85f,.29f,ink);
  }
  printTextZ("HOLD D-PAD / Y SAVE / X NEXT",10,218,.85f,.29f,ink);
  return;
 }
 if(slterrain_menu && slsc_page==10){
  const u32 ink=C2D_Color32(38,53,68,255),white=C2D_Color32(255,255,255,255);
  C2D_DrawRectSolid(0,0,.5f,320,240,C2D_Color32(239,235,214,255));
  C2D_DrawRectSolid(8,8,.5f,304,25,ink);
  char line[128];int b=slbm_current;
  snprintf(line,sizeof(line),"EDGE SCENERY / %s",slbm_names[b]);
  printTextZ(line,12,14,.85f,.35f,white);
  const char *names[]={"ENABLED","WIDTH","HEIGHT","X OFFSET","Y OFFSET","EMBED","COVERAGE","RANDOM MIRROR"};
  for(int i=0;i<8;i++){
   char value[48];
   if(i==0)snprintf(value,sizeof(value),"%s",slbm_edgeEnabled[b]?"ON":"OFF");
   else if(i==1)snprintf(value,sizeof(value),"%.0f%%",slbm_edgeWidth[b]*100.f);
   else if(i==2)snprintf(value,sizeof(value),"%.0f%%",slbm_edgeHeight[b]*100.f);
   else if(i==3)snprintf(value,sizeof(value),"%+.2f",slbm_edgeX[b]);
   else if(i==4)snprintf(value,sizeof(value),"%+.2f",slbm_edgeY[b]);
   else if(i==5)snprintf(value,sizeof(value),"%+.2f",slbm_edgeEmbed[b]);
   else if(i==6)snprintf(value,sizeof(value),"%.0f%%",slbm_edgeCoverage[b]*100.f);
   else snprintf(value,sizeof(value),"%s",slbm_edgeMirror[b]?"ON":"OFF");
   snprintf(line,sizeof(line),"%c[B] %s: %s",slbm_edgeSelected==i?'>':' ',names[i],value);
   printTextZ(line,11,35+i*18,.85f,.33f,ink);
  }
  printTextZ("INTERIOR MESHES UNAFFECTED",10,202,.85f,.30f,ink);
  printTextZ("HOLD D-PAD / Y SAVE / X NEXT",10,218,.85f,.29f,ink);
  return;
 }
 if(slterrain_menu && slsc_page>=5){
  const u32 ink=C2D_Color32(38,53,68,255),white=C2D_Color32(255,255,255,255);
  C2D_DrawRectSolid(0,0,.5f,320,240,C2D_Color32(239,235,214,255));
  C2D_DrawRectSolid(8,8,.5f,304,27,ink);
  char title[80],line[112];int b=slbm_current;
  snprintf(title,sizeof(title),"%s / %s",slsc_page==5?"MESH EDIT":slsc_page==6?"BIOME PLACEMENT":"DESERT CLIFFS",slbm_names[b]);
  printTextZ(title,12,14,.85f,.36f,white);
  if(slsc_page==5){
   int id=slbm_meshEditorMesh;
   if(b==SLBM_DESERT&&(id<0||id>6))id=6;
   const char *labels[]={"SELECT MESH","SPAWN DENSITY","WIDTH","HEIGHT","EMBED","HORIZONTAL OFFSET"};
   for(int i=0;i<6;i++){
    if(i==0){
     static const char *desertMeshNames[7]={"Cliff 1","Cliff 2","Cliff 3","Rock 1","Rock 2","Shrub","Cactus"};
     const char *name=b==SLBM_DESERT?desertMeshNames[id<7?id:6]:
      ((b==SLBM_CITY||b==SLBM_CITY2)&&id>=SLBM_MESH_COUNT?
        slbm_cityMeshNames[(id-SLBM_MESH_COUNT)%SLNEW_CITY_EDIT_COUNT]:slbm_meshNames[id<SLBM_MESH_COUNT?id:0]);
     snprintf(line,sizeof(line),"%c %d: %.31s",slbm_meshEditorSelected==i?'>':' ',id,name);
    }
    else if(i<=3){
     bool city=(b==SLBM_CITY||b==SLBM_CITY2)&&id>=SLBM_MESH_COUNT;
     int ix=id-SLBM_MESH_COUNT;
     float v=city?(i==1?slbm_cityMeshRate[b][ix]:i==2?slbm_cityMeshWidth[b][ix]:slbm_cityMeshHeight[b][ix]):
      (i==1?slbm_meshRate[b][id]:i==2?slbm_meshWidthScale[b][id]:slbm_meshHeightScale[b][id]);
     snprintf(line,sizeof(line),"%c %s: %.0f%%",slbm_meshEditorSelected==i?'>':' ',labels[i],v*100.f);
    }else{
     bool city=(b==SLBM_CITY||b==SLBM_CITY2)&&id>=SLBM_MESH_COUNT;
     int ix=id-SLBM_MESH_COUNT;
     float v=city?(i==4?slbm_cityMeshEmbed[b][ix]:slbm_cityMeshOffset[b][ix]):
      (i==4?slbm_meshEmbed[b][id]:slbm_meshOffset[b][id]);
     snprintf(line,sizeof(line),"%c %s: %+.2f",slbm_meshEditorSelected==i?'>':' ',labels[i],v);
    }
    printTextZ(line,12,44+i*24,.85f,.36f,ink);
   }
  }else if(slsc_page==6){
   snprintf(line,sizeof(line),"%c BIOME DENSITY: %.0f%%",slbm_biomeEditorSelected==0?'>':' ',slbm_biomeDensity[b]*100.f);printTextZ(line,12,48,.85f,.36f,ink);
   snprintf(line,sizeof(line),"%c CLIFF OFFSET: %.0f%%",slbm_biomeEditorSelected==1?'>':' ',slbm_biomeCliffOffset[b]*100.f);printTextZ(line,12,72,.85f,.36f,ink);
   snprintf(line,sizeof(line),"%c SCENERY EMBED: %+.2f",slbm_biomeEditorSelected==2?'>':' ',slbm_biomeEmbed[b]);printTextZ(line,12,96,.85f,.36f,ink);
   snprintf(line,sizeof(line),"%c CENTER EDGE MATCH: %s",slbm_biomeEditorSelected==3?'>':' ',slbm_centerMatch[b]?"ON":"OFF");printTextZ(line,12,120,.85f,.36f,ink);
   snprintf(line,sizeof(line),"%c RIVERBANK FOLLOW: %s",slbm_biomeEditorSelected==4?'>':' ',slbm_bankFollow[b]?"ON":"OFF");printTextZ(line,12,144,.85f,.36f,ink);
   snprintf(line,sizeof(line),"%c PLANE COUNT: %d",slbm_biomeEditorSelected==5?'>':' ',slbm_planeCount[b]);printTextZ(line,12,168,.85f,.36f,ink);
  }else{
   if(b!=SLBM_DESERT){printTextZ("SELECT DESERT ON BIOME PAGE",12,55,.85f,.37f,ink);return;}
   float vals[]={slsc_enabled?1.f:0.f,slsc_cliffs?1.f:0.f,(float)slsc_detail,slsc_chance[0]*100.f,slsc_chance[1]*100.f,slsc_chance[2]*100.f,slsc_size[0]*100.f,slsc_size[1]*100.f,slsc_size[2]*100.f,slsc_size[3]*100.f,slsc_winding*100.f,slsc_mode32?1.f:0.f,slsc_cliffRed*100.f,slsc_cliffOut*100.f,slsc_showFps?1.f:0.f,slsc_cliffHeight*100.f,slsc_cliff3Size*100.f,slsc_embed*100.f,slsc_letterShade*100.f,slsc_cliffCoverage*100.f,slsc_showLogo?1.f:0.f,slsc_showLetters?1.f:0.f,slsc_quarterArc?1.f:0.f,(float)slhemi_count(),slsc_distantBoost*100.f,slsc_convergence*100.f,slsc_horizonOpening*100.f,slsc_cliff2Size*100.f};
   int total=(int)(sizeof(slsc_desertItems)/sizeof(slsc_desertItems[0]));
   int first=slbm_desertEditorSelected-5;if(first<0)first=0;if(first>total-8)first=total>8?total-8:0;
   for(int k=first;k<first+8&&k<total;k++){
    int i=slsc_desertItems[k];
    if(i==1)snprintf(line,sizeof(line),"%c %s: %s",k==slbm_desertEditorSelected?'>':' ',slsc_settingNames[i],vals[i]>0.f?"ON":"OFF");
    else snprintf(line,sizeof(line),"%c %s: %.0f%%",k==slbm_desertEditorSelected?'>':' ',slsc_settingNames[i],vals[i]);
    printTextZ(line,12,42+(k-first)*19,.85f,.34f,ink);
   }
  }
  if(slsc_page==5)printTextZ(slbm_extendedScale?"SCALE STEP: 10%  X NEXT  Y SAVE":"SCALE STEP: 1%  X NEXT  Y SAVE",10,216,.85f,.30f,ink);
  else printTextZ("D-PAD EDIT  X NEXT  Y SAVE  B EXIT",10,216,.85f,.30f,ink);
  return;
 }
 if(slterrain_menu && slsc_page>=2){
  const u32 ink=C2D_Color32(38,53,68,255),white=C2D_Color32(255,255,255,255);
  C2D_DrawRectSolid(0,0,.5f,320,240,C2D_Color32(239,235,214,255));
  C2D_DrawRectSolid(8,8,.5f,304,27,ink);
  char titleLine[96],line[120];
  const SLBiomePreset *p=&slbm_preset[slbm_current];
  snprintf(titleLine,sizeof(titleLine),"%s - %s  %ds",slsc_page==2?"BIOME":(slsc_page==3?"OBJECTS":"WEATHER"),slbm_names[slbm_current],(int)slbm_elapsed);
  printTextZ(titleLine,12,14,.85f,.37f,white);
  int total=slsc_page==2?14:slsc_page==3?17:19;
  int selected=slsc_page==2?slbm_selected:slsc_page==3?slbm_objSelected:slbm_weatherSelected;
  int first=selected-5;if(first<0)first=0;if(first>total-11)first=total>11?total-11:0;
  for(int i=first;i<first+11&&i<total;i++){
   line[0]=0;
   if(slsc_page==2){
    switch(i){
     case 0:snprintf(line,sizeof(line),"BIOME: %s",slbm_names[slbm_current]);break;
     case 1:snprintf(line,sizeof(line),"RANDOM CYCLE: %s",slbm_auto?"ON":"OFF");break;
     case 2:snprintf(line,sizeof(line),"CYCLE: %.0f SEC",slbm_cycleSeconds);break;
     case 3:snprintf(line,sizeof(line),"TRANSITIONS: %s",slbm_transitions?"ON":"OFF");break;
     case 4:snprintf(line,sizeof(line),"TRANSITION: %.0f SEC",slbm_transitionSeconds);break;
     case 5:snprintf(line,sizeof(line),"FORCE NEW BIOME NOW");break;
     case 6:snprintf(line,sizeof(line),"ALT PALETTES: %s",slbm_altColors?"ON":"OFF");break;
     case 7:snprintf(line,sizeof(line),"ALT PALETTE CHANCE: %.0f%%",slbm_altChance*100.f);break;
     case 8:snprintf(line,sizeof(line),"REVERSE GRADIENT: %s",slbm_reverseGradient?"ON":"OFF");break;
     case 9:snprintf(line,sizeof(line),"CENTER CHANCE: %.0f%%",p->roadChance*100.f);break;
     case 10:snprintf(line,sizeof(line),"CENTER WIDTH: %.0f%%",p->centerWidth*100.f);break;
     case 11:snprintf(line,sizeof(line),"WIDTH NOISE: %.0f%%",p->widthNoise*100.f);break;
     case 12:snprintf(line,sizeof(line),"CENTER TYPE: %s",p->centerType==0?"ROAD":(p->centerType==1?"RIVER":"ICE"));break;
     case 13:snprintf(line,sizeof(line),"RAIN CHANCE: %.0f%%",p->rainChance*100.f);break;
    }
   }else if(slsc_page==3){
    if(i==12)snprintf(line,sizeof(line),"SCENERY VERT BUDGET: %d",slbm_vertexLimit);
    else if(i==13)snprintf(line,sizeof(line),"AUTO MESH SIZE: %s",slbm_autoMeshSize?"ON":"OFF");
    else if(i==14)snprintf(line,sizeof(line),"EXTENDED SCALE: %s",slbm_extendedScale?"ON":"OFF");
    else if(i==15)snprintf(line,sizeof(line),"FISH HEIGHT: %.0f%%",slbm_fishHeight*100.f);
    else if(i==16)snprintf(line,sizeof(line),"JELLY HEIGHT: %.0f%%",slbm_jellyHeight*100.f);
    else{
     int category=i/2;
     snprintf(line,sizeof(line),"%s %s: %.0f%%",slbm_objectNames[category],(i&1)?"SCALE":"RATE",100.f*((i&1)?p->scale[category]:p->chance[category]));
    }
   }else if(i<6)snprintf(line,sizeof(line),"%s WEIGHT: %.1f (P9)",slbm_weatherNames[i],p->weather[i]);
   else if(i==6)snprintf(line,sizeof(line),"MAX PARTICLES: %d",slbm_maxParticles);
   else if(i==7)snprintf(line,sizeof(line),"WIND: %.0f%%",slbm_wind*100.f);
   else if(i==8)snprintf(line,sizeof(line),"TURBULENCE: %.0f%%",slbm_turbulence*100.f);
   else if(i==9)snprintf(line,sizeof(line),"RAIN: %s",slbm_rainMode[slbm_current]==0?"AUTO":slbm_rainMode[slbm_current]==1?"ON":"OFF");
   else if(i==10)snprintf(line,sizeof(line),"INFO TARGET %d / LIVE %d / DRAWN %d",slbm_targetVisible,slbm_activeParticles(),slbm_drawnLast);
   else if(i==11)snprintf(line,sizeof(line),"DEPTH GRADIENT: %s",slbm_depthGradient?"ON":"OFF");
   else if(i==12)snprintf(line,sizeof(line),"SPAWN BOX BOTTOM: %.2f",slbm_particleBoxBottom);
   else if(i==13)snprintf(line,sizeof(line),"SPAWN BOX TOP: %.2f",slbm_particleBoxTop);
   else if(i==14)snprintf(line,sizeof(line),"SPAWN BOX HALF-WIDTH: %.2f",slbm_particleBoxHalfWidth);
   else if(i==15)snprintf(line,sizeof(line),"SPAWN BOX NEAR: %.2f",slbm_particleBoxNear);
   else if(i==16)snprintf(line,sizeof(line),"SPAWN BOX FAR: %.2f",slbm_particleBoxFar);
   else if(i==17)snprintf(line,sizeof(line),"SPAWN WIREFRAME: %s",slbm_wireBox?"ON":"OFF");
   else snprintf(line,sizeof(line),"BOX CAMERA OFFSET: %+.2f",slbm_particleBoxCameraOffset);
   char selectedLine[124];
   /* G=global, B=active biome. Individual mesh pages are always B. */
   bool local=(slsc_page==2?(i==0||i>=9):slsc_page==3?(i<12):
    (i<6||i==9));
   snprintf(selectedLine,sizeof(selectedLine),"%c[%c] %s",i==selected?'>':' ',local?'B':'G',line);
   printTextZ(selectedLine,12,40+(i-first)*16,.85f,.335f,ink);
  }
  printTextZ("D-PAD EDIT   X NEXT PAGE   Y SAVE",10,219,.85f,.30f,ink);
  return;
 }
 if(slterrain_menu){
  const u32 ink=C2D_Color32(38,53,68,255);
  C2D_DrawRectSolid(0,0,.5f,320,240,C2D_Color32(239,235,214,255));
  C2D_DrawRectSolid(8,8,.5f,304,28,ink);
  printTextZ("TERRAIN DEBUG / X: NEXT",12,15,.85f,.41f,C2D_Color32(255,255,255,255));
  const char *names[]={"TERRAIN","MIN HEIGHT","MAX HEIGHT","ROUGHNESS","ROAD WIDTH","EDGE FALLOFF","CYL RED BLEND","BASE SHADOW","CENTER EDGE MATCH"};
  float vals[]={slterrain_enabled?100.f:0.f,slbm_preset[slbm_current].minHeight*100.f,slbm_preset[slbm_current].maxHeight*100.f,slbm_preset[slbm_current].roughness*100.f,slterrain_roadWidth*100.f,slbm_preset[slbm_current].falloff*100.f,slterrain_cylinderBlend*100.f,slterrain_baseShadow*100.f,slbm_centerMatch[slbm_current]?100.f:0.f};
  char line[90];
  for(int i=0;i<9;i++){
   if(i==0||i==8)snprintf(line,sizeof(line),"%c[%c] %s: %s",i==slterrain_selected?'>':' ',i==8?'B':'G',names[i],(i==0?slterrain_enabled:slbm_centerMatch[slbm_current])?"ON":"OFF");
   else snprintf(line,sizeof(line),"%c[%c] %s: %.1f%%",i==slterrain_selected?'>':' ',(i==1||i==2||i==3||i==5)?'B':'G',names[i],vals[i]);
   printTextZ(line,12,42+i*18,.85f,.42f,ink);
  }
  printTextZ("UP/DOWN: SELECT  LEFT/RIGHT: EDIT",10,204,.85f,.32f,ink);
  printTextZ("Y: SAVE  B / SELECT: CLOSE",10,221,.85f,.33f,ink);
  return;
 }
 const float z=.5f;
 const u32 dark=C2D_Color32(38,53,68,255),light=C2D_Color32(239,235,214,255);
 C2D_DrawRectSolid(0,0,z,320,240,light);
 C2D_DrawRectSolid(8,8,z,304,30,dark);
 printTextZ("STEREOLAB / SPLASH DEV",15,15,.85f,.52f,C2D_Color32(255,255,255,255));
 /* FPS is rendered as a shared overlay after all debug pages. */
 char line[128];
 snprintf(line,sizeof(line),"GROUP: %s",sl3d_names[sl3d_group]);
 printTextZ(line,10,45,.85f,.38f,dark);
 snprintf(line,sizeof(line),"X %.3f   Y %.3f   Z %.3f",sl3d_pos[sl3d_group][0],sl3d_pos[sl3d_group][1],sl3d_pos[sl3d_group][2]);
 printTextZ(line,10,67,.85f,.39f,dark);
 snprintf(line,sizeof(line),"%s  ROT %.0f %.0f %.0f",sl3d_modeNames[sl3d_editMode],sl3d_rot[sl3d_group][0],sl3d_rot[sl3d_group][1],sl3d_rot[sl3d_group][2]);
 printTextZ(line,10,91,.85f,.35f,dark);
 snprintf(line,sizeof(line),"SCALE %.2f %.2f %.2f",sl3d_scale[sl3d_group][0],sl3d_scale[sl3d_group][1],sl3d_scale[sl3d_group][2]);
 printTextZ(line,10,108,.85f,.35f,dark);
 
 printTextZ("UP/DOWN: MOVE / ROTATE / SCALE",10,145,.85f,.36f,dark);
 printTextZ("PAD: X  L+PAD: Y  R+PAD: Z",10,164,.85f,.34f,dark);
 printTextZ("CIRCLE: GROUP   Y: SAVE",10,183,.85f,.38f,dark);
 snprintf(line,sizeof(line),"BIOME: %s%s",slbm_names[slbm_current],slbm_currentPal==slbm_defaultPalette[slbm_current]?"":" / ALT COLOR");
 printTextZ(line,10,128,.85f,.34f,dark);
 printTextZ("SELECT: TERRAIN DEBUG",10,195,.85f,.35f,dark);
 printTextZ("B: HOME",10,218,.85f,.38f,dark);
}

#include "slvideo_library.h"
#include "slhome.h"
#include "slswirl_mesh.h"
#include "slswirl_vector.h"
#include "slwallfx.h"
#include "slobservatory.h"
#include "slfireworks.h"
#include "sl_dpad_repeat.h"
static void uploadPickerEnter(void);
static u64 uploadPickerQueuedAt=0;
#include "slsocial.h"
#include "slupdate_install.h"
/* Reuse the existing social title glyph atlas for the serif QR labels. */
static float slqr_label(int font,const char *s,float x,float baseline,float scale,u32 color){
    C3D_Tex *tex=sls_ready?&sls_fontTex:slc_fontReady?&slc_font:NULL;
    if(!tex){printTextZ(s,x,baseline-10,.995f,.38f,color);return x+strlen(s)*6;}
    const unsigned char *q=(const unsigned char*)s;
    while(*q){const SLSGlyph*g=sls_find(font,sls_utf8(&q));if(!g)continue;SLSRect r=g->r;
        if(r.w&&r.h){Tex3DS_SubTexture sub={r.w,r.h,r.x/(float)SLS_FW,1-r.y/(float)SLS_FH,(r.x+r.w)/(float)SLS_FW,1-(r.y+r.h)/(float)SLS_FH};C2D_Image im={tex,&sub};C2D_ImageTint tint;C2D_PlainImageTint(&tint,color,1);C2D_DrawImageAt(im,x+g->ox*scale,baseline+g->oy*scale,.995f,&tint,scale,scale);}x+=g->advance*scale;}
    return x;
}
static void slqr_alignText(const char*s,float x,float cy,float z,float scale,u32 color,bool center){
    C2D_TextParse(&textObj,textBuf,s);C2D_TextOptimize(&textObj);float w=0,h=0;C2D_TextGetDimensions(&textObj,scale,scale,&w,&h);C2D_DrawText(&textObj,C2D_WithColor,center?x-w*.5f:x,cy-h*.5f,z,scale,scale,color);
}
#include "slnotification_draw.h"
#include "slloading.h"
#define SL_HELP_GLYPH_METRICS 1
#include "sleditor.h"
#define SGS_NATIVE_AVAILABLE 1
#include "slgallery_settings.h"
#define VPS_NATIVE_AVAILABLE 1
#include "slvideo_settings.h"
#define WPU_NATIVE_AVAILABLE 1
#include "slwallpaper_ui.h"
#include "slupdate_ui.h"
#include "slwelcome_ui.h"
#include "slhelp.h"
static SLDpadRepeat galleryDpadRepeat;
#include "slcommunity_upload_picker.h"
#include "slwallpaper_draw.h"
#include "slwallpaper_benchmark.h"
#include "slwallpaper_runtime.h"
#include "slvideo_runtime.h"

/* Keep completed gallery textures warm for normal navigation, but never
 * retain unfinished JPEG/SD work while a different screen is active. */
static void slgallery_suspendWork(void){
    if(previewJob.active){
        if(previewJob.eye)previewRightAttempted=false;
        else previewAttempted=false;
        cancelPreviewJob();
    }
    if(thumbJob.active){
        int slot=thumbJob.slot;
        if(thumbCacheBuildPhoto>=0){
            if(thumbCacheBuildPhoto<thumbCacheBackgroundIndex)thumbCacheBackgroundIndex=thumbCacheBuildPhoto;
            thumbCacheBuildPhoto=-1;
        }
        cancelThumbJob();
        if(slot>=0&&slot<PAGE_SIZE){thumbCell[slot]=-1;thumbFailed[slot]=false;}
    }
    if(inventoryStage||inventoryDepth)inventoryCancel();
    if(!ga_dirty&&ga_write){free(ga_write);ga_write=NULL;ga_writePage=-1;}
    slmem_event("gallery_jobs_suspended");
}

/* Installation runs after ROMFS closes. Keep a real progress bar on the
 * libctru console instead of rendering against released GPU assets. */
static void slu_consoleProgress(const char *label,size_t done,size_t total){
    static u64 last=0;static const char *prior=NULL;u64 now=osGetTime();
    if(label==prior&&done<total&&now-last<150)return;
    prior=label;last=now;
    unsigned pct=total?(unsigned)((uint64_t)done*100/total):0;
    if(pct>100)pct=100;
    printf("\x1b[2J\x1b[HStereoLab software update\n\n%s\n\n[",label);
    for(unsigned i=0;i<24;i++)putchar(i<pct*24/100?'#':'-');
    if(total)printf("] %u%%\n%lu / %lu bytes\n",pct,(unsigned long)done,(unsigned long)total);
    else printf("]\nWorking...\n");
    printf("\nDo not turn off your system.\n");fflush(stdout);gspWaitForVBlank();
}
int main(int argc, char **argv) {
    const char *launchPath=argc>0?argv[0]:NULL;
    const char *updateTarget=slu_runningPath(launchPath);
    bool runningPrevious=launchPath&&(!strcmp(launchPath,SLU_PREVIOUS)||!strcmp(launchPath,SLU_PREVIOUS+5)||!strcmp(launchPath,SLU_LEGACY_PREVIOUS)||!strcmp(launchPath,SLU_LEGACY_PREVIOUS+5));
    bool runningBackup=runningPrevious||(launchPath&&(!strcmp(launchPath,SLU_BACKUP)||!strcmp(launchPath,SLU_BACKUP+5)||!strcmp(launchPath,SLU_LEGACY_BACKUP)||!strcmp(launchPath,SLU_LEGACY_BACKUP+5)));
    /* A separately launched rollback copy restores the standard folder layout. */
    if(runningBackup)updateTarget=SLU_TARGET;
    int updateAction=0,updateConfirm=0;u64 updateConfirmAt=0;
    if(!slstorage_prepare()) {
        gfxInitDefault();
        consoleInit(GFX_BOTTOM, NULL);
        printf("StereoLab storage setup failed.\nBack up the SD card and free space or\ncheck the storage directory permissions.\nPress START to exit.\n");
        while(sl_app_poll()){hidScanInput();if(hidKeysDown()&KEY_START)break;gspWaitForVBlank();}
        gfxExit();return 1;
    }
    if(updateTarget&&!runningBackup)(void)slu_recoveryPrepare();
    gfxInitDefault();
    romfsInit(); /* v33: stereoscopic PNG overlays */
    slfactory_boot();
    loadTimePreference();loadFilterMask();
    loadExportPreferences();
    /* v1.5.9.3.6: Do not initialize the libctru text console on GFX_BOTTOM.
       consoleInit owns/writes the bottom framebuffer while C2D uses a
       GPU render target on that same screen; mixing them causes corruption
       that persists into Gallery. C2D exclusively owns the screen now. */
    gfxFlushBuffers(); gfxSwapBuffers(); gspWaitForVBlank();
    videoAudioInitialized=false;
    /* Detect actual hardware. Never request New 3DS clock on Old 3DS. */
    APT_CheckNew3DS(&videoHardwareNew3DS);
    loadGlobalCpuMode();
    videoSetCpuFast(globalCpuFast);
    loadRevealPrefs();
    loadPreviewPlaceholderMode();
    /* Thumbnail-priority gallery mode retired; image preview follows selection. */
    gfxFlushBuffers(); gfxSwapBuffers(); gspWaitForVBlank();
    if(!C3D_Init(C3D_DEFAULT_CMDBUF_SIZE)){
        /* No console framebuffer is active; return cleanly on failure. */
        while(sl_app_poll()){hidScanInput();if(hidKeysDown()&KEY_START)break;gspWaitForVBlank();}
        romfsExit();gfxExit();return 1;
    }
    gfxFlushBuffers(); gfxSwapBuffers(); gspWaitForVBlank();
    sl_app_install();
    if(!C2D_Init(C2D_DEFAULT_MAX_OBJECTS)){
        /* No console framebuffer is active; return cleanly on failure. */
        while(sl_app_poll()){hidScanInput();if(hidKeysDown()&KEY_START)break;gspWaitForVBlank();}
        sl_app_uninstall();C3D_Fini();romfsExit();gfxExit();return 1;
    }
    C2D_Prepare();
    gfxSet3D(true);
    topTarget = C2D_CreateScreenTarget(GFX_TOP, GFX_LEFT);
    topRightTarget = C2D_CreateScreenTarget(GFX_TOP, GFX_RIGHT);
    bottomTarget = C2D_CreateScreenTarget(GFX_BOTTOM, GFX_LEFT);
    textBuf = C2D_TextBufNew(16384);
    slmem_beginSession();
    if(!topTarget||!topRightTarget||!bottomTarget||!textBuf){
        slmem_event("startup_target_or_text_allocation_failed");
        if(textBuf)C2D_TextBufDelete(textBuf);
        C2D_Fini();sl_app_uninstall();C3D_Fini();gfxSet3D(false);gfxExit();romfsExit();return 1;
    }
    slmem_event("graphics_ready");
    slpng_initialize();
    sw_mode=videoHardwareNew3DS?SW_ADAPTIVE_HALF:6;
    sw_staticLayers=videoHardwareNew3DS?9:3;
    sw_load();wpu_readPrefs();
    slf_rewardLoad();if(!(wp_unlockMask&1))sw_datamosh=false;if(!(wp_unlockMask&2))sw_fireworks=false;if(!(wp_unlockMask&4))bl_hearts=false;
    slh_init();
    initFeathers();
    loadUiSheet(0,"sdmc:/3ds/StereoLab/ui/background.rgba");
    loadUiSheet(12,"sdmc:/3ds/StereoLab/ui/top.rgba");
    loadUiSheet(1,"sdmc:/3ds/StereoLab/ui/ui-elements.rgba");
    loadUiSheet(2,"sdmc:/3ds/StereoLab/ui/ui-click.rgba");
    loadUiSheet(3,"sdmc:/3ds/StereoLab/ui/scroll.rgba");
    loadUiSheet(4,"sdmc:/3ds/StereoLab/ui/badges.rgba");
    loadUiSheet(5,"sdmc:/3ds/StereoLab/ui/pixfont-atlas.rgba");
    loadUiSheet(6,"sdmc:/3ds/StereoLab/ui/popup-atlas.rgba");
    if(!loadUiSheet(7,"romfs:/social/popup-buttons.rgba"))loadUiSheet(7,"sdmc:/3ds/StereoLab/ui/popup-buttons.rgba");
    loadUiSheet(8,"sdmc:/3ds/StereoLab/ui/locks.rgba");
    loadUiSheet(21,"romfs:/social/popup-icons.rgba");
    loadUiSheet(9,"sdmc:/3ds/StereoLab/ui/close.rgba");
    loadUiSheet(10,"sdmc:/3ds/StereoLab/ui/close-pressed.rgba");
    loadUiSheet(11,"sdmc:/3ds/StereoLab/ui/arrows.rgba");
    loadHeartSettings();
    loadHiddenSettings();sgs_loadExtra();
    loadUiSheet(13,"sdmc:/3ds/StereoLab/ui/filter-icon.rgba");
    loadUiSheet(14,"sdmc:/3ds/StereoLab/ui/filter-atlas.rgba");
    loadUiSheet(15,"sdmc:/3ds/StereoLab/ui/favorites-atlas.rgba");
    loadUiSheet(16,"sdmc:/3ds/StereoLab/ui/video-bg.rgba");
    loadUiSheet(17,"sdmc:/3ds/StereoLab/ui/video-controls.rgba");
    loadUiSheet(18,"sdmc:/3ds/StereoLab/ui/video-volume.rgba");
    loadUiSheet(19,"sdmc:/3ds/StereoLab/ui/video-digits.rgba");
    loadDateAtlas(0,"sdmc:/3ds/StereoLab/ui/date-month.rgba");
    loadDateAtlas(1,"sdmc:/3ds/StereoLab/ui/date-year.rgba");
    loadDateAtlas(2,"sdmc:/3ds/StereoLab/ui/date-photos.rgba");
    loadDateAtlas(3,"sdmc:/3ds/StereoLab/ui/date-inner.rgba");
    loadDateAtlas(4,"sdmc:/3ds/StereoLab/ui/date-background.rgba");
    loadDateAtlas(5,"romfs:/ui/date-abbrev.rgba");
    loadDateAtlas(6,"romfs:/ui/date-compact.rgba");
    loadAlbumColor(0);
    slmini_load();
    slmedium_load();
    thumbCacheLoadSettings();
    /* Static slot arrays initially contain zero; cached inventory does not scanMedia(). */
    clearThumbs();
    navy = C2D_Color32(30,49,78,255);
    if(!thumbCacheMode)dm_cacheClear();
    blue = C2D_Color32(67,135,169,255);
    cream = C2D_Color32(239,235,214,255);
    white = C2D_Color32(255,255,255,255);
    dark = C2D_Color32(38,53,68,255);
    accent = C2D_Color32(235,124,92,255);

    loadVideoPlayerSettings();
    /* World preferences used to load on every splash input; retain first-frame initialization. */
    sl3dLoad();slterrainLoadSettings();slsc_load();slbm_v30Defaults();slpng_loadSettings();slbm_load();
    /* Warm photo resources while screens are still black. Bound cold SD
       discovery and decode; continue unfinished work cooperatively. */
    dm_booting=true;dm_warmOnly=true;u64 dmBootStart=osGetTime();unsigned dmBootBudget=(sw_static||sw_datamosh||sw_bubbles||sw_fireworks)?5000:3500;dm_bootDeadline=dmBootStart+dmBootBudget;
    for(unsigned i=0;i<4096&&(sw_datamosh||(sw_bubbles&&bl_photo)||(sw_fireworks&&fw_photo)||(sw_static&&sw_staticSignal))&&!dm_warmed&&osGetTime()-dmBootStart<dmBootBudget;i++){
        if(!sl_app_poll()||sl_app_suspended)break;
        dm_tick();
    }
    dm_booting=false;dm_warmOnly=false;dm_clockAt=0;
    if(!sl_app_closing&&!sl_app_suspended){
        slbm_tick();slterrain_update();
        if(!sw_enabled&&!sw_static&&!sw_flake&&!sw_bubbles&&!sw_datamosh&&!sw_lattice&&!sw_observatory&&!sw_fireworks&&slgpuInit())slgpuFill();
        if(sw_observatory)ob_prepare(true);
        if(sw_static||sw_datamosh||(sw_bubbles&&bl_photo)||(sw_fireworks&&fw_photo)){
            dm_setMode((sw_bubbles&&bl_photo)||(sw_fireworks&&fw_photo)||(sw_static&&sw_staticSignal),sw_static&&sw_staticSignal);
            if(sw_static){slstatic_prepare();if(slstatic_ready&&sw_staticLayers>3&&slstatic_depthAlloc(sw_staticLayers-1)){u64 now=osGetTime();slstatic_refresh(now);slstatic_partition(now,slstatic_depthCount);}if(sw_staticSignal)dm_signalUpdate();}else dm_update(videoHardwareNew3DS);
        }
    }
    videoSetCpuFast(globalCpuFast);
    slmem_event("startup_complete");
    bool exitByStart=false;
    int slmem_lastScreen=-1,slmem_lastWallpaper=-1,slmem_lastBattery=-1;
    while (sl_app_poll()) {
        if(sl_app_restored){if(shareActive){shareStop();snprintf(shareStatus,sizeof(shareStatus),"Sharing stopped on suspend");}dm_forgetCatalog();slmem_event("resume");if(slbench_active)slbench_stop("interrupted by suspend");sl_app_restored=false;videoSetCpuFast(globalCpuFast);if(galleryInventoryReady)inventoryNeedsVerify=true;}
        hidScanInput();
        u32 down=hidKeysDown();
        u32 held=hidKeysHeld();
        u32 up=hidKeysUp();

        /* Two deliberate presses. Commit only after normal shutdown and ROMFS close. */
        if(!inGallery&&!sls_active&&!sw_menu&&!slh_debug&&!gh_state&&(slc_mode==0||slc_mode==1)&&!sluu_open&&!slf_thread&&!slbench_active&&
           (held&(KEY_L|KEY_R))==(KEY_L|KEY_R)&&(down&(KEY_A|KEY_X))){
            int action=(down&KEY_X)||runningBackup?2:1;u64 now=osGetTime();
            bool allowed=updateTarget&&(action==2?slu_recoveryPath()!=NULL:slu_configured()&&slu_exists(SLU_CANDIDATE)&&slu_exists(SLU_MANIFEST));
            if(!allowed){slr_postError("No verified candidate or rollback at supported path");updateConfirm=0;}
            else if(updateConfirm==action&&now-updateConfirmAt<=5000){updateAction=action;break;}
            else {updateConfirm=action;updateConfirmAt=now;slr_post(action==1?"L+R+A again: install and exit":"Repeat shortcut: restore and exit",false);}
            down=held=up=0;
        }
        /* Temporary .35.98 reward UI preview, no unlock or saved state changes. */
#ifdef SL_DEV_REWARD_TEST
        if(!inGallery&&!sls_active&&!sw_menu&&!slh_debug&&!gh_state&&!slc_mode&&!sluu_open&&!slh_socialPending&&!uploadPickerQueuedAt&&!slbench_active&&!slf_thread&&
           (held&(KEY_L|KEY_R))==(KEY_L|KEY_R)&&(down&KEY_DDOWN)){
            slc_previewRewards();down=held=up=0;
        }
#endif
        /* Explicit update check/download shortcut on Home only. */
        if(!inGallery&&!sls_active&&!sw_menu&&!slh_debug&&!gh_state&&!slc_mode&&!sluu_open&&!slh_socialPending&&!uploadPickerQueuedAt&&
           (held&(KEY_L|KEY_R))==(KEY_L|KEY_R)&&(down&KEY_Y)){
            slf_updateShortcut();down=held=up=0;
        }
        if(slf_updateBusy()&&!inGallery&&!sls_active&&!sw_menu&&(held&(KEY_L|KEY_R))==(KEY_L|KEY_R)&&(down&KEY_B)){slf_updateCancel();down=held=up=0;}
        /* L+R+X is reserved for diagnostics while the wallpaper popup is open. */
        if(sw_menu&&!inGallery&&!sls_active&&!slh_debug&&!slbench_active&&!gh_state&&!slf_updateBusy()&&
           (held&(KEY_L|KEY_R))==(KEY_L|KEY_R)&&(down&KEY_X)){
            slbench_start();down=held=up=0;
        }
        if(slbench_active){if(down&(KEY_B|KEY_START))slbench_stop("cancelled");down=held=up=0;}
        /* Hold L+R and press SELECT on Home or in the ordinary Gallery. */
        if((held&(KEY_L|KEY_R))==(KEY_L|KEY_R)&&(down&KEY_SELECT)&&!sluu_open&&!sharePanel&&!videoPlayer&&!editorOpen&&!popup&&!settings&&!sls_active&&!sw_menu&&!slh_debug){slload_preview();slh_last=0;down=held=up=0;if(sl_app_closing)break;}
        if(!sluu_open&&!inGallery&&!sls_active&&!sw_menu&&!slc_mode&&!slh_debug&&!slwelcome_open&&gh_state==1&&(held&(KEY_L|KEY_R))==(KEY_L|KEY_R)&&(down&(KEY_L|KEY_R))){gh_state=0;gh_select=gh_touch=gh_a=false;slwelcome_replay=true;slwelcome_open=true;slwelcome_page=0;slwelcome_pressed=-1;slwelcome_touch=false;slwelcome_localCache=thumbCacheMode!=0;slf_prefLoad();slwelcome_socialCache=slf_prefMode!=0;down=held=up=0;}
        else if(!sluu_open&&!slwelcome_open)gh_input(&down,&held,&up);
        else down&=~(KEY_START|KEY_SELECT);
        if(inGallery&&thumbCachePrompt){bool yes=(down&KEY_A)!=0,no=(down&KEY_B)!=0;if(down&KEY_TOUCH){touchPosition t;hidTouchRead(&t);if(t.py>=151&&t.py<=185){yes=t.px>=32&&t.px<=152;no=t.px>=168&&t.px<=288;}}if(yes||no){thumbCachePending=yes?1:0;thumbCacheAtlasPending=true;thumbCacheApply();if(!thumbCacheMode)dm_cacheClear();dm_warmed=false;thumbCachePrompt=false;}down&=KEY_START;held=up=0;}
        if(!inGallery||videoPlayer||settings||editorOpen||popup||filterOpen||dateSelectorOpen||sharePanel)galleryDpadRepeat=(SLDpadRepeat){0};
        if(inGallery && !uploadPicker && !videoPlayer && !settings && !editorOpen && (held & KEY_L) && (down & KEY_Y)){
            if(sharePanel){shareStop();sharePanel=false;popup=false;}else{popup=false;shareStart(selected);}
        }
        /* Home input is handled once below, separately from world debug. */
        sharePoll();
        {static char lastShareStatus[96];if(sharePanel){if(strcmp(lastShareStatus,shareStatus)){snprintf(lastShareStatus,sizeof(lastShareStatus),"%s",shareStatus);slr_post(shareStatus,shareActive&&!shareQrReady);}}else lastShareStatus[0]=0;}
        if(sharePanel){
            /* STOP/RESUME keeps the panel open. Touch releases activate only the same target. */
            if(down&KEY_TOUCH){touchPosition t;hidTouchRead(&t);shareTouch=shareHit(t.px,t.py);}
            if((held&KEY_TOUCH)&&shareTouch){touchPosition t;hidTouchRead(&t);if(shareHit(t.px,t.py)!=shareTouch)shareTouch=0;}
            int action=(up&KEY_TOUCH)?shareTouch:0;if(up&KEY_TOUCH)shareTouch=0;if(down&KEY_A)action=1;if(down&KEY_B)action=2;
            if(action==2){shareStop();sharePanel=false;shareTouch=0;}
            else if(action==1){if(shareActive){shareStop();snprintf(shareStatus,sizeof(shareStatus),"Sharing stopped");slr_post("Sharing stopped",false);}else{unsigned req=shareRequestCount,ok=shareCompletedCount,err=shareErrorCount;unsigned long sent=shareBytesSent;shareStart(selected);shareRequestCount=req;shareCompletedCount=ok;shareErrorCount=err;shareBytesSent=sent;slr_post(shareActive?"Sharing resumed":shareStatus,false);}}
            else if(action==3&&shareIsMpo()){shareWantMpo=!shareWantMpo;shareSavePrefs();}
            else if(action==4&&shareIsMpo()){
                shareWantSbs=!shareWantSbs;shareSavePrefs();
                if(shareWantSbs&&shareActive&&!shareSbsReady&&!sharePrepareStage&&shareClient<0){
                    shareSbsAttempted=false;sharePrepareStage=3;shareQrReady=false;
                    snprintf(shareStatus,sizeof(shareStatus),"PREPARING SBS JPEG...");
                }
            }
            down=0;held=0;up=0;
        }
        if(videoPlayer&&!videoGalleryView){
            videoHandleInput(down,held,up);
            down=0;up=0;held &= ~(KEY_TOUCH|KEY_A|KEY_B|KEY_DLEFT|KEY_DRIGHT|KEY_L|KEY_R);
        }
        /* View-only convergence adjustment. No changes to original MPO files. */
        circlePosition circle;
        hidCircleRead(&circle);
        circlePosition cstick={0,0};
        hidCstickRead(&cstick);
        if(slbench_active||gh_state==2||gh_state>=4){circle.dx=circle.dy=cstick.dx=cstick.dy=0;}
        float wx=(!inGallery&&!sls_active&&abs(cstick.dx)>25)?fmaxf(-1,fminf(1,cstick.dx/150.f)):0;
        float wy=(!inGallery&&!sls_active&&abs(cstick.dy)>25)?fmaxf(-1,fminf(1,-cstick.dy/150.f)):0;
        wfx_stickX+=(wx-wfx_stickX)*.18f;wfx_stickY+=(wy-wfx_stickY)*.18f;wfx_stickPower=fminf(1,sqrtf(wfx_stickX*wfx_stickX+wfx_stickY*wfx_stickY));
        sl3d_scrub=(!inGallery&&!sls_active&&!slh_debug&&!slc_mode&&abs(cstick.dy)>25)?(cstick.dy>0?1.f+7.f*fminf(1.f,abs(cstick.dy)/150.f):-8.f*fminf(1.f,abs(cstick.dy)/150.f)):1.f;

        slider3DActive = osGet3DSliderState() > 0.02f;
        /* Slider enabled mid-decode: finish and display the 2D eye first,
           then decode the stereo eye and play the reveal when ready. */
        if(slider3DActive && !sliderPreviouslyOn && inGallery && !videoPlayer && photoCount &&
           previewSelected==galleryPreviewRequest && previewAttempted && !rightPreviewReady &&
           prefer3D && galleryPreviewRequest>=0 && photos[galleryPreviewRequest].hasMpo)
            revealAfter2DLoad=true;
        sliderPreviouslyOn=slider3DActive;
        /* SELECT held: compare with unedited source; restore every edit on release. */
        if(editorOpen && (held&KEY_SELECT))editorLUsed=true;
        if(editorOpen && !sle_modal && (held & KEY_SELECT) && !(held & KEY_X) && !editorSelectReset && !editorBeforeAfter && previewReady) {
            compareBrightness=editBrightness;compareContrast=editContrast;compareCrop=editCrop;
            compareMirror=editMirror;compareMirrorV=editMirrorV;compareInvert=editInvert;
            memcpy(compareAdj,editAdj,sizeof(editAdj));
            compareZoom=viewZoom;compareShift=stereoShift;compareVertical=stereoVerticalOffset;comparePanX=editorCropPanX;comparePanY=editorCropPanY;
            editBrightness=0;editContrast=0;editCrop=0;editMirror=false;editMirrorV=false;editInvert=false;
            memset(editAdj,0,sizeof(editAdj));
            viewZoom=slphoto_default_zoom(previewAspect,false);stereoShift=0;stereoVerticalOffset=0;editorCropPanX=editorCropPanY=0;
            refreshEditedColors();editorBeforeAfter=true;
        } else if(editorBeforeAfter && (!(held & KEY_SELECT) || !editorOpen)) {
            editBrightness=compareBrightness;editContrast=compareContrast;editCrop=compareCrop;
            editMirror=compareMirror;editMirrorV=compareMirrorV;editInvert=compareInvert;
            memcpy(editAdj,compareAdj,sizeof(editAdj));
            viewZoom=compareZoom;stereoShift=compareShift;stereoVerticalOffset=compareVertical;editorCropPanX=comparePanX;editorCropPanY=comparePanY;
            refreshEditedColors();editorBeforeAfter=false;
        }
        if(editorOpen && (up & KEY_SELECT)) editorSelectReset=false;
        if(!editorOpen) {editorLUsed=false;editorRUsed=false;editorSelectReset=false;}
        if (!slider3DActive && !editorOpen && !editStoredView) stereoShift = 0.0f;
        /* Lock to the first dominant Circle Pad axis until released. */
        int ax=abs(circle.dx), ay=abs(circle.dy);
        if (ax<25 && ay<25) { circleAxis=0; zoomLatch=0; }
        else if (circleAxis==0 && (ax>45 || ay>45))
            circleAxis=(ax>=ay)?1:2;
        if(editorOpen && !editorBeforeAfter && !sle_modal && gh_state!=2 && gh_state<4) {
            /* Match gallery Circle Pad axis locking, convergence speed and zoom stops. */
            if(circleAxis==1 && prefer3D && rightPreviewReady && slider3DActive) {
                if(circle.dx>35)stereoShift+=0.22f;
                if(circle.dx< -35)stereoShift-=0.22f;
                if(stereoShift>18.0f)stereoShift=18.0f;
                if(stereoShift< -18.0f)stereoShift=-18.0f;
            }
            if(circleAxis==2){
                int dir=circle.dy>45?1:(circle.dy< -45?-1:0);
                if(exportZoomMode==2){if(dir)viewZoom+=dir*0.025f;}
                else if(dir && zoomLatch==0){
                    viewZoom=dir<0?(exportZoomMode==0&&viewZoom>1.5f?1.f:(viewZoom>0.f?0.f:previewAspect>400.f/240.f?-1.f:0.f)):(viewZoom<0.f?0.f:exportZoomMode==1?1.f:(viewZoom<.5f?1.f:2.f));
                    zoomLatch=dir;
                }
                if(!dir)zoomLatch=0;
                if(viewZoom>2.0f)viewZoom=2.0f;
                if(viewZoom<(previewAspect>400.f/240.f?-1.f:0.f))viewZoom=previewAspect>400.f/240.f?-1.f:0.f;
            }
            /* New 3DS C-stick: continuous fine adjustment after a short hold. */
            if(abs(cstick.dx)>30 || abs(cstick.dy)>30) {
                editorCstickRepeat++;
                if(editorCstickRepeat==1 || (editorCstickRepeat>12 && editorCstickRepeat%3==0)) {
                    if(sle_page()!=3) {
                        if(abs(cstick.dx)>30)editorCropPanX-=(cstick.dx>0?1.0f:-1.0f);
                        if(abs(cstick.dy)>30)editorCropPanY-=(cstick.dy>0?-1.0f:1.0f);
                    } else {
                        if(abs(cstick.dx)>30)stereoShift+=(cstick.dx>0?0.25f:-0.25f);
                        if(abs(cstick.dy)>30)stereoVerticalOffset+=(cstick.dy>0?0.5f:-0.5f);
                        if(stereoShift>18) stereoShift=18;
                if(stereoShift< -18) stereoShift=-18;
                        if(stereoVerticalOffset>12)stereoVerticalOffset=12;
                        if(stereoVerticalOffset< -12)stereoVerticalOffset=-12;
                    }
                }
            } else editorCstickRepeat=0;
            if(editCrop<=0){editorCropPanX=0;editorCropPanY=0;}
            clampEditorCropPan();
        } else editorCstickRepeat=0;
        if (inGallery && !settings && !popup && previewReady && !editorOpen && !videoSettingsOpen) {
            if (circleAxis==1 && prefer3D && rightPreviewReady && slider3DActive) {
                if (circle.dx>35) stereoShift+=0.22f;
                if (circle.dx< -35) stereoShift-=0.22f;
                if (stereoShift>18.0f) stereoShift=18.0f;
                if (stereoShift< -18.0f) stereoShift=-18.0f;
            }
            if (circleAxis==2) {
                int zoomMode=videoPlayer?vp_values[VP_ZOOM]:exportZoomMode;
                int dir=circle.dy>45?1:(circle.dy< -45?-1:0);
                if (zoomMode==2) {
                    if (dir) viewZoom+=dir*0.025f;
                } else if (dir && zoomLatch==0) {
                    if (dir<0) viewZoom=zoomMode==0&&viewZoom>1.5f?1.f:(viewZoom>0.f?0.f:!videoPlayer&&previewAspect>400.f/240.f?-1.f:0.f);
                    else viewZoom=viewZoom<0.f?0.f:zoomMode==1?1.f:(viewZoom<.5f?1.f:2.f);
                    zoomLatch=dir;
                }
                if (!dir) zoomLatch=0;
                if (viewZoom>2.0f) viewZoom=2.0f;
                if (viewZoom<(!videoPlayer&&previewAspect>400.f/240.f?-1.f:0.f)) viewZoom=!videoPlayer&&previewAspect>400.f/240.f?-1.f:0.f;
            }
        }
        static u64 exitArmedUntil=0;
        if(down&KEY_START){if(inGallery&&uploadPicker){uploadPickerExit();continue;}u64 now=osGetTime();if(exitArmedUntil&&now<=exitArmedUntil){exitByStart=true;break;}exitArmedUntil=now+2500;slr_post("Press START again to exit",false);down&=~KEY_START;}else if(down)exitArmedUntil=0;
        if (!inGallery) {
            if(slwelcome_open){slwelcome_input(down,held,up);}
            else if(uploadPickerQueuedAt){if(down&KEY_B){uploadPickerQueuedAt=0;slr_post("Gallery loading cancelled",false);}else if(osGetTime()>=uploadPickerQueuedAt){uploadPickerQueuedAt=0;uploadPickerEnterNow();}}
            else if(slc_mode){slfilm_stopMic();slf_poll(sld_open&&sld_live);bool installRequested=false;bool consumed=slc_mode==1&&!slc_previewSaved&&sluu_input(down,held,up,updateTarget&&!runningBackup,true,&installRequested);if(installRequested){updateAction=1;break;}if(!consumed)slc_input(down,held,up);}
            else if(sls_active)sls_input(down,held,up);
            else if(slh_socialPending){slh_tick();if(slh_returnAge>=.63f && slh_ribbon<.5f && fabsf(slh_ribbonY)<.5f){slh_socialPending=false;slh_resetClock();shareStop();sharePanel=false;clearPreview();releaseHeldPreview();if(thumbCacheBuildPhoto>=0){thumbCacheBuildPhoto=-1;if(thumbCacheBackgroundIndex>0)thumbCacheBackgroundIndex--;}clearThumbs();galleryPreviewRequest=-1;if(!sls_begin()){slh_socialError=true;slh_noticeUntil=osGetTime()+3200;}}}
            else {slf_poll(false);if(sw_menu){if(!slbench_active)wpu_input(down,held,up);}else{
                bool installRequested=false;
                bool consumed=!slh_debug&&slh_ready&&!gh_state&&!slbench_active&&sluu_input(down,held,up,updateTarget&&!runningBackup,false,&installRequested);
                if(installRequested){updateAction=1;break;}
                if(!consumed)slh_input(down,held,up);
            }}
            if(galleryProgressExit||sl_app_closing)break;
        } else if(videoPlayer&&!videoGalleryView) { /* Independent player controls handled above. */
        } else if (settings) {
            sgs_input(down,held,up);
            if(!settings&&selected>=0&&selected<photoCount)prefer3D=photos[selected].hasMpo&&photos[selected].mode3D;
        } else if (editorOpen) {
            sle_input(down,held,up);
        } else if(filterOpen){
            if(down&KEY_B){
                filterHeldSource=0;dateHeldSource=0;
                if(dateSelectorOpen)dateSelectorOpen=false;
                else filterOpen=false;
            }
            if(dateSelectorOpen){
                if(down&KEY_DLEFT){if(dateFocus==13)dateFocus=12;else if(dateFocus==15)dateFocus=14;else if(dateFocus<12 && dateFocus%3)dateFocus--;}
                if(down&KEY_DRIGHT){if(dateFocus==12)dateFocus=13;else if(dateFocus==14)dateFocus=15;else if(dateFocus<12 && dateFocus%3<2)dateFocus++;}
                if(down&KEY_DUP){if(dateFocus>=14)dateFocus=dateYearMode?6:9;else if(dateFocus>=3 && dateFocus<12)dateFocus-=3;else if(dateFocus>=0 && dateFocus<3)dateFocus=dateFocus==0?12:13;}
                if(down&KEY_DDOWN){if(dateFocus==12||dateFocus==13)dateFocus=0;else if(dateFocus>=0 && dateFocus<(dateYearMode?6:9))dateFocus+=3;}
                if(down&KEY_TOUCH){
                    touchPosition t;hidTouchRead(&t);
                    if(t.px>=238 && t.px<312 && t.py>=120 && t.py<164){dateSelectorOpen=false;dateFocus=-1;}
                    else if(t.px>=8 && t.px<158 && t.py>=75 && t.py<95)dateFocus=t.px<74?12:(t.px>=96?13:-1);
                    else if(dateYearMode && t.py>=143 && t.py<158 && t.px>=13 && t.px<153)dateFocus=t.px<73?16:17;
                    else if(t.px>=17 && t.px<157 && t.py>=101 && t.py<158){
                        int c=(t.px-17)/46,r=(t.py-101)/14;
                        if(c<3 && r<(dateYearMode?3:4))dateFocus=r*3+c;
                    }else if(dateYearMode && t.py>=143 && t.py<160)dateFocus=t.px<73?16:17;
                    else if(t.py>=158 && t.py<187 && t.px>=14 && t.px<160)dateFocus=t.px<87?14:15;
                    else if(t.px>157 && t.px<170 && t.py>=90 && t.py<120){dateSelectorOpen=false;}
                    else dateFocus=-1;
                }
                if(down&(KEY_A|KEY_TOUCH) && dateFocus!=14 && dateFocus!=15){
                    if(dateFocus==12||dateFocus==13){dateYearMode=(dateFocus==13);dateFocus=0;}
                    else if(dateFocus>=0 && dateFocus<12){
                        int idx=dateYearMode?dateYearPage*9+dateFocus:dateFocus;
                        if(dateYearMode){if(idx<dateYearCount)draftYearMask^=1u<<idx;}
                        else draftMonthMask^=1u<<idx;
                    }else if(dateFocus==16 && dateYearPage>0)dateYearPage--;
                    else if(dateFocus==17 && (dateYearPage+1)*9<dateYearCount)dateYearPage++;
                    
                }
                if(!dateHeldSource && (down&(KEY_A|KEY_TOUCH)) && (dateFocus==14||dateFocus==15)){
                    dateHeldSource=(down&KEY_TOUCH)?1:2;dateHeldTarget=dateFocus;
                }
                if(dateHeldSource && (up&(dateHeldSource==1?KEY_TOUCH:KEY_A))){
                    int target=dateHeldTarget;dateHeldSource=0;dateHeldTarget=-1;
                    if(target==14)dateSelectorOpen=false;
                    else if(target==15){dateMonthMask=draftMonthMask;dateYearMask=draftYearMask;dateSelectorOpen=false;}
                }
            }else{
                if(down&KEY_DLEFT && (filterFocus%2))filterFocus--;
                if(down&KEY_DRIGHT && !(filterFocus%2))filterFocus++;
                if(down&KEY_DUP && filterFocus>=2)filterFocus-=2;
                if(down&KEY_DDOWN && filterFocus<=7)filterFocus+=2;
                if(down&KEY_TOUCH){
                    touchPosition t;hidTouchRead(&t);
                    if(t.px>=292 && t.px<=312 && t.py>=31 && t.py<=52){filterOpen=false;filterFocus=-1;}
                    else if(t.px>=167 && t.px<=311 && t.py>=57 && t.py<125){
                        int col=t.px>=239?1:0,row=(t.py-57)/22;
                        filterFocus=row*2+col;
                    }else if(t.px>=167 && t.px<=311 && t.py>=125 && t.py<165)filterFocus=t.px<238?6:7;
                    else if(t.px>=167 && t.px<=311 && t.py>=160 && t.py<190)filterFocus=t.px<238?8:9;
                    else if(t.px<163 || t.py>197){filterOpen=false;filterFocus=-1;}
                    else filterFocus=-1;
                }
                if((down&(KEY_A|KEY_TOUCH)) && filterFocus>=0 && filterFocus<8){
                    static const int bits[6]={0,5,2,1,4,3};
                    if(filterFocus<6){
                        /* Video filter now selects indexed AVI entries. */
                        if(!uploadPicker||(filterFocus!=1&&filterFocus!=2))draftFilterMask^=1u<<bits[filterFocus];
                    }else if(filterFocus==6){draftFilterMask^=FAVORITE_FILTER_BIT;
                    }else if(filterFocus==7){
                        collectFilterYears();draftMonthMask=dateMonthMask;draftYearMask=dateYearMask;
                        dateYearMode=false;dateYearPage=0;dateFocus=0;dateSelectorOpen=true;
                    }
                }
                if(!filterHeldSource && (down&(KEY_A|KEY_TOUCH)) && (filterFocus==8||filterFocus==9)){
                    filterHeldSource=(down&KEY_TOUCH)?1:2;filterHeldTarget=filterFocus;
                }
                if(filterHeldSource && (up&(filterHeldSource==1?KEY_TOUCH:KEY_A))){
                    int target=filterHeldTarget;filterHeldSource=0;filterHeldTarget=-1;
                    if(target==8){draftFilterMask=0;filterMask=0;dateMonthMask=0;dateYearMask=0;saveFilterMask();applyFilterAndKeepSelection();}
                    else if(target==9){filterMask=draftFilterMask;saveFilterMask();applyFilterAndKeepSelection();filterOpen=false;}
                }
            }
        } else if (popup) {
            /* B cancels a held action before it can be released. */
            if(down&KEY_B) {
                if(popupHeldSource) {popupCancelHeld=true;popupHeldTarget=-1;}
                else if(popupConfirm){popupConfirm=false;popupFocus=popupOptionFocusBeforeConfirm;}
                else {popup=false;popupLastX=popupX;}
            }
            if(popup && !popupHeldSource) {
                if(popupConfirm||uploadPicker) {
                    if(down&(KEY_DLEFT|KEY_DRIGHT))popupConfirmFocus^=1;
                } else {
                    if(popupFocus>=5){if(down&KEY_DLEFT)popupFocus=popupFocus==5?9:popupFocus==9?8:5;if(down&KEY_DRIGHT)popupFocus=popupFocus==8?9:popupFocus==9?5:8;if(down&(KEY_DUP|KEY_DDOWN))popupFocus=0;}
                    else {if(down&(KEY_DLEFT|KEY_DRIGHT))popupFocus^=1;
                    if(down&KEY_DUP)popupFocus=popupFocus<2?8:popupFocus-2;
                    if(down&KEY_DDOWN)popupFocus=popupFocus>=2?8:popupFocus+2;}
                }
            }
            if(popup && (down&KEY_A) && !popupHeldSource) {
                popupHeldSource=2;popupHeldTarget=(popupConfirm||uploadPicker)?6+popupConfirmFocus:popupFocus;
                popupCancelHeld=false;
            }
            if(popup && (down&KEY_TOUCH) && !popupHeldSource) {
                touchPosition t;hidTouchRead(&t);
                int hit=popupHit(t.px,t.py);
                if(hit>=0) {
                    popupHeldSource=1;popupHeldTarget=hit;popupCancelHeld=false;
                    if(hit<=3)popupFocus=hit;
                    if((popupConfirm||uploadPicker)&&(hit==6||hit==7))popupConfirmFocus=hit-6;else if(!popupConfirm&&(hit==5||hit==8||hit==9))popupFocus=hit;
                } else if(!popupConfirm && t.px>=popupX+30&&t.px<popupX+125&&t.py>=popupY&&t.py<popupY+22) {
                    popupDrag=true;popupDragTouch=t.px;popupDragOrigin=popupX;popupVelocity=0;
                } else if(!popupConfirm&&!videoGalleryView) {
                    /* Switch directly to another visible photograph while Options is open. */
                    int c=cols[density],r=rows[density];
                    float cw=300.0f/c,ch=156.0f/r;
                    if(!(t.px>=popupX&&t.px<popupX+150&&t.py>=popupY&&t.py<popupY+96) && t.px>=10&&t.px<310&&t.py>=29&&t.py<185) {
                        int col=(int)((t.px-(density==2?11:10))/cw),row=(int)((t.py-(density==2?31:29))/ch);
                        int cell=first+row*c+col;
                        if(col>=0&&col<c&&row>=0&&row<r&&cell<cellCount&&galleryCells[cell]>=0&&cell!=selectedCell) {
                            selectedCell=cell;selected=galleryCells[cell];previewAttempted=false;
                            touchQuickPreview=true;
                            if(uploadPicker||!thumbnailPriorityMode){galleryPreviewRequest=selected;prefer3D=photos[selected].hasMpo&&(uploadPicker||photos[selected].mode3D);}
                            openPopupAt(t.px,t.py);
                        }
                    }
                }
            }
            if(popup && popupHeldSource==1 && (held&KEY_TOUCH)) {
                touchPosition t;hidTouchRead(&t);
                int hit=popupHit(t.px,t.py);
                popupHeldTarget=hit;
                if((popupConfirm||uploadPicker) && (hit==6||hit==7))popupConfirmFocus=hit-6;
                else if(!popupConfirm&&hit>=0&&hit<=3)popupFocus=hit;
            }
            if(popupDrag && (held&KEY_TOUCH)) {
                touchPosition t;hidTouchRead(&t);
                int next=popupClampX(popupDragOrigin+t.px-popupDragTouch);
                popupVelocity=(next-popupFloatX)*0.45f;
                popupFloatX=next;popupX=next;
            }
            if(popupDrag && (up&KEY_TOUCH))popupDrag=false;
            if(!popupDrag && fabsf(popupVelocity)>0.15f) {
                float target=popupFloatX+popupVelocity;
                int bounded=popupClampX((int)target);
                if(bounded!=(int)target)popupVelocity*=-0.25f;
                popupFloatX=bounded;popupX=bounded;popupVelocity*=0.78f;
            }
            bool release=(popupHeldSource==1&&(up&KEY_TOUCH)) ||
                         (popupHeldSource==2&&(up&KEY_A));
            if(release) {
                int hit=popupHeldTarget;
                bool cancel=popupCancelHeld;
                popupHeldTarget=-1;popupHeldSource=0;popupCancelHeld=false;
                if(!cancel && popup) {
                    if(uploadPicker){if(hit==6){popup=false;popupLastX=popupX;uploadPickerSubmit();}else if(hit==7||hit==4){popup=false;popupLastX=popupX;}}
                    else if(popupConfirm) {
                        if(hit==6 || hit==7) {
                            if(hit==6) {
                                if(popupAction==3) {
                                    if(!viewLocked[selected]&&photos[selected].slExport&&photos[selected].hasMpo&&!photos[selected].hasJpg)
                                        {if(deleteSelectedStereoLabMpo())slr_post("Photo deleted",false);else slr_post("Delete failed",false);}
                                    popup=false;
                                } else if(popupAction==2&&!viewLocked[selected]) {
                                    char path[160];editSidecarPath(path,sizeof(path));remove(path);char editBak[168];snprintf(editBak,sizeof(editBak),"%s.bak",path);remove(editBak);
                                    viewSidecarPath(selected,path,sizeof(path));remove(path);
                                    viewSaved[selected]=false;viewLocked[selected]=false;
                                    photos[selected].hasSavedEdits=false;
                                    resetEditValues();viewZoom=slphoto_default_zoom(previewAspect,false);stereoShift=0;
                                    refreshEditedColors();popup=false;slr_post("View reset",false);
                                }
                            }
                            popupConfirm=false;popupFocus=popupOptionFocusBeforeConfirm;
                        }
                    } else if(hit==4) {popup=false;popupLastX=popupX;}
                    else if(hit==5) {
                        viewLocked[selected]=!viewLocked[selected];
                        /* Lock state is not an edit: persist it without creating a saved-view badge. */
                        if(!viewSaved[selected]){viewSavedZoom[selected]=viewZoom;viewSavedShift[selected]=stereoShift;}
                        saveViewForPhoto(selected);slr_post(viewLocked[selected]?"View locked":"View unlocked",false);
                    } else if(hit==8&&!viewLocked[selected]){
                        viewSaved[selected]=true;viewSavedZoom[selected]=viewZoom;viewSavedShift[selected]=stereoShift;saveViewForPhoto(selected);slr_post("View saved",false);
                    } else if(hit==9){if(popupCanDelete()){popupAction=3;popupConfirm=true;popupOptionFocusBeforeConfirm=popupFocus;popupConfirmFocus=1;}else slr_post("Delete unavailable for this file",false);
                    } else if(hit>=0&&hit<=3&&!popupOptionDisabled(hit)) {
                        if(photos[selected].isVideo){
                            if(hit==0){if(videoGalleryView)videoTogglePlayback();else{videoStart();if(videoPlayer){videoGalleryView=true;videoResolutionDivisor=1<<vp_values[VP_PREVIEW];videoTogglePlayback();}else slr_post("Video unavailable",false);}}
                            else if(hit==1){popup=false;if(videoGalleryView){videoGalleryView=false;videoResolutionDivisor=vp_divisor(vp_values[VP_RES],videoHardwareNew3DS);videoSeekTo(videoFrame);}else videoStart();}
                            else if(hit==2){if(videoGalleryView)videoStop();viewZoom=0;stereoShift=0;slr_post("View reset",false);}
                        }
                        else {
                        if(hit==0 && previewReady && previewSelected==selected && galleryPreviewRequest==selected) {
                            popup=false;editorOpen=true;sle_begin();
                        } else if(hit==3) {popup=false;shareStart(selected);
                        } else if(hit==2) {
                            popupAction=hit;popupConfirm=true;popupOptionFocusBeforeConfirm=popupFocus;popupConfirmFocus=1;
                        }
                        }
                    }
                }
            }
            if(popupHeldSource==2 && !(held&KEY_A) && !(up&KEY_A)) {
                popupHeldSource=0;popupHeldTarget=-1;popupCancelHeld=false;
            }
            if(popupHeldSource==1 && !(held&KEY_TOUCH) && !(up&KEY_TOUCH)) {
                popupHeldSource=0;popupHeldTarget=-1;popupCancelHeld=false;
            }
        } else {
            if (down & KEY_B) {
                if(uploadPicker){uploadPickerExit();continue;}
                /* Stop transient scroll gestures, retain loaded gallery state. */
                draggingScroll=false;
                gallerySyncScroll();
                pageRepeatDirection=0;pageRepeatAt=0;
                slgallery_suspendWork();
                inGallery=false;
                continue;
            }
            if (!uploadPicker && (down & KEY_X)) { cacheBuilding=false; showPreparing(); scanMedia();slload_end(); if(galleryProgressExit||sl_app_closing)break; }
            /* Both shoulder buttons support held page-repeat. */
            int repeatDir = (held & KEY_R) ? 1 : ((held & KEY_L) ? -1 : 0);
            u64 repeatNow=osGetTime();
            if (repeatDir != pageRepeatDirection || (down&(KEY_L|KEY_R))) {
                pageRepeatDirection=repeatDir;pageRepeatAt=repeatNow+350;
                if(repeatDir){pageMove(repeatDir);lastTappedPhotoCell=-1;}
            } else if(repeatDir&&repeatNow>=pageRepeatAt){
                pageMove(repeatDir);lastTappedPhotoCell=-1;pageRepeatAt=repeatNow+120;
            }
            u32 nav=slDpadRepeat(&galleryDpadRepeat,down,held,osGetTime());
            if (nav & KEY_DLEFT) {lastTappedPhotoCell=-1;moveSelection(-1);}
            if (nav & KEY_DRIGHT) {lastTappedPhotoCell=-1;moveSelection(1);}
            if (nav & KEY_DUP) {lastTappedPhotoCell=-1;moveSelection(-cols[density]);}
            if (nav & KEY_DDOWN) {lastTappedPhotoCell=-1;moveSelection(cols[density]);}
            if ((down & KEY_A) && photoCount) {
                if(uploadPicker)openPopup();
                else if(thumbnailPriorityMode)commitGalleryPreview();
                else openPopup();
                lastTappedPhotoCell=-1;
            }
            uiPressedButton=-1;
            if(held & KEY_TOUCH) {
                touchPosition pressed;hidTouchRead(&pressed);
                if(pressed.py>=190&&pressed.py<=216) {
                    if(pressed.px<34)uiPressedButton=0;
                    else if(pressed.px<65)uiPressedButton=1;
                    else if(pressed.px>=286)uiPressedButton=3;
                    else if(pressed.px>=255)uiPressedButton=2;
                }
            }
            if (down & KEY_TOUCH) {
                touchPosition t; hidTouchRead(&t);
                if(heartAllowed() && !heartFalling && t.px>=284 && t.py>=218){
                    heartDragging=true;heartRespawning=false;heartVY=0;heartVX=0;heartReturning=false;heartAge=0;
                    heartLastTouchX=t.px;heartLastTouchY=t.py;
                    /* The visible 36x22 hit rectangle maps to the full inverted heart. */
                    /* Interpolate grab correction: upper-right (-23,-23), lower-right (-16,-8). */
                    float grabT=fmaxf(0.0f,fminf(1.0f,(t.py-218.0f)/22.0f));
                    heartGrabDX=(t.px-284.0f)*(39.0f/36.0f)+(-23.0f+7.0f*grabT);
                    heartGrabDY=(t.py-218.0f)*(35.0f/22.0f)+(-23.0f+15.0f*grabT);
                    heartAngle=3.14159265f;heartAngularV=0;
                }
                else if(t.px>=294 && t.py<=23){filterOpen=true;draftFilterMask=filterMask;filterHeldSource=0;dateHeldSource=0;lastTappedPhotoCell=-1;}
                else if (t.py>=29 && t.py<185 && t.px>=10 && t.px<310) {
                    galleryWasMovingAtTouch=galleryKinetic || galleryTapSnap ||
                        fabsf(galleryRowsVelocity)>0.014f;
                    galleryTapSnap=false;galleryTapVelocity=0.0f;
                    galleryTouchCandidate=true;galleryTouchMoved=false;
                    galleryTouchStartX=t.px;galleryTouchStartY=t.py;
                    galleryTouchLastY=t.py;galleryTouchAge=0;
                    galleryTouchStartPos=galleryRowsPos;
                    galleryRowsVelocity=0;galleryKinetic=false;
                    int c=cols[density];
                    int col=(int)((t.px-(density==2?11:10))/(300.0f/c));
                    int row=(int)((t.py-(density==2?31:29))/(156.0f/rows[density])+galleryRowsPos);
                    galleryTouchStartCell=row*c+col;
                } else if (t.py>=190 && t.py<=219) {
                    if (t.px<34) {changeDensity(1);lastTappedPhotoCell=-1;}
                    else if (t.px<65) {pageMove(-1);lastTappedPhotoCell=-1;}
                    else if (t.px>=286) {changeDensity(-1);lastTappedPhotoCell=-1;}
                    else if (t.px>=255) {pageMove(1);lastTappedPhotoCell=-1;}
                    else if (t.py>=193 && t.px>=69 && t.px<=249) {
                                        float maxRows=galleryMaxRows();
                        float fraction=maxRows>0.0f?galleryRowsPos/maxRows:0.0f;
                        float knobCenter=78.0f+fraction*162.0f;
                        if(fabsf(t.px-knobCenter)<=11.0f) {
                        draggingScroll = true;
                        lastTappedPhotoCell=-1;
                        scrollToTouch(t.px);
                        }
                    }
                } else if (t.py>=220 && t.px<81) {if(uploadPicker){uploadPickerExit();continue;}sgs_begin();} else if(t.py>=220&&t.px<100&&!uploadPicker)sgs_begin();
                else if(t.py>=220 && t.px>=245) {viewZoom=slphoto_default_zoom(previewAspect,videoPlayer);stereoShift=0;}
            }
        }
        if(heartDragging){
            if(held&KEY_TOUCH){
                touchPosition t;hidTouchRead(&t);
                heartLastTouchX=t.px;heartLastTouchY=t.py;
                float targetX=t.px-heartGrabDX,targetY=t.py-heartGrabDY;
                heartVX+=(targetX-heartX)*0.25f;heartVY+=(targetY-heartY)*0.25f;
                heartVX*=0.64f;heartVY*=0.64f;
                heartX+=heartVX;heartY+=heartVY;
                float desiredAngle=(heartWideSwing?0.32f:0.18f)*heartVX+(heartWideSwing?0.15f:0.08f)*heartVY;
                float angleLimit=heartWideSwing?1.55f:0.8f;
                if(desiredAngle>angleLimit)desiredAngle=angleLimit;
                if(desiredAngle< -angleLimit)desiredAngle=-angleLimit;
                heartAngularV+=(desiredAngle-heartAngle)*(heartSlowStart && heartAge<36?0.035f:0.07f);
                heartAngularV*=0.70f;heartAngle+=heartAngularV;
                if(heartAge<60)heartAge++;
            }
            if(up&KEY_TOUCH){
                int pi=heartHitPhoto(heartLastTouchX,heartLastTouchY);
                if(pi>=0){
                    if(hiddenMode){
                        hiddenPhoto[pi]=!hiddenPhoto[pi];hiddenSavePending=true;dm_cacheClear();dm_warmed=false;
                        if(hiddenPhoto[pi])hiddenPurgeDiskCache(pi);
                        /* With Hidden filter OFF, membership has not changed. */
                        if(filterMask&FAVORITE_FILTER_BIT)favoriteFilterRefreshPending=1;
                    }else{favorite[pi]=!favorite[pi];favoriteSavePending=true;
                        if(filterMask&FAVORITE_FILTER_BIT)favoriteFilterRefreshPending=1;}
                    heartBlipX=heartX+2;heartBlipY=heartY;heartBlipFrames=30;
                    /* Immediately hide the heart, then bounce it back from below the screen. */
                    heartDragging=false;heartFalling=false;heartRespawning=true;
                    heartX=299;heartY=284;heartVX=0;heartVY=-8;heartAngle=3.14159265f;
                    heartRespawnFrames=0;
                }else{
                    heartDragging=false;heartFalling=true;heartRespawning=false;
                    heartVY+=2.5f;heartAngularV+=heartVX*0.008f;
                }
            }
        }
        heartStep();
        /* Keep following the stylus while held: never decode during a drag. */
        if (draggingScroll) {
            if (held & KEY_TOUCH) {
                touchPosition t; hidTouchRead(&t);
                scrollToTouch(t.px);
                lastTappedPhotoCell=-1;
            } else draggingScroll = false;
        }
        if(inGallery && !settings && !editorOpen && galleryTouchCandidate) {
            if(held & KEY_TOUCH) {
                touchPosition t;hidTouchRead(&t);
                int dy=t.py-galleryTouchStartY;
                galleryTouchAge++;
                if(abs(dy)>5)galleryTouchMoved=true;
                if(galleryTouchMoved) {
                    float rowHeight=156.0f/rows[density];
                    static const float dragSpeed[3]={1.64f,2.15f,2.46f};
                    float next=galleryTouchStartPos-(float)dy/rowHeight*dragSpeed[galleryScrollSpeed];
                    float max=galleryMaxRows();
                    /* Soft resistance at both ends; no blocks escape the viewport. */
                    if(next<0)next=next*0.22f;
                    if(next>max)next=max+(next-max)*0.22f;
                    static const float flickSpeed[3]={0.70f,0.95f,1.05f};
                    float instant=(galleryTouchLastY-t.py)/rowHeight*flickSpeed[galleryScrollSpeed];
                    float maxFlick=galleryScrollSpeed==2?0.25f:(galleryScrollSpeed==1?0.20f:0.17f);
                    if(instant>maxFlick)instant=maxFlick;
                    if(instant< -maxFlick)instant=-maxFlick;
                    galleryRowsVelocity=galleryRowsVelocity*0.70f+instant*0.30f;
                    galleryRowsPos=next;
                    galleryTouchLastY=t.py;
                    lastTappedPhotoCell=-1;
                    idleFrames=0;
                }
            }
            if(up & KEY_TOUCH) {
                galleryTouchCandidate=false;
                if(galleryTouchMoved) {
                    galleryKinetic=true;
                    if(galleryTouchAge>8 && fabsf(galleryRowsVelocity)<0.09f)
                        galleryRowsVelocity=0;
                } else {
                    int idx=galleryTouchStartCell;
                    if(idx>=0 && idx<cellCount && galleryCells[idx]==-1){
                        /* Date cards use the original blue artwork. */
                        lastTappedPhotoCell=-1;
                    }else if(idx>=0 && idx<cellCount && galleryCells[idx]>=0) {
                        if(uploadPicker&&!galleryWasMovingAtTouch){selectCell(idx,1);commitGalleryPreview();openPopupAt(galleryTouchStartX,galleryTouchStartY);lastTappedPhotoCell=-1;}else if(!thumbnailPriorityMode && !galleryWasMovingAtTouch && lastTappedPhotoCell==idx && selectedCell==idx){
                            openPopupAt(galleryTouchStartX,galleryTouchStartY);
                            lastTappedPhotoCell=-1;
                        }else{
                            float beforeTap=galleryRowsPos;
                            selectCell(idx,1);
                            touchQuickPreview=true;
                            if(galleryWasMovingAtTouch) {
                                /* Only interrupting an active flick triggers a
                                   springy settle to the tapped photograph. */
                                float targetRow=(float)(idx/cols[density]);
                                float maxRow=galleryMaxRows();
                                if(targetRow>maxRow)targetRow=maxRow;
                                if(targetRow<0)targetRow=0;
                                galleryRowsPos=beforeTap;
                                galleryTapTarget=targetRow;
                                galleryTapVelocity=(targetRow>=beforeTap?0.035f:-0.035f);
                                galleryTapSnap=true;
                                galleryKinetic=true;
                            } else {
                                /* Ordinary photo selection does not scroll or bounce. */
                                galleryKinetic=false;
                                galleryTapSnap=false;
                                galleryRowsVelocity=0.0f;
                                galleryTapVelocity=0.0f;
                            }
                            if(thumbnailPriorityMode)commitGalleryPreview();
                            lastTappedPhotoCell=idx;idleFrames=0;
                        }
                    }
                }
            }
        }
        if(selected!=previewSelectionTracked){previewSelectionTracked=selected;previewSelectionFrames=0;}
        if(videoGalleryView&&!popup){videoStop();}
        if(inGallery && !videoPlayer && photoCount && cellCount && (galleryPreviewRequest<0||(uploadPicker&&galleryPreviewRequest!=selected)))commitGalleryPreview();
        else if(previewSelectionFrames<1000)previewSelectionFrames++;
        if(inGallery && !videoPlayer && !settings && !editorOpen)galleryScrollTick();
        if(inGallery && settings && !videoPlayer && !sharePanel){
            if(galleryPreviewRequest>=0 && galleryPreviewRequest<photoCount){
                if(slider3DActive && photos[galleryPreviewRequest].hasMpo)prefer3D=true;
                updatePreview();
            }
        }
        if (inGallery && !videoPlayer && photoCount && !settings && !editorOpen && !sharePanel) {
            if(!galleryKinetic && !galleryTouchCandidate && !draggingScroll)ensureVisible();
            if(!galleryKinetic && !galleryTouchCandidate && !draggingScroll && fabsf(galleryRowsPos-first/cols[density])>0.01f)gallerySyncScroll();
            /* Selection transitions are handled by updatePreview(), preserving the last image. */
            if (down || (held & KEY_TOUCH) || draggingScroll || galleryKinetic) idleFrames = 0;
            else if (idleFrames < 1000) idleFrames++;
            /* Interleave independent JPEG jobs. Neither decoder waits for the
               other to finish; both yield after small batches each frame. */
            if((uploadPicker&&!galleryTouchCandidate&&!draggingScroll&&!galleryKinetic) || (!heartDragging && !heartFalling && !heartRespawning && heartBlipFrames==0 && (idleFrames>=3 || previewJob.active || previewAttempted || previewSelected!=galleryPreviewRequest) &&
               (!galleryTouchCandidate && !draggingScroll && (!galleryKinetic || galleryTapSnap))))
                updatePreview();
            /* Prioritize responsive scrolling over JPEG decoding at 2x/fast.
               Existing partial jobs remain queued and resume when settled. */
            galleryDecodeFrame++;
            bool movingGallery=galleryKinetic || galleryTouchCandidate || draggingScroll || galleryTapSnap;
            bool allowThumbWork=(!movingGallery || galleryTapSnap) && !heartDragging && !heartFalling && !heartRespawning && heartBlipFrames==0;
            bool needSelected=selectedCell>=0&&selectedCell<cellCount&&galleryCells[selectedCell]==selected&&findThumb(selectedCell)<0;
            if(allowThumbWork && needSelected && thumbJob.active && (thumbJob.photo!=selected || thumbCell[thumbJob.slot]!=selectedCell)){
                int slot=thumbJob.slot;
                if(thumbCacheBuildPhoto==thumbJob.photo){thumbCacheBuildPhoto=-1;if(thumbCacheBackgroundIndex>0)thumbCacheBackgroundIndex--;}
                cancelThumbJob();thumbCell[slot]=-1;thumbReady[slot]=false;thumbFailed[slot]=false;
            }
            bool urgent=needSelected || (thumbJob.active&&thumbJob.photo==selected);
            bool thumbTurn=thumbnailPriorityMode || !previewJob.active || urgent || (!thumbJob.active&&thumbCacheMode&&thumbCacheAtlas) || galleryDecodeFrame%2==0;
            if(allowThumbWork && thumbTurn && (!galleryTapSnap || urgent)){
                if(thumbJob.active)stepThumbJob();
                else if(idleFrames>=2 || urgent || !visibleThumbsSettled()){u64 cacheStart=osGetTime();for(int batch=0;batch<(thumbCacheMode&&thumbCacheAtlas?4:1);batch++){unsigned before=cacheClock;loadOneVisible();if(thumbJob.active||cacheClock==before||osGetTime()-cacheStart>=3)break;}}
            }
            /* Starting a thumbnail job never blocks a preview step. */
        }
        /* EDIT must not suspend an in-flight right-eye decode. */
        if(inGallery && editorOpen && !videoPlayer && !settings &&
           previewSelected==selected && galleryPreviewRequest==selected)
            updatePreview();
        if(editorOpen)slep_sync();
        if(videoPlayer)videoPlaybackTick();
        /* Cache progress is live in Settings: advance one bounded JPEG batch per frame.
           Background work never competes with scrolling or preview decoding. */
        if(inGallery && settings && settingsPage==4 && thumbCacheApplying){
            if(thumbJob.active)stepThumbJob();
            else thumbCacheBackgroundStep();
        }
        /* Commit the favorite only after the blip animation.  A slow SD write
           must never freeze the visible heart/blip mid-frame. */
        if(!videoPlayer && (favoriteSavePending||hiddenSavePending||favoriteFilterRefreshPending) && !heartDragging && heartBlipFrames==0){
            if(favoriteSavePending){saveFavorites();favoriteSavePending=false;}
            if(hiddenSavePending){
                if(saveHidden()){hiddenSavePending=false;hiddenSaveError=false;}
                else {hiddenSaveError=true;hiddenSavePending=false;}
            }
            if(favoriteFilterRefreshPending){
                hiddenReflowOnePhoto();
                favoriteFilterRefreshPending=0;
            }
        }
        if(sl_app_closing)break;
        /* Badge filesystem lookups must not compete with wheel/shoulder input. */
        if(!uploadPicker&&inGallery && !videoPlayer && !sharePanel && !settings && !heartDragging && !heartFalling && !heartRespawning && heartBlipFrames==0 && !draggingScroll && !galleryKinetic &&
           !inventoryNeedsVerify && !previewJob.active && previewReady && idleFrames>=120 && idleFrames%12==0)
            thumbCacheBackgroundStep();
        if(!uploadPicker&&inGallery && !videoPlayer && !sharePanel && !settings && !heartDragging && !heartFalling && !heartRespawning && heartBlipFrames==0 && !draggingScroll && !galleryKinetic && idleFrames>=15 && idleFrames%6==0 && visibleThumbsSettled())
            updateVisibleBadge();
        if(!sharePanel&&thumbCacheMode&&thumbCacheAtlas&&ga_dirty&&!thumbJob.active&&idleFrames>=120&&idleFrames%120==0)if(!ga_flush())thumbCacheFailures++;
        if(thumbCacheMode&&!thumbCacheAtlas&&!sharePanel && thumbCacheIndexDirty && idleFrames>=120 && idleFrames%120==0 && !thumbJob.active)thumbCacheSaveIndex();
        /* Verification competes with neither the selected photo nor active navigation.
           Empty/stale galleries must still make progress even without a preview. */
        if(!uploadPicker&&inGallery&&!videoPlayer&&!sharePanel&&!settings&&!editorOpen&&!popup&&!filterOpen&&!dateSelectorOpen&&
           !heartDragging&&!heartFalling&&!heartRespawning&&!heartBlipFrames&&!draggingScroll&&!galleryKinetic&&!galleryTouchCandidate&&!galleryTapSnap&&
           !down&&!held&&!up&&!previewJob.active&&!thumbJob.active&&!favoriteSavePending&&!hiddenSavePending&&!favoriteFilterRefreshPending&&
           ((idleFrames>=12&&visibleThumbsSettled())||!cellCount||!photoCount)){u64 start=osGetTime();for(int step=0;step<4&&inventoryNeedsVerify&&osGetTime()-start<3;step++)inventoryStep();}
        if(sl_app_closing)break;
        if(!slider3DActive)stereoRevealWasOn=false;
        if(slider3DActive && rightPreviewReady && prefer3D){
            if(revealReplay || (revealTrigger==0 && stereoRevealPending) || (revealTrigger==1 && (stereoRevealPending || !stereoRevealWasOn))){
                revealManualActive=revealReplay;stereoRevealFrame=0;stereoRevealPending=false;revealReplay=false;
            }else if(stereoRevealFrame<revealFrames)stereoRevealFrame++;
            if(stereoRevealFrame>=revealFrames)revealManualActive=false;
            stereoRevealWasOn=true;
        }
        if(revealTrigger==0 && !slider3DActive && rightPreviewReady)stereoRevealPending=false;
        if(borderTransitionFrames<30)borderTransitionFrames++;
        slr_tick(osGetTime());
        bool staticWallpaperVisible=!inGallery&&(sw_static||(sw_datamosh&&!dm_current))&&(!sls_active||sls_age<1.05f);
        if(slstatic_ready&&!staticWallpaperVisible&&!slstatic_wanted&&slstatic_notice.shown<=0)slstatic_free();
        slstatic_wanted=NULL;
        cropDashTick++;
        if(sharePanel||(editorOpen&&sle_modal==3)||gh_state>=4||sw_menu||inGallery)slc_loadFont();
        else if(!slc_mode&&slc_fontReady){C3D_TexDelete(&slc_font);slc_fontReady=false;}
        C2D_TextBufClear(textBuf);
        float socialPhase=sls_active?slh_clamp(sls_age/.42f,0,1):0;
        slsocial_flatten=1-slh_smooth(socialPhase);
        sw_socialPhase=socialPhase;
        slsocial_frameZoom=1+.28f*socialPhase*socialPhase*socialPhase;
        slsocial_frameAlpha=1-slh_smooth((socialPhase-.50f)/.50f);
        SlWallpaperFrame wallFrame=slwall_prepare(cstick,down,held,up);
        int memScreen=inGallery?(videoPlayer?2:editorOpen?3:1):(sls_active?4:0);
        int memWallpaper=wpu_active();
        if(memScreen!=slmem_lastScreen||memWallpaper!=slmem_lastWallpaper||wpu_battery!=slmem_lastBattery){
            char event[80];
            snprintf(event,sizeof event,"screen_%d_wallpaper_%d_battery_%d",memScreen,memWallpaper,wpu_battery);
            slmem_event(event);
            slmem_lastScreen=memScreen;slmem_lastWallpaper=memWallpaper;slmem_lastBattery=wpu_battery;
        }
        bool wpu_renderNow=wallFrame.render;
        u64 slgpu_syncStart=(!inGallery&&slsc_showFps)?osGetTime():0;
        u64 slbench_sync=slbench_begin();
        bool frameReady=C3D_FrameBegin(C3D_FRAME_SYNCDRAW);
        slbench_end(SLB_frame_begin,slbench_sync);
        if(!frameReady)continue;
        
        if(slgpu_syncStart)slprof_syncWaitSum+=(float)(osGetTime()-slgpu_syncStart);
        if(!sw_menu&&wpu_artReady){C3D_TexDelete(&wpu_art);wpu_artReady=false;}
        slwall_updateGpu(wallFrame);
        if(wpu_renderNow){
        u64 slbench_eyeStart=slbench_begin();
        C2D_TargetClear(topTarget, inGallery?navy:slbm_sky());
        slwall_drawEye(false);
        slstatic_ribbon(false);slr_draw(!sls_active&&!inGallery);
        slbench_end(SLB_top_left,slbench_eyeStart);slbench_eyeStart=slbench_begin();
        /* With the physical slider fully down, only the left LCD image is
         * visible. Keep gallery/social/debug paths and the first stereo frame
         * on the established dual-target path. */
        if(inGallery||sls_active||slh_debug||osGet3DSliderState()>0.f){
            C2D_TargetClear(topRightTarget, inGallery?navy:slbm_sky());
            slwall_drawEye(true);
            slstatic_ribbon(true);slr_draw(!sls_active&&!inGallery);
            slbench_end(SLB_top_right,slbench_eyeStart);
        }else slprof_frameDone();
        }
        u64 slbench_bottomStart=slbench_begin();
        /* Isolate Citro3D state leakage after the splash GPU pass. */
        if(!inGallery && (slgpu_diag_mode==2 || slgpu_diag_mode==3)){
            C3D_DepthTest(false,GPU_ALWAYS,GPU_WRITE_COLOR);
            C3D_CullFace(GPU_CULL_NONE);
        }
        /* Rebind Citro2D shader, vertex attributes, buffers and texture env
           after custom Citro3D splash draw. SceneBegin alone does not
           necessarily restore all of these GPU registers. */
        C2D_Prepare();
        C2D_TargetClear(bottomTarget, cream);
        C2D_SceneBegin(bottomTarget);
        C3D_DepthTest(true,GPU_GEQUAL,GPU_WRITE_ALL);
        if(!inGallery){
            if(slh_debug || !slh_ready)sl3dBottom();else if(!sls_active||sls_age<.68f)slh_draw();
            if(sw_menu)wpu_draw();
            if(sls_active)sls_bottom();
            if(slc_mode)slc_draw();
            if(slwelcome_open)slwelcome_draw();
            if(!slwelcome_open&&!slh_debug&&slh_ready&&!sls_active&&(slc_mode==0||(slc_mode==1&&!slc_previewSaved))&&!sw_menu&&!slh_socialPending&&!slbench_active&&!gh_state&&!uploadPickerQueuedAt)sluu_draw(slc_mode==1);
            if(slh_debug && slterrain_menu){
             const char *scope=(slsc_page==1||slsc_page==8)?"GLOBAL":(slsc_page==5?"PER MESH":"PER BIOME");
             if(slsc_page==0||slsc_page==2||slsc_page==3||slsc_page==4||slsc_page==9)scope="G=ALL B=BIOME";
             if(slsc_page==7)scope="DESERT ONLY";
             if(slsc_page==10)scope="PER BIOME EDGE";
             if(slsc_page==11||slsc_page==12)scope="PER BIOME";
             if(slsc_page==13)scope="DESERT EVENT";
             C2D_DrawRectSolid(229,197,.997f,89,16,C2D_Color32(31,48,65,235));
             printTextZ(scope,232,200,.998f,.28f,C2D_Color32(255,255,255,255));
            }

            char diagLine[80];
            snprintf(diagLine,sizeof(diagLine),"TERRAIN 64 / ROAD 25%% / 6 OCLOCK");
            if(slh_debug)printTextZ(diagLine,8,222,0.999f,0.33f,C2D_Color32(20,20,20,255));
        }else drawBottom();
        if(sharePanel){
            if(uiReady[6]){drawFilterWindow(40,20,240,210,.985f);drawInfoPill(40,44,164,.986f);}
            else C2D_DrawRectSolid(40,20,.985f,240,210,cream);
            printTextZ("QR SHARE",48,22,.991f,.53f,white);
            if(uiReady[9])drawUiCrop(shareTouch==2?10:9,0,0,17,16,257,22,.993f);
            if(uiReady[7])drawUiCrop(7,(shareTouch==1?3:1)*75,0,70,30,203,41,.990f);
            else C2D_DrawRectSolid(205,45,.990f,65,18,blue);
            slqr_alignText(shareActive?"STOP":"RESUME",238,55,.995f,.33f,dark,true);
            char size[24],name[160];if(shareOriginalBytes>=1000000ULL)snprintf(size,sizeof(size),"%.1fMB",shareOriginalBytes/1000000.0);else snprintf(size,sizeof(size),"%.0fKB",ceil(shareOriginalBytes/1000.0));snprintf(name,sizeof(name),"%.20s · %s",shareName,size);
            slqr_alignText(name,50,56,.995f,.32f,dark,false);
            float addressEnd=slqr_label(2,"Address:",48,80,.80f,navy);
            /* Fit the longer private QR URL without overlapping the dialog edge. */
            float urlScale=fminf(1.10f,(270.f-addressEnd-3.f)/fmaxf(1.f,strlen(shareUrl)*6.f));
            slqr_label(1,shareUrl,addressEnd+3,80,urlScale,dark);
            char line[64];snprintf(line,sizeof(line),"Sent:%luKB",shareBytesSent/1024UL);printTextZ(line,190,94,.995f,.30f,dark);
            snprintf(line,sizeof(line),"Req:%u",shareRequestCount);printTextZ(line,190,122,.995f,.30f,dark);
            snprintf(line,sizeof(line),"Err:%u",shareErrorCount);printTextZ(line,190,136,.995f,.30f,dark);
            const char *opts[3]={shareWantMpo?"MPO ON":"MPO OFF",shareWantSbs?"SBS JPEG ON":"SBS JPEG OFF","ADD MORE"};
            for(int i=0;i<3;i++){
                bool disabled=i==2||!shareIsMpo();int by=154+i*23;
                if(uiReady[7])drawUiCrop(7,(shareTouch==i+3?3:1)*75,disabled?34:0,70,27,186,by-4,.990f);
                else C2D_DrawRectSolid(189,by,.990f,64,18,disabled?cream:blue);
                slqr_alignText(opts[i],221,by+9,.995f,.30f,disabled?C2D_Color32(125,125,120,255):dark,true);
            }
            C2D_DrawRectSolid(47,86,.996f,134,134,C2D_Color32(173,172,165,255));
            C2D_DrawRectSolid(48,87,.9965f,132,132,white);
            if(shareQrEncoded&&(!shareActive||shareQrReady)){const float qx=56,qy=95,scale=4;
                float progress=shareActive?fminf(1,(osGetTime()-shareQrRevealAt)/600.f):1;
                u32 ink=shareActive?C2D_Color32(0,0,0,255):C2D_Color32(191,191,191,255);
                for(int yy=0;yy<29;yy++)for(int xx=0;xx<29;xx++)if(slqr_modules[yy][xx]){
                    /* Deterministic permutation of all 841 cells, each pops at full size. */
                    unsigned rank=((unsigned)(yy*29+xx)*389u+97u)%841u;
                    if(rank<progress*841)C2D_DrawRectSolid(qx+xx*scale,qy+yy*scale,.997f,scale,scale,ink);
                }
            }
        }
        gh_draw();
        if(slbench_active)slbench_draw();
        slbench_end(SLB_bottom_draw,slbench_bottomStart);
        u64 slgpu_endStart=(!inGallery&&slsc_showFps)?osGetTime():0;
        SLBENCH_CALL(frame_end,C3D_FrameEnd(0));
        if(!inGallery&&!sls_active){slsc_tickFps();wpu_noteFrame(osGetTime(),wpu_renderNow);}
        if(slgpu_endStart)slprof_frameEndSum+=(float)(osGetTime()-slgpu_endStart);
        slbench_frame(wpu_renderNow);
        /* Wallpaper cadence is independent of the bottom-screen frame. */
    }
    if(slbench_active)slbench_stop("application exit");
    sl_app_closing=true;
    slmem_event("shutdown_begin");
    sl_shutdown_log("begin",true);
    sl_shutdown_log(updateAction?"reason: update transaction":exitByStart?"reason: START confirmed":"reason: app lifecycle or other exit",false);
    slf_requestStop();
    sl_shutdown_log("GPU queue drain",false);
    sl_gpu_idle();
    sl_shutdown_log("inventory and video",false);
    inventoryCancel();
    videoStop();
    if(photos!=galleryPhotos){free(photos);photos=galleryPhotos;}
    if(videoAudioInitialized)ndspExit();
    sl_shutdown_log("QR share and gallery jobs",false);
    /* Do not start a potentially blocking SD transaction after HOME exit. Previous committed pages survive. */
    if(!sl_app_suspended&&thumbCacheMode&&thumbCacheAtlas&&ga_dirty)ga_flush();
    free(ga_write);ga_write=NULL;ga_dirty=false;
    shareStop();
    clearPreview();
    releaseHeldPreview();
    clearThumbs();
    free(galleryPhotos);galleryPhotos=photos=NULL;
    for(int ac=0;ac<ALBUM_COLOR_COUNT;ac++)if(albumColorReady[ac])C3D_TexDelete(&albumColorTex[ac]);
    for(int m=0;m<3;m++) if(featherReady[m]) C3D_TexDelete(&featherTextures[m]);
    for(int d=0;d<7;d++)if(dateTexReady[d])C3D_TexDelete(&dateTex[d]);
    sl_shutdown_log("social detail and microphone",false);
    if(sld_open)sld_leave();
    slfilm_free();
    sld_save();
    sl_shutdown_log("social worker join",false);
    sls_close();slf_stop();
    sl_shutdown_log("social cleanup complete",false);
    if(slmini_ready)C3D_TexDelete(&slmini_tex);
    if(slmedium_ready)C3D_TexDelete(&slmedium_tex);
    sl_shutdown_log("preparing popup and static textures",false);
    if(wpu_dirty&&!sl_app_suspended)wpu_saveSettings();
    wpu_releaseArt();
    slload_end();sgs_end();sle_free();
    sl_shutdown_log("swirl, snowflake and biome textures",false);
    slwall_releaseAll();
    slh_close();
    for(int i=0;i<22;i++)if(uiReady[i]){C3D_TexDelete(&uiTex[i]);uiReady[i]=false;}
    for(int i=0;i<9;i++)if(slpng_ready[i]){C3D_TexDelete(&slpng_tex[i]);slpng_ready[i]=false;}
    if(slc_fontReady){C3D_TexDelete(&slc_font);slc_fontReady=false;}
    slmem_event("shutdown_resources_released");
    sl_shutdown_log("C2D_Fini",false);
    C2D_TextBufDelete(textBuf);
    C2D_Fini();
    sl_shutdown_log("C3D_Fini",false);
    sl_app_uninstall();
    C3D_Fini();
    sl_shutdown_log("gfxExit",false);
    gfxSet3D(false);
    romfsExit();
    if(updateAction&&!sl_app_suspended){
        consoleInit(GFX_BOTTOM,NULL);slu_installProgress=slu_consoleProgress;slu_step("Preparing installation");
        const char *error=updateAction==1?slu_install(updateTarget):slu_restore(updateTarget,runningPrevious?SLU_PREVIOUS:runningBackup?SLU_BACKUP:NULL);
        sl_shutdown_log(error?error:"update transaction verified; returning to loader",false);
        slu_installProgress=NULL;
        printf("\x1b[2J\x1b[H%s\n\n%s\nPress START to return to Homebrew.\n",error?"Update operation did not complete":"Update operation complete",error?error:"Relaunch StereoLab manually.");
        /* Lifecycle hook has been removed; APT main loop is safe here. */
        while(aptMainLoop()){hidScanInput();if(hidKeysDown()&KEY_START)break;gspWaitForVBlank();}
    }
    gfxExit();
    sl_shutdown_log("complete; returning to loader",false);
    return 0;
}
