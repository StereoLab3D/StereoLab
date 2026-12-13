#pragma once
/* Export confirmation: render a small, opaque preview from the edited eye
 * caches. The checkerboard is UI only; black canvas pixels are baked output.
 * Rebuilt only when opening or switching format, not every frame. */
#define SLEP_TEX_SIZE 256
static bool slep_active,slep_camera,slep_native,slep_hasCamera,slep_stereo,slep_pair,slep_rightOnly,slep_right;
static bool slep_ready[2];
static C3D_Tex slep_tex[2];
static Tex3DS_SubTexture slep_sub;
static float slep_aspect;

static void slep_release(void){
    for(int i=0;i<2;i++)if(slep_ready[i]){C3D_TexDelete(&slep_tex[i]);slep_ready[i]=false;}
}
static void slep_close(void){slep_release();slep_active=false;}
static size_t slep_offset(unsigned x,unsigned y,unsigned width){
    unsigned m=0;
    for(unsigned bit=0;bit<3;bit++)m|=((x>>bit)&1)<<(2*bit)|((y>>bit)&1)<<(2*bit+1);
    return (((size_t)(y/8)*(width/8)+x/8)*64+m)*4;
}
static void slep_build(void){
    slep_release();
    slep_pair=false;slep_rightOnly=false;
    if(!slep_native&&!slep_hasCamera)return;
    int unusedW,unusedH;float iw,ih;
    getExportGeometry(&unusedW,&unusedH,&iw,&ih);
    float shift=slep_stereo?stereoShift:0.f;
    float ly=slep_stereo?leftVerticalOffset():0.f,ry=slep_stereo?rightVerticalOffset():0.f;
    SLEditFrame f=sledit_frame(iw,ih,editorCropPanX,editorCropPanY,shift,ly,ry,exportCropMode,slep_stereo&&editorCropVerticalAlignment);
    float fw=f.x1-f.x0,fh=f.y1-f.y0;
    if(fw<1||fh<1)return;
    slep_aspect=slep_camera?4.f/3.f:fw/fh;
    /* Work in square texture coordinates but fit the camera canvas using
       its true logical aspect. The texture is drawn at the output aspect. */
    float cw=slep_aspect,ch=1.f,fitW,fitH;
    sledit_canvasFit(cw,ch,fw/fh,&fitW,&fitH);
    unsigned char *pixels=linearAlloc(SLEP_TEX_SIZE*SLEP_TEX_SIZE*4);
    if(!pixels)return;
    slep_pair=slep_camera||(slep_stereo&&(exportMpo||(exportJpegPair&&exportJpegMode==2)));
    slep_rightOnly=!slep_pair&&slep_stereo&&exportJpegPair&&exportJpegMode==1;
    for(int eye=0;eye<2;eye++){
        if(!slep_pair && (eye!=(slep_rightOnly?1:0)))continue;
        const unsigned char *src=((eye!=0)!=(slep_stereo&&editMirror))?exportRight:exportLeft;
        if(!src)continue;
        float ex=eye?-shift:shift,ey=eye?ry:ly;
        for(unsigned y=0;y<SLEP_TEX_SIZE;y++)for(unsigned x=0;x<SLEP_TEX_SIZE;x++){
            float nx=sledit_canvasCoordinate((x+.5f)*cw/SLEP_TEX_SIZE,cw,fitW,slep_camera);
            float ny=sledit_canvasCoordinate((y+.5f)*ch/SLEP_TEX_SIZE,ch,fitH,slep_camera);
            float sx=f.x0+nx*fw,sy=f.y0+ny*fh;
            float px=sx-ex-editorCropPanX,py=sy-ey-editorCropPanY;
            unsigned char *dst=pixels+slep_offset(x,y,SLEP_TEX_SIZE);
            dst[0]=255;dst[1]=dst[2]=dst[3]=0;
            if((slep_camera&&(nx<0||nx>=1||ny<0||ny>=1))||
               sledit_outside(px,200.f,iw,exportCropMode)||sledit_outside(py,120.f,ih,exportCropMode))continue;
            int u=clampStep((int)(((px-200.f)/iw+.5f)*PREVIEW_W),0,PREVIEW_W-1);
            int v=clampStep((int)(((py-120.f)/ih+.5f)*PREVIEW_H),0,PREVIEW_H-1);
            const unsigned char *rgb=src+slep_offset(u,v,PREVIEW_W);
            float feather=viewZoom>.001f?(exportFeatherCrop&&!slep_camera&&exportCropMode==SL_CROP_FLUSH?
                featherOpacityBounds(sx-f.x0,sy-f.y0,fw,fh):featherOpacityAt(sx,sy)):0.f;
            for(int k=1;k<4;k++)dst[k]=(unsigned char)(rgb[k]*(1.f-feather)+.5f);
        }
        if(C3D_TexInit(&slep_tex[eye],SLEP_TEX_SIZE,SLEP_TEX_SIZE,GPU_RGBA8)){
            C3D_TexUpload(&slep_tex[eye],pixels);
            C3D_TexSetFilter(&slep_tex[eye],GPU_LINEAR,GPU_LINEAR);slep_ready[eye]=true;
        }
    }
    linearFree(pixels);
    slep_sub.width=SLEP_TEX_SIZE;slep_sub.height=SLEP_TEX_SIZE;
    slep_sub.left=0;slep_sub.right=1;slep_sub.top=1;slep_sub.bottom=0;
}
static void slep_open(void){
    slep_active=true;slep_right=false;
    slep_stereo=rightPreviewReady&&baseRight;
    slep_native=(exportJpegPair&&exportJpegMode!=3&&(exportJpegMode!=1||slep_stereo))||(exportMpo&&slep_stereo);
    slep_hasCamera=exportCameraMpo&&slep_stereo;
    slep_camera=slep_hasCamera&&!slep_native;
    slep_build();
}
/* A right-eye decode may finish while the confirmation is open. Match the
 * exporter's current stereo eligibility before displaying or confirming. */
static void slep_sync(void){
    if(slep_active && slep_stereo!=(rightPreviewReady&&baseRight)){
        bool wasCamera=slep_camera;slep_open();
        if(wasCamera&&slep_hasCamera&&!slep_camera){slep_camera=true;slep_build();}
    }
}
static void slep_input(u32 down){
    if(slep_native&&slep_hasCamera&&(down&(KEY_L|KEY_R))){slep_camera=!slep_camera;slep_build();}
    if(down&KEY_X)slep_right=!slep_right;
}
static void slep_draw(bool rightEye){
    C2D_DrawRectSolid(0,0,0,400,240,C2D_Color32(166,166,166,255));
    /* Large checker cells keep draw calls low on O3DS. */
    for(int y=24;y<216;y+=16)for(int x=(y/16%2)*16;x<400;x+=32)
        C2D_DrawRectSolid(x,y,.02f,16,fminf(16,216-y),C2D_Color32(204,204,204,255));
    C2D_DrawRectSolid(0,0,.1f,400,24,C2D_Color32(28,33,43,255));
    C2D_DrawRectSolid(0,216,.1f,400,24,C2D_Color32(28,33,43,255));
    int eye=slep_pair?(slider3DActive?rightEye:slep_right):slep_rightOnly;
    const char *title=slep_camera?"3DS MPO - 640 x 480":(exportMpo&&slep_stereo?(exportJpegPair&&exportJpegMode!=3?"STANDARD MPO / JPEG":"STANDARD MPO"):"JPEG EXPORT");
    if(!slep_native&&!slep_hasCamera)title="NO VALID EXPORT FORMAT";
    printCentered(title,200,6,.9f,.46f,white);
    if(slep_ready[eye]){
        float w,h;sledit_canvasFit(384,184,slep_aspect,&w,&h);
        float x=(400-w)*.5f,y=24+(192-h)*.5f;
        C2D_Image im={&slep_tex[eye],&slep_sub};
        C2D_DrawRectSolid(x-1,y-1,.15f,w+2,h+2,C2D_Color32(55,55,55,255));
        C2D_DrawImageAt(im,x,y,.3f,NULL,w/SLEP_TEX_SIZE,h/SLEP_TEX_SIZE);
    }else printCentered("Preview unavailable",200,111,.9f,.5f,C2D_Color32(20,20,20,255));
    char info[100];const char *mode=exportCropMode==SL_CROP_FLUSH?"Flush":exportCropMode==SL_CROP_SMEAR?"Smear":"Black Bars";
    snprintf(info,sizeof(info),"%s | %s%s%s",mode,slep_pair&&slider3DActive?"Stereo":eye?"Right eye":"Left eye",slep_native&&slep_hasCamera?" | L/R: format":"",slep_pair&&!slider3DActive?" | X: eye":"");
    printCentered(info,200,222,.9f,.35f,white);
}
