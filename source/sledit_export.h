/* Non-destructive editing, sidecar serialization and full-resolution export.
 * Internal implementation: include from main.c in dependency order. */
static void resetEditValues(void) {
    editCrop=0;editMirror=false;editMirrorV=false;editInvert=false;editStoredView=false;
    editBrightness=0;editContrast=0;memset(editAdj,0,sizeof(editAdj));
    editorCropPanX=editorCropPanY=stereoVerticalOffset=0;stereoEyeMovementMode=0;editorCropVerticalAlignment=false;
}
static void loadPhotoEdits(int index) {
    resetEditValues();
    if(index<0||index>=photoCount)return;
    char path[160];editSidecarPathForPhoto(index,path,sizeof(path));
    FILE *f=fopen(path,"rb");
    if(!f){char bak[168];snprintf(bak,sizeof(bak),"%s.bak",path);f=fopen(bak,"rb");}
    if(f){
        EditRecordV2 v={0};size_t n=fread(&v,1,sizeof(v),f);fclose(f);
        EditRecord *r=&v.old;
        if(n>=sizeof(*r)&&r->magic==0x534C4544u&&((r->version==1&&n==sizeof(*r))||(r->version==2&&n==sizeof(v)))){
            bool old=r->version==1;int m=old?100:1;
            editCrop=old?(int)roundf(10000.f*(1.f-1.f/(1.f+clampStep(r->crop,0,10)*.03f))):clampStep(r->crop,0,9000);
            editMirror=r->mirrorH!=0;editMirrorV=r->mirrorV!=0;
            editBrightness=clampStep(r->brightness,old?-4:-1275,old?4:1275)*m;
            editContrast=clampStep(r->contrast,old?-4:-625,old?4:2500)*m;
            for(int i=0;i<ADJ_COUNT;i++)editAdj[i]=clampStep(r->adj[i],old?-4:-5000,old?4:5000)*m;
            if(!old){editInvert=v.invert!=0;stereoEyeMovementMode=clampStep(v.eye,0,2);editorCropVerticalAlignment=v.vcrop!=0;
                editorCropPanX=isfinite(v.panX)?fmaxf(-2000,fminf(2000,v.panX)):0;
                editorCropPanY=isfinite(v.panY)?fmaxf(-2000,fminf(2000,v.panY)):0;
                stereoVerticalOffset=isfinite(v.vertical)?fmaxf(-12,fminf(12,v.vertical)):0;
                editStoredView=true;editStoredZoom=isfinite(v.zoom)?fmaxf(-1,fminf(2,v.zoom)):0;editStoredShift=isfinite(v.shift)?fmaxf(-18,fminf(18,v.shift)):0;}
        }
    }
}
static bool savePhotoEdits(void) {
    if(!photoCount)return false;
    ensureEditDir();EditRecordV2 v={0};EditRecord *r=&v.old;
    r->magic=0x534C4544u;r->version=2;r->crop=editCrop;r->mirrorH=editMirror;r->mirrorV=editMirrorV;
    r->brightness=editBrightness;r->contrast=editContrast;memcpy(r->adj,editAdj,sizeof(editAdj));
    v.invert=editInvert;v.eye=stereoEyeMovementMode;v.vcrop=editorCropVerticalAlignment;
    v.panX=editorCropPanX;v.panY=editorCropPanY;v.vertical=stereoVerticalOffset;v.zoom=viewZoom;v.shift=stereoShift;
    char path[160],tmp[168];editSidecarPath(path,sizeof(path));snprintf(tmp,sizeof(tmp),"%s.tmp",path);
    FILE *f=fopen(tmp,"wb");if(!f)return false;
    bool ok=fwrite(&v,sizeof(v),1,f)==1;if(fclose(f)!=0)ok=false;
    if(ok){char bak[168];snprintf(bak,sizeof(bak),"%s.bak",path);remove(bak);bool backup=rename(path,bak)==0;
        ok=rename(tmp,path)==0;if(ok)remove(bak);else if(backup)rename(bak,path);}
    remove(tmp);if(ok){photos[selected].hasSavedEdits=true;badgesChecked[selected]=true;editStoredView=true;editStoredZoom=viewZoom;editStoredShift=stereoShift;if(viewSaved[selected]){viewSavedZoom[selected]=viewZoom;viewSavedShift[selected]=stereoShift;saveViewForPhoto(selected);}}
    return ok;
}

/* v1.3.3 exports the visible composition, without display pillarboxes.
   Exported JPGs are preview-quality; full-resolution MPO is future work. */
static char exportMessage[96]="Y: SAVE VISIBLE CROP";
static unsigned exportCounter=0;

static float featherOpacityBounds(float px,float py,float w,float h) {
    if(featherMode==SL_EDGE_NONE)return 0.f;
    float dx=fminf(px,w-1.f-px),dy=fminf(py,h-1.f-py);
    const float radius=20.0f;
    float d;
    if(featherMode==1) d=dx;
    else if(featherMode==2) d=dy;
    else {
        float ax=fmaxf(0.0f,radius-dx),ay=fmaxf(0.0f,radius-dy);
        d=fmaxf(0.0f,radius-sqrtf(ax*ax+ay*ay));
    }
    float t=d<radius?(radius-d)/radius:0.0f;
    t=t*t*(3.0f-2.0f*t);
    return t*fminf(1.0f,fmaxf(0.0f,viewZoom));
}
static float featherOpacityAt(float px,float py){return featherOpacityBounds(px,py,400,240);}
static void getExportGeometry(int *outW,int *outH,float *imageW,float *imageH) {
    float w=240.0f*previewAspect,h=240.0f;
    float zoomScale=slphoto_scale(previewAspect,viewZoom,false);
    zoomScale*=1.0f/fmaxf(0.10f,1.0f-editCrop*0.0001f);
    *imageW=w*zoomScale; *imageH=h*zoomScale;
    float visibleW=fminf(400.0f,*imageW);
    float visibleH=fminf(240.0f,*imageH);
    /* Preserve screen pixel proportions, max 400x240. */
    *outW=(int)(visibleW+0.5f);
    *outH=(int)(visibleH+0.5f);
    if(*outW<1)*outW=1;
    if(*outH<1)*outH=1;
}
/* Full-resolution streaming exporter. Uses temporary RGB spool files to keep
   peak memory small on the 3DS. Output dimensions follow visible crop. */
static bool spoolJpegRGB(const char *path,long offset,const char *spool,
                         unsigned *width,unsigned *height) {
    FILE *in=fopen(path,"rb");FILE *volatile out=NULL;
    if(!in)return false;
    if(offset>0 && fseek(in,offset,SEEK_SET)!=0){fclose(in);return false;}
    struct jpeg_decompress_struct d;
    struct JpegError err;
    memset(&d,0,sizeof(d));
    d.err=jpeg_std_error(&err.pub);err.pub.error_exit=jpegFail;
    volatile bool created=false,ok=false;
    if(setjmp(err.jump))goto done;
    jpeg_create_decompress(&d);created=true;
    jpeg_stdio_src(&d,in);
    jpeg_read_header(&d,TRUE);
    d.out_color_space=JCS_RGB;
    jpeg_start_decompress(&d);
    if(!d.output_width||!d.output_height||d.output_width>8192||d.output_height>8192||d.output_components!=3)goto done;
    *width=d.output_width;*height=d.output_height;
    out=fopen(spool,"wb");
    if(!out)goto done;
    setvbuf(out,NULL,_IOFBF,65536);
    JSAMPARRAY scan=(*d.mem->alloc_sarray)((j_common_ptr)&d,JPOOL_IMAGE,d.output_width*3,1);
    ok=true;
    while(d.output_scanline<d.output_height) {
        if(slload_active){char info[48];snprintf(info,sizeof(info),"%u / %u",d.output_scanline,d.output_height);slload_update("Reading source image",info,d.output_scanline,d.output_height,false);}
        if(sl_app_closing){ok=false;break;}
        if(jpeg_read_scanlines(&d,scan,1)!=1){ok=false;break;}
        if(fwrite(scan[0],1,d.output_width*3,out)!=d.output_width*3){ok=false;break;}
    }
    if(ok)jpeg_finish_decompress(&d);
done:
    if(out){if(fclose(out)!=0)ok=false;}
    if(created)jpeg_destroy_decompress(&d);
    fclose(in);
    if(!ok)remove(spool);
    return ok;
}
static bool exportNeedsColorAdjust(void) {
    if(editBrightness || editContrast || editInvert) return true;
    for(int i=0;i<ADJ_COUNT;i++) if(editAdj[i]) return true;
    return false;
}
static void adjustFullPixel(unsigned char *c) {
    float exposure=powf(2.0f,editAdj[ADJ_EXPOSURE]*0.0025f);
    float contrast=1.0f+editContrast*0.0016f;
    float v[3];
    for(int k=0;k<3;k++)
        v[k]=clampUnit(((c[k]/255.0f)*exposure-0.5f)*contrast+0.5f+editBrightness*0.20f/255.0f);
    float lum=clampUnit(v[0]*0.2126f+v[1]*0.7152f+v[2]*0.0722f);
    float shadow=(1-lum)*(1-lum),high=lum*lum;
    for(int k=0;k<3;k++)v[k]=clampUnit(v[k]+editAdj[ADJ_SHADOWS]*0.00045f*shadow+editAdj[ADJ_HIGHLIGHTS]*0.00045f*high);
    lum=clampUnit(v[0]*0.2126f+v[1]*0.7152f+v[2]*0.0722f);
    float chroma=fmaxf(v[0],fmaxf(v[1],v[2]))-fminf(v[0],fminf(v[1],v[2]));
    float sat=(1+editAdj[ADJ_SATURATION]*0.0018f)*(1+editAdj[ADJ_VIBRANCE]*0.0018f*(1-chroma));
    for(int k=0;k<3;k++)v[k]=lum+(v[k]-lum)*sat;
    if(editAdj[ADJ_HUE]) {
        float a=editAdj[ADJ_HUE]*0.0013f,co=cosf(a),si=sinf(a);
        float r=v[0],g=v[1],b=v[2];
        v[0]=r*(0.213f+co*0.787f-si*0.213f)+g*(0.715f-co*0.715f-si*0.715f)+b*(0.072f-co*0.072f+si*0.928f);
        v[1]=r*(0.213f-co*0.213f+si*0.143f)+g*(0.715f+co*0.285f+si*0.140f)+b*(0.072f-co*0.072f-si*0.283f);
        v[2]=r*(0.213f-co*0.213f-si*0.787f)+g*(0.715f-co*0.715f+si*0.715f)+b*(0.072f+co*0.928f+si*0.072f);
    }
    float black=editAdj[ADJ_BLACK]*0.00035f,white=1-editAdj[ADJ_WHITE]*0.00035f;
    float range=fmaxf(0.1f,white-black),gamma=powf(2.0f,-editAdj[ADJ_GAMMA]*0.0012f);
    for(int k=0;k<3;k++) {
        float x=powf(clampUnit((v[k]-black)/range),gamma);
        c[k]=(unsigned char)(clampUnit(editInvert?1.0f-x:x)*255+0.5f);
    }
}
/* Full EXIF APP1 for standalone JPEGs and both MPO eyes.
   Original Nintendo camera identification is retained, while a custom
   StereoLab UserComment marks the edited output. */
static void wr16(unsigned char *p,unsigned v){p[0]=(unsigned char)v;p[1]=(unsigned char)(v>>8);}
static void wr32(unsigned char *p,unsigned v){for(int i=0;i<4;i++)p[i]=(unsigned char)(v>>(i*8));}
static void ifdEntry(unsigned char *p,unsigned tag,unsigned type,unsigned n,unsigned val){
    wr16(p,tag);wr16(p+2,type);wr32(p+4,n);wr32(p+8,val);
}
static size_t buildPhotoExif(unsigned char *app,size_t cap,const char *stamp){
    if(cap<256)return 0;
    memset(app,0,256);
    memcpy(app,"Exif\0\0",6);
    unsigned char *t=app+6;
    t[0]='I';t[1]='I';wr16(t+2,42);wr32(t+4,8);
    /* IFD0: Make, Model, Software, DateTime, ExifIFDPointer. */
    wr16(t+8,5);
    unsigned base=8+2+5*12+4; /* 74 */
    unsigned make=base,model=make+12,software=model+16,date=software+8,exif=date+20;
    ifdEntry(t+10,0x010F,2,9,make);
    ifdEntry(t+22,0x0110,2,13,model);
    ifdEntry(t+34,0x0131,2,6,software);
    ifdEntry(t+46,0x0132,2,20,date);
    ifdEntry(t+58,0x8769,4,1,exif);
    memcpy(t+make,"Nintendo",9);
    memcpy(t+model,"Nintendo 3DS",13);
    memcpy(t+software,"00204",6);
    if(stamp&&strlen(stamp)==19)memcpy(t+date,stamp,19);
    else memcpy(t+date,"2000:01:01 00:00:00",19);
    wr16(t+exif,1);
    unsigned original=exif+2+12+4;
    ifdEntry(t+exif+2,0x9003,2,20,original);
    memcpy(t+original,t+date,20);
    return 6+original+20;
}
static void exportExifStamp(char out[20]){
    if(exportOriginalTime&&photoCount && photos[selected].hasDate){memcpy(out,photos[selected].timestamp,20);return;}
    time_t now=time(NULL);struct tm *tmv=localtime(&now);
    if(tmv && strftime(out,20,"%Y:%m:%d %H:%M:%S",tmv)==19)return;
    memcpy(out,"2000:01:01 00:00:00",20);
}

/* The camera and regular export share the decoded RGB spool for each eye.
   The caller removes the temporary files after all formats are finished. */
static char spoolCachePath[2][160];
static char spoolCacheSrc[2][PATH_LEN];
static long spoolCacheOffset[2];
static unsigned spoolCacheW[2],spoolCacheH[2];
static bool spoolCacheValid[2];
static void clearExportSpoolCache(void) {
    for(int i=0;i<2;i++) {
        if(spoolCacheValid[i]) remove(spoolCachePath[i]);
        spoolCacheValid[i]=false;
    }
}
static bool exportFullEye(const char *src,long offset,const char *dest,
                          const char *spool,bool cameraMode) {
    unsigned w=0,h=0;
    int slot=strstr(spool,"_r.rgb")?1:0;
    if(spoolCacheValid[slot] && !strcmp(spoolCachePath[slot],spool) &&
       !strcmp(spoolCacheSrc[slot],src) && spoolCacheOffset[slot]==offset) {
        w=spoolCacheW[slot];h=spoolCacheH[slot];
    } else {
        if(spoolCacheValid[slot]) {remove(spoolCachePath[slot]);spoolCacheValid[slot]=false;}
        if(!spoolJpegRGB(src,offset,spool,&w,&h))return false;
        snprintf(spoolCachePath[slot],sizeof(spoolCachePath[slot]),"%s",spool);
        snprintf(spoolCacheSrc[slot],sizeof(spoolCacheSrc[slot]),"%s",src);
        spoolCacheOffset[slot]=offset;
        spoolCacheW[slot]=w;spoolCacheH[slot]=h;
        spoolCacheValid[slot]=true;
    }
    int viewW,viewH;float imageW,imageH;
    getExportGeometry(&viewW,&viewH,&imageW,&imageH);
    bool stereo=rightPreviewReady && baseRight;
    float shift=stereo?stereoShift:0.f;
    float leftY=stereo?leftVerticalOffset():0.f,rightY=stereo?rightVerticalOffset():0.f;
    SLEditFrame frame=sledit_frame(imageW,imageH,editorCropPanX,editorCropPanY,
                                   shift,leftY,rightY,exportCropMode,
                                   stereo&&editorCropVerticalAlignment);
    float visibleW=frame.x1-frame.x0,visibleH=frame.y1-frame.y0;
    if(visibleW<1.f||visibleH<1.f)return false;
    /* Scale output to native source pixels, preserving composition. */
    int ow=(int)(visibleW*(float)w/imageW+0.5f);
    int oh=(int)(visibleH*(float)h/imageH+0.5f);
    if(ow<1)ow=1;
    if(oh<1)oh=1;
    if(cameraMode){ow=640;oh=480;}
    if(ow>8192||oh>8192)return false;
    FILE *raw=fopen(spool,"rb"),*fp=fopen(dest,"wb");
    if(raw)setvbuf(raw,NULL,_IOFBF,65536);
    if(fp)setvbuf(fp,NULL,_IOFBF,65536);
    if(!raw||!fp){if(raw)fclose(raw);if(fp)fclose(fp);remove(spool);return false;}
    struct jpeg_compress_struct c;
    struct JpegError err;
    memset(&c,0,sizeof(c));
    c.err=jpeg_std_error(&err.pub);err.pub.error_exit=jpegFail;
    volatile bool created=false,ok=false;
    unsigned char *row=NULL,*sourceRow=NULL,*sharpPrev=NULL,*sharpNext=NULL;
    if(setjmp(err.jump))goto finish;
    jpeg_create_compress(&c);created=true;
    jpeg_stdio_dest(&c,fp);
    c.image_width=ow;c.image_height=oh;c.input_components=3;c.in_color_space=JCS_RGB;
    jpeg_set_defaults(&c);jpeg_set_quality(&c,exportJpegQuality,TRUE);
    jpeg_start_compress(&c,TRUE);
    unsigned char exifData[256];char stamp[20];exportExifStamp(stamp);
    size_t exifLen=buildPhotoExif(exifData,sizeof(exifData),stamp);
    if(exifLen)jpeg_write_marker(&c,JPEG_APP0+1,exifData,(unsigned int)exifLen);
    row=malloc((size_t)ow*3);sourceRow=malloc((size_t)w*3);
    if(editAdj[ADJ_SHARPEN]>0){sharpPrev=malloc((size_t)w*3);sharpNext=malloc((size_t)w*3);}
    if(!row||!sourceRow||(editAdj[ADJ_SHARPEN]>0&&(!sharpPrev||!sharpNext)))goto finish;
    ok=true;
    bool applyColor=exportNeedsColorAdjust();
    /* Camera mode fits the uncropped-aspect output in a 640x480 canvas. */
    float canvasW=(float)ow,canvasH=(float)oh;
    float fitW,fitH;
    sledit_canvasFit(canvasW,canvasH,visibleW/visibleH,&fitW,&fitH);
    /* Reuse source pixel locations across all scanlines instead of doing
       screen-to-source floating point mapping for every output pixel. */
    int *xLookup=malloc((size_t)ow*sizeof(int));
    unsigned char *xBlack=malloc((size_t)ow);
    float *xScreen=malloc((size_t)ow*sizeof(float));
    if(!xLookup||!xBlack||!xScreen){free(xLookup);free(xBlack);free(xScreen);ok=false;goto finish;}
    float eyeShift=(offset==0?shift:-shift);
    if(editMirror)eyeShift=-eyeShift;
    for(int x=0;x<ow;x++) {
        float nx=sledit_canvasCoordinate(x+0.5f,canvasW,fitW,cameraMode);
        float screenX=frame.x0+nx*visibleW;
        float sourceX=screenX-eyeShift-editorCropPanX;
        xScreen[x]=screenX;
        xBlack[x]=(cameraMode&&(nx<0||nx>=1)) ||
          sledit_outside(sourceX,200.f,imageW,exportCropMode);
        int sx=(int)(((sourceX-200.0f)/imageW+0.5f)*w);
        if(sx<0)sx=0;
        if(sx>=(int)w)sx=w-1;
        if(editMirror)sx=w-1-sx;
        xLookup[x]=sx;
    }
    for(int y=0;y<oh;y++) {
        if(slload_active){char info[48];snprintf(info,sizeof(info),"%d / %d",y,oh);slload_update(slot?"Rendering right image":"Rendering left image",info,y,oh,false);}
        if(sl_app_closing){ok=false;break;}
        float normalizedY=sledit_canvasCoordinate(y+0.5f,canvasH,fitH,cameraMode);
        if(cameraMode && (normalizedY<0||normalizedY>=1)) {
            memset(row,0,(size_t)ow*3);
            JSAMPROW scan=row;jpeg_write_scanlines(&c,&scan,1);
            continue;
        }
        float screenY=frame.y0+normalizedY*visibleH;
        float eyeY=(offset==0?leftY:rightY);
        if(editMirror)eyeY=(offset==0?rightY:leftY);
        float sourceY=screenY-editorCropPanY-eyeY;
        if(sledit_outside(sourceY,120.f,imageH,exportCropMode)) {
            memset(row,0,(size_t)ow*3);
            JSAMPROW scan=row;jpeg_write_scanlines(&c,&scan,1);
            continue;
        }
        int sy=(int)(((screenY-120.0f-editorCropPanY-eyeY)/imageH+0.5f)*h);
        if(sy<0)sy=0;
        if(sy>=(int)h)sy=h-1;
        if(editMirrorV)sy=h-1-sy;
        if(fseek(raw,(long)((size_t)sy*w*3),SEEK_SET)!=0 ||
           fread(sourceRow,1,(size_t)w*3,raw)!=(size_t)w*3){ok=false;break;}
        if(sharpPrev&&sharpNext){int yp=sy>0?sy-1:sy,yn=sy<(int)h-1?sy+1:sy;
            if(fseek(raw,(long)((size_t)yp*w*3),SEEK_SET)||fread(sharpPrev,1,(size_t)w*3,raw)!=(size_t)w*3||fseek(raw,(long)((size_t)yn*w*3),SEEK_SET)||fread(sharpNext,1,(size_t)w*3,raw)!=(size_t)w*3){ok=false;break;}}
        for(int x=0;x<ow;x++) {
            if(xBlack[x]) {memset(row+x*3,0,3);continue;}
            float screenX=xScreen[x];
            int sx=xLookup[x];
            unsigned char pix[3];
            memcpy(pix,sourceRow+(size_t)sx*3,3);
            if(applyColor)adjustFullPixel(pix);
            if(sharpPrev&&sharpNext&&sx>0&&sx<(int)w-1&&sy>0&&sy<(int)h-1){
                unsigned char n[4][3];memcpy(n[0],sourceRow+(size_t)(sx-1)*3,3);memcpy(n[1],sourceRow+(size_t)(sx+1)*3,3);memcpy(n[2],sharpPrev+(size_t)sx*3,3);memcpy(n[3],sharpNext+(size_t)sx*3,3);
                for(int k=0;k<4;k++)adjustFullPixel(n[k]);
                for(int k=0;k<3;k++){float avg=(n[0][k]+n[1][k]+n[2][k]+n[3][k])*.25f;pix[k]=(unsigned char)roundf(fmaxf(0,fminf(255,pix[k]+editAdj[ADJ_SHARPEN]*.0033f*(pix[k]-avg))));}}
            float f=viewZoom>0.001f?(exportFeatherCrop&&!cameraMode&&exportCropMode==SL_CROP_FLUSH?featherOpacityBounds(screenX-frame.x0,screenY-frame.y0,visibleW,visibleH):featherOpacityAt(screenX,screenY)):0.0f;
            if(f<=0.0f)memcpy(row+x*3,pix,3);
            else for(int k=0;k<3;k++)row[x*3+k]=(unsigned char)(pix[k]*(1-f)+0.5f);
        }
        JSAMPROW scan=row;
        jpeg_write_scanlines(&c,&scan,1);
    }
    free(xLookup);free(xBlack);free(xScreen);
    if(ok)jpeg_finish_compress(&c);
    if(ok&&slload_active){char info[48];snprintf(info,sizeof(info),"%d / %d",oh,oh);slload_update("Finishing image",info,oh,oh,true);}
finish:
    free(row);free(sourceRow);free(sharpPrev);free(sharpNext);
    if(created)jpeg_destroy_compress(&c);
    fclose(raw);fclose(fp);
    if(!ok)remove(dest);
    return ok;
}


/* MPF APP2 metadata for a two-image stereoscopic MPO. All offsets use
   little-endian TIFF and are relative to the MP TIFF header (file offset 10). */
static void put16(unsigned char *p,unsigned v){p[0]=v&255;p[1]=(v>>8)&255;}
static void put32(unsigned char *p,unsigned v){for(int i=0;i<4;i++)p[i]=(v>>(8*i))&255;}
static bool copyStream(FILE *in,FILE *out,long skip){
    unsigned char buf[8192];
    if(fseek(in,skip,SEEK_SET)!=0)return false;
    size_t n;
    while((n=fread(buf,1,sizeof(buf),in))>0)
        if(fwrite(buf,1,n,out)!=n)return false;
    return !ferror(in);
}
static bool makeStereoMpo(const char *left,const char *right,const char *mpo,const char *stamp){
    FILE *a=fopen(left,"rb"),*b=fopen(right,"rb"),*out=NULL;
    bool ok=false;
    if(!a||!b)goto done;
    if(fseek(a,0,SEEK_END)||fseek(b,0,SEEK_END))goto done;
    long al=ftell(a),bl=ftell(b);
    if(al<4||bl<4||al>0x7fffffff-90||bl>0x7fffffff)goto done;
    unsigned char soi[2];
    rewind(a);if(fread(soi,1,2,a)!=2||soi[0]!=255||soi[1]!=216)goto done;
    rewind(b);if(fread(soi,1,2,b)!=2||soi[0]!=255||soi[1]!=216)goto done;
    (void)stamp;
    size_t exifSize=0;
    unsigned char app[90]={0};
    app[0]=255;app[1]=226;app[2]=0;app[3]=88; /* 88 incl length bytes */
    memcpy(app+4,"MPF\0",4);
    unsigned char *t=app+8;
    t[0]='I';t[1]='I';put16(t+2,42);put32(t+4,8);
    put16(t+8,3);
    put16(t+10,0xB000);put16(t+12,7);put32(t+14,4);
    memcpy(t+18,"0100",4);
    put16(t+22,0xB001);put16(t+24,4);put32(t+26,1);put32(t+30,2);
    put16(t+34,0xB002);put16(t+36,7);put32(t+38,32);put32(t+42,50);
    put32(t+46,0);
    unsigned char *entry=t+50;
    put32(entry,0x20020002u);put32(entry+4,(unsigned)(al+90+exifSize));put32(entry+8,0);
    put32(entry+16,0x00020002u);put32(entry+20,(unsigned)bl);
    put32(entry+24,(unsigned)(al+90-10));
    out=fopen(mpo,"wb");if(!out)goto done;
    unsigned char head[2]={255,216};
    ok=fwrite(head,1,2,out)==2
       && fwrite(app,1,90,out)==90
       && copyStream(a,out,2) && copyStream(b,out,0);
done:
    if(out){if(fclose(out)!=0)ok=false;}
    if(a)fclose(a);
    if(b)fclose(b);
    if(ok && secondJpegOffset(mpo)<0)ok=false;
    if(!ok)remove(mpo);
    return ok;
}

static void drawTop(bool rightEye);
static void showExportSaving(void) {
    slload_begin(5,false);
    slload_update("Preparing photo",NULL,0,0,true);
}

/* Camera exports stay beside the photograph being edited. Never overwrite. */
static bool cameraOutputPath(char out[160]){
    if(!photoCount)return false;
    const Photo *p=&photos[selected];
    const char *source=p->hasMpo?p->mpo:p->jpg;
    const char *slash=strrchr(source,'/');
    if(!slash)return false;
    size_t dirlen=(size_t)(slash-source);
    if(dirlen<9 || dirlen>=110)return false;
    char folder[128];memcpy(folder,source,dirlen);folder[dirlen]=0;
    /* Only write to the source's existing Nintendo DCIM folder. */
    const char *base=strrchr(folder,'/');
    if(!base || strlen(base+1)!=8 || strncasecmp(base+4,"NIN",3)!=0 ||
       strncasecmp(folder,"sdmc:/DCIM/",11)!=0)return false;
    char candidate[160],sidecar[160],video[160];
    for(int n=1;n<=9999;n++){
        snprintf(candidate,sizeof(candidate),"%s/HNI_%04d.MPO",folder,n);
        snprintf(sidecar,sizeof(sidecar),"%s/HNI_%04d.JPG",folder,n);
        snprintf(video,sizeof(video),"%s/HNI_%04d.AVI",folder,n);
        /* Camera numbering is shared with videos; do not reuse an AVI stem. */
        if(access(candidate,F_OK)!=0 && access(sidecar,F_OK)!=0 && access(video,F_OK)!=0){
            snprintf(out,160,"%s",candidate);return true;
        }
    }
    return false;
}

static void markStereoLabExport(const char *path);
static void registerCameraExport(const char *path,const Photo *original);
static void exportEditedImpl(void) {
    if(!exportJpegPair && !exportMpo && !exportCameraMpo) {
        snprintf(exportMessage,sizeof(exportMessage),"SELECT EXPORT TYPES IN SETTINGS");return;
    }
    showExportSaving();
    if(sl_app_closing)return;
    clearExportSpoolCache();
    mkdir("sdmc:/3ds",0777);
    mkdir("sdmc:/3ds/StereoLab",0777);
    mkdir("sdmc:/3ds/StereoLab/exports",0777);
    char left[160],right[160],mpo[160],camera[160];
    unsigned n=exportCounter;
    do {
        n++;
        snprintf(left,sizeof(left),"sdmc:/3ds/StereoLab/exports/SL_%04u_L.JPG",n);
        snprintf(right,sizeof(right),"sdmc:/3ds/StereoLab/exports/SL_%04u_R.JPG",n);
        snprintf(mpo,sizeof(mpo),"sdmc:/3ds/StereoLab/exports/SL_%04u.MPO",n);
        snprintf(camera,sizeof(camera),"sdmc:/3ds/StereoLab/exports/SL_%04u_3DS.MPO",n);
        if(n>=99999){snprintf(exportMessage,sizeof(exportMessage),"EXPORT DIRECTORY FULL");return;}
    }while(access(left,F_OK)==0||access(right,F_OK)==0||access(mpo,F_OK)==0||access(camera,F_OK)==0);
    exportCounter=n;
    bool stereo=rightPreviewReady && baseRight;
    Photo *p=&photos[selected];
    if(!stereo&&exportJpegMode==1&&exportJpegPair){snprintf(exportMessage,sizeof(exportMessage),"RIGHT JPEG REQUIRES STEREO PHOTO");return;}
    const char *src=stereo?p->mpo:(p->hasJpg?p->jpg:p->mpo);
    long rightOffset=stereo?secondJpegOffset(p->mpo):-1;
    bool okL=true,okR=true,okM=true,okC=true;
    bool cameraSaved=false;
    if(exportJpegPair||exportMpo) {
        long lOffset=(stereo&&editMirror)?rightOffset:0;
        long rOffset=(stereo&&editMirror)?0:rightOffset;
        okL=lOffset>=0&&exportFullEye(src,lOffset,left,
              "sdmc:/3ds/StereoLab/exports/.stereo_tmp_l.rgb",false);
        if(stereo)okR=rOffset>=0&&exportFullEye(src,rOffset,right,
              "sdmc:/3ds/StereoLab/exports/.stereo_tmp_r.rgb",false);
        if(stereo&&exportMpo&&okL&&okR) {
            okM=makeStereoMpo(left,right,mpo,p->hasDate?p->timestamp:NULL);
            if(okM)markStereoLabExport(mpo);
        }
        if(!exportJpegPair||exportJpegMode==1||exportJpegMode==3)remove(left);
        if(stereo&&(!exportJpegPair||exportJpegMode==0||exportJpegMode==3))remove(right);
    }
    if(stereo&&exportCameraMpo) {
        if(!cameraOutputPath(camera))okC=false;
        char cl[160],cr[160];
        snprintf(cl,sizeof(cl),"sdmc:/3ds/StereoLab/exports/.camera_l.jpg");
        snprintf(cr,sizeof(cr),"sdmc:/3ds/StereoLab/exports/.camera_r.jpg");
        long lOffset=editMirror?rightOffset:0,rOffset=editMirror?0:rightOffset;
        okC=okC&&lOffset>=0&&exportFullEye(src,lOffset,cl,
                 "sdmc:/3ds/StereoLab/exports/.stereo_tmp_l.rgb",true);
        if(okC)okC=rOffset>=0&&exportFullEye(src,rOffset,cr,
                 "sdmc:/3ds/StereoLab/exports/.stereo_tmp_r.rgb",true);
        if(okC)okC=makeStereoMpo(cl,cr,camera,p->hasDate?p->timestamp:NULL);
        if(okC){markStereoLabExport(camera);cameraSaved=true;}
        remove(cl);remove(cr);
    }
    clearExportSpoolCache();
    if(cameraSaved)registerCameraExport(camera,p);
    if(!stereo && (exportMpo||exportCameraMpo) && !exportJpegPair)
        snprintf(exportMessage,sizeof(exportMessage),"MPO REQUIRES STEREO PHOTO");
    else if(okL&&okR&&okM&&okC)
        snprintf(exportMessage,sizeof(exportMessage),"EXPORT %04u SAVED",n);
    else snprintf(exportMessage,sizeof(exportMessage),"EXPORT FAILED: CHECK SD / DCIM");
}

static void exportEdited(void){exportEditedImpl();slload_end();}

