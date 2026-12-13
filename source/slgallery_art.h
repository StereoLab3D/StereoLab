/* Gallery artwork, date cells, heart, popup primitives and footer.
 * Internal implementation: include from main.c in dependency order. */
/* v1.4.9 gallery art: original 320x240 pixel assets, no smoothing. */
static C3D_Tex uiTex[22];
static Tex3DS_SubTexture uiSub[22];
static bool uiReady[22]={false};
static bool loadUiSheet(int index,const char *path) {
    FILE *f=slstorage_openUi(path); if(!f)return false;
    unsigned char *raw=malloc(320*240*4);
    unsigned char *gpu=linearAlloc(512*256*4);
    if(!raw || !gpu) {if(raw)free(raw);if(gpu)linearFree(gpu);fclose(f);return false;}
    bool ok=fread(raw,1,320*240*4,f)==320*240*4;
    fclose(f);
    if(ok) {
        memset(gpu,0,512*256*4);
        for(unsigned y=0;y<240;y++)for(unsigned x=0;x<320;x++) {
            unsigned m=0;
            for(unsigned b=0;b<3;b++)m|=((x>>b)&1)<<(2*b),m|=((y>>b)&1)<<(2*b+1);
            unsigned off=(((y/8)*64+(x/8))*64+m)*4;
            unsigned char *p=raw+(y*320+x)*4;
            gpu[off]=p[3];gpu[off+1]=p[2];gpu[off+2]=p[1];gpu[off+3]=p[0];
        }
        ok=C3D_TexInit(&uiTex[index],512,256,GPU_RGBA8);
        if(ok) {
            C3D_TexUpload(&uiTex[index],gpu);
            C3D_TexSetFilter(&uiTex[index],GPU_NEAREST,GPU_NEAREST);
            uiSub[index]=(Tex3DS_SubTexture){320,240,0.0f,1.0f,320.0f/512.0f,1.0f-240.0f/256.0f};
            uiReady[index]=true;
        }
    }
    free(raw);linearFree(gpu);return ok;
}
static void drawUiCrop(int index,int sx,int sy,int w,int h,float dx,float dy,float z) {
    if(!uiReady[index])return;
    Tex3DS_SubTexture sub={(u16)w,(u16)h,
        (float)sx/512.0f,1.0f-(float)sy/256.0f,
        (float)(sx+w)/512.0f,1.0f-(float)(sy+h)/256.0f};
    C2D_Image im={&uiTex[index],&sub};
    C2D_DrawImageAt(im,dx,dy,z,NULL,1,1);
}


/* Favorite heart: sprite origin is top-left. The docked heart is rotated 180 degrees. */
static bool heartAllowed(void){return !uploadPicker && inGallery && !editorOpen && !popup && !filterOpen && !settings && !galleryKinetic && !galleryTapSnap && !galleryTouchCandidate && !draggingScroll && fabsf(galleryRowsVelocity)<0.015f;}
static void heartStep(void){
    if(heartDragging){if(heartBlipFrames>0)heartBlipFrames--;return;}
    if(heartFalling){
        heartVY+=0.65f;heartVX*=0.993f;heartX+=heartVX;heartY+=heartVY;
        heartAngle+=heartAngularV;heartAngularV*=0.99f;
        if(heartY>275 || heartX< -85 || heartX>385){
            heartFalling=false;heartRespawning=true;heartRespawnFrames=0;
            heartX=299;heartY=284;heartVX=0;heartVY=-8.0f;
            heartAngle=3.14159265f;heartAngularV=0;
        }
    }else if(heartRespawning){
        /* Bounce upward into the dock, with two progressively smaller rebounds. */
        heartVY+=(240.0f-heartY)*0.20f;
        heartVY*=0.72f;heartY+=heartVY;
        heartAngle=3.14159265f;heartAngularV=0; /* no rotation during respawn */
        heartRespawnFrames++;
        if(heartRespawnFrames>65 || (heartRespawnFrames>20 && fabsf(heartY-241)<0.4f && fabsf(heartVY)<0.3f)){
            heartRespawning=false;heartY=241;heartX=299;heartVY=0;heartAngle=3.14159265f;heartAngularV=0;
        }
    }
    if(heartBlipFrames>0)heartBlipFrames--;
}
static int heartHitPhoto(int tx,int ty){
    if(tx<10||tx>=310||ty<28||ty>=185)return -1;
    int c=cols[density],r=rows[density];
    float cw=300.0f/c,ch=156.0f/r;
    int firstRow=(int)floorf(galleryRowsPos);
    float frac=galleryRowsPos-firstRow;
    for(int i=0;i<c*(r+2);i++){
        int cell=firstRow*c+i;
        if(cell<0||cell>=cellCount)continue;
        int pi=galleryCells[cell];if(pi<0)continue;
        int col=i%c,row=i/c;
        float x=11+col*cw,y=28+(row-frac)*ch;if(density==2)y=roundf(y)+3;
        if(density==1)y=roundf(y)+2;
        if(tx>=x && tx<x+(density==1?73:cw-(density==2?3:4)) && ty>=y && ty<y+(density==1?50:ch-4))return pi;
    }
    return -1;
}
/* Hidden sprites in the 320x240 favorites atlas (ROMFS ui/favorites-atlas.rgba):
 * docked eye (0,65,39,35), dragging eye (40,65,39,35),
 * hidden thumbnail marker (80,110,9,9), filter off (0,110,23,21),
 * filter on (25,110,23,21). */
static void drawFavoriteHeart(void){
    if(uploadPicker || !uiReady[15] || !inGallery || settings || editorOpen || popup || filterOpen)return;
    int artY=hiddenMode?65:0,ax=hiddenMode?0:40,bx=hiddenMode?40:80;
    Tex3DS_SubTexture a={39,35,ax/512.f,1.0f-artY/256.f,(ax+39)/512.f,1.0f-(artY+35)/256.f};
    Tex3DS_SubTexture b={39,35,bx/512.f,1.0f-artY/256.f,(bx+39)/512.f,1.0f-(artY+35)/256.f};
    C2D_Image tab={&uiTex[15],&a},big={&uiTex[15],&b};
    float blend=heartDragging?fminf(1.0f,heartAge/(heartSlowStart?36.0f:18.0f)):0.0f;
    if(heartDragging){
        C2D_ImageTint tint;
        if(blend<1.0f){C2D_PlainImageTint(&tint,C2D_Color32(255,255,255,(u8)((1-blend)*255)),0);
            C2D_DrawImageAtRotated(tab,heartX,heartY,0.9992f,heartAngle,&tint,1,1);}
        if(blend>0.0f){C2D_PlainImageTint(&tint,C2D_Color32(255,255,255,(u8)(blend*255)),0);
            C2D_DrawImageAtRotated(big,heartX,heartY,0.9993f,heartAngle,&tint,1,1);}
    }else if(!heartFalling && !heartRespawning){
        /* Use the same sprite renderer as the moving heart. Explicitly place the
           docked inverted pink heart above the bottom edge (not at y=241). */
        /* Docked gray sprite is atlas x=40..78, y=0..34.
           A 180-degree turn puts its visible 39x35 bounds at
           x=243..282, y=191..226, entirely within the touchscreen. */
        C2D_DrawImageAtRotated(tab,299.5f,240.5f,0.9999f,3.14159265f,NULL,1,1);
    }else{
        if(heartRespawning)C2D_DrawImageAtRotated(tab,roundf(heartX),roundf(heartY),0.9992f,3.14159265f,NULL,1,1);
        else C2D_DrawImageAtRotated(big,heartX,heartY,0.9992f,heartAngle,NULL,1,1);
    }
    if(heartBlipFrames>0 && !hiddenMode)drawUiCrop(15,120,0,51,52,heartBlipX-25,heartBlipY-26,0.9995f);
}

/* Popup atlas v1.5.5.9: source art is preserved pixel-for-pixel. */
enum { SP_POPUP_TOP_LEFT, SP_POP_RIGHT_PILL, SP_POP_CENTER_PILL, SP_POP_LEFT_PILL, SP_POP_CENTER_PILL_RED, SP_POP_RIGHT_PILL_RED, SP_POP_LEFT_PILL_RED, SP_POPUP_RIGHT, SP_POPUP_CENTER, SP_POPUP_LEFT, SP_POPUP_BOTTOM, SP_POPUP_BOTTOM_RIGHT, SP_POPUP_BOTTOM_LEFT, SP_POPUP_TOP_RIGHT_RED, SP_POPUP_TOP_RIGHT, SP_POPUP_TOP_RED, SP_POPUP_TOP, SP_POPUP_TOP_LEFT_RED };
typedef struct {int x,y,w,h;} PopupTile;
static const PopupTile popupTiles[]={
/* popup-top-left */ {2,2,14,23},
/* pop-right-pill */ {33,2,14,25},
/* pop-center-pill */ {64,2,14,25},
/* pop-left-pill */ {95,2,14,25},
/* pop-center-pill-red */ {126,2,14,25},
/* pop-right-pill-red */ {157,2,14,25},
/* pop-left-pill-red */ {188,2,14,25},
/* popup-right */ {219,2,14,12},
/* popup-center */ {250,2,14,12},
/* popup-left */ {281,2,14,12},
/* popup-bottom */ {2,34,14,8},
/* popup-bottom-right */ {33,34,14,8},
/* popup-bottom-left */ {64,34,14,8},
/* popup-top-right-red */ {95,34,14,23},
/* popup-top-right */ {126,34,14,23},
/* popup-top-red */ {157,34,14,23},
/* popup-top */ {188,34,14,23},
/* popup-top-left-red */ {219,34,14,23},
};
static void drawPopupTile(int tile,float x,float y,float w,float h,float z) {
    if(!uiReady[6] || tile<0 || tile>=(int)(sizeof(popupTiles)/sizeof(popupTiles[0])))return;
    PopupTile r=popupTiles[tile];
    Tex3DS_SubTexture sub={(u16)r.w,(u16)r.h,
        (float)r.x/512.0f,1.0f-(float)r.y/256.0f,
        (float)(r.x+r.w)/512.0f,1.0f-(float)(r.y+r.h)/256.0f};
    C2D_Image im={&uiTex[6],&sub};
    C2D_DrawImageAt(im,x,y,z,NULL,w/r.w,h/r.h);
}
static void drawPopupNineSlice(float x,float y,float w,float h,bool red,float z) {
    /* All horizontal sections retain their original 14px end caps. */
    if(w<42 || h<56)return;
    int tl=red?SP_POPUP_TOP_LEFT_RED:SP_POPUP_TOP_LEFT;
    int tc=red?SP_POPUP_TOP_RED:SP_POPUP_TOP;
    int tr=red?SP_POPUP_TOP_RIGHT_RED:SP_POPUP_TOP_RIGHT;
    drawPopupTile(tl,x,y,14,23,z);
    drawPopupTile(tc,x+14,y,w-28,23,z);
    drawPopupTile(tr,x+w-14,y,14,23,z);
    if(red) {
        drawPopupTile(SP_POP_LEFT_PILL_RED,x,y+23,14,25,z);
        drawPopupTile(SP_POP_CENTER_PILL_RED,x+14,y+23,w-28,25,z);
        drawPopupTile(SP_POP_RIGHT_PILL_RED,x+w-14,y+23,14,25,z);
    } else {
        /* Original 150px popup: 14 + 94 + 14 + 14 + 14. */
        float pillW=w-56;
        drawPopupTile(SP_POP_LEFT_PILL,x,y+23,14,25,z);
        drawPopupTile(SP_POP_CENTER_PILL,x+14,y+23,pillW,25,z);
        drawPopupTile(SP_POP_RIGHT_PILL,x+w-42,y+23,14,25,z);
        drawPopupTile(SP_POPUP_CENTER,x+w-28,y+23,14,25,z);
        drawPopupTile(SP_POPUP_RIGHT,x+w-14,y+23,14,25,z);
    }
    float midH=h-56;
    drawPopupTile(SP_POPUP_LEFT,x,y+48,14,midH,z);
    drawPopupTile(SP_POPUP_CENTER,x+14,y+48,w-28,midH,z);
    drawPopupTile(SP_POPUP_RIGHT,x+w-14,y+48,14,midH,z);
    drawPopupTile(SP_POPUP_BOTTOM_LEFT,x,y+h-8,14,8,z);
    drawPopupTile(SP_POPUP_BOTTOM,x+14,y+h-8,w-28,8,z);
    drawPopupTile(SP_POPUP_BOTTOM_RIGHT,x+w-14,y+h-8,14,8,z);
}

/* Filter variant has a continuous beige area, no pillbox. */
static void drawFilterWindow(float x,float y,float w,float h,float z){
    if(w<42||h<56)return;
    drawPopupTile(SP_POPUP_TOP_LEFT,x,y,14,23,z);
    drawPopupTile(SP_POPUP_TOP,x+14,y,w-28,23,z);
    drawPopupTile(SP_POPUP_TOP_RIGHT,x+w-14,y,14,23,z);
    drawPopupTile(SP_POPUP_LEFT,x,y+23,14,h-31,z);
    drawPopupTile(SP_POPUP_CENTER,x+14,y+23,w-28,h-31,z);
    drawPopupTile(SP_POPUP_RIGHT,x+w-14,y+23,14,h-31,z);
    drawPopupTile(SP_POPUP_BOTTOM_LEFT,x,y+h-8,14,8,z);
    drawPopupTile(SP_POPUP_BOTTOM,x+14,y+h-8,w-28,8,z);
    drawPopupTile(SP_POPUP_BOTTOM_RIGHT,x+w-14,y+h-8,14,8,z);
}

static void drawInfoPill(float x,float y,float w,float z){
    drawPopupTile(SP_POP_LEFT_PILL,x,y,14,25,z);
    drawPopupTile(SP_POP_CENTER_PILL,x+14,y,w-28,25,z);
    drawPopupTile(SP_POP_RIGHT_PILL,x+w-14,y,14,25,z);
}
static C3D_Tex dateTex[7];
static bool dateTexReady[7]={0};
static const int dateWidths[7]={72,11,132,85,98,28,141};
static const int dateHeights[7]={212,92,21,24,78,130,83};
static const int dateTexWidths[7]={128,16,256,128,128,32,256};
static const int dateTexHeights[7]={256,128,32,32,128,256,128};
static void drawDateSprite(int id,int sx,int sy,int w,int h,float x,float y,float z,float scale);
/* 0=cerulean, 1..13 selectable colors, 14=UNKNOWN special. */
#define ALBUM_COLOR_COUNT 15
static C3D_Tex albumColorTex[ALBUM_COLOR_COUNT];
static bool albumColorReady[ALBUM_COLOR_COUNT]={false};
static const char *albumColorNames[ALBUM_COLOR_COUNT]={"cerulean","orange","brown","black","gray","yellow","lime","green","teal","blue","violet","purple","pink","red","extra"};
static void loadAlbumColor(int id){
    char path[160];snprintf(path,sizeof(path),"sdmc:/3ds/StereoLab/ui/album-%s.rgba",albumColorNames[id]);
    FILE*f=slstorage_openUi(path);if(!f)return;
    const int w=98,h=78,tw=128,th=128;
    unsigned char*raw=malloc(w*h*4),*gpu=linearAlloc(tw*th*4);
    if(!raw||!gpu){if(raw)free(raw);if(gpu)linearFree(gpu);fclose(f);return;}
    bool ok=fread(raw,1,w*h*4,f)==(size_t)(w*h*4);fclose(f);
    if(ok){memset(gpu,0,tw*th*4);
        for(int y=0;y<h;y++)for(int x=0;x<w;x++){
            unsigned m=0;for(unsigned b=0;b<3;b++){m|=((x>>b)&1)<<(2*b);m|=((y>>b)&1)<<(2*b+1);}
            unsigned off=(((y/8)*(tw/8)+(x/8))*64+m)*4;
            unsigned char*p=raw+(y*w+x)*4;
            gpu[off]=p[3];gpu[off+1]=p[2];gpu[off+2]=p[1];gpu[off+3]=p[0];
        }
        ok=C3D_TexInit(&albumColorTex[id],tw,th,GPU_RGBA8);
        if(ok){C3D_TexUpload(&albumColorTex[id],gpu);C3D_TexSetFilter(&albumColorTex[id],GPU_NEAREST,GPU_NEAREST);albumColorReady[id]=true;}
    }
    free(raw);linearFree(gpu);
}
static void drawAlbumColor(int id,float x,float y,float w,float h){
    if(id<0||id>=ALBUM_COLOR_COUNT||!albumColorReady[id])return;
    Tex3DS_SubTexture sub={98,78,0,1,98.0f/128,1-78.0f/128};
    C2D_Image im={&albumColorTex[id],&sub};
    C2D_DrawImageAt(im,x,y,0.10f,NULL,w/98.0f,h/78.0f);
}
static int albumColorForCell(int cell){(void)cell;return 0;}

/* v1.4.188: fixed calendar artwork, never a photo-derived tint. */
static void drawDateFrameTint(int cell,float x,float y,float w,float h){
    int color=albumColorForCell(cell);
    if(albumColorReady[color]){
        if(w>=98.0f && h>=76.0f)drawAlbumColor(color,floorf(x+0.5f),floorf(y+2.5f),98,78);
        else drawAlbumColor(color,x,y+2,w,h);
    }else if(dateTexReady[4]){
        if(w>=98.0f && h>=76.0f)drawDateSprite(4,0,0,98,78,floorf(x+0.5f),floorf(y+2.5f),0.10f,1.0f);
        else {Tex3DS_SubTexture sub={98,78,0,1,98.0f/128,1-78.0f/128};C2D_Image im={&dateTex[4],&sub};C2D_DrawImageAt(im,x,y+2,0.10f,NULL,w/98,h/78);}
    }else C2D_DrawRectSolid(x,y,0.10f,w,h,navy);
}
/* v1.4.187: native-resolution date-card atlas textures. */
static bool loadDateAtlas(int id,const char *path){
    FILE *f=slstorage_openUi(path);if(!f)return false;
    int w=dateWidths[id],h=dateHeights[id],tw=dateTexWidths[id],th=dateTexHeights[id];
    unsigned char *raw=malloc(w*h*4),*gpu=linearAlloc(tw*th*4);
    if(!raw||!gpu){if(raw)free(raw);if(gpu)linearFree(gpu);fclose(f);return false;}
    bool ok=fread(raw,1,w*h*4,f)==(size_t)(w*h*4);fclose(f);
    if(ok){
        memset(gpu,0,tw*th*4);
        for(int y=0;y<h;y++)for(int x=0;x<w;x++){
            unsigned m=0;
            for(unsigned b=0;b<3;b++){m|=((x>>b)&1)<<(2*b);m|=((y>>b)&1)<<(2*b+1);}
            unsigned off=(((y/8)*(tw/8)+(x/8))*64+m)*4;
            unsigned char *p=raw+(y*w+x)*4;
            gpu[off]=p[3];gpu[off+1]=p[2];gpu[off+2]=p[1];gpu[off+3]=p[0];
        }
        ok=C3D_TexInit(&dateTex[id],tw,th,GPU_RGBA8);
        if(ok){C3D_TexUpload(&dateTex[id],gpu);C3D_TexSetFilter(&dateTex[id],GPU_NEAREST,GPU_NEAREST);dateTexReady[id]=true;}
    }
    free(raw);linearFree(gpu);return ok;
}
static void drawDateSprite(int id,int sx,int sy,int w,int h,float x,float y,float z,float scale){
    if(!dateTexReady[id]||w<=0||h<=0)return;
    float tw=(float)dateTexWidths[id],th=(float)dateTexHeights[id];
    Tex3DS_SubTexture sub={(u16)w,(u16)h,sx/tw,1.0f-sy/th,(sx+w)/tw,1.0f-(sy+h)/th};
    C2D_Image im={&dateTex[id],&sub};C2D_DrawImageAt(im,x,y,z,NULL,scale,scale);
}
static void drawDateNumber(int id,int value,float right,float y,float z,float scale){
    char str[16];snprintf(str,sizeof(str),"%d",value);
    int n=(int)strlen(str);
    static const int bigX[10]={51,2,15,33,51,9,27,47,12,32};
    static const int bigY[10]={184,132,132,132,132,158,158,158,184,184};
    static const int bigW[10]={20,12,18,18,19,17,18,18,19,18};
    float total=0;
    for(int i=0;i<n;i++){int d=str[i]-'0';total+=(id==0?bigW[d]:(d==1?7:9))*scale;if(i+1<n)total+=scale;}
    float x=floorf(right-total+0.5f);
    for(int i=0;i<n;i++){
        int d=str[i]-'0';
        if(id==0){drawDateSprite(0,bigX[d]+(d==6?1:0),bigY[d],bigW[d],24,x,floorf(y+0.5f),z,scale);x+=(bigW[d]+1)*scale;}
        else{
            int sx=d==0?122:39+(d-1)*9;
            int dw=9;
            if(d==1){sx+=2;dw-=2;}
            if(d>=4 && d<=9)sx+=1;
            drawDateSprite(2,sx,0,dw,11,x,floorf(y+0.5f),z,scale);
            x+=(dw+1)*scale;
        }
    }
}
static void slc_loadFont(void);
static float slc_width(int font,const char*s);
static void slc_text(int font,const char*s,float x,float y,float right,u32 color,float z);
static void drawDateCard(int cell,float x,float y,float w,float h){
    int year=0,month=0,day=0;
    bool known=sscanf(dividerDates[cell],"%4d:%2d:%2d",&year,&month,&day)==3 && month>=1&&month<=12&&day>=1&&day<=31;
    int count=0;
    for(int i=0;i<photoCount;i++){
        if(known){if(filterMatch(i) && photos[i].hasDate && strncmp(photos[i].timestamp,dividerDates[cell],10)==0)count++;}
        else if(filterMatch(i) && !photos[i].hasDate)count++;
    }
    /* No overlay rectangle: the underlying selected-frame artwork is tinted by the gallery draw pass. */
    if(density>0 && dateTexReady[5] && dateTexReady[6]){
        bool small=density==2; int bw=small?57:73, bh=small?35:48;
        /* Align the card to the same native box origin as neighboring photos. */
        float bx=roundf(x),by=roundf(y)+(small?0:2);
        drawDateSprite(6,small?79:2,small?23:8,bw,bh,bx,by,.61f,1);
        int pw=small?51:64; float px=roundf(bx+(bw-pw)*.5f),py=by+bh-17;
        drawDateSprite(6,small?82:7,60,pw,14,px,py,.62f,1);
        if(known){
            static const int left[12]={1,1,0,1,0,1,1,1,0,1,0,0};
            static const int right[12]={28,23,27,27,27,25,23,26,23,25,26,23};
            int mi=month-1,mw=right[mi]-left[mi];
            static const int dw[10]={20,12,18,18,19,17,18,18,19,18};
            int nw=day<10?dw[day]:dw[day/10]+1+dw[day%10];
            /* Compact cards follow Album Side, not numeric date format. */
            bool first=dateBlockLeftAligned;
            if(!small){
                int margin=(bw-mw-nw-1)/2;if(margin>5)margin=5;if(margin<1)margin=1;
                float start=first?bx+margin:bx+bw-margin-mw-nw-1;
                drawDateSprite(5,left[mi],mi*10,mw,9,first?start+nw+1:start,py-12,.65f,1);
                drawDateNumber(0,day,first?start+nw:start+mw+1+nw,py-25,.66f,1);
            }else{
                char d[8];snprintf(d,sizeof d,"%d",day);slc_loadFont();
                int digitWidth=(int)ceilf(slc_width(2,d));float start=first?bx+4:bx+bw-4-mw-digitWidth-1;
                if(start<bx+2)start=bx+2;
                drawDateSprite(5,left[mi],mi*10,mw,9,first?start+digitWidth+1:start,py-12,.65f,1);
                slc_text(2,d,first?start:start+mw+1,py-3,bx+bw-2,white,.66f);
            }
        }else printHeaderDate("UNKNOWN",bx+3,by+12,.65f,white);
        char digits[16];snprintf(digits,sizeof digits,"%d",count);int nw=0;for(int i=0;digits[i];i++)nw+=(digits[i]=='1'?7:9)+1;nw--;
        /* Use native count sprites; compact count follows Album Side with a
         * 3 px inset. The small word uses the existing atlas, not per-pixel rectangles. */
        if(small){
            slc_loadFont();
            const char *suffix="photos";
            float sw=ceilf(slc_width(0,suffix));
            if(nw+2+sw>pw-6){suffix="pics";sw=ceilf(slc_width(0,suffix));}
            if(nw+2+sw>pw-6){suffix="";sw=0;}
            float total=nw+(sw?sw+2:0);
            if(total>pw-6){slc_text(0,digits,px+3,py+11,px+pw-3,dark,.68f);return;}
            float left=dateBlockLeftAligned?px+3:px+pw-3-total;
            drawDateNumber(2,count,left+nw,py+1,.68f,1);
            if(sw)slc_text(0,suffix,left+nw+2,py+11,px+pw-3,dark,.69f);
            return;
        }
        int word=nw+1+38<=pw-4?38:nw+1+20<=pw-4?20:0;
        float left=roundf(px+(pw-nw-(word?word+1:0))*.5f);drawDateNumber(2,count,left+nw,py+1,.68f,1);
        if(word==38)drawDateSprite(2,94,11,38,10,left+nw+1,py+2,.69f,1);else if(word==20)drawDateSprite(5,0,120,20,10,left+nw+1,py+2,.69f,1);
        return;
    }
    if(w<91 || h<73){
        /* Deliberate compact layout at high-density grids; never scale bitmap glyphs fractionally. */
        char shortDate[24],shortCount[20];
        static const char* months[]={"JAN","FEB","MAR","APR","MAY","JUN","JUL","AUG","SEP","OCT","NOV","DEC"};
        if(known){if(dayFirst)snprintf(shortDate,sizeof(shortDate),"%d %s",day,months[month-1]);else snprintf(shortDate,sizeof(shortDate),"%s %d",months[month-1],day);}
        else snprintf(shortDate,sizeof(shortDate),"UNKNOWN");
        printHeaderDate(shortDate,floorf(dateBlockLeftAligned?x+4:x+w-4-strlen(shortDate)*6),floorf(y+5),0.63f,white);
        snprintf(shortCount,sizeof(shortCount),"%d",count);
        printHeaderDate(shortCount,floorf(x+4),floorf(y+h-13),0.67f,white);
        printTextZ("photos",x+5+strlen(shortCount)*6,y+h-14,.67f,.27f,white);
        return;
    }
    /* All pixel-art sprites render at exactly 1:1, on integer screen pixels. */
    float right=floorf(x+w-18.0f+0.5f),top=floorf(y+9.0f+0.5f);
    if(dateBlockLeftAligned)right=floorf(x+(dateBlockShowYear?17.0f:5.0f)+0.5f);
    else if(!dateBlockShowYear)right=floorf(x+w-5.0f+0.5f);
    int mi=known?month-1:12;
    static const int lefts[13]={15,8,27,34,45,40,42,23,0,15,5,7,9};
    int mw=72-lefts[mi];
    drawDateSprite(0,lefts[mi],mi*10,mw,9,dateBlockLeftAligned?right:right-mw,top,0.61f,1.0f);
    if(known){
        if(dateBlockLeftAligned) {
            /* Day is left-aligned with the month, using its natural glyph widths. */
            int n=day>=10?2:1;
            int digit0=day>=10?day/10:day;
            static const int widths[10]={20,12,18,18,19,17,18,18,19,18};
            float dayWidth=widths[digit0]+(n==2?widths[day%10]+1:0);
            drawDateNumber(0,day,right+dayWidth,top+10,0.62f,1.0f);
        } else drawDateNumber(0,day,right,top+10,0.62f,1.0f);
        if(dateBlockShowYear) {
        char yearText[8];snprintf(yearText,sizeof(yearText),"%04d",year);
        float yy=top-1.0f;
        static const int yy0[10]={2,87,76,67,57,48,39,30,21,11};
        static const int hh[10]={8,4,8,8,8,7,7,7,8,8};
        for(int j=0;j<4;j++){
            int d=yearText[3-j]-'0';
            drawDateSprite(1,0,yy0[d],11,hh[d],dateBlockLeftAligned?x+4:right+1,yy,0.63f,1.0f);
            yy+=hh[d]+1;
        }
        }
    }
    float bx=floorf(x+(w-85)*0.5f+0.5f),by=floorf(y+h-27+0.5f);
    drawDateSprite(3,0,0,85,24,bx,by,0.65f,1.0f);
    const float textRight=bx+85.0f-4.0f; /* photo-count digits retain their existing position */
    /* Move only the word "photos" 2 px right; keep digits unchanged. */
    if(dateBlockLeftAligned) {
        /* The existing count renderer is right-anchored; calculate its natural width. */
        char digits[20];snprintf(digits,sizeof(digits),"%d",count);
        static const int pw[10]={9,7,9,9,9,9,9,9,9,9};
        float countWidth=0;
        for(int j=0;digits[j];j++){
            if(digits[j]>='0' && digits[j]<='9')countWidth+=pw[digits[j]-'0']+1;
        }
        if(countWidth>0)countWidth-=1;
        drawDateNumber(2,count,bx+4+countWidth,by+2,0.68f,1.0f);
        drawDateSprite(2,94,11,38,10,bx+4,by+12,0.69f,1.0f);
    } else {
        drawDateNumber(2,count,textRight,by+2,0.68f,1.0f);
        drawDateSprite(2,94,11,38,10,textRight-38.0f+2.0f,by+12,0.69f,1.0f);
    }
}

static void drawPixelLabel(const char *str,float x,float y,float z,float scale,u32 color) {
    (void)color; /* Glyph atlas is white with a one-pixel dark outline. */
    const float labelRight=density==2?x+43.f:10000.f;
    if(!uiReady[5]) {printTextZ(str,x,y,z,0.25f,dark);return;}
    for(const unsigned char *p=(const unsigned char *)str;*p;p++) {
        if((*p=='a'||*p=='p')&&p>(const unsigned char*)str&&p[-1]>='0'&&p[-1]<='9')x+=scale;
        if(*p==' ') {x+=(density==0 && (p[1]=='A'||p[1]=='P') && p[2]=='M'?1:density==2?3:4)*scale;continue;}
        int sx=0,sy=0,w=3,h=7;
        switch(*p) {
    case 65: sx=0;sy=0;w=3;h=7;break;
    case 66: sx=11;sy=0;w=3;h=7;break;
    case 67: sx=22;sy=0;w=3;h=7;break;
    case 68: sx=33;sy=0;w=3;h=7;break;
    case 69: sx=44;sy=0;w=3;h=7;break;
    case 70: sx=55;sy=0;w=3;h=7;break;
    case 71: sx=66;sy=0;w=3;h=7;break;
    case 72: sx=77;sy=0;w=3;h=7;break;
    case 73: sx=88;sy=0;w=1;h=7;break;
    case 74: sx=99;sy=0;w=3;h=7;break;
    case 75: sx=110;sy=0;w=3;h=7;break;
    case 76: sx=121;sy=0;w=3;h=7;break;
    case 77: sx=132;sy=0;w=5;h=7;break;
    case 78: sx=143;sy=0;w=4;h=7;break;
    case 79: sx=154;sy=0;w=3;h=7;break;
    case 80: sx=165;sy=0;w=3;h=7;break;
    case 81: sx=176;sy=0;w=4;h=7;break;
    case 82: sx=187;sy=0;w=3;h=7;break;
    case 83: sx=198;sy=0;w=3;h=7;break;
    case 84: sx=209;sy=0;w=3;h=7;break;
    case 85: sx=220;sy=0;w=3;h=7;break;
    case 86: sx=231;sy=0;w=3;h=7;break;
    case 87: sx=242;sy=0;w=5;h=7;break;
    case 88: sx=253;sy=0;w=3;h=7;break;
    case 89: sx=264;sy=0;w=3;h=7;break;
    case 90: sx=275;sy=0;w=3;h=7;break;
    case 97: sx=0;sy=11;w=3;h=9;break;
    case 98: sx=11;sy=11;w=3;h=9;break;
    case 99: sx=22;sy=11;w=3;h=9;break;
    case 100: sx=33;sy=11;w=3;h=9;break;
    case 101: sx=44;sy=11;w=3;h=9;break;
    case 102: sx=55;sy=11;w=2;h=9;break;
    case 103: sx=66;sy=11;w=3;h=9;break;
    case 104: sx=77;sy=11;w=3;h=9;break;
    case 105: sx=88;sy=11;w=1;h=9;break;
    case 106: sx=99;sy=11;w=2;h=9;break;
    case 107: sx=110;sy=11;w=3;h=9;break;
    case 108: sx=121;sy=11;w=1;h=9;break;
    case 109: sx=132;sy=11;w=5;h=9;break;
    case 110: sx=143;sy=11;w=3;h=9;break;
    case 111: sx=154;sy=11;w=3;h=9;break;
    case 112: sx=165;sy=11;w=3;h=9;break;
    case 113: sx=176;sy=11;w=3;h=9;break;
    case 114: sx=187;sy=11;w=2;h=9;break;
    case 115: sx=198;sy=11;w=3;h=9;break;
    case 116: sx=209;sy=11;w=2;h=9;break;
    case 117: sx=220;sy=11;w=3;h=9;break;
    case 118: sx=231;sy=11;w=3;h=9;break;
    case 119: sx=242;sy=11;w=5;h=9;break;
    case 120: sx=253;sy=11;w=3;h=9;break;
    case 121: sx=264;sy=11;w=3;h=9;break;
    case 122: sx=275;sy=11;w=3;h=9;break;
    case 49: sx=0;sy=22;w=1;h=8;break;
    case 50: sx=11;sy=22;w=3;h=8;break;
    case 51: sx=22;sy=22;w=3;h=8;break;
    case 52: sx=33;sy=22;w=3;h=8;break;
    case 53: sx=44;sy=22;w=3;h=8;break;
    case 54: sx=55;sy=22;w=3;h=8;break;
    case 55: sx=66;sy=22;w=3;h=8;break;
    case 56: sx=77;sy=22;w=3;h=8;break;
    case 57: sx=88;sy=22;w=3;h=8;break;
    case 48: sx=99;sy=22;w=3;h=8;break;
    case 46: sx=110;sy=22;w=1;h=8;break;
    case 44: sx=121;sy=22;w=1;h=8;break;
    case 63: sx=132;sy=22;w=3;h=8;break;
    case 47: sx=143;sy=22;w=3;h=8;break;
    case 126: sx=154;sy=22;w=7;h=8;break;
    case 34: sx=165;sy=22;w=1;h=8;break;
    case 39: sx=176;sy=22;w=1;h=8;break;
    case 58: sx=187;sy=22;w=1;h=8;break;
    case 59: sx=110;sy=22;w=1;h=8;break;
    case 45: sx=110;sy=22;w=1;h=8;break;
    case 43: sx=110;sy=22;w=1;h=8;break;
    case 37: sx=110;sy=22;w=1;h=8;break;
        default: x+=4*scale;continue;
        }
        if(x+w+1>labelRight)break;
        /* Each cell contains an authored 1px opaque black dilation, including
           the first column and colon. No per-frame outline passes. */
        drawUiCrop(5,sx,sy,w+2,h+2,roundf(x)-1,roundf(y)-1+(9-h)*scale,z);
        x+=(w+(*p=='1'?2:1))*scale;
    }
}
static int uiPressedButton=-1;
static int lastTappedPhotoCell=-1;
static char galleryHeaderCounter[32];
#include "sl_minibox_frame.h"
#include "sl_minibox.h"
#include "sl_mediumbox.h"
#define SL_SHARED_FONT12 1
static float sl12_width(const char *text);
static float sl12_draw(const char *text,float x,float baseline,float right,u32 color,float z);
static void drawGalleryUi(void) {
    /* Background contains the original Photo Gallery title: do not draw another title. */
    galleryHeaderCounter[0]=0;
    drawUiCrop(uploadPicker&&uiReady[20]?20:0,0,0,320,240,0,0,0.01f);
    int c=cols[density],r=rows[density];
    float cw=300.0f/c,ch=156.0f/r;
    int firstRow=(int)floorf(galleryRowsPos);
    float rowOffset=galleryRowsPos-firstRow;
    /* Clip y=28..206. The rotated framebuffer uses X=240-206=34
       and END=240-28=212, not a width of 178. */
    C2D_Flush();C3D_SetScissor(GPU_SCISSOR_NORMAL,34,0,212,320);
    for(int i=0;i<c*(r+2);i++) {
        int cell=firstRow*c+i;if(cell>=cellCount)break;
        int pi=galleryCells[cell],col=i%c,row=i/c;
        if(pi==-2)continue;
        float x=11+col*cw,y=29+(row-rowOffset)*ch,w=cw-(density==2?3:4),h=ch-4;
        if(y+h<=28 || y>=206)continue;
        y-=1.0f; /* Album/photo artwork, including contents, moves up 1px. */
        if(density==2)y=roundf(y)+3;
        if(pi<0){if(density==0||!dateTexReady[5]||!dateTexReady[6])drawDateFrameTint(cell,x,y-(density==2?2:0),w,h);}
        else if(density==2)slmini_draw(x,y,cell==selectedCell);
        else if(density==1)slmedium_draw(roundf(x),roundf(y)+2,cell==selectedCell);
        else if(density==0) drawUiCrop(1,cell==selectedCell?10:111,29,98,77,x-(cell==selectedCell?1.0f:0.0f),y,0.10f);
        else C2D_DrawRectSolid(x,y,0.1f,w,h,cell==selectedCell?C2D_Color32(114,135,145,255):cream);
        if(pi<0) {
            drawDateCard(cell,x,y,w,h);
            continue;
        }
        /* Exact gallery artwork geometry: 75x58 photograph, 1px white
           inner outline and 1px dark outer outline. No scaling of frames. */
        /* Restore v1.5.4.9 photo geometry; no extra offset on unselected cells. */
        float px=x+11.0f;
        float py=y+(cell==selectedCell?10.0f:9.0f);
        float pw=density==0?75.0f:w-18.0f;
        float ph=density==0?58.0f:h-19.0f;
        if(density==2){px=x+SLMB_X;py=y+SLMB_Y;pw=SLMB_PW;ph=SLMB_PH;}
        if(density==1){px=roundf(x)+8;py=roundf(y)+10;pw=58;ph=34;}
        const u32 photoOutline=density==1?C2D_Color32(70,72,62,255):C2D_Color32(67,72,70,255);
        if(density==2)slmb_frame(x,y,.19f);
        else {
            C2D_DrawRectSolid(px-2,py-2,0.19f,pw+4,ph+4,photoOutline);
            C2D_DrawRectSolid(px-1,py-1,0.20f,pw+2,ph+2,white);
        }
        if(gradientReady[pi]) {
            int R=gradientRGB[pi][0],G=gradientRGB[pi][1],B=gradientRGB[pi][2];
            /* Dark, saturated upper half to warm illuminated lower half.
               Drawn as 16 strips; no extra texture allocation or decoding. */
            for(int band=0;band<16;band++) {
                float t=(band+0.5f)/16.0f;
                float shade=0.58f+0.72f*t;
                int r=(int)(R*shade+13*t),g=(int)(G*shade+10*t),b=(int)(B*shade+5*t);
                if(r>255)r=255;
                if(g>255)g=255;
                if(b>255)b=255;
                C2D_DrawRectSolid(px,py+ph*band/16.0f,0.21f,pw,ph/16.0f+0.2f,C2D_Color32(r,g,b,255));
            }
        } else C2D_DrawRectSolid(px,py,0.21f,pw,ph,C2D_Color32(145,153,157,255));
        int slot=findThumb(cell);
        if(slot>=0&&thumbReady[slot]) {
            thumbAge[slot]=++cacheClock;
            C2D_Image thumb={ga_texture(slot),&thumbSubs[slot]};
            C2D_DrawImageAt(thumb,px,py,0.30f,NULL,pw/64.0f,ph/64.0f);
        }
        char stamp[40];compactDateLabel(&photos[pi],stamp,sizeof(stamp));
        /* 1px from left and bottom of photo; outlined white bitmap glyphs. */
        drawPixelLabel(stamp,px+3,py+ph-(density==2?11:10),0.75f,1.0f,white);
        if(uiReady[15]) {
            /* Right aligned: 3D, 2D, Video, SL, Edit FX, Edit no FX. */
            float bx=px+pw-9,by=py;
            int icons[6],n=0;
            if(photos[pi].hasMpo && (uploadPicker||photos[pi].mode3D))icons[n++]=1;
            if(!photos[pi].hasMpo || (!uploadPicker&&!photos[pi].mode3D))icons[n++]=3;
            if(photos[pi].isVideo)icons[n++]=5;
            if(photos[pi].slExport)icons[n++]=7;
            if(photos[pi].hasSavedEdits)icons[n++]=2;
            else if(viewSaved[pi])icons[n++]=0;
            for(int k=0;k<n;k++){
                int id=icons[k];
                if(density==2){static const unsigned char rgb[8][3]={{145,145,145},{205,45,52},{250,193,64},{145,145,145},{63,153,69},{126,75,188},{255,130,184},{43,147,204}};C2D_DrawRectSolid(bx-k*9,by,.80f,9,2,C2D_Color32(rgb[id][0],rgb[id][1],rgb[id][2],255));}
                else drawUiCrop(15,(id%4)*9,(id/4)*9,9,9,bx-k*9,by,0.80f);
            }
            if(hiddenMode){if(hiddenPhoto[pi])drawUiCrop(15,80,110,9,9,px,by,0.81f);}
            else if(favorite[pi])drawUiCrop(15,18,9,9,9,px,by,0.81f);
        }
    }
    C2D_Flush();C3D_SetScissor(GPU_SCISSOR_DISABLE,0,0,0,0);
    /* Header restored from confirmed working v1.5.3.2_1. Draw after scissor is disabled. */
    if(cellCount>0 && photoCount && selected>=0 && selected<photoCount && filterMatch(selected)) {
        int yr=0,mo=0,dy=0;
        sscanf(photos[selected].timestamp,"%4d:%2d:%2d",&yr,&mo,&dy);
        static const char *months[]={"JAN","FEB","MAR","APR","MAY","JUN","JUL","AUG","SEP","OCT","NOV","DEC"};
        char date[32],count[32];
        if(mo>=1&&mo<=12&&yr>0)snprintf(date,sizeof(date),"%s %04d",months[mo-1],yr);
        else snprintf(date,sizeof(date),"NO DATE");
        /* Counter indexes only photos included by the active filter.
           Photo order is the same as the chronological photos[] array. */
        int filteredTotal=0, filteredPosition=0;
        for(int k=0;k<photoCount;k++) {
            if(!filterMatch(k))continue;
            filteredTotal++;
            if(k==selected)filteredPosition=filteredTotal;
        }
        snprintf(count,sizeof(count),"%d/%d",filteredPosition,filteredTotal);
        /* Header date is drawn in the final foreground pass. */
        /* Save for the final header foreground pass; bitmap avoids the blue glyph tiles. */
        snprintf(galleryHeaderCounter,sizeof(galleryHeaderCounter),"%s",count);
    }
    /* Art stacking: background v2 -> scrolling cells -> top/fade artwork
       -> buttons/scrollbar -> popups and dimming (drawn by caller). */
    if(uiReady[12])drawUiCrop(12,0,0,320,240,0,0,0.86f);
    /* Restore the authored header artwork after the scrolling scissor pass.
       Only redraw the top strip, so gallery thumbnails and controls are untouched.
       The header text remains above this artwork at z=0.93. */
    drawUiCrop(uploadPicker&&uiReady[20]?20:0,0,0,320,28,0,0,0.865f);
    /* Draw after header art and after disabling scissor, not inside thumbnail clipping. */
    if(cellCount>0 && photoCount && selected>=0 && selected<photoCount && filterMatch(selected)) {
        int hy=0,hm=0,hd=0;char headerDate[32];
        static const char *mnames[]={"JAN","FEB","MAR","APR","MAY","JUN","JUL","AUG","SEP","OCT","NOV","DEC"};
        sscanf(photos[selected].timestamp,"%4d:%2d:%2d",&hy,&hm,&hd);
        if(hy>0&&hm>=1&&hm<=12)snprintf(headerDate,sizeof(headerDate),"%s %04d",mnames[hm-1],hy);
        else snprintf(headerDate,sizeof(headerDate),"NO DATE");
        printHeaderDate(headerDate,uploadPicker?86:155,8,0.965f,white);
    }
    if(galleryHeaderCounter[0])printCounter(galleryHeaderCounter,289,8,0.965f,1.0f,white);
    if(uiReady[13])drawUiCrop(13,0,0,17,16,297,4,0.95f);
    /* The normal and pressed buttons are alternatives, never overlays.
       Exclude x=66..254 completely: the spritesheet's decorative scroll
       bar is not the real, interactive scroll bar. */
    /* Draw each button independently, avoiding double drop shadows. */
    drawUiCrop(uiPressedButton==0 && uiReady[2]?2:1,0,188,32,28,0,188,0.90f);
    drawUiCrop(uiPressedButton==1 && uiReady[2]?2:1,32,188,34,28,32,188,0.90f);
    drawUiCrop(uiPressedButton==2 && uiReady[2]?2:1,254,188,34,28,254,188,0.90f);
    drawUiCrop(uiPressedButton==3 && uiReady[2]?2:1,288,188,32,28,288,188,0.90f);
    /* Actual scroll bar and knob, moved down exactly three pixels. */
    if(uiReady[3]) {
        drawUiCrop(3,32,11,182,7,68,199,0.91f);
        float maxRows=galleryMaxRows();
        float fraction=maxRows>0?galleryRowsPos/maxRows:0;
        if(fraction<0)fraction=0;
        if(fraction>1)fraction=1;
        drawUiCrop(3,5,5,18,19,69+fraction*162,193,0.92f);
    }
    /* Foreground footer labels must be ABOVE all art. */
    /* Labels are plain text on the original footer art, no gray rectangles. */
    {const char *label=uploadPicker?"BACK":"SETTINGS";sl12_draw(label,43-sl12_width(label)*.5f,234,80,C2D_Color32(37,37,37,255),.94f);}
    /* Percentage is relative to the full-image fit. */
    float zoomPercent=slphoto_percent(previewAspect,viewZoom,videoPlayer);
    char view[96];
    snprintf(view,sizeof(view),"CONVERGENCE:%+.0f  ZOOM:%.0f%%",stereoShift,zoomPercent);
    printTextZ(view,89,223,0.94f,0.35f,dark);
    printTextZ("RESET",hiddenMode?246:251,223,.95f,.35f,dark);
}

static void commitGalleryPreview(void){
    if(selected<0 || selected>=photoCount)return;
    galleryPreviewRequest=selected;
    prefer3D=photos[selected].hasMpo && (uploadPicker||photos[selected].mode3D);
    previewSelectionFrames=1000;
    idleFrames=5;
}
static void savePreviewPlaceholderMode(void){
    mkdir("sdmc:/3ds/StereoLab",0777);
    FILE *f=fopen("sdmc:/3ds/StereoLab/data/settings/preview_mode_v1.cfg","wb");
    if(f){fprintf(f,"%d\n",previewPlaceholderMode);fclose(f);}
}
static void loadPreviewPlaceholderMode(void){
    FILE *f=fopen("sdmc:/3ds/StereoLab/data/settings/preview_mode_v1.cfg","rb");
    if(f){int mode=0;if(fscanf(f,"%d",&mode)==1 && (mode==0||mode==1))previewPlaceholderMode=mode;fclose(f);}
}
