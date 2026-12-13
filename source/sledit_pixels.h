/* Stereo JPEG offset, preview color processing and edit sidecar paths.
 * Internal implementation: include from main.c in dependency order. */
/* Locate the MPO second eye after the actual first JPEG EOI. Scanning for
   an arbitrary FF D9 / FF D8 pair can mistake EXIF thumbnails for the eye. */
static long secondJpegOffset(const char *path){
    FILE *fp=fopen(path,"rb");
    if(!fp)return -1;
    long firstEnd=shareMpoFirstJpegSize(fp),result=-1;
    if(firstEnd>=0 && fseek(fp,0,SEEK_END)==0){
        long total=ftell(fp);
        if(firstEnd<total && fseek(fp,firstEnd,SEEK_SET)==0){
            long scan=firstEnd;
            while(scan<total && scan-firstEnd<65536){
                int b=fgetc(fp);
                if(b==EOF)break;
                if(b==0xff){
                    int next=fgetc(fp);
                    if(next==0xd8){result=scan;break;}
                    if(next==EOF)break;
                    scan+=2;
                }else scan++;
            }
        }
    }
    fclose(fp);
    return result;
}

/* Input buffers are GPU-tiled ABGR. Process RGB in linear row order,
   then upload a new tiled texture. Both eyes use identical settings. */
static void updateColorTexture(C3D_Tex *tex, unsigned char *original) {
    if(!original) return;
    const int w=PREVIEW_W,h=PREVIEW_H;
    const size_t bytes=(size_t)w*h*4;
    unsigned char *adjusted=linearAlloc(bytes);
    unsigned char *rgb=malloc((size_t)w*h*3);
    if(!adjusted || !rgb) {
        if(adjusted)linearFree(adjusted);
        free(rgb); return;
    }
    const float exposure=powf(2.0f,editAdj[ADJ_EXPOSURE]*0.0025f);
    const float contrast=1.0f+editContrast*0.0016f;
    const float saturation=1.0f+editAdj[ADJ_SATURATION]*0.0018f;
    const float hue=editAdj[ADJ_HUE]*0.0013f;
    const float gamma=powf(2.0f,-editAdj[ADJ_GAMMA]*0.0012f);
    const bool hueActive=editAdj[ADJ_HUE]!=0;
    const float hueCo=hueActive?cosf(hue):1.0f;
    const float hueSi=hueActive?sinf(hue):0.0f;
    const bool toneActive=editAdj[ADJ_SHADOWS] || editAdj[ADJ_HIGHLIGHTS];
    const bool saturationActive=editAdj[ADJ_SATURATION] || editAdj[ADJ_VIBRANCE];
    const bool levelsActive=editAdj[ADJ_BLACK] || editAdj[ADJ_WHITE] || editAdj[ADJ_GAMMA];
    unsigned char baseLut[256];
    for(int i=0;i<256;i++) {
        float v=clampUnit(((i/255.0f)*exposure-0.5f)*contrast+0.5f+editBrightness*0.20f/255.0f);
        baseLut[i]=(unsigned char)(v*255.0f+0.5f);
    }
    const float black=editAdj[ADJ_BLACK]*0.00035f;
    const float white=1.0f-editAdj[ADJ_WHITE]*0.00035f;
    for(int y=0;y<h;y++) for(int x=0;x<w;x++) {
        int m=0;
        for(int bit=0;bit<3;bit++) {
            m|=((x>>bit)&1)<<(2*bit);
            m|=((y>>bit)&1)<<(2*bit+1);
        }
        int sx=editMirror?w-1-x:x, sy=editMirrorV?h-1-y:y;
        m=0;
        for(int bit=0;bit<3;bit++) {
            m|=((sx>>bit)&1)<<(2*bit);
            m|=((sy>>bit)&1)<<(2*bit+1);
        }
        int off=(((sy/8)*(w/8)+(sx/8))*64+m)*4;
        float c[3]={original[off+3]/255.0f,original[off+2]/255.0f,original[off+1]/255.0f};
        c[0]=baseLut[original[off+3]]/255.0f;
        c[1]=baseLut[original[off+2]]/255.0f;
        c[2]=baseLut[original[off+1]]/255.0f;
        float lum=clampUnit(c[0]*0.2126f+c[1]*0.7152f+c[2]*0.0722f);
        if(toneActive) {
            float shadow=(1.0f-lum)*(1.0f-lum);
            float highlight=lum*lum;
            for(int k=0;k<3;k++)
                c[k]=clampUnit(c[k]+editAdj[ADJ_SHADOWS]*0.00045f*shadow
                                    +editAdj[ADJ_HIGHLIGHTS]*0.00045f*highlight);
        }
        lum=clampUnit(c[0]*0.2126f+c[1]*0.7152f+c[2]*0.0722f);
        if(saturationActive) {
            float maxc=fmaxf(c[0],fmaxf(c[1],c[2]));
            float minc=fminf(c[0],fminf(c[1],c[2]));
            float chroma=maxc-minc;
            float vib=1.0f+editAdj[ADJ_VIBRANCE]*0.0018f*(1.0f-chroma);
            for(int k=0;k<3;k++) c[k]=lum+(c[k]-lum)*saturation*vib;
        }
        /* Hue rotation around the grayscale axis, preserving luminance approximately. */
        if(hueActive) {
        float co=hueCo,si=hueSi;
        float r=c[0],g=c[1],b=c[2];
        c[0]=r*(0.213f+co*0.787f-si*0.213f)
            +g*(0.715f-co*0.715f-si*0.715f)
            +b*(0.072f-co*0.072f+si*0.928f);
        c[1]=r*(0.213f-co*0.213f+si*0.143f)
            +g*(0.715f+co*0.285f+si*0.140f)
            +b*(0.072f-co*0.072f-si*0.283f);
        c[2]=r*(0.213f-co*0.213f-si*0.787f)
            +g*(0.715f-co*0.715f+si*0.715f)
            +b*(0.072f+co*0.928f+si*0.072f);
        }
        float range=fmaxf(0.1f,white-black);
        for(int k=0;k<3;k++) {
            float v=levelsActive?powf(clampUnit((c[k]-black)/range),gamma):clampUnit(c[k]);
            if(editInvert)v=1.0f-v;
            rgb[((size_t)y*w+x)*3+k]=(unsigned char)(clampUnit(v)*255.0f+0.5f);
        }
    }
    for(int y=0;y<h;y++) for(int x=0;x<w;x++) {
        size_t p=((size_t)y*w+x)*3;
        int m=0;
        for(int bit=0;bit<3;bit++) {
            m|=((x>>bit)&1)<<(2*bit);
            m|=((y>>bit)&1)<<(2*bit+1);
        }
        int off=(((y/8)*(w/8)+(x/8))*64+m)*4;
        adjusted[off]=255;
        for(int k=0;k<3;k++) {
            float v=rgb[p+k];
            if(editAdj[ADJ_SHARPEN]>0 && x>0 && y>0 && x<w-1 && y<h-1) {
                float neighbor=(rgb[p-3+k]+rgb[p+3+k]+
                    rgb[p-w*3+k]+rgb[p+w*3+k])*0.25f;
                v+=editAdj[ADJ_SHARPEN]*0.0033f*(v-neighbor);
            }
            if(v<0) v=0;
            if(v>255) v=255;
            adjusted[off+3-k]=(unsigned char)(v+0.5f);
        }
    }
    unsigned char **cached=(original==baseLeft)?&exportLeft:&exportRight;
    if(!*cached) *cached=malloc(bytes);
    if(*cached) memcpy(*cached,adjusted,bytes);
    C3D_TexUpload(tex,adjusted);
    linearFree(adjusted);
    free(rgb);
}

static void refreshEditedColors(void) {
    if(previewReady && baseLeft) updateColorTexture(&previewTex,baseLeft);
    if(rightPreviewReady && baseRight) updateColorTexture(&rightPreviewTex,baseRight);
}


/* Per-photo edit sidecars. Originals are never changed. */
typedef struct {
    unsigned magic,version;
    int crop, mirrorH,mirrorV,brightness,contrast;
    int adj[ADJ_COUNT];
} EditRecord;
typedef struct { EditRecord old; int invert,eye,vcrop; float panX,panY,vertical,zoom,shift; } EditRecordV2;
static void editSidecarPathForPhoto(int index,char *out,size_t cap) {
    const unsigned char *p=(const unsigned char *)photos[index].stem;
    unsigned hash=2166136261u;
    while(*p) {hash^=*p++;hash*=16777619u;}
    snprintf(out,cap,"sdmc:/3ds/StereoLab/data/edits/%08lX.dat",(unsigned long)hash);
}
static void editSidecarPath(char *out,size_t cap) {
    editSidecarPathForPhoto(selected,out,cap);
}
static void ensureEditDir(void) {
    mkdir("sdmc:/3ds",0777);
    mkdir("sdmc:/3ds/StereoLab",0777);
    mkdir("sdmc:/3ds/StereoLab/data/edits",0777);
}
