/* AVI extraction, indexing, audio, decoding and frame queue.
 * Internal implementation: include from main.c in dependency order. */
/* Stage 1: extract the first JPEG packet from each native 3DS Camera AVI video
   stream (00dc and 02dc). AVI LIST chunks are recursively bounded. The JPEG
   cache is used by the ordinary photo thumbnail and preview decoders. */
static unsigned aviLE32(const unsigned char *b){return (unsigned)b[0]|((unsigned)b[1]<<8)|((unsigned)b[2]<<16)|((unsigned)b[3]<<24);}
static bool aviCopyFrame(FILE *src,unsigned size,const char *dst){
    if(size<128 || size>4*1024*1024)return false;
    unsigned char *data=malloc(size);
    if(!data)return false;
    bool ok=fread(data,1,size,src)==size && data[0]==0xff && data[1]==0xd8;
    if(ok){FILE *out=fopen(dst,"wb");if(!out)ok=false;
        else {ok=fwrite(data,1,size,out)==size;if(fclose(out)!=0)ok=false;if(!ok)remove(dst);}}
    free(data);return ok;
}
static void aviScanChunks(FILE *f,long end,int depth,const char *left,const char *right,bool *gotL,bool *gotR){
    if(depth>7)return;
    while(ftell(f)>=0 && ftell(f)+8<=end && !(*gotL&&*gotR) && !galleryProgressExit){
        if(depth>0)galleryProgress("Preparing video thumbnails",photoCount,0,false);
        unsigned char h[8];if(fread(h,1,8,f)!=8)break;
        unsigned len=aviLE32(h+4);long start=ftell(f);
        if(len>(unsigned)(end-start))break;
        long next=start+(long)len+(len&1u);
        if(!memcmp(h,"LIST",4) && len>=4){
            unsigned char kind[4];if(fread(kind,1,4,f)!=4)break;
            if(!memcmp(kind,"movi",4)||!memcmp(kind,"rec ",4))aviScanChunks(f,start+len,depth+1,left,right,gotL,gotR);
        }else if(!memcmp(h,"RIFF",4) && len>=4){
            if(fseek(f,4,SEEK_CUR)==0)aviScanChunks(f,start+len,depth+1,left,right,gotL,gotR);
        }else if(!memcmp(h,"00dc",4) && !*gotL){
            *gotL=aviCopyFrame(f,len,left);
        }else if(!memcmp(h,"02dc",4) && !*gotR){
            *gotR=aviCopyFrame(f,len,right);
        }
        if(fseek(f,next,SEEK_SET)!=0)break;
    }
}
static bool aviFirstFrames(const char *avi,const char *left,const char *right){
    FILE *f=fopen(avi,"rb");if(!f)return false;
    unsigned char h[12];bool l=false,r=false;
    if(fread(h,1,12,f)==12 && !memcmp(h,"RIFF",4) && !memcmp(h+8,"AVI ",4)){
        long end=(long)aviLE32(h+4)+8;
        if(end>12)aviScanChunks(f,end,0,left,right,&l,&r);
    }
    fclose(f);return l;
}
/* Native 3DS AVI player: JPEG video packets and supported audio.
   Index frame offsets once when opening a video. */
#define VIDEO_MAX_FRAMES 2048
static long videoOffsets[2][VIDEO_MAX_FRAMES];
static unsigned videoSizes[2][VIDEO_MAX_FRAMES];
static int videoCounts[2]={0,0};
#define VIDEO_MAX_AUDIO_CHUNKS 4096
static long videoAudioOffsets[VIDEO_MAX_AUDIO_CHUNKS];
static unsigned videoAudioSizes[VIDEO_MAX_AUDIO_CHUNKS];
static int videoAudioChunks=0;
static bool videoAudioAvailable=false;
static bool videoAudioInitialized=false;
static s16 *videoAudioPcm=NULL;
static s16 *videoAudioBoostPcm=NULL;
static int videoVolumePercent=100;
static unsigned videoAudioSamples=0;
static ndspWaveBuf videoAudioWave;
static bool videoAudioRunning=false;
static int videoAudioStartFrame=-1;
static const int videoImaIndex[16]={-1,-1,-1,-1,2,4,6,8,-1,-1,-1,-1,2,4,6,8};
static const int videoImaStep[89]={7,8,9,10,11,12,13,14,16,17,19,21,23,25,28,31,34,37,41,45,50,55,60,66,73,80,88,97,107,118,130,143,157,173,190,209,230,253,279,307,337,371,408,449,494,544,598,658,724,796,876,963,1060,1166,1282,1411,1552,1707,1878,2066,2272,2499,2749,3024,3327,3660,4026,4428,4871,5358,5894,6484,7132,7845,8630,9493,10442,11487,12635,13899,15289,16718,18974,20872,22960,25256,27782,30560,32767};
static void videoAudioStop(void){
    if(videoAudioInitialized){ndspChnSetPaused(0,false);ndspChnWaveBufClear(0);}
    videoAudioRunning=false;videoAudioStartFrame=-1;
}
static void videoAudioFree(void){
    videoAudioStop();
    if(videoAudioBoostPcm){linearFree(videoAudioBoostPcm);videoAudioBoostPcm=NULL;}
    if(videoAudioPcm){linearFree(videoAudioPcm);videoAudioPcm=NULL;}
    videoAudioSamples=0;videoAudioAvailable=false;
}
static void videoAudioPlayAt(int frame){
    if(!videoAudioInitialized||!videoAudioAvailable||!videoAudioPcm)return;
    if(frame<0)frame=0;
    unsigned start=(unsigned)frame*800u; /* 16000 Hz / 20 FPS */
    if(start>=videoAudioSamples){videoAudioStop();return;}
    videoAudioStop();
    memset(&videoAudioWave,0,sizeof(videoAudioWave));
    videoAudioWave.data_pcm16=(videoVolumePercent>100 && videoAudioBoostPcm?videoAudioBoostPcm:videoAudioPcm)+start;
    videoAudioWave.nsamples=videoAudioSamples-start;
    videoAudioWave.looping=false;
    DSP_FlushDataCache(videoAudioWave.data_pcm16,(videoAudioSamples-start)*sizeof(s16));
    ndspChnSetPaused(0,false);
    float mix[12]={0};
    mix[0]=mix[1]=(videoVolumePercent<=100?(float)videoVolumePercent/100.0f:1.0f);
    ndspChnSetMix(0,mix);
    ndspChnWaveBufAdd(0,&videoAudioWave);
    videoAudioRunning=true;videoAudioStartFrame=frame;
}
/* Preserve the original PCM. The boosted copy is rebuilt only when volume changes.
   Soft limiting avoids hard digital clipping, but cannot guarantee speaker safety. */
static void videoAudioSetVolume(int percent,int currentFrame,bool playing){
    if(percent<0)percent=0;
    if(percent>200)percent=200;
    if(percent==videoVolumePercent)return;
    videoVolumePercent=percent;
    if(videoAudioAvailable && videoAudioPcm && percent>100){
        if(!videoAudioBoostPcm)videoAudioBoostPcm=linearAlloc((size_t)videoAudioSamples*sizeof(s16));
        if(videoAudioBoostPcm){
            float gain=(float)percent/100.0f;
            for(unsigned i=0;i<videoAudioSamples;i++){
                float x=((float)videoAudioPcm[i]/32768.0f)*gain;
                /* unity below 100% is handled by NDSP channel mixing */
                float y=x/(1.0f+fabsf(x)*0.35f);
                if(y>1.0f)y=1.0f;
                if(y< -1.0f)y=-1.0f;
                videoAudioBoostPcm[i]=(s16)(y*32767.0f);
            }
            DSP_FlushDataCache(videoAudioBoostPcm,videoAudioSamples*sizeof(s16));
        }
    }
    if(videoAudioRunning){
        videoAudioPlayAt(currentFrame);
        if(!playing)ndspChnSetPaused(0,true);
    }
}
static void videoAudioPause(bool pause){
    if(videoAudioInitialized&&videoAudioRunning)ndspChnSetPaused(0,pause);
}
/* Native 3DS Camera AVI audio: mono 16-kHz IMA ADPCM in WAV-style blocks.
   Decode once to a linear PCM buffer, leaving MJPEG decoding on the main loop. */
static void videoAudioLoad(FILE *f){
    videoAudioFree();
    if(!videoAudioInitialized||videoAudioChunks==0)return;
    unsigned capacity=0;
    for(int i=0;i<videoAudioChunks;i++){
        unsigned n=videoAudioSizes[i];
        if(n>=4&&n<=8192)capacity+=((n+255)/256)*505;
    }
    if(!capacity||capacity>16000*60*5)return;
    videoAudioPcm=linearAlloc((size_t)capacity*sizeof(s16));
    if(!videoAudioPcm)return;
    unsigned used=0;
    unsigned char block[256];
    for(int i=0;i<videoAudioChunks;i++){
        unsigned remaining=videoAudioSizes[i];
        if(remaining<4||remaining>8192)continue;
        if(fseek(f,videoAudioOffsets[i],SEEK_SET)!=0)break;
        while(remaining>=4){
            unsigned n=remaining>256?256:remaining;
            if(fread(block,1,n,f)!=n)break;
            remaining-=n;
            int pred=(s16)((unsigned)block[0]|((unsigned)block[1]<<8));
            int idx=block[2];if(idx>88)idx=88;
            if(used>=capacity)break;
            videoAudioPcm[used++]=(s16)pred;
            for(unsigned j=4;j<n;j++)for(int shift=0;shift<=4;shift+=4){
                int code=(block[j]>>shift)&15;
                int step=videoImaStep[idx];
                int diff=step>>3;
                if(code&1)diff+=step>>2;
                if(code&2)diff+=step>>1;
                if(code&4)diff+=step;
                pred+=(code&8)?-diff:diff;
                if(pred>32767)pred=32767;
                if(pred< -32768)pred=-32768;
                idx+=videoImaIndex[code];
                if(idx<0)idx=0;
                if(idx>88)idx=88;
                if(used<capacity)videoAudioPcm[used++]=(s16)pred;
            }
        }
    }
    videoAudioSamples=used;
    videoAudioAvailable=used>1600;
    /* Reset boost on each file; do not retain buffers from a previous AVI. */
    if(videoAudioAvailable && videoVolumePercent>100){int pct=videoVolumePercent;videoVolumePercent=100;videoAudioSetVolume(pct,0,false);}
    if(videoAudioAvailable){
        ndspChnReset(0);
        ndspChnSetInterp(0,NDSP_INTERP_LINEAR);
        ndspChnSetRate(0,16000.0f);
        ndspChnSetFormat(0,NDSP_FORMAT_MONO_PCM16);
    }
}

static FILE *videoFile=NULL;
static bool videoPlayer=false,videoPlaying=false,videoFramePending=false,videoGalleryView=false;
static int videoFrame=0,videoTargetFrame=0,videoClock=0;
static void videoIndexChunks(FILE*f,long end,int depth){
    if(depth>12)return;
    while(ftell(f)>=0 && ftell(f)+8<=end){
        unsigned char h[8];if(fread(h,1,8,f)!=8)break;
        unsigned n=aviLE32(h+4);long pos=ftell(f);
        if(n>64*1024*1024 || pos+(long)n>end)break;
        if(!memcmp(h,"LIST",4)&&n>=4){
            unsigned char kind[4];if(fread(kind,1,4,f)!=4)break;
            if(!memcmp(kind,"movi",4)||!memcmp(kind,"rec ",4))videoIndexChunks(f,pos+n,depth+1);
        }else if(!memcmp(h,"01wb",4) && n>0 && videoAudioChunks<VIDEO_MAX_AUDIO_CHUNKS){
            videoAudioOffsets[videoAudioChunks]=pos;
            videoAudioSizes[videoAudioChunks++]=n;
        }else if(h[2]=='d'&&h[3]=='c'&&h[0]>='0'&&h[0]<='9'&&h[1]>='0'&&h[1]<='9'){
            int stream=(h[0]-'0')*10+h[1]-'0';int eye=stream==0?0:(stream==2?1:-1);
            if(eye>=0&&videoCounts[eye]<VIDEO_MAX_FRAMES){
                int i=videoCounts[eye]++;videoOffsets[eye][i]=pos;videoSizes[eye][i]=n;
            }
        }
        if(fseek(f,pos+(long)n+(n&1),SEEK_SET)!=0)break;
    }
}
static void videoDiscardNext(void);
static void videoFreeScratch(void);
/* AVI read-ahead cache, video-only. Keeps several adjacent MJPEG packets
   in RAM, avoiding one SD read transaction per decoded frame. */
#define VIDEO_READAHEAD_BYTES (512*1024)
static unsigned char *videoReadAhead=NULL;
static long videoReadAheadOffset=-1;
static size_t videoReadAheadLength=0;
static void videoResetReadAhead(void){videoReadAheadOffset=-1;videoReadAheadLength=0;}
static bool videoReadPacket(int frame,int eye,unsigned char *dest,unsigned size){
    long offset=videoOffsets[eye][frame];
    if(videoReadAhead && videoReadAheadOffset>=0 &&
       offset>=videoReadAheadOffset &&
       (unsigned long)(offset-videoReadAheadOffset)+size<=videoReadAheadLength){
        memcpy(dest,videoReadAhead+(offset-videoReadAheadOffset),size);
        return true;
    }
    if(videoReadAhead && size<=VIDEO_READAHEAD_BYTES){
        if(fseek(videoFile,offset,SEEK_SET)!=0)return false;
        videoReadAheadLength=fread(videoReadAhead,1,VIDEO_READAHEAD_BYTES,videoFile);
        videoReadAheadOffset=offset;
        if(videoReadAheadLength>=size){memcpy(dest,videoReadAhead,size);return true;}
    }
    videoResetReadAhead();
    return fseek(videoFile,offset,SEEK_SET)==0 && fread(dest,1,size,videoFile)==size;
}
#include "slvideo_prefs.h"
static bool videoSettingsOpen=false;
static void vps_close(void);
static void vps_draw(void);

static void videoStop(void){
    if(videoSettingsOpen)vps_close();
    videoPlayer=false;videoPlaying=false;videoFramePending=false;videoSettingsOpen=false;videoGalleryView=false;
    videoAudioFree();
    videoDiscardNext();
    videoFreeScratch();
    free(videoReadAhead);videoReadAhead=NULL;videoResetReadAhead();
    if(videoFile){fclose(videoFile);videoFile=NULL;}
    previewSelected=-1;previewAttempted=false;galleryPreviewRequest=-1;
}
/* Video decoding never writes frame JPEGs to the SD card.  Prepare the
   replacement stereo pair offscreen and publish both eyes together. */
/* Small predecoded stereo FIFO. Slots own their textures until published. */
#define VIDEO_BUFFER_PAIRS 3
static C3D_Tex videoQueueTex[VIDEO_BUFFER_PAIRS][2];
static bool videoQueueReady[VIDEO_BUFFER_PAIRS][2];
static bool videoQueueAllocated[VIDEO_BUFFER_PAIRS][2];
static int videoQueueFrame[VIDEO_BUFFER_PAIRS];
static int videoQueueHead=0,videoQueueCount=0,videoQueueNext=0;
static int videoDecodeEye=-1,videoDecodeFrame=-1;
static u64 videoNextTick=0;
static bool videoBuffering=true;
static bool videoDecodeStereo=true;
static u64 videoPlaybackOrigin=0;
static int videoPlaybackStartFrame=0;
static int videoDroppedFrames=0;
static void videoDiscardNext(void){
    for(int i=0;i<VIDEO_BUFFER_PAIRS;i++)for(int eye=0;eye<2;eye++){
        if(videoQueueAllocated[i][eye]){C3D_TexDelete(&videoQueueTex[i][eye]);videoQueueAllocated[i][eye]=false;}
        videoQueueReady[i][eye]=false;
    }
    videoQueueHead=0;videoQueueCount=0;
    videoDecodeEye=-1;videoDecodeFrame=-1;
}
static void videoSeekTo(int frame){
    if(frame<0)frame=0;
    if(frame>=videoCounts[0])frame=videoCounts[0]-1;
    videoAudioStop();
    videoDiscardNext();
    videoResetReadAhead();
    videoQueueNext=frame;
    videoTargetFrame=frame;
    videoFramePending=true;
    videoBuffering=true;
    videoPlaybackStartFrame=frame;
    videoPlaybackOrigin=osGetTime();
    videoNextTick=osGetTime()+50;
}
struct JpegError { struct jpeg_error_mgr pub; jmp_buf jump; };
static void jpegFail(j_common_ptr cinfo) {
    struct JpegError *err = (struct JpegError *)cinfo->err;
    longjmp(err->jump, 1);
}

/* Video-only reusable workspaces: photo JPEG decoding is unchanged. */
static unsigned char *videoJpegScratch=NULL,*videoRgbScratch=NULL,*videoGpuScratch=NULL;
static size_t videoJpegCapacity=0,videoRgbCapacity=0;
static u64 videoDecodeLastMs=0;
static u64 videoReadMs=0,videoJpegMs=0,videoTileMs=0,videoUploadMs=0;
static u64 videoDecodedFrames=0,videoDecodeTotalMs=0;
/* Cached destination-to-source coordinates and 8x8 Morton offsets.
   Build once per source resolution instead of recomputing 512+256
   divisions and thousands of bit manipulations every video frame. */
static unsigned videoMapW=0,videoMapH=0;
static unsigned videoMapX[PREVIEW_W],videoMapY[PREVIEW_H];
static unsigned char videoMorton[8][8];
static bool videoMortonReady=false;
static void videoPrepareTileMap(unsigned w,unsigned h){
    if(!videoMortonReady){
        for(unsigned y=0;y<8;y++)for(unsigned x=0;x<8;x++)
            videoMorton[y][x]=(unsigned char)(((x&1)<<0)|((y&1)<<1)|((x&2)<<1)|((y&2)<<2)|((x&4)<<2)|((y&4)<<3));
        videoMortonReady=true;
    }
    if(videoMapW==w && videoMapH==h)return;
    for(unsigned x=0;x<PREVIEW_W;x++)videoMapX[x]=(unsigned)(((u64)x*w/PREVIEW_W)*3);
    for(unsigned y=0;y<PREVIEW_H;y++)videoMapY[y]=(unsigned)(((u64)y*h/PREVIEW_H)*w*3);
    videoMapW=w;videoMapH=h;
}
/* Pair timing includes both eyes, unlike the per-eye diagnostic. */
static u64 videoPairStartMs=0,videoPairLastMs=0,videoPairWorkMs=0;
/* v1.5.7.9: temporary per-player benchmarking controls. */
static float videoSourceAspect=2.f;
static int videoResolutionDivisor=1; /* 1=native, 2=half, 4=quarter */
static bool videoHardwareNew3DS=false;
static bool videoCpuFast=false;
static bool globalCpuFast=true;
static void saveGlobalCpuMode(void){
    FILE *f=fopen("sdmc:/3ds/StereoLab/data/settings/cpu_test_mode.cfg","wb");
    if(f){fprintf(f,"%d\n",globalCpuFast?1:0);fclose(f);}
}
static void loadGlobalCpuMode(void){
    FILE *f=fopen("sdmc:/3ds/StereoLab/data/settings/cpu_test_mode.cfg","rb");
    if(f){int v=1;if(fscanf(f,"%d",&v)==1)globalCpuFast=(v!=0);fclose(f);}
}

static void videoSetCpuFast(bool fast){
    if(!videoHardwareNew3DS){videoCpuFast=false;return;}
    osSetSpeedupEnable(fast);
    videoCpuFast=fast; /* requested mode, not a measured clock reading */
    globalCpuFast=fast;
}
static void videoResetBenchmark(void){
    videoDroppedFrames=0;
    videoReadMs=videoJpegMs=videoTileMs=videoUploadMs=0;
    videoDecodeLastMs=videoPairLastMs=0;
    videoDecodedFrames=videoDecodeTotalMs=0;
    videoMapW=videoMapH=0;
    videoSeekTo(videoFrame);
}


static bool videoEnsureScratch(unsigned jpegSize,unsigned w,unsigned h){
    if(jpegSize>videoJpegCapacity){
        unsigned char *p=realloc(videoJpegScratch,jpegSize);
        if(!p)return false;
        videoJpegScratch=p;videoJpegCapacity=jpegSize;
    }
    size_t rgbSize=(size_t)w*h*3;
    if(rgbSize>videoRgbCapacity){
        unsigned char *p=realloc(videoRgbScratch,rgbSize);
        if(!p)return false;
        videoRgbScratch=p;videoRgbCapacity=rgbSize;
    }
    if(!videoGpuScratch)videoGpuScratch=linearAlloc(PREVIEW_W*PREVIEW_H*4);
    return videoGpuScratch!=NULL;
}
static void videoFreeScratch(void){
    free(videoJpegScratch);videoJpegScratch=NULL;videoJpegCapacity=0;
    free(videoRgbScratch);videoRgbScratch=NULL;videoRgbCapacity=0;
    if(videoGpuScratch){linearFree(videoGpuScratch);videoGpuScratch=NULL;}
}
static bool videoDecodeDirect(int frame,int eye,C3D_Tex *dst,bool *allocated){
    if(!videoFile||frame<0||frame>=videoCounts[eye])return false;
    unsigned size=videoSizes[eye][frame];
    if(size<16||size>2*1024*1024)return false;
    if(!videoEnsureScratch(size,480,240))return false;
    unsigned char *jpg=videoJpegScratch;
    u64 decodeStart=osGetTime();
    bool ok=false;
    if(videoReadPacket(frame,eye,jpg,size)){
        u64 jpegStart=osGetTime();
        videoReadMs=jpegStart-decodeStart;
        struct jpeg_decompress_struct dec;
        struct JpegError err;
        memset(&dec,0,sizeof(dec));
        dec.err=jpeg_std_error(&err.pub);err.pub.error_exit=jpegFail;
        if(!setjmp(err.jump)){
            jpeg_create_decompress(&dec);
            jpeg_mem_src(&dec,jpg,size);
            if(jpeg_read_header(&dec,TRUE)==JPEG_HEADER_OK){
                dec.out_color_space=JCS_RGB;
                /* Faster software IDCT and no expensive chroma interpolation.
                   Both are supported by the existing libjpeg API. */
                dec.dct_method=JDCT_IFAST;
                dec.do_fancy_upsampling=FALSE;
                dec.do_block_smoothing=FALSE;
                /* Scale during JPEG IDCT, not after full-resolution decoding. */
                dec.scale_num=1;
                dec.scale_denom=videoResolutionDivisor;
                jpeg_start_decompress(&dec);
                unsigned w=dec.output_width,h=dec.output_height;
                if(w && h && w<=1024 && h<=512 && dec.output_components==3){
                    if(eye==0&&dec.image_height)videoSourceAspect=(float)dec.image_width/dec.image_height;
                    if(videoEnsureScratch(size,w,h)){
                        unsigned char *pixels=videoRgbScratch;
                        unsigned char *gpu=videoGpuScratch;
                        while(dec.output_scanline<h){
                            JSAMPROW row=pixels+(size_t)dec.output_scanline*w*3;
                            jpeg_read_scanlines(&dec,&row,1);
                        }
                        u64 tileStart=osGetTime();
                        videoJpegMs=tileStart-jpegStart;
                        videoPrepareTileMap(w,h);
                        /* Write destination in native tile order, using cached
                           source coordinates and cached Morton addresses. */
                        for(unsigned by=0;by<PREVIEW_H;by+=8){
                            for(unsigned bx=0;bx<PREVIEW_W;bx+=8){
                                u32 *tile=(u32 *)(gpu+((by/8)*(PREVIEW_W/8)+bx/8)*256);
                                for(unsigned ly=0;ly<8;ly++){
                                    const unsigned char *srcRow=pixels+videoMapY[by+ly];
                                    for(unsigned lx=0;lx<8;lx++){
                                        const unsigned char *rgb=srcRow+videoMapX[bx+lx];
                                        /* RGBA8 in 3DS texture memory is ABGR byte order. */
                                        tile[videoMorton[ly][lx]]=((u32)rgb[0]<<24)|((u32)rgb[1]<<16)|((u32)rgb[2]<<8)|255u;
                                    }
                                }
                            }
                        }
                        u64 uploadStart=osGetTime();
                        videoTileMs=uploadStart-tileStart;
                        if(*allocated || C3D_TexInit(dst,PREVIEW_W,PREVIEW_H,GPU_RGBA8)){
                            *allocated=true;
                            C3D_TexUpload(dst,gpu);
                            C3D_TexSetFilter(dst,GPU_LINEAR,GPU_LINEAR);
                            ok=true;
                        }
                        videoUploadMs=osGetTime()-uploadStart;
                    }
                }
                jpeg_finish_decompress(&dec);
            }
            jpeg_destroy_decompress(&dec);
        }else{
            /* The JPEG error callback long-jumps here on damaged frames. */
            if(dec.mem)jpeg_destroy_decompress(&dec);
        }
    }
    videoDecodeLastMs=osGetTime()-decodeStart;
    if(ok){videoDecodedFrames++;videoDecodeTotalMs+=videoDecodeLastMs;}
    return ok;
}
static void videoPublishBuffered(void){
    if(videoQueueCount<1)return;
    int slot=videoQueueHead;
    int frame=videoQueueFrame[slot];
    if(!videoQueueReady[slot][0])return;
    if(videoDecodeStereo && frame<videoCounts[1]&&!videoQueueReady[slot][1])return;
    /* Swap textures with the previously displayed pair: queue slots can
       recycle those allocations on the next decode without C3D_TexInit. */
    C3D_Tex oldLeft=previewTex;
    bool hadLeft=previewReady;
    C3D_Tex oldRight=rightPreviewTex;
    bool hadRight=rightPreviewReady;
    previewTex=videoQueueTex[slot][0];previewReady=true;
    videoQueueTex[slot][0]=oldLeft;
    videoQueueAllocated[slot][0]=hadLeft;
    videoQueueReady[slot][0]=false;
    if(videoQueueReady[slot][1]){
        rightPreviewTex=videoQueueTex[slot][1];rightPreviewReady=true;
        videoQueueTex[slot][1]=oldRight;
        videoQueueAllocated[slot][1]=hadRight;
        videoQueueReady[slot][1]=false;
    }else {
        /* Retain the previous right-eye texture for slider transitions. */
        rightPreviewReady=hadRight;
    }
    previewSub=(Tex3DS_SubTexture){PREVIEW_W,PREVIEW_H,0,1,1,0};
    previewAspect=videoSourceAspect;
    previewSelected=selected;previewAttempted=true;
    videoFrame=frame;
    videoQueueHead=(videoQueueHead+1)%VIDEO_BUFFER_PAIRS;
    videoQueueCount--;
}
static float videoWheelVisualAngle[2]={0,0};
static float videoWheelVisualSpeed[2]={0,0};
static float videoWheelAngle[2]={0,0},videoWheelVelocity[2]={0,0};
static void clearPreview(void);
static void releaseHeldPreview(void);
static void videoStart(void){
    videoStop();
    for(int wi=0;wi<2;wi++){videoWheelVisualAngle[wi]=0;videoWheelVisualSpeed[wi]=0;videoWheelAngle[wi]=0;videoWheelVelocity[wi]=0;}
    if(selected<0 || selected>=photoCount || !photos[selected].isVideo)return;
    videoFile=fopen(photos[selected].avi,"rb");if(!videoFile)return;
    videoReadAhead=malloc(VIDEO_READAHEAD_BYTES);
    videoResetReadAhead();
    unsigned char h[12];if(fread(h,1,12,videoFile)!=12||memcmp(h,"RIFF",4)||memcmp(h+8,"AVI ",4)){videoStop();return;}
    videoCounts[0]=videoCounts[1]=0;
    videoAudioChunks=0;
    videoIndexChunks(videoFile,(long)aviLE32(h+4)+8,0);
    if(videoCounts[0]<1){videoStop();return;}
    clearPreview();releaseHeldPreview();
    prefer3D=videoCounts[1]>0;
    galleryPreviewRequest=selected;
    videoResolutionDivisor=vp_divisor(vp_values[VP_RES],videoHardwareNew3DS);
    videoSourceAspect=2.f;
    videoSetCpuFast(globalCpuFast);
    videoAudioLoad(videoFile);
    videoPairStartMs=videoPairLastMs=0;
    videoPlayer=true;videoPlaying=false;videoFrame=0;videoTargetFrame=0;videoClock=0;videoFramePending=true;
    videoQueueNext=0;videoBuffering=true;videoDecodeStereo=osGet3DSliderState()>0.02f;
    videoPlaybackOrigin=osGetTime();videoPlaybackStartFrame=0;videoDroppedFrames=0;videoNextTick=osGetTime()+50;
}
