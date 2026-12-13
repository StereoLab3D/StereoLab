/* Top-screen photo/video preview and feather compositing.
 * Internal implementation: include from main.c in dependency order. */
/* One alpha field per edge mode.  A single texture eliminates overlapping
   horizontal/vertical strips and the diagonal seam at their intersections.
   Alpha is computed once per pixel and combined with MAX, not addition. */
static void initFeathers(void) {
    const int tw=512, th=256, radius=20;
    unsigned char *buf=linearAlloc(tw*th*4);
    if (!buf) return;
    featherSub.left=0; featherSub.right=400.0f/tw;
    featherSub.top=1; featherSub.bottom=1.0f-240.0f/th;
    featherSub.width=400; featherSub.height=240;
    for(int mode=0;mode<3;mode++) {
        memset(buf,0,tw*th*4);
        for(int y=0;y<240;y++) for(int x=0;x<400;x++) {
            int dx=x<399-x?x:399-x, dy=y<239-y?y:239-y;
            float d;
            if(mode==1) d=dx;
            else if(mode==2) d=dy;
            else {
                float ax=fmaxf(0.0f,radius-dx), ay=fmaxf(0.0f,radius-dy);
                d=radius-sqrtf(ax*ax+ay*ay);
                if(d<0) d=0;
            }
            float t=d<radius?(radius-d)/(float)radius:0.0f;
            t=t*t*(3.0f-2.0f*t);
            int a=(int)(255*t+0.5f);
            int morton=0;
            for(int bit=0;bit<3;bit++) {
                morton|=((x>>bit)&1)<<(2*bit);
                morton|=((y>>bit)&1)<<(2*bit+1);
            }
            int off=(((y/8)*(tw/8)+(x/8))*64+morton)*4;
            buf[off]=a; buf[off+1]=0; buf[off+2]=0; buf[off+3]=0;
        }
        if(C3D_TexInit(&featherTextures[mode],tw,th,GPU_RGBA8)) {
            C3D_TexUpload(&featherTextures[mode],buf);
            C3D_TexSetFilter(&featherTextures[mode],GPU_LINEAR,GPU_LINEAR);
            featherReady[mode]=true;
        }
    }
    linearFree(buf);
}

static void drawFeather(float zoom) {
    int mode=videoPlayer?vp_values[VP_EDGES]-1:featherMode;
    if(mode<0||mode>=3||!featherReady[mode]) return;
    float strength=zoom;
    if(strength<0) strength=0;
    if(strength>1) strength=1;
    if(strength<=0) return;
    C2D_Image im={&featherTextures[mode],&featherSub};
    C2D_ImageTint tint;
    C2D_PlainImageTint(&tint,C2D_Color32(0,0,0,(u8)(strength*255)),1.0f);
    C2D_DrawImageAt(im,0,0,0.75f,&tint,1,1);
}

unsigned cropDashTick=0;
/* Fill exposed screen-side margins with a horizontal color gradient.
   The visible image boundary is recomputed for each eye/convergence value. */
static void drawPreviewEdgeGradient(bool rightEye,float imageLeft,float imageRight) {
    if(!gradientBorders || selected<0 || selected>=photoCount || !gradientReady[selected])return;
    float mix=(float)borderTransitionFrames/30.0f;
    if(mix>1.0f)mix=1.0f;
    mix=mix*mix*(3.0f-2.0f*mix);
    int R=(int)(borderFromRGB[0]*(1-mix)+borderToRGB[0]*mix);
    int G=(int)(borderFromRGB[1]*(1-mix)+borderToRGB[1]*mix);
    int B=(int)(borderFromRGB[2]*(1-mix)+borderToRGB[2]*mix);
    float left=fmaxf(0.0f,fminf(400.0f,imageLeft));
    float right=fmaxf(0.0f,fminf(400.0f,imageRight));
    (void)rightEye;
    const int steps=32;
    for(int i=0;i<steps;i++) {
        float t=((float)i+0.5f)/steps;
        float light=0.44f+0.65f*t;
        int r=(int)fminf(255.0f,R*light+10.0f*t);
        int g=(int)fminf(255.0f,G*light+8.0f*t);
        int b=(int)fminf(255.0f,B*light+5.0f*t);
        if(left>0.0f)C2D_DrawRectSolid(left*i/steps,0,0.05f,left/steps+0.5f,240,C2D_Color32(r,g,b,255));
        if(right<400.0f)C2D_DrawRectSolid(right+(400.0f-right)*(steps-1-i)/steps,0,0.05f,
            (400.0f-right)/steps+0.5f,240,C2D_Color32(r,g,b,255));
    }
}
static void drawTop(bool rightEye) {
    if(editorOpen && slep_active){slep_draw(rightEye);return;}
    C2D_DrawRectSolid(0,0,0,400,240,inGallery?C2D_Color32(0,0,0,255):navy);
    if (!inGallery) {
        printText("STEREOLAB",20,20,0.85f,white);
        printText("PHOTO WORKSHOP",30,98,0.8f,cream);
        printText("PRESS A TO OPEN GALLERY",30,145,0.55f,white);
    } else if (!photoCount) {
        slstatic_draw(rightEye,"No photos found");
    } else if (!videoPlayer && (!cellCount || selected<0 || selected>=photoCount || !filterMatch(selected))) {
        slstatic_draw(rightEye,hiddenMode?"No hidden photos":"No photos match this filter");
    } else if (previewReady && (videoPlayer ? previewSelected==selected :
               (previewSelected==galleryPreviewRequest && ((!uploadPicker&&!touchQuickPreview) || previewSelected==selected) &&
               (editorOpen || uploadPicker || touchQuickPreview || !(previewPlaceholderMode==1 && !thumbnailPriorityMode && previewSelectionFrames<36 && !(slider3DActive && prefer3D && photos[selected].hasMpo)))))) {
        /* Draw the decoded photo using its current view stop. */
        C2D_DrawRectSolid(0,0,0,400,240,C2D_Color32(0,0,0,255));
        /* Base dimensions are at fit-height; scaling handles wide images. */
        float w=240.0f*previewAspect, h=240.0f;
        if (videoPlayer&&w>400.0f) { w=400.0f; h=w/previewAspect; }
        bool stereo = (prefer3D || editorOpen) && rightPreviewReady;
        C2D_Image im={((rightEye && stereo) != (stereo && !videoPlayer && editMirror)) ? &rightPreviewTex : &previewTex,&previewSub};
        float shift=(stereo && (slider3DActive || editorOpen)) ? (rightEye ? -stereoShift : stereoShift) : 0.0f;
        float verticalShift=(!videoPlayer && stereo && (slider3DActive || editorOpen)) ?
                            (rightEye ? rightVerticalOffset() : leftVerticalOffset()) : 0.0f;
        float zoomScale=slphoto_scale(previewAspect,viewZoom,videoPlayer);
        if(videoPlayer)zoomScale/=fminf(1.f,400.f/(240.f*previewAspect));
        float vw=400,vh=240;
        if(videoPlayer){float aspect=previewAspect;float cover;vp_box(aspect,vp_values[VP_ASPECT],&vw,&vh,&cover);
            if(vp_values[VP_ASPECT]){w=240*aspect*cover;h=240*cover;}
            if(vp_values[VP_CROP]&&fabsf(shift)>0){float extra=1.f+2*fabsf(shift)/w;w*=extra;h*=extra;}
        }
        float zw=w*zoomScale, zh=h*zoomScale;
        float zx=(400.0f-zw)*0.5f, zy=(240.0f-zh)*0.5f;
        /* Background margins follow per-eye convergence; no vertical bands. */
        if(!videoPlayer)drawPreviewEdgeGradient(rightEye,zx+shift,zx+shift+zw);
        if (editorOpen) {
            /* Crop slider: 0..10 steps, 3% scale per step. */
            float cropScale=1.0f/fmaxf(0.10f,1.0f-editCrop*0.0001f);
            zw*=cropScale; zh*=cropScale;
            zx=(400.0f-zw)*0.5f;
            zy=(240.0f-zh)*0.5f;
            /* Each physical eye keeps its own normal image; the other eye
               is an optional colored alignment reference, not a replacement. */
            float drawX=zx+shift+editorCropPanX;
            float drawY=zy+verticalShift+editorCropPanY;
            C2D_DrawImageAt(im,drawX,drawY,0.5f,NULL,zw/PREVIEW_W,zh/PREVIEW_H);
            if(stereoGhostOverlay && stereo && slider3DActive && !editorBeforeAfter) {
                C2D_Image other={rightEye?&previewTex:&rightPreviewTex,&previewSub};
                C2D_ImageTint ghostTint;
                C2D_PlainImageTint(&ghostTint,rightEye?
                    C2D_Color32(0,240,255,175):C2D_Color32(255,40,55,175),1.0f);
                float otherShift=rightEye?stereoShift:-stereoShift;
                float otherY=rightEye?leftVerticalOffset():rightVerticalOffset();
                C2D_DrawImageAt(other,zx+otherShift+editorCropPanX,
                    zy+otherY+editorCropPanY,0.7f,&ghostTint,
                    zw/PREVIEW_W,zh/PREVIEW_H);
            }
            drawFeather(viewZoom);
            if(stereoAlignmentGuide) {
                /* Non-destructive viewfinder reference; identical in both eyes. */
                const u32 gridColor=C2D_Color32(240,245,255,105);
                const u32 centerColor=C2D_Color32(255,208,96,210);
                for(int gx=50;gx<400;gx+=50) C2D_DrawRectSolid((float)gx,0,0.96f,1,240,gridColor);
                for(int gy=40;gy<240;gy+=40) C2D_DrawRectSolid(0,(float)gy,0.96f,400,1,gridColor);
                C2D_DrawRectSolid(199,0,0.97f,2,240,centerColor);
                C2D_DrawRectSolid(0,119,0.97f,400,2,centerColor);
            }
            /* The white outline is the exact exported screen rectangle.
               In 2D the left eye retains its stereo framing for inspection. */
            SLEditFrame frame=sledit_frame(zw,zh,editorCropPanX,editorCropPanY,
                stereo?stereoShift:0.f,stereo?leftVerticalOffset():0.f,
                stereo?rightVerticalOffset():0.f,exportCropMode,
                stereo&&editorCropVerticalAlignment);
            float gx0=frame.x0,gx1=frame.x1,gy0=frame.y0,gy1=frame.y1;
            if(gx1>gx0+4 && gy1>gy0+4) {
                float phase=(float)(cropDashTick/5%24);
                u32 guide=C2D_Color32(255,255,255,230);
                for(float k=-phase;k<gx1-gx0;k+=24) {
                    float a=fmaxf(gx0,gx0+k),b=fminf(gx1,gx0+k+12);
                    if(b>a) {
                        C2D_DrawRectSolid(a,gy0,0.90f,b-a,2,guide);
                        C2D_DrawRectSolid(a,gy1-2,0.90f,b-a,2,guide);
                    }
                }
                for(float k=-phase;k<gy1-gy0;k+=24) {
                    float a=fmaxf(gy0,gy0+k),b=fminf(gy1,gy0+k+12);
                    if(b>a) {
                        C2D_DrawRectSolid(gx0,a,0.90f,2,b-a,guide);
                        C2D_DrawRectSolid(gx1-2,a,0.90f,2,b-a,guide);
                    }
                }
                /* Amber marks the current eye's actual source edge. White
                   marks the export rectangle, even with the slider off. */
                float eyeLeft=drawX,eyeRight=drawX+zw;
                {
                    u32 cut=C2D_Color32(255,205,95,235);
                    for(int side=0;side<2;side++) {
                        float x=side?eyeRight-1:eyeLeft;
                        if(x<0||x>398||fabsf(x-(side?gx1-1:gx0))<.5f)continue;
                        for(float y=gy0-phase;y<gy1;y+=24) {
                            float a=fmaxf(gy0,y),b=fminf(gy1,y+12);
                            if(b>a)C2D_DrawRectSolid(x,a,0.94f,2,b-a,cut);
                        }
                    }
                }
            }

        } else {
            if(!videoPlayer&&editCrop>0){float cs=1.0f/fmaxf(.10f,1-editCrop*.0001f);zw*=cs;zh*=cs;zx=(400-zw)*.5f;zy=(240-zh)*.5f;}
            C2D_DrawImageAt(im,zx+shift+(videoPlayer?0:editorCropPanX),zy+verticalShift+(videoPlayer?0:editorCropPanY),0.5f,NULL,zw/PREVIEW_W,zh/PREVIEW_H);
            if(videoPlayer&&vp_values[VP_ASPECT]){
                float lx=(400-vw)*.5f,ty=(240-vh)*.5f;u32 black=C2D_Color32(0,0,0,255);
                if(lx>0){C2D_DrawRectSolid(0,0,.70f,lx,240,black);C2D_DrawRectSolid(400-lx,0,.70f,lx,240,black);}
                if(ty>0){C2D_DrawRectSolid(0,0,.70f,400,ty,black);C2D_DrawRectSolid(0,240-ty,.70f,400,ty,black);}
            }
            drawFeather(viewZoom);
            if(rightEye && stereo && slider3DActive)
                drawRevealGhost(zx,zy,zw,zh,shift);
        }
    } else if(!videoPlayer && !thumbnailPriorityMode && (uploadPicker || touchQuickPreview || (previewPlaceholderMode==1 && previewSelectionFrames>=12+(selected%25))) && selectedCell>=0 && selectedCell<cellCount &&
               galleryCells[selectedCell]==selected && previewSelected==selected && previewAspectKnown && (previewJob.active||previewReady) &&
               findThumb(selectedCell)>=0 &&
               thumbReady[findThumb(selectedCell)]) {
        /* Touch gets an immediate placeholder; preserve the existing D-pad setting. */
        int slot=findThumb(selectedCell);
        float aspect=previewAspect;
        float scale=slphoto_scale(aspect,slphoto_default_zoom(aspect,false),false);
        float w=240.0f*aspect*scale,h=240.0f*scale;
        float x=(400.0f-w)*0.5f,y=(240.0f-h)*0.5f;
        C2D_DrawRectSolid(0,0,0,400,240,C2D_Color32(0,0,0,255));
        drawPreviewEdgeGradient(rightEye,x,x+w);
        C2D_Image thumb={ga_texture(slot),&thumbSubs[slot]};
        C2D_DrawImageAt(thumb,x,y,0.5f,NULL,w/64.0f,h/64.0f);
    } else if(!videoPlayer && !uploadPicker && heldLeftReady && !(previewAttempted&&!previewJob.active&&!previewReady&&previewSelected==galleryPreviewRequest)) {
        /* Retain previous full-resolution preview if the new thumbnail is not ready. */
        C2D_DrawRectSolid(0,0,0,400,240,C2D_Color32(0,0,0,255));
        float w=240.0f*heldAspect,h=240.0f;
        if(w>400.0f){w=400.0f;h=w/heldAspect;}
        bool stereo=heldRightReady && slider3DActive;
        C2D_Image oldImage={rightEye && stereo?&heldRightTex:&heldLeftTex,&previewSub};
        float shift=stereo?(rightEye?-heldShift:heldShift):0.0f;
        float x=(400.0f-w)*0.5f+shift,y=(240.0f-h)*0.5f;
        drawPreviewEdgeGradient(rightEye,x,x+w);
        C2D_DrawImageAt(oldImage,x,y,0.5f,NULL,w/PREVIEW_W,h/PREVIEW_H);
    } else {
        /* The loading phase is not a decoder failure. Only show the persistent
           unavailable state after an attempted preview has actually ended. */
        if(previewAttempted&&!previewJob.active&&!previewReady&&(videoPlayer||previewSelected==galleryPreviewRequest))slstatic_draw(rightEye,(videoPlayer||(selected>=0&&selected<photoCount&&photos[selected].isVideo))?"Video preview unavailable":"Photo preview unavailable");
        else if(uploadPicker)printText("LOADING PHOTO...",40,108,.48f,white);
    }
}


