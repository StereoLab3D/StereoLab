/* Gallery bottom rendering, popup activation and protected export deletion.
 * Internal implementation: include from main.c in dependency order. */
#include "slui_filter_button.h"
static void sle_draw(void);
static void sgs_draw(void);
static void drawBottom(void) {
    if(videoPlayer&&!videoGalleryView){drawVideoControls();return;}
    C2D_DrawRectSolid(0,0,0,320,240,cream);
    C2D_DrawRectSolid(0,0,0,320,25,blue);
    if(!(inGallery && !settings && !editorOpen && uiReady[0])) printText("PHOTO GALLERY", 10,4,0.57f,white);
    if (!inGallery) {
        C2D_DrawRectSolid(35,88,0,250,55,accent);
        printText("OPEN GALLERY",64,103,0.8f,white);
        return;
    }
    if(thumbCachePrompt){
        C2D_DrawRectSolid(20,43,.9f,280,154,white);C2D_DrawRectSolid(20,43,.91f,280,25,blue);
        printTextZ("THUMBNAIL CACHE",34,47,.99f,.48f,white);
        printTextZ("Would you like to cache your gallery",30,80,.99f,.39f,dark);
        printTextZ("thumbnails for faster thumbnail loading?",30,99,.99f,.39f,dark);
        printTextZ("Change anytime in Gallery Settings.",30,126,.99f,.34f,dark);
        C2D_DrawRectSolid(32,151,.92f,120,34,blue);C2D_DrawRectSolid(168,151,.92f,120,34,blue);
        printTextZ("YES (A)",56,159,.99f,.44f,white);printTextZ("NO (B)",192,159,.99f,.44f,white);return;
    }
    if(settings){sgs_draw();return;}
    if(editorOpen){sle_draw();return;}
    if(uiReady[0] && uiReady[1]) { drawGalleryUi(); } else {
    int c = cols[density], r = rows[density];
    float cellW = 300.0f / c, cellH = 156.0f / r;
    for (int i=0; i<c*r; i++) {
        int idx=first+i;
        if (idx>=cellCount) break;
        int photoIndex = galleryCells[idx];
        int col=i%c, row=i/c;
        float x=11+col*cellW, y=28+row*cellH;
        float w=cellW-4, h=cellH-4;
        if(photoIndex<0)drawDateFrameTint(idx,x,y,w,h);
        else C2D_DrawRectSolid(x,y,0,w,h,idx==selectedCell?accent:white);
        if (photoIndex < 0) {
            drawDateCard(idx,x,y,w,h);
            continue;
        }
        C2D_DrawRectSolid(x+3,y+3,0,w-6,h-17,C2D_Color32(150,155,158,255));
        int slot=findThumb(idx);
        if (slot>=0 && thumbReady[slot]) {
            thumbAge[slot]=++cacheClock;
            C2D_Image im={ga_texture(slot),&thumbSubs[slot]};
            C2D_DrawImageAt(im,x+3,y+3,0.5f,NULL,(w-6)/64.0f,(h-17)/64.0f);
        }
        char num[24];
        compactDateLabel(&photos[photoIndex],num,sizeof(num));
        printText(num,x+3,y+h-13,density==2?0.22f:density==1?0.27f:0.30f,dark);
        if (photos[photoIndex].hasMpo) {
            u32 labelColor=photos[photoIndex].mode3D
                ? C2D_Color32(224,42,55,255)
                : C2D_Color32(135,135,135,255);
            printText("3D",x+w-23,y+4,0.32f,labelColor);
            if(photos[photoIndex].hasSavedEdits)
                printText("*",x+w-31,y+2,0.45f,accent);
            if(photos[photoIndex].slExport)
                printText("SL",x+w-44,y+15,0.30f,blue);
        }
    }
    /* Controls: [-] [<] [scroll track] [>] [+] */
    C2D_DrawRectSolid(5,190,0,28,25,blue);
    C2D_DrawRectSolid(37,190,0,27,25,blue);
    C2D_DrawRectSolid(256,190,0,27,25,blue);
    C2D_DrawRectSolid(287,190,0,28,25,blue);
    printText("-",14,191,0.75f,white);
    printText("<",45,193,0.62f,white);
    printText(">",264,193,0.62f,white);
    printText("+",294,191,0.75f,white);
    C2D_DrawRectSolid(70,200,0,180,5,C2D_Color32(130,143,149,255));
    int maxFirst = cellCount > visibleCount() ? cellCount-visibleCount() : 0;
    float fraction = maxFirst ? (float)first/maxFirst : 0;
    C2D_DrawRectSolid(70+fraction*162,193,0,18,19,accent);
    C2D_DrawRectSolid(8,219,0,90,18,blue);
    printText(uploadPicker?"BACK":"SETTINGS",15,220,0.39f,white);
    char status[80];
    int visibleTotal=0,visiblePosition=0;
    for(int k=0;k<photoCount;k++)if(filterMatch(k)){visibleTotal++;if(k==selected)visiblePosition=visibleTotal;}
    snprintf(status,sizeof(status),"%d/%d   %dx%d",visiblePosition,visibleTotal,r,c);
    printText(status,145,221,0.42f,dark);
    }
    if(filterOpen){
        C2D_DrawRectSolid(0,0,0.955f,320,240,C2D_Color32(0,0,0,86));
        if(uiReady[11])drawUiCrop(11,0,0,25,13,284,20,0.970f);
        drawFilterWindow(163,31,150,160,0.972f);
        printTextZ("FILTER",175,33,0.985f,0.53f,white);
        if(uiReady[9])drawUiCrop(9,0,0,17,16,292,33,0.989f);
        static const char *names[6]={"SL Export","Video","2D Image","3D Image","Edit","Edit+FX"};
        static const int icon[6]={0,1,3,2,5,4};
        static const int bits[6]={0,5,2,1,4,3};
        for(int k=0;k<6;k++){
            int x=171+(k%2)*73,y=59+(k/2)*22;
            bool chosen=(draftFilterMask&(1u<<bits[k]))!=0;
            int sx=(chosen?100:2)+16*icon[k];
            if(uiReady[14])drawUiCrop(14,sx,2,16,16,x,y,0.982f);
            printTextZ(names[k],x+18,y+1,0.984f,0.39f,(uploadPicker&&(k==1||k==2))?C2D_Color32(155,155,155,255):filterFocus==k?C2D_Color32(112,145,159,255):dark);
            
        }
        if(uiReady[14]){
            drawUiCrop(hiddenMode?15:14,
                hiddenMode?((draftFilterMask&FAVORITE_FILTER_BIT)?25:0):((draftFilterMask&FAVORITE_FILTER_BIT)?223:198),
                hiddenMode?110:2,23,21,190,125,0.982f);
            drawUiCrop(14,(dateSelectorOpen||dateMonthMask||dateYearMask)?24:2,25,20,22,261,125,0.982f);
        }
        printTextZ(hiddenMode?"Hidden":"Favorites",hiddenMode?194:179,149,0.984f,0.39f,filterFocus==6?C2D_Color32(112,145,159,255):dark);
        printTextZ("Date Selector",240,149,0.984f,0.39f,filterFocus==7?C2D_Color32(112,145,159,255):dark);
        
        
        slui_filterButton(167,160,false,filterFocus==8,filterHeldSource && filterHeldTarget==8);
        slui_filterButton(237,160,true,filterFocus==9,filterHeldSource && filterHeldTarget==9);
        if(dateSelectorOpen){
            drawPopupNineSlice(8,31,150,160,true,0.987f);
            printTextZ("DATE SELECTOR",20,33,0.990f,0.53f,white);
            if(uiReady[14])drawUiCrop(14,46,25,13,25,157,91,0.995f);
            /* pill summary: compact display, ellipsis when too long */
            char summary[80]="";int count=0;
            static const char *mo[12]={"JAN","FEB","MAR","APR","MAY","JUN","JUL","AUG","SEP","OCT","NOV","DEC"};
            if(dateYearMode){
                for(int i=0;i<dateYearCount;i++)if(draftYearMask&(1u<<i)){
                    char b[12];snprintf(b,sizeof(b),"%s%d",count?", ":"",dateYearList[i]);
                    if(strlen(summary)+strlen(b)>32){strcat(summary,"...");break;}
                    strcat(summary,b);count++;
                }
            }else{
                for(int i=0;i<12;i++)if(draftMonthMask&(1u<<i)){
                    char b[12];snprintf(b,sizeof(b),"%s%s",count?", ":"",mo[i]);
                    if(strlen(summary)+strlen(b)>32){strcat(summary,"...");break;}
                    strcat(summary,b);count++;
                }
            }
            if(!count)strcpy(summary,dateYearMode?"ALL YEARS":"ALL MONTHS");
            printTextZ(summary,24,61,0.993f,0.31f,dark);
            printTextZ("MONTH",22,80,0.993f,0.37f,dateFocus==12?C2D_Color32(155,35,35,255):dark);
            printTextZ("YEAR",108,80,0.993f,0.37f,dateFocus==13?C2D_Color32(155,35,35,255):dark);
            if(uiReady[14]){
                if(!dateYearMode)drawUiCrop(14,61,25,22,16,74,76,0.994f);
                else { /* mirrored switch using a horizontal C2D image flip */
                    Tex3DS_SubTexture sub={22,16,61.0f/512.0f,1.0f-25.0f/256.0f,83.0f/512.0f,1.0f-41.0f/256.0f};
                    C2D_Image im={&uiTex[14],&sub};C2D_DrawImageAt(im,73,76,0.994f,NULL,-1,1);
                }
            }
            int total=dateYearMode?dateYearCount:12;
            int firstYear=dateYearPage*9;
            for(int j=0;j<(dateYearMode?9:12);j++){
                int i=dateYearMode?firstYear+j:j;
                if(i>=total)break;
                int x=19+(j%3)*46,y=102+(j/3)*14;
                bool on=dateYearMode?((draftYearMask&(1u<<i))!=0):((draftMonthMask&(1u<<i))!=0);
                if(uiReady[14])drawUiCrop(14,on?121:107,25,12,12,x,y,0.994f);
                char label[12];if(dateYearMode)snprintf(label,sizeof(label),"%d",dateYearList[i]);
                else snprintf(label,sizeof(label),"%s",mo[i]);
                printTextZ(label,x+13,y+1,0.995f,0.30f,(on||dateFocus==j)?C2D_Color32(127,35,41,255):dark);
                /* D-pad focus uses white labels rather than underline. */
            }
            if(dateYearMode){
                if(uiReady[14]){
                    drawUiCrop(14,85,25,20,13,19,144,0.995f);
                    /* right arrow mirrored */
                    Tex3DS_SubTexture sub={20,13,85.0f/512.0f,1.0f-25.0f/256.0f,105.0f/512.0f,1.0f-38.0f/256.0f};
                    C2D_Image im={&uiTex[14],&sub};C2D_DrawImageAt(im,126,144,0.995f,NULL,-1,1);
                }
            }
            if(uiReady[7]){
                drawUiCrop(7,(dateHeldSource && dateHeldTarget==14?3:(dateFocus==14?1:0))*75,34,70,27,12,160,0.996f);
                drawUiCrop(7,(dateHeldSource && dateHeldTarget==15?3:(dateFocus==15?1:0))*75,34,70,27,82,160,0.996f);
            }
            printTextZ("CANCEL",30,169,0.998f,0.36f,dateHeldSource && dateHeldTarget==14?white:dark);
            printTextZ("APPLY",105,169,0.998f,0.36f,dateHeldSource && dateHeldTarget==15?white:dark);
        }
    }
    if (popup && photoCount) {
        /* Dim the gallery by 33%, then redraw the selected thumbnail above it. */
        C2D_DrawRectSolid(0,0,0.955f,320,240,C2D_Color32(0,0,0,84));
        /* Original selected thumbnail remains visually prominent. */
        int slot=selectedCell-first;
        if(slot>=0&&slot<visibleCount()&&density==0) {
            int col=slot%3,row=slot/3;
            float x=11+col*100.0f,y=28+row*78.0f;
            drawUiCrop(1,10,29,98,77,x-1,y,0.960f);
            float px=x+11,py=y+10;
            C2D_DrawRectSolid(px-2,py-2,0.961f,79,62,C2D_Color32(67,72,70,255));
            C2D_DrawRectSolid(px-1,py-1,0.962f,77,60,white);
            int pi=galleryCells[selectedCell];
            if(pi>=0 && gradientReady[pi]){
                int R=gradientRGB[pi][0],G=gradientRGB[pi][1],B=gradientRGB[pi][2];
                for(int band=0;band<16;band++){
                    float t=(band+0.5f)/16.0f,shade=0.58f+0.72f*t;
                    int rr=(int)(R*shade+13*t),gg=(int)(G*shade+10*t),bb=(int)(B*shade+5*t);
                    if(rr>255)rr=255;
                    if(gg>255)gg=255;
                    if(bb>255)bb=255;
                    C2D_DrawRectSolid(px,py+58.0f*band/16.0f,0.9625f,75,58.0f/16.0f+0.2f,C2D_Color32(rr,gg,bb,255));
                }
            }else C2D_DrawRectSolid(px,py,0.9625f,75,58,C2D_Color32(145,153,157,255));
            int s=findThumb(selectedCell);
            if(s>=0&&thumbReady[s]) {
                C2D_Image im={ga_texture(s),&thumbSubs[s]};
                C2D_DrawImageAt(im,px,py,0.963f,NULL,75.0f/64,58.0f/64);
            }
        }
        /* Popup body: 150x96, exact original sprite. */
        if(uiReady[6]){if(uploadPicker)drawPopupNineSlice(popupX,popupY,150,96,true,0.970f);else{drawFilterWindow(popupX,popupY,150,96,.970f);drawInfoPill(popupX,popupY+23,94,.972f);}}
        else C2D_DrawRectSolid(popupX,popupY,0.970f,150,96,cream);
        int arrowX=popupAnchorX-12;
        if(arrowX<popupX+10)arrowX=popupX+10;
        if(arrowX>popupX+150-34)arrowX=popupX+150-34;
        if(uiReady[11])drawUiCrop(11,0,popupAbove?13:0,25,13,arrowX,popupAbove?popupY+96:popupY-13,0.975f);
        printTextZ(uploadPicker?"SUBMIT?":"OPTIONS",popupX+8,popupY+2,0.98f,0.53f,white);
        if(uiReady[9])drawUiCrop((popupHeldTarget==4)?10:9,0,0,17,16,popupX+130,popupY+1,0.98f);
        if(uploadPicker){
            printCentered("SUBMIT THIS 3D PHOTO?",popupX+75,popupY+29,.98f,.32f,dark);
            for(int i=0;i<2;i++){int bx=popupOptionButtonX(i),by=popupY+47;int state=popupHeldTarget==6+i?3:popupConfirmFocus==i?1:0;if(uiReady[7])drawUiCrop(7,state*75,0,70,30,bx,by-3,.98f);else C2D_DrawRectSolid(bx,by,.98f,66,18,blue);printCentered(i==0?"YES":"NO",bx+37,by+6,.99f,.34f,popupHeldTarget==6+i?white:dark);}
        }else{
        char info[64];popupMediaInfo(info,sizeof(info));printTextZ(info,popupX+12,popupY+30,.98f,.30f,dark);
        if(uiReady[21]){
            const int edges[]={0,16,31,46};
            for(int i=0;i<3;i++){
                int id=i==0?8:i==1?9:5;bool disabled=i<2&&viewLocked[selected];
                bool pressed=popupHeldTarget==id,focused=popupFocus==id;
                int row=disabled?3:pressed?2:focused?1:0;
                int sx=edges[i],w=edges[i+1]-sx;
                if(i==2){
                    /* Lock artwork is named inconsistently: use visual state.
                       Pressed sprites depict the resulting lock state. */
                    if(viewLocked[selected]){row=pressed?4:focused?3:0;if(pressed)sx=16;}
                    else row=pressed?2:focused?4:1;
                }
                drawUiCrop(21,sx,row*17,w,17,popupX+96+edges[i],popupY+27,.98f);
            }
        }
        const char *names[4]={videoGalleryView?(videoPlaying?"PAUSE":"UNPAUSE"):"VIEW","PLAY","RESET","EDIT"};
        if(!photos[selected].isVideo){static const char *photoNames[4]={"EDIT","CREATE","RESET","SHARE"};for(int i=0;i<4;i++)names[i]=photoNames[i];}
        for(int i=0;i<4;i++) {
            int bx=popupOptionButtonX(i),by=popupY+47+(i/2)*22;
            bool disabled=popupOptionDisabled(i);
            int state=disabled?0:(popupFocus==i?1:0);
            if(popupHeldTarget==i&&!disabled)state=3;
            if(uiReady[7])drawUiCrop(7,state*75,disabled?34:0,70,30,bx,by-3,0.98f);
            else C2D_DrawRectSolid(bx,by,0.89f,66,18,disabled?cream:blue);
            printCentered(names[i],bx+37,by+6,0.99f,0.34f,(popupHeldTarget==i)?white:(disabled?C2D_Color32(130,130,130,255):dark));
        }
        if(popupConfirm) {
            int targetX=popupX+3+(popupAction%2)*74+35;
            int confirmX=popupConfirmX(),confirmY=popupConfirmY();
            bool below=confirmY>popupY;
            if(uiReady[6])drawPopupNineSlice(confirmX,confirmY,150,75,true,0.991f);
            else C2D_DrawRectSolid(confirmX,confirmY,0.991f,150,75,cream);
            /* Below: upward red arrow. Above: original beige downward arrow. */
            int arrowX=targetX-12;
            if(arrowX<confirmX+10)arrowX=confirmX+10;
            if(arrowX>confirmX+115)arrowX=confirmX+115;
            if(uiReady[11])drawUiCrop(11,0,below?26:13,25,13,arrowX,below?confirmY-13:confirmY+75,0.992f);
            printTextZ(popupAction==3?"DELETE":"RESET",confirmX+12,confirmY+2,0.993f,0.53f,white);
            printCentered("ARE YOU SURE?",confirmX+75,confirmY+30,0.994f,0.32f,dark);
            for(int i=0;i<2;i++) {
                int bx=popupConfirmButtonX(i);
                bool active=popupConfirmFocus==i;
                bool pressed=popupHeldTarget==6+i;
                /* Packed sheet second row: gray x=0, red x=150, dark red x=225. */
                int spriteX=pressed?225:(active?150:0);
                if(uiReady[7])drawUiCrop(7,spriteX,34,70,27,bx,confirmY+42,0.995f);
                else C2D_DrawRectSolid(bx,confirmY+42,0.995f,70,27,active?C2D_Color32(180,70,75,255):C2D_Color32(140,140,140,255));
                printCentered(i==0?"YES":"NO",bx+37,confirmY+51,0.999f,0.34f,pressed?white:dark);
            }
        }
        }
    }
    drawFavoriteHeart();
    if(uploadPicker&&osGetTime()<uploadPickerNoticeUntil){C2D_DrawRectSolid(8,190,.998f,304,25,C2D_Color32(30,40,45,240));printTextZ(uploadPickerNotice,14,198,.999f,.38f,white);}
}

static void openPopupAt(int touchX,int touchY) {
    if(uploadPicker&&(!cellCount||selected<0||selected>=photoCount||!filterMatch(selected)))return;
    if(uploadPicker)popupConfirmFocus=1;
    popup=true;popupConfirm=false;popupFocus=0;popupHeldTarget=-1;popupHeldSource=0;popupCancelHeld=false;
    int c=cols[density],slot=selectedCell-first;
    int col=slot%c,row=slot/c;
    float cw=300.0f/c,ch=156.0f/rows[density];
    int x=(int)(10+col*cw),y=(int)(29+row*ch);
    popupAnchorX=touchX>=0?touchX:(int)(x+cw/2);
    popupAnchorY=touchY>=0?touchY:(int)(y+ch/2);
    popupAbove=row>=rows[density]/2;
    popupY=popupAbove?popupAnchorY-110:popupAnchorY+13;
    if(popupY<17)popupY=17;
    if(popupY>137)popupY=137;
    int ideal=popupLastX>=0?popupLastX:popupAnchorX-75;
    popupX=popupClampX(ideal);popupFloatX=popupX;
    popupVelocity=0;popupDrag=false;
    resetConfirm=false;deleteConfirm=false;
}
static void openPopup(void){openPopupAt(-1,-1);}


/* Delete only an MPO whose StereoLab export tag matches its exact path.
   Never remove a paired JPG or any untagged Nintendo Camera original. */
static bool deleteSelectedStereoLabMpo(void) {
    if(selected<0 || selected>=photoCount) return false;
    Photo *p=&photos[selected];
    if(!p->slExport || !p->hasMpo || p->hasJpg) return false;
    const char *dot=strrchr(p->mpo,'.');
    if(!dot || strcasecmp(dot,".MPO")) return false;
    unsigned hash=2166136261u;
    for(const unsigned char *c=(const unsigned char*)p->mpo;c<(const unsigned char*)dot;c++)
        {hash^=*c;hash*=16777619u;}
    char tag[160];
    snprintf(tag,sizeof(tag),"sdmc:/3ds/StereoLab/exports/sl_%08lX.tag",(unsigned long)hash);
    FILE *f=fopen(tag,"rb");
    if(!f) return false;
    char marker[32]={0};
    size_t n=fread(marker,1,sizeof(marker)-1,f);
    fclose(f);
    if(n<23 || strcmp(marker,"StereoLab exported MPO\n")) return false;
    if(remove(p->mpo)!=0) return false;
    inventoryCancel();
    remove(tag);
    videoAudioFree();
    if(videoAudioInitialized){ndspExit();videoAudioInitialized=false;}
    shareStop();
    clearPreview();
    releaseHeldPreview();
    clearThumbs();
    memmove(&photos[selected],&photos[selected+1],(photoCount-selected-1)*sizeof(Photo));
    photoCount--;photoMapCount=-1;
    /* Per-index metadata arrays must be shifted with the photo inventory. */
    memmove(&favorite[selected],&favorite[selected+1],(photoCount-selected)*sizeof(favorite[0]));
    memmove(&hiddenPhoto[selected],&hiddenPhoto[selected+1],(photoCount-selected)*sizeof(hiddenPhoto[0]));
    rebuildCells();
    memset(badgesChecked,0,sizeof(badgesChecked));
    ensureVisible();inventorySave();inventoryNeedsVerify=true;
    return true;
}
