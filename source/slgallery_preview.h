/* Incremental stereo preview and reveal textures.
 * Internal implementation: include from main.c in dependency order. */
/* Incremental JPEG preview pipeline: input is polled between small batches of
   scanlines and GPU tile rows. Unlike the old blocking loadPreview(), this
   continues while the Options dialog is open. */
typedef struct {
    FILE *fp;
    struct jpeg_decompress_struct jpg;
    struct JpegError error;
    bool created,active;
    int phase,eye;
    unsigned w,h,convertY;
    unsigned char *pixels,*gpu;
    char path[PATH_LEN];
    long offset;
} PreviewJob;
static PreviewJob previewJob;
/* True only after the current left-eye JPEG header established its aspect. */
static bool previewAspectKnown=false;
/* Stereo reveal runs only on the right-eye display, without blocking input. */
static int stereoRevealFrame=40;
static bool stereoRevealPending=false;
static bool stereoRevealWasOn=false;
/* 1.4.182: persistent 3D reveal style (0=off,1=rubber,2=ripple,3=slide)
   and duration in frames. A small separate preference file keeps existing
   gallery/export preference formats untouched. */
static int revealStyle=1;
static int revealFrames=24; /* Faster default: 1.67x the previous 40-frame reveal. */
/* 0=only when a new right eye finishes, 1=every stereo activation, 2=never */
static int revealTrigger=0;
static int revealQuality=0; /* 0 full, 1 smooth (half warp update rate) */
static bool gradientBorders=false;
static bool revealReplay=false,revealManualActive=false;
static void saveRevealPrefs(void){
    mkdir("sdmc:/3ds/StereoLab",0777);
    FILE *f=fopen("sdmc:/3ds/StereoLab/data/settings/reveal_v1.cfg","wb");
    if(f){fprintf(f,"%d %d %d %d %d\n",revealStyle,revealFrames,revealTrigger,revealQuality,gradientBorders?1:0);fclose(f);}
}
static void loadRevealPrefs(void){
    FILE *f=fopen("sdmc:/3ds/StereoLab/data/settings/reveal_v1.cfg","rb");
    if(!f)return;
    int style=1,frames=40,trigger=0,quality=0,borders=0;
    int fields=fscanf(f,"%d %d %d %d %d",&style,&frames,&trigger,&quality,&borders);
    if(fields>=2){
        if(style>=0 && style<=3)revealStyle=style;
        if(frames>=18 && frames<=72)revealFrames=frames;
        if(fields>=3 && trigger>=0 && trigger<=2)revealTrigger=trigger;
        if(fields>=4 && quality>=0 && quality<=2)revealQuality=quality;
        if(fields>=5)gradientBorders=borders!=0;
    }
    fclose(f);
}
/* v1.4.183: A continuous displacement field sampled from the left-eye
   texture. Unlike separate strips, neighboring pixels share a continuous
   warp. The radial ripple expands from the center. Render at half preview
   resolution to keep the CPU/GPU upload cost manageable on 3DS. */
#define WARP_W 256
#define WARP_H 128
static C3D_Tex warpTex;
static bool warpTexReady=false;
static u8 *warpPixels=NULL;
static Tex3DS_SubTexture warpSub={WARP_W,WARP_H,0.0f,1.0f,1.0f,0.0f};
static int warpFrameCached=-1,warpSelectedCached=-1;
static unsigned warpMorton(unsigned x,unsigned y){
    unsigned m=0;
    for(unsigned bit=0;bit<3;bit++){
        m|=((x>>bit)&1u)<<(bit*2);
        m|=((y>>bit)&1u)<<(bit*2+1);
    }
    return m;
}
static unsigned warpOffset(unsigned x,unsigned y,unsigned width){
    return (((y/8)*(width/8)+(x/8))*64+warpMorton(x,y))*4;
}
static void releaseWarpTexture(void){
    if(warpTexReady)C3D_TexDelete(&warpTex);
    warpTexReady=false;
    if(warpPixels)linearFree(warpPixels);
    warpPixels=NULL;
    warpFrameCached=-1;
    warpSelectedCached=-1;
}
static bool initWarpTexture(void){
    if(warpTexReady)return true;
    warpPixels=linearAlloc(WARP_W*WARP_H*4);
    if(!warpPixels)return false;
    if(!C3D_TexInit(&warpTex,WARP_W,WARP_H,GPU_RGBA8)){
        linearFree(warpPixels);warpPixels=NULL;return false;
    }
    C3D_TexSetFilter(&warpTex,GPU_LINEAR,GPU_LINEAR);
    warpTexReady=true;
    return true;
}
static void drawRevealGhost(float x,float y,float w,float h,float shift){
    if(revealStyle==0 || (revealTrigger==2&&!revealManualActive) || stereoRevealFrame>=revealFrames || !baseLeft)return;
    if(!initWarpTexture())return;
    float t=(float)stereoRevealFrame/(float)revealFrames;
    if(t<0.0f)t=0.0f;
    if(t>1.0f)t=1.0f;
    const float pi=3.14159265358979323846f;
    float env=sinf(pi*t);
    /* ECO reduces spatial warp samples rather than skipping animation frames. */
    int warpTick=(revealQuality==1 && revealStyle!=3)?(stereoRevealFrame/2)*2:stereoRevealFrame;
    if(warpFrameCached!=warpTick || warpSelectedCached!=selected){
        const unsigned step=(revealQuality==2 && (revealStyle==1 || revealStyle==2))?2u:1u;
        for(unsigned yy=0;yy<WARP_H;yy+=step){
            float v=((float)yy+0.5f)/(float)WARP_H;
            float ny=(v-0.5f)*2.0f;
            for(unsigned xx=0;xx<WARP_W;xx+=step){
                float u=((float)xx+0.5f)/(float)WARP_W;
                float nx=(u-0.5f)*2.0f;
                float sx=u,sy=v;
                if(revealStyle==1){
                    /* Receding concave bowl: a curved focal point travels
                       50 screen pixels right, easing in and out. The edges
                       resist the pull, as if the photo is a flexible sheet. */
                    float eased=t*t*(3.0f-2.0f*t);
                    float centerX=0.5f+50.0f*eased/400.0f;
                    float dx=u-centerX,dy=v-0.5f;
                    float rr=dx*dx*3.0f+dy*dy*4.0f;
                    float bowl=expf(-rr*3.4f);
                    float recede=0.22f*t*bowl;
                    /* Monotonic translation, with no sin-based recoil. */
                    sx=u-50.0f*eased/400.0f+dx*recede;
                    sy=v+dy*recede;
                }else if(revealStyle==2){
                    /* Concentric circular wave expanding from photo center. */
                    float r=sqrtf(nx*nx+ny*ny);
                    float front=1.65f*t;
                    float distance=r-front;
                    float ring=expf(-distance*distance*32.0f);
                    float radial=0.045f*env*ring*sinf(23.0f*distance);
                    if(r>0.0001f){
                        sx-=nx/r*radial;
                        sy-=ny/r*radial;
                    }
                }else if(revealStyle==3){
                    sx-=60.0f*t/(w>1.0f?w:400.0f);
                }
                if(sx<0.0f)sx=0.0f;
                if(sx>0.99999f)sx=0.99999f;
                if(sy<0.0f)sy=0.0f;
                if(sy>0.99999f)sy=0.99999f;
                unsigned px=(unsigned)(sx*PREVIEW_W);
                unsigned py=(unsigned)(sy*PREVIEW_H);
                unsigned src=warpOffset(px,py,PREVIEW_W);
                unsigned dst=warpOffset(xx,yy,WARP_W);
                memcpy(warpPixels+dst,baseLeft+src,4);
                /* Nearest-neighbor fill of the 2x2 ECO block: one expensive
                   ripple/rubber sample for four output texels. */
                if(step==2u){
                    memcpy(warpPixels+warpOffset(xx+1,yy,WARP_W),warpPixels+dst,4);
                    memcpy(warpPixels+warpOffset(xx,yy+1,WARP_W),warpPixels+dst,4);
                    memcpy(warpPixels+warpOffset(xx+1,yy+1,WARP_W),warpPixels+dst,4);
                }
            }
        }
        C3D_TexUpload(&warpTex,warpPixels);
        warpFrameCached=warpTick;
        warpSelectedCached=selected;
    }
    /* Ripple restores its original continuous opacity fade. Other effects
       keep the half-duration hold followed by a smooth fade. */
    float fade;
    if(revealStyle==2) fade=t;
    else {
        fade=t<=0.5f?0.0f:(t-0.5f)*2.0f;
        fade=fade*fade*(3.0f-2.0f*fade);
    }
    float alpha=1.0f-fade;
    C2D_ImageTint tint;
    C2D_AlphaImageTint(&tint,alpha);
    C2D_Image ghost={&warpTex,&warpSub};
    C2D_DrawImageAt(ghost,x+shift,y,0.60f,&tint,w/WARP_W,h/WARP_H);
}

static bool previewNeedRight=false;
static bool revealAfter2DLoad=false;
static bool sliderPreviouslyOn=false;
static bool previewRightAttempted=false;
static void cancelPreviewJob(void) {
    if(previewJob.created)jpeg_destroy_decompress(&previewJob.jpg);
    if(previewJob.fp)fclose(previewJob.fp);
    free(previewJob.pixels);
    if(previewJob.gpu)linearFree(previewJob.gpu);
    memset(&previewJob,0,sizeof(previewJob));
}
static bool startPreviewJob(const char *path,long offset,int eye) {
    cancelPreviewJob();
    const int index=previewSelected;
    if(index<0||index>=photoCount||!path||!*path||offset<0||eye<0||eye>1)return false;
    PreviewJob *j=&previewJob;
    j->eye=eye;
    j->fp=fopen(path,"rb");
    if(!j->fp)return false;
    if(offset>0&&fseek(j->fp,offset,SEEK_SET)!=0){cancelPreviewJob();return false;}
    j->jpg.err=jpeg_std_error(&j->error.pub);
    j->error.pub.error_exit=jpegFail;
    if(setjmp(j->error.jump)){cancelPreviewJob();return false;}
    jpeg_create_decompress(&j->jpg);j->created=true;
    jpeg_stdio_src(&j->jpg,j->fp);
    if(jpeg_read_header(&j->jpg,TRUE)!=JPEG_HEADER_OK){cancelPreviewJob();return false;}
    j->jpg.scale_num=1;j->jpg.scale_denom=uploadPicker?1:(photos[index].isVideo?1<<vp_values[VP_PREVIEW]:2);
    j->jpg.out_color_space=JCS_RGB;
    j->jpg.dct_method=JDCT_IFAST;
    j->jpg.do_fancy_upsampling=FALSE;
    j->jpg.do_block_smoothing=FALSE;
    jpeg_calc_output_dimensions(&j->jpg);
    if(!j->jpg.output_width||!j->jpg.output_height||j->jpg.output_width>4096||j->jpg.output_height>4096){cancelPreviewJob();return false;}
    if(!jpeg_start_decompress(&j->jpg)){cancelPreviewJob();return false;}
    j->w=j->jpg.output_width;j->h=j->jpg.output_height;
    if(!j->w||!j->h||j->w>4096||j->h>4096||j->jpg.output_components!=3){cancelPreviewJob();return false;}
    j->pixels=malloc((size_t)j->w*j->h*3);
    if(!j->pixels){cancelPreviewJob();return false;}
    if(eye==0){
        /* Original dimensions avoid aspect drift from rounded JPEG downscaling. */
        previewAspect=photos[index].isVideo?4.0f/3.0f:
            (float)j->jpg.image_width/j->jpg.image_height;
        previewAspectKnown=true;
        viewZoom=slphoto_default_zoom(previewAspect,photos[index].isVideo);
    }
    j->active=true;j->phase=1;
    return true;
}
static void releaseHeldPreview(void);
static void stepPreviewJob(void) {
    PreviewJob *j=&previewJob;
    if(!j->active)return;
    if(j->phase==1){
        if(setjmp(j->error.jump)){cancelPreviewJob();return;}
        unsigned n=0;
        while(j->jpg.output_scanline<j->h && n++<12){
            JSAMPROW row=j->pixels+(size_t)j->jpg.output_scanline*j->w*3;
            if(jpeg_read_scanlines(&j->jpg,&row,1)!=1){cancelPreviewJob();return;}
        }
        if(j->jpg.output_scanline<j->h)return;
        if(!jpeg_finish_decompress(&j->jpg)){cancelPreviewJob();return;}
        jpeg_destroy_decompress(&j->jpg);j->created=false;
        fclose(j->fp);j->fp=NULL;
        j->gpu=linearAlloc(PREVIEW_W*PREVIEW_H*4);
        if(!j->gpu){if(uploadPicker){snprintf(uploadPickerNotice,sizeof(uploadPickerNotice),"Not enough memory for photo preview");uploadPickerNoticeUntil=osGetTime()+5000;}cancelPreviewJob();return;}
        memset(j->gpu,0,PREVIEW_W*PREVIEW_H*4);
        j->phase=2;j->convertY=0;
        return;
    }
    if(j->phase==2){
        unsigned stop=j->convertY+8;
        if(stop>PREVIEW_H)stop=PREVIEW_H;
        for(unsigned y=j->convertY;y<stop;y++)for(unsigned x=0;x<PREVIEW_W;x++){
            float fx=((float)x+0.5f)*j->w/PREVIEW_W-0.5f;
            float fy=((float)y+0.5f)*j->h/PREVIEW_H-0.5f;
            if(fx<0)fx=0;
            if(fy<0)fy=0;
            unsigned x0=(unsigned)fx,y0=(unsigned)fy;
            unsigned x1=x0+1<j->w?x0+1:x0,y1=y0+1<j->h?y0+1:y0;
            float tx=fx-x0,ty=fy-y0;
            unsigned char rgb[3];
            for(int k=0;k<3;k++){
                float a=j->pixels[((size_t)y0*j->w+x0)*3+k]*(1-tx)+j->pixels[((size_t)y0*j->w+x1)*3+k]*tx;
                float b=j->pixels[((size_t)y1*j->w+x0)*3+k]*(1-tx)+j->pixels[((size_t)y1*j->w+x1)*3+k]*tx;
                rgb[k]=(unsigned char)(a*(1-ty)+b*ty+0.5f);
            }
            unsigned m=0;
            for(unsigned bit=0;bit<3;bit++){
                m|=((x>>bit)&1)<<(bit*2);
                m|=((y>>bit)&1)<<(bit*2+1);
            }
            unsigned dest=(((y/8)*(PREVIEW_W/8)+(x/8))*64+m)*4;
            j->gpu[dest]=255;j->gpu[dest+1]=rgb[2];j->gpu[dest+2]=rgb[1];j->gpu[dest+3]=rgb[0];
        }
        j->convertY=stop;
        if(stop<PREVIEW_H)return;
        C3D_Tex *tex=j->eye?&rightPreviewTex:&previewTex;
        unsigned char **base=j->eye?&baseRight:&baseLeft;
        if(C3D_TexInit(tex,PREVIEW_W,PREVIEW_H,GPU_RGBA8)){
            *base=malloc(PREVIEW_W*PREVIEW_H*4);
            if(*base)memcpy(*base,j->gpu,PREVIEW_W*PREVIEW_H*4);
            C3D_TexUpload(tex,j->gpu);
            C3D_TexSetFilter(tex,GPU_LINEAR,GPU_LINEAR);
            previewSub.left=0;previewSub.right=1;
            previewSub.top=1;previewSub.bottom=0;
            previewSub.width=PREVIEW_W;previewSub.height=PREVIEW_H;
            if(j->eye){
                rightPreviewReady=true;
                if(baseRight)updateColorTexture(&rightPreviewTex,baseRight);
                releaseHeldPreview();
                stereoRevealPending=(!slider3DActive || revealAfter2DLoad) && previewReady;
                revealAfter2DLoad=false;
            }
            else{
                previewReady=true;
                /* Left eye is already usable; no need to hold the old photo. */
                releaseHeldPreview();
                loadPhotoEdits(previewSelected);
                applySavedView(previewSelected);
                refreshEditedColors();
            }
        }else if(uploadPicker){snprintf(uploadPickerNotice,sizeof(uploadPickerNotice),"Photo texture allocation failed");uploadPickerNoticeUntil=osGetTime()+5000;}
        cancelPreviewJob();
    }
}
/* Keep the last completed top-screen image visible while the next JPEG decodes. */
static C3D_Tex heldLeftTex,heldRightTex;
static bool heldLeftReady=false,heldRightReady=false;
static float heldAspect=4.0f/3.0f;
static float heldShift=0.0f;
static void releaseHeldPreview(void) {
    if(heldLeftReady)C3D_TexDelete(&heldLeftTex);
    if(heldRightReady)C3D_TexDelete(&heldRightTex);
    heldLeftReady=false;heldRightReady=false;
}
static void retainPreviewBeforeClear(void) {
    if(!previewReady)return; /* Keep the previous hold through rapid selections. */
    releaseHeldPreview();
    if(previewReady){heldLeftTex=previewTex;heldLeftReady=true;previewReady=false;}
    if(rightPreviewReady){heldRightTex=rightPreviewTex;heldRightReady=true;rightPreviewReady=false;}
    heldAspect=previewAspect;
    heldShift=stereoShift;
}
/* Transition between two photo-derived border colors over 30 frames. */
static int borderTransitionFrames=30;
static unsigned char borderFromRGB[3]={18,29,45};
static unsigned char borderToRGB[3]={18,29,45};
static void startBorderTransition(int oldPhoto,int newPhoto) {
    for(int k=0;k<3;k++) {
        float t=(30-borderTransitionFrames)/30.0f;
        borderFromRGB[k]=(unsigned char)(borderFromRGB[k]*(1.0f-t)+borderToRGB[k]*t+0.5f);
        if(oldPhoto>=0 && oldPhoto<photoCount && gradientReady[oldPhoto] && borderTransitionFrames>=30)
            borderFromRGB[k]=gradientRGB[oldPhoto][k];
        borderToRGB[k]=(newPhoto>=0 && newPhoto<photoCount && gradientReady[newPhoto])?gradientRGB[newPhoto][k]:borderFromRGB[k];
    }
    borderTransitionFrames=0;
}
static void clearPreview(void) {
    /* Do not release held preview here: it is deliberately retained across
       a selection change until the new decode completes. */
    releaseWarpTexture();
    cancelPreviewJob();
    free(exportLeft);exportLeft=NULL;
    free(exportRight);exportRight=NULL;
    free(baseLeft);baseLeft=NULL;
    free(baseRight);baseRight=NULL;
    if(previewReady)C3D_TexDelete(&previewTex);
    if(rightPreviewReady)C3D_TexDelete(&rightPreviewTex);
    rightPreviewReady=false;
    stereoRevealFrame=revealFrames;stereoRevealPending=false;stereoRevealWasOn=false;revealManualActive=false;
    previewNeedRight=false;previewRightAttempted=false;revealAfter2DLoad=false;
    stereoShift=0.0f;viewZoom=0.0f;circleAxis=0;zoomLatch=0;
    previewReady=false;previewAttempted=false;previewSelected=-1;previewAspectKnown=false;
}
static void updatePreview(void) {
    if(!inGallery||!photoCount||!cellCount)return;
    int target=galleryPreviewRequest;
    if(target<0 || target>=photoCount || (uploadPicker?!filterMatch(target):!hiddenAllowed(target)))return;
    if(previewSelected!=target){int old=previewSelected; if(uploadPicker)releaseHeldPreview();else retainPreviewBeforeClear(); clearPreview(); startBorderTransition(old,target); previewSelected=target;}
    const Photo *p=&photos[target];
    if(!previewAttempted){
        previewAttempted=true;
        /* Fast 2D-first path: use the paired JPG whenever present, even for
           stereo photos. The right MPO eye is scheduled separately. */
        const char *path=uploadPicker?p->mpo:(p->hasJpg?p->jpg:p->mpo);
        startPreviewJob(path,0,0);
    }
    if(previewJob.active){stepPreviewJob();return;}
    /* Never compete with the first-eye decode. When the slider is off,
       postpone second-eye decoding until navigation has been idle; switching
       the slider on schedules it immediately. */
    if(previewReady&&!previewRightAttempted&&prefer3D&&p->hasMpo &&
       (uploadPicker || editorOpen || slider3DActive || (idleFrames>=90 &&
        !galleryKinetic && !galleryTouchCandidate && !draggingScroll && !galleryTapSnap))){
        previewRightAttempted=true;
        if(p->isVideo){if(p->videoRight[0])startPreviewJob(p->videoRight,0,1);}
        else if(uploadPicker&&p->videoRight[0])startPreviewJob(p->videoRight,0,1);
        else {long second=secondJpegOffset(p->mpo);
            if(second>=0)startPreviewJob(p->mpo,second,1);}
    }
}


