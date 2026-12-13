/* Video settings persistence, controls and rendering.
 * Internal implementation: include from main.c in dependency order. */
static int videoScrubFramesPerTurn=20;

static int videoSettingsPage=0;
static void saveVideoPlayerSettings(void){
    FILE *f=fopen("sdmc:/3ds/StereoLab/data/settings/video_player_v1.cfg","wb");
    if(f){fprintf(f,"%d",videoScrubFramesPerTurn);for(int i=0;i<VP_COUNT;i++)fprintf(f," %d",vp_values[i]);fputc('\n',f);fclose(f);}
}
static void loadVideoPlayerSettings(void){
    FILE *f=fopen("sdmc:/3ds/StereoLab/data/settings/video_player_v1.cfg","rb");
    if(f){int v=20;if(fscanf(f,"%d",&v)==1&&(v==10||v==20||v==30))videoScrubFramesPerTurn=v;
        vp_values[VP_SCRUB]=videoScrubFramesPerTurn/10-1;
        for(int i=0;i<VP_COUNT;i++)if(fscanf(f,"%d",&v)==1)vp_values[i]=vp_clamp(i,v);else break;
        videoScrubFramesPerTurn=10*(vp_values[VP_SCRUB]+1);fclose(f);}
}
static int videoSeekPreviewFrame=-1;
static int videoScrubIdle=0;
static bool videoWasScrubbing=false;


static int videoTouchControl=0;
static bool videoTouchHeld=false;
static int videoTouchLastX=0,videoTouchLastY=0;
static int videoLHold=0,videoRHold=0;
static bool videoTouchMoved=false;
static float videoWheelLastTheta=0;
static bool videoWheelAngleValid=false;

static int videoFpsShown=0,videoFpsFrames=0;
static u64 videoFpsLastTick=0;
static void videoDrawSprite(int atlas,int sx,int sy,int w,int h,float x,float y,float z){
    drawUiCrop(atlas,sx,sy,w,h,x,y,z);
}
static void videoDrawWheel(int sx,float cx,float cy,float angle){
    if(!uiReady[17])return;
    Tex3DS_SubTexture sub={57,57,(float)sx/512.0f,1.0f-115.0f/256.0f,(float)(sx+57)/512.0f,1.0f-172.0f/256.0f};
    C2D_Image im={&uiTex[17],&sub};
    C2D_DrawImageAtRotated(im,cx,cy,0.90f,angle,NULL,1.0f,1.0f);
}
static void videoDrawClock(int seconds,int x){
    if(seconds<0)seconds=0;
    int d[4]={seconds/600%10,seconds/60%10,seconds/10%6,seconds%10};
    for(int i=0;i<4;i++){
        int digit=d[i];int row=(digit==0?9:digit-1);
        videoDrawSprite(19,row*21,0,11,24,x+i*11+(i>=2?2:0),169,0.91f);
    }
}
static void videoTogglePlayback(void){
    if(!videoPlaying){
        if(videoCounts[0]>0 && videoFrame>=videoCounts[0]-1){videoSeekTo(0);}
        videoPlaybackOrigin=osGetTime()-(u64)(videoFrame-videoPlaybackStartFrame)*50;
        videoNextTick=osGetTime()+50;
    }
    videoPlaying=!videoPlaying;
    if(videoPlaying&&!videoAudioRunning&&!videoBuffering)videoAudioPlayAt(videoFrame);
    videoAudioPause(!videoPlaying);
}
static void videoCycleResolution(void){
    videoResolutionDivisor=videoHardwareNew3DS?(videoResolutionDivisor==1?2:videoResolutionDivisor==2?4:1):(videoResolutionDivisor==2?4:2);
    videoResetBenchmark();
}
static void videoStepFrame(int delta){
    if(videoPlaying)videoTogglePlayback();
    videoSeekTo(videoFrame+delta);
}
static void drawVideoControls(void){
    if(videoSettingsOpen){vps_draw();return;}
    if(uiReady[16])videoDrawSprite(16,0,0,320,240,0,0,0.05f);
    else C2D_DrawRectSolid(0,0,0,320,240,blue);
    char s[80];
    if(selected>=0&&selected<photoCount){
        int vi=0,vc=0;for(int i=0;i<photoCount;i++)if(photos[i].isVideo){vc++;if(i<=selected)vi++;}
        snprintf(s,sizeof(s),"%d/%d",vi,vc);printCounter(s,289,8,0.965f,1.0f,white);
        int yr=0,mo=0,dy=0;char date[32];
        static const char *mn[]={"JAN","FEB","MAR","APR","MAY","JUN","JUL","AUG","SEP","OCT","NOV","DEC"};
        sscanf(photos[selected].timestamp,"%4d:%2d:%2d",&yr,&mo,&dy);
        if(yr<2000||mo<1||mo>12)sscanf(photos[selected].timestamp,"%4d-%2d-%2d",&yr,&mo,&dy);
        if(yr<2000||mo<1||mo>12){time_t ts=(time_t)photos[selected].aviMtime;struct tm *t=localtime(&ts);if(t&&t->tm_year>=100&&t->tm_year<=150){yr=t->tm_year+1900;mo=t->tm_mon+1;}}
        if(yr>0&&mo>=1&&mo<=12)snprintf(date,sizeof(date),"%s %04d",mn[mo-1],yr);
        else snprintf(date,sizeof(date),"NO DATE");
        printHeaderDate(date,155,8,0.965f,white);
    }
    snprintf(s,sizeof(s),"%s RESOLUTION",videoResolutionDivisor==1?"FULL":videoResolutionDivisor==2?"HALF":"QUARTER");
    printText(s,72,37,0.36f,white);
    if(videoFile&&vp_values[VP_INFO]){if(vp_values[VP_INFO]==2&&selected>=0&&selected<photoCount){double bytes=(double)photos[selected].aviSize;if(bytes>=1000000)snprintf(s,sizeof s,"AVI %.1fMB",bytes/1000000.0);else snprintf(s,sizeof s,"AVI %.0fKB",bytes/1000.0);printText(s,190,37,0.30f,white);}else printText("AVI",225,37,0.35f,white);}
    int vi=(videoVolumePercent-100+10)/20;if(vi<0)vi=0;if(vi>5)vi=5;
    videoDrawSprite(18,vi*41,0,41,101,8,23,0.91f);
    videoDrawSprite(17,(videoTouchHeld&&videoTouchControl==7)?170:114,115,56,28,264,34,0.92f);
    videoDrawSprite(17,(videoTouchHeld&&videoTouchControl==8)?170:114,143,56,30,264,62,0.92f);
    videoDrawWheel(0,103.5f,87.5f,videoWheelVisualAngle[0]);
    videoDrawWheel(57,215.5f,87.5f,videoWheelVisualAngle[1]);
    /* The sprite wheel is updated separately from the seek target to avoid decode storms. */
    int displayFrame=(videoTouchHeld && (videoTouchControl==1||videoTouchControl==2||videoTouchControl==4))||videoBuffering?videoTargetFrame:videoFrame;
    videoDrawSprite(17,226,115,15,14,44+(int)((218.0f*(videoCounts[0]>1?displayFrame:0))/(videoCounts[0]>1?videoCounts[0]-1:1)),147,0.94f);
    videoDrawClock(videoPlaying || displayFrame>0 ? displayFrame/20 : 0,47);
    videoDrawClock(videoCounts[0]/20,228);
    bool pressed=videoTouchHeld&&videoTouchControl==3;
    videoDrawSprite(17,pressed?160:0,videoPlaying?57:0,160,57,80,166,0.93f);
    if(vp_values[VP_FPS]){snprintf(s,sizeof(s),"FPS: %d",videoPlaying?(videoFpsShown>0?videoFpsShown:20):0);printText(s,270,100,0.36f,white);
    snprintf(s,sizeof(s),"MS: %llu",(unsigned long long)(videoDecodeStereo?videoPairLastMs:videoDecodeLastMs));printText(s,270,112,0.34f,white);}
    sl12_draw("SETTINGS",43-sl12_width("SETTINGS")*.5f,234,80,white,.95f);
    float vz=viewZoom<=1.0f?viewZoom*100.0f:100.0f+(viewZoom-1.0f)*8.0f;
    snprintf(s,sizeof(s),"CONVERGENCE:%+.0f ZOOM:%.0f%%",stereoShift,vz);printText(s,91,224,0.30f,white);
    printText("RESET",266,224,0.35f,white);
    /* Keep the existing video frame visible during a normal seek; no flashing LOADING label. */

}
