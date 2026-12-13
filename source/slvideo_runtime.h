/* Player input and per-frame playback scheduling. Included after UI declarations. */
static void videoHandleInput(u32 down,u32 held,u32 up){
    if(videoSettingsOpen){vps_input(down,held,up);}
    else if(down&KEY_B){slh_leaveVideo();}
    else {
        if(down&KEY_A)videoTogglePlayback();
        if(down&KEY_X)videoCycleResolution();
        if((down&KEY_Y)&&videoHardwareNew3DS){videoSetCpuFast(!videoCpuFast);saveGlobalCpuMode();videoResetBenchmark();}
        if(!videoPlaying){
            videoLHold=(held&KEY_L)?videoLHold+1:0;
            videoRHold=(held&KEY_R)?videoRHold+1:0;
            if(videoLHold==1||(videoLHold>18&&(videoLHold-18)%7==0))videoStepFrame(-1);
            if(videoRHold==1||(videoRHold>18&&(videoRHold-18)%7==0))videoStepFrame(1);
        }else{videoLHold=0;videoRHold=0;}
        if(down&(KEY_ZL|KEY_ZR)){
            int next=-1;
            if(down&KEY_ZL){for(int i=selected-1;i>=0;i--)if(photos[i].isVideo && (slh_videoFromHome || hiddenAllowed(i))){next=i;break;}}
            else{for(int i=selected+1;i<photoCount;i++)if(photos[i].isVideo && (slh_videoFromHome || hiddenAllowed(i))){next=i;break;}}
            if(next>=0){videoStop();selected=next;videoStart();if(!videoPlayer)slh_leaveVideo();videoFpsShown=0;videoFpsFrames=0;videoFpsLastTick=0;}
        }
        if(down&KEY_DLEFT)videoSeekTo(videoFrame>=20?videoFrame-20:0);
        if(down&KEY_DRIGHT)videoSeekTo(videoFrame+20);
        if(down&KEY_TOUCH){
            touchPosition vt;hidTouchRead(&vt);int x=vt.px,y=vt.py;
            videoTouchHeld=true;videoTouchControl=0;videoTouchLastX=x;videoTouchLastY=y;videoTouchMoved=false;
            if(x>=144&&x<176&&y>=56&&y<88)videoTouchControl=5;
            else if(x>=144&&x<176&&y>=88&&y<120)videoTouchControl=6;
            else if(x>=264&&y>=34&&y<62)videoTouchControl=7;
            else if(x>=264&&y>=62&&y<92)videoTouchControl=8;
            else if(x>=80&&x<240&&y>=166&&y<222)videoTouchControl=3;
            else if(x>=75&&x<132&&y>=59&&y<116)videoTouchControl=1;
            else if(x>=187&&x<244&&y>=59&&y<116)videoTouchControl=2;
            else if(x>=34&&x<=293&&y>=140&&y<165)videoTouchControl=4;
            else if(x>=18&&x<39&&y>=23&&y<124)videoTouchControl=9;
            else if(y>=216&&x<79)videoTouchControl=11;
            else if(y>=216&&x>=254)videoTouchControl=12;
            else if(x>=68&&x<252&&y>=31&&y<53)videoTouchControl=10;
            if(videoTouchControl==1||videoTouchControl==2||videoTouchControl==4){
                if(videoPlaying)videoTogglePlayback();
                videoTargetFrame=videoFrame;videoSeekPreviewFrame=-1;videoWasScrubbing=false;
            }
            if(videoTouchControl==1||videoTouchControl==2){float cx=videoTouchControl==1?103.5f:215.5f;videoWheelLastTheta=atan2f((float)y-87.5f,(float)x-cx);videoWheelAngleValid=hypotf((float)x-cx,(float)y-87.5f)>=9.f;videoWheelAngle[videoTouchControl-1]=0;}
        }
        if((held&KEY_TOUCH)&&videoTouchHeld){
            touchPosition vt;hidTouchRead(&vt);
            videoTouchLastX=vt.px;videoTouchLastY=vt.py;
            if(videoTouchControl==4){
                int px=vt.px;if(px<44)px=44;if(px>262)px=262;
                int target=(px-44)*(videoCounts[0]-1)/218;
                if(target!=videoTargetFrame){videoTargetFrame=target;videoSeekPreviewFrame=target;videoScrubIdle=0;videoWasScrubbing=true;}
            }
            if(videoTouchControl==1||videoTouchControl==2){
                float cx=videoTouchControl==1?103.5f:215.5f;
                float theta=atan2f((float)vt.py-87.5f,(float)vt.px-cx);
                bool outside=hypotf((float)vt.px-cx,(float)vt.py-87.5f)>=9.f;
                float d=outside&&videoWheelAngleValid?theta-videoWheelLastTheta:0;videoWheelAngleValid=outside;
                if(d>3.14159265f)d-=6.2831853f;
                if(d< -3.14159265f)d+=6.2831853f;
                if(fabsf(d)>0.03f){
                    videoTouchMoved=true;
                    /* Native drag angle: clockwise advances the scroll ball right. */
                    int wi=videoTouchControl-1,other=1-wi;
                    videoWheelAngle[wi]+=d;
                    videoWheelVelocity[wi]=d;
                    videoWheelVisualAngle[wi]+=d;
                    videoWheelVisualSpeed[wi]=d;
                    videoWheelVisualAngle[other]+=d*0.10f;
                    videoWheelVisualSpeed[other]=d*0.10f;
                    int steps=(int)(videoWheelAngle[videoTouchControl-1]*videoScrubFramesPerTurn/6.2831853f);
                    if(steps!=0){
                        int target=videoTargetFrame+steps;
                        if(target<0)target=0;
                        if(target>=videoCounts[0])target=videoCounts[0]-1;
                        videoTargetFrame=target;videoSeekPreviewFrame=target;videoScrubIdle=0;videoWasScrubbing=true;
                        videoWheelAngle[videoTouchControl-1]-=steps*6.2831853f/videoScrubFramesPerTurn;
                    }
                }
                videoWheelLastTheta=theta;
            }
        }
        if((up&KEY_TOUCH)&&videoTouchHeld){
            int x=videoTouchLastX,y=videoTouchLastY,action=videoTouchControl;
            videoTouchHeld=false;videoTouchControl=0;
            if((action==1||action==2||action==4)&&videoWasScrubbing){
                videoSeekTo(videoTargetFrame);
                videoSeekPreviewFrame=-1;videoWasScrubbing=false;
            }
            if(action==3&&x>=80&&x<240&&y>=166&&y<222)videoTogglePlayback();
            else if(action==1&&!videoTouchMoved&&x>=75&&x<132&&y>=59&&y<116)videoStepFrame(-1);
            else if(action==2&&!videoTouchMoved&&x>=187&&x<244&&y>=59&&y<116)videoStepFrame(1);
            else if(action==9&&x>=18&&x<39&&y>=23&&y<124){
                int localY=y-23;
                int pct=(localY>=6&&localY<=30)?200:(localY<=44?180:(localY<=58?160:(localY<=72?140:(localY<=92?120:100))));
                videoAudioSetVolume(pct,videoFrame,videoPlaying);
            }
            else if(action==10&&x>=68&&x<252&&y>=31&&y<53)videoCycleResolution();
            else if(action==12&&y>=216&&x>=254){stereoShift=0.0f;viewZoom=0.0f;}
            else if(action==11&&y>=216&&x<79){vps_begin();}
            else if((action==5||action==6)&&x>=144&&x<176&&y>=56&&y<120){
                int next=-1;
                if(action==5){for(int i=selected-1;i>=0;i--)if(photos[i].isVideo && (slh_videoFromHome || hiddenAllowed(i))){next=i;break;}}
                else {for(int i=selected+1;i<photoCount;i++)if(photos[i].isVideo && (slh_videoFromHome || hiddenAllowed(i))){next=i;break;}}
                if(next>=0){videoStop();selected=next;videoStart();if(!videoPlayer)slh_leaveVideo();videoFpsShown=0;videoFpsFrames=0;videoFpsLastTick=0;}
            }
            /* Editor and frame export remain intentionally unbound until their workflows are integrated. */
        }
    }
}

static void videoPlaybackTick(void){
    for(int wi=0;wi<2;wi++){
        if(!(videoTouchHeld && videoTouchControl==wi+1)){
            videoWheelVisualSpeed[wi]*=0.82f;
            videoWheelVisualAngle[wi]+=videoWheelVisualSpeed[wi];
            /* Snap to the nearest frame detent, not to the knob's original angle. */
            float detent=6.2831853f/(float)videoScrubFramesPerTurn;
            float nearest=roundf(videoWheelVisualAngle[wi]/detent)*detent;
            float error=nearest-videoWheelVisualAngle[wi];
            videoWheelVisualSpeed[wi]+=error*0.10f;
            if(fabsf(error)<0.002f && fabsf(videoWheelVisualSpeed[wi])<0.002f){
                videoWheelVisualAngle[wi]=nearest;videoWheelVisualSpeed[wi]=0;
            }
            /* Keep accumulated rotations bounded without changing the pose. */
            if(fabsf(videoWheelVisualAngle[wi])>628.0f)
                videoWheelVisualAngle[wi]=remainderf(videoWheelVisualAngle[wi],6.2831853f);
        }
    }
    /* Switching 3D modes invalidates only future buffered frames.
       Preserve the last displayed image while rebuilding the queue. */
    bool stereoWanted=slider3DActive && videoCounts[1]>0;
    if(stereoWanted!=videoDecodeStereo){
        videoDecodeStereo=stereoWanted;
        videoSeekTo(videoFrame);
    }
    /* Decode one eye per main-loop iteration, keeping rendering responsive.
       A complete stereo pair is enqueued atomically. */
    if(previewJob.active)cancelPreviewJob();
    /* Catch up BEFORE the next expensive decode. The previous version
       only skipped after decoding and therefore ran in slow motion. */
    if(videoPlaying && !videoBuffering && videoDecodeEye<0 &&
       videoQueueCount==0 && videoQueueNext<videoCounts[0]){
        u64 elapsed=osGetTime()-videoPlaybackOrigin;
        int desired=videoPlaybackStartFrame+(int)(elapsed/50);
        if(desired>videoQueueNext+1){
            desired--; /* keep one frame of tolerance for scheduling jitter */
            if(desired>=videoCounts[0])desired=videoCounts[0]-1;
            videoDroppedFrames+=desired-videoQueueNext;
            videoQueueNext=desired;
        }
    }
    if(videoQueueCount<VIDEO_BUFFER_PAIRS && videoQueueNext<videoCounts[0]){
        int slot=(videoQueueHead+videoQueueCount)%VIDEO_BUFFER_PAIRS;
        if(videoDecodeEye<0){videoDecodeFrame=videoQueueNext;videoDecodeEye=0;videoPairStartMs=osGetTime();videoPairWorkMs=0;}
        if(videoDecodeEye==0){
            if(videoDecodeDirect(videoDecodeFrame,0,&videoQueueTex[slot][0],&videoQueueAllocated[slot][0])){
                videoPairWorkMs+=videoDecodeLastMs;
                videoQueueReady[slot][0]=true;
                videoDecodeEye=(videoDecodeStereo && videoDecodeFrame<videoCounts[1])?1:2;
            }else{videoDecodeEye=-1;videoQueueNext++;}
        }else if(videoDecodeEye==1){
            if(videoDecodeDirect(videoDecodeFrame,1,&videoQueueTex[slot][1],&videoQueueAllocated[slot][1])){
                videoPairWorkMs+=videoDecodeLastMs;
                videoQueueReady[slot][1]=true;videoDecodeEye=2;
            }else{
                videoQueueReady[slot][0]=false;
                videoDecodeEye=-1;videoQueueNext++;
            }
        }
        if(videoDecodeEye==2){
            videoPairLastMs=videoPairWorkMs;
            videoQueueFrame[slot]=videoDecodeFrame;
            videoQueueCount++;videoQueueNext++;
            videoDecodeEye=-1;videoDecodeFrame=-1;
        }
    }
    int needed=videoCounts[0]-videoFrame;
    if(needed>VIDEO_BUFFER_PAIRS)needed=VIDEO_BUFFER_PAIRS;
    if(needed<1)needed=1;
    if(videoBuffering && ((!videoPlaying && videoQueueCount>0) || videoQueueCount>=needed || videoQueueNext>=videoCounts[0])){
        videoBuffering=false;
        videoPlaybackOrigin=osGetTime();
        videoPlaybackStartFrame=videoQueueCount?videoQueueFrame[videoQueueHead]:videoFrame;
        videoNextTick=videoPlaybackOrigin;
        if(videoPlaying)videoAudioPlayAt(videoPlaybackStartFrame);
    }
    if(!videoBuffering && videoQueueCount>0 &&
       (videoFramePending || (videoPlaying && osGetTime()>=videoNextTick))){
        videoPublishBuffered();
        if(videoPlaying){
            u64 now=osGetTime();
            if(!videoFpsLastTick)videoFpsLastTick=now;
            videoFpsFrames++;
            if(now-videoFpsLastTick>=1000){videoFpsShown=(int)(((u64)videoFpsFrames*1000+(now-videoFpsLastTick)/2)/(now-videoFpsLastTick));videoFpsFrames=0;videoFpsLastTick=now;}
        }
        videoFramePending=false;
        /* Keep real-time deadlines; never restart a 50 ms timer
           after each costly JPEG decode. */
        videoNextTick=videoPlaybackOrigin+(u64)(videoFrame-videoPlaybackStartFrame+1)*50;
        if(videoFrame>=videoCounts[0]-1){bool wasPlaying=videoPlaying;videoPlaying=false;videoAudioStop();if(videoGalleryView)videoStop();else if(wasPlaying&&vp_values[VP_REPEAT]){
            int next=selected;
            if(vp_values[VP_REPEAT]==2){for(int k=1;k<=photoCount;k++){int i=(selected+k)%photoCount;if(photos[i].isVideo&&(slh_videoFromHome||hiddenAllowed(i))){next=i;break;}}}
            else if(vp_values[VP_REPEAT]==3){int n=0;for(int i=0;i<photoCount;i++)if(i!=selected&&photos[i].isVideo&&(slh_videoFromHome||hiddenAllowed(i))){if(rand()%++n==0)next=i;}}
            if(next==selected){videoSeekTo(0);videoPlaying=true;}else{selected=next;videoStart();if(videoPlayer)videoPlaying=true;else slh_leaveVideo();}
        }}
    }
    /* A single catch-up decision runs before decoding. Do not perform
       a second skip immediately after finishing an eye: that can
       discard frames before the queued stereo pair is published. */
}
