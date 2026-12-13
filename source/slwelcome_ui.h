#pragma once
/* First-launch only; existing installations are never reset. */
#define SLW_PAGES 5
#define SLW_DOT_X 132
#define SLW_DOT_Y 173
#define SLW_DOT_STEP 12
#define SLW_CLOSE_X 251
#define SLW_CLOSE_Y 50
enum {SLW_BACK=0,SLW_NEXT=1,SLW_CLOSE=2,SLW_LOCAL=3,SLW_SOCIAL=4,SLW_DOT=5};
static int slwelcome_pressed=-1;
static bool slwelcome_touch=false,slwelcome_replay=false;
static void slwelcome_finish(bool apply){
    slwelcome_pressed=-1;slwelcome_touch=false;
    if(slwelcome_replay){slwelcome_replay=false;slwelcome_open=false;return;}
    if(apply){thumbCachePending=slwelcome_localCache?1:0;thumbCacheApply();slf_prefApply(slwelcome_socialCache?1:0,10);}
    if(slfactory_mark(SL_FACTORY_DONE)){remove(SL_FACTORY_PENDING);slwelcome_open=false;}
    else slr_postError("Could not save welcome settings");
}
static int slwelcome_hit(int x,int y){
    if(x>=247&&x<273&&y>=43&&y<74)return SLW_CLOSE;
    if(slwelcome_page==2&&x>=67&&x<253){
        if(y>=121&&y<143)return SLW_LOCAL;
        if(y>=145&&y<167)return SLW_SOCIAL;
    }
    if(y>=SLW_DOT_Y-4&&y<SLW_DOT_Y+11){
        for(int i=0;i<SLW_PAGES;i++)if(x>=SLW_DOT_X+i*SLW_DOT_STEP-2&&x<SLW_DOT_X+i*SLW_DOT_STEP+10)return SLW_DOT+i;
    }
    if(y>=193&&y<220){
        if(x>=85&&x<155&&slwelcome_page>0)return SLW_BACK;
        if(x>=165&&x<235)return SLW_NEXT;
    }
    return -1;
}
static void slwelcome_activate(int id){
    if(id==SLW_CLOSE)slwelcome_finish(false);
    else if(id==SLW_BACK&&slwelcome_page>0)slwelcome_page--;
    else if(id==SLW_NEXT){if(slwelcome_page==SLW_PAGES-1)slwelcome_finish(true);else slwelcome_page++;}
    else if(id==SLW_LOCAL&&slwelcome_page==2)slwelcome_localCache=!slwelcome_localCache;
    else if(id==SLW_SOCIAL&&slwelcome_page==2)slwelcome_socialCache=!slwelcome_socialCache;
    else if(id>=SLW_DOT&&id<SLW_DOT+SLW_PAGES)slwelcome_page=id-SLW_DOT;
}
static void slwelcome_input(u32 down,u32 held,u32 up){
    if(down&KEY_B){slwelcome_finish(false);return;}
    if(down&(KEY_DLEFT|KEY_L|KEY_DRIGHT|KEY_R)){
        slwelcome_pressed=-1;slwelcome_touch=false;
        int delta=(down&(KEY_DLEFT|KEY_L))?-1:1;
        int page=slwelcome_page+delta;
        if(page>=0&&page<SLW_PAGES)slwelcome_page=page;
        return;
    }
    if((down&KEY_X)&&slwelcome_page==2){slwelcome_activate(SLW_LOCAL);return;}
    if((down&KEY_Y)&&slwelcome_page==2){slwelcome_activate(SLW_SOCIAL);return;}
    if(down&KEY_A){slwelcome_pressed=SLW_NEXT;slwelcome_touch=false;}
    if(down&KEY_TOUCH){touchPosition t;hidTouchRead(&t);slwelcome_pressed=slwelcome_hit(t.px,t.py);slwelcome_touch=true;}
    if(slwelcome_touch&&(held&KEY_TOUCH)){
        touchPosition t;hidTouchRead(&t);
        if(slwelcome_hit(t.px,t.py)!=slwelcome_pressed)slwelcome_pressed=-1;
    }
    if((slwelcome_touch&&(up&KEY_TOUCH))||(!slwelcome_touch&&(up&KEY_A))){
        int id=slwelcome_pressed;slwelcome_pressed=-1;slwelcome_touch=false;
        if(id>=0)slwelcome_activate(id);
    }
}
static void slwelcome_button(int id,const char *label,bool enabled){
    int x=id==SLW_NEXT?165:85;
    bool pressed=enabled&&slwelcome_pressed==id;
    bool focused=enabled&&(slwelcome_pressed==id||(slwelcome_pressed<0&&id==SLW_NEXT));
    if(uiReady[7])drawUiCrop(7,(pressed?3:focused?1:0)*75,0,70,27,x,193,.99f);
    else C2D_DrawRectSolid(x,193,.99f,70,27,pressed?blue:cream);
    slqr_alignText(label,x+37,206,.999f,.34f,!enabled?C2D_Color32(135,135,135,255):pressed?white:dark,true);
}
static void slwelcome_dot(int i){
    int x=SLW_DOT_X+i*SLW_DOT_STEP;
    bool active=i==slwelcome_page;
    if(slh_texReady){
        /* Reuse the existing home/gallery page-indicator artwork, not the
           custom home vertex batch (this modal is drawn by Citro2D). */
        int id=active?SLH_EMPTY_DOT:SLH_FULL_DOT;
        slload_crop(&slh_tex,SLH_ATLAS_W,SLH_ATLAS_H,slh_assets[id].x,slh_assets[id].y,
                    slh_assets[id].w,slh_assets[id].h,x,SLW_DOT_Y,.99f);
    }else C2D_DrawCircleSolid(x+3.5f,SLW_DOT_Y+3.5f,.99f,3,active?blue:dark);
}
static void slwelcome_draw(void){
    static const char*const title[]={"Welcome to StereoLab!","Need help?","Smoother browsing","Make it yours","Stay up to date"};
    static const char*const lines[SLW_PAGES][4]={
        {"Explore and edit your 3D photos.","Gallery, Image Editor and Video Player","are available now.","Other main menu tools are coming later."},
        {"Press SELECT to enter Help mode.","Choose a highlighted control to see","what it does and how to use it.","Press SELECT again to leave Help."},
        {"Cache thumbnails for smoother browsing.","Online cache: first atlas of 10 galleries.","",""},
        {"Change animated wallpapers in Settings.","Earn more by submitting gallery photos","or participating in the community.","Your starting nickname is Anonymous."},
        {"Inbox delivers software updates,","new galleries, activity and rewards.","Community uses an app-only console ID","to prevent abuse after reinstalls."}
    };
    C2D_Flush();C3D_SetScissor(GPU_SCISSOR_DISABLE,0,0,0,0);C3D_DepthTest(false,GPU_ALWAYS,GPU_WRITE_COLOR);
    C2D_DrawRectSolid(0,0,.95f,320,240,C2D_Color32(0,0,0,100));
    if(!slload_artReady)slload_artFor(0);
    sluu_panel();
    /* The artwork's header occupies y=42..75, rather than y=33..60. */
    wpu_boldColor(title[slwelcome_page],58,63,245,white,.99f);
    if(uiReady[9])drawUiCrop(slwelcome_pressed==SLW_CLOSE&&uiReady[10]?10:9,0,0,17,16,SLW_CLOSE_X,SLW_CLOSE_Y,.995f);
    else slqr_alignText("X",259.5f,58,.995f,.45f,white,true);
    if(slwelcome_page==2){
        for(int i=0;i<2;i++)slqr_alignText(lines[2][i],160,94+i*17,.99f,.35f,dark,true);
        C2D_DrawRectSolid(67,121,.98f,186,22,slwelcome_pressed==SLW_LOCAL?blue:cream);
        slqr_alignText(slwelcome_localCache?"Local: Recent 100 (ON)":"Local cache: OFF",160,132,.99f,.36f,dark,true);
        C2D_DrawRectSolid(67,145,.98f,186,22,slwelcome_pressed==SLW_SOCIAL?blue:cream);
        slqr_alignText(slwelcome_socialCache?"Social atlas cache: ON":"Social atlas cache: OFF",160,156,.99f,.36f,dark,true);
    }else{
        for(int i=0;i<4;i++)slqr_alignText(lines[slwelcome_page][i],160,99+i*17,.99f,.35f,dark,true);
    }
    for(int i=0;i<SLW_PAGES;i++)slwelcome_dot(i);
    slwelcome_button(SLW_BACK,"BACK",slwelcome_page>0);
    slwelcome_button(SLW_NEXT,slwelcome_page==SLW_PAGES-1?"FINISH":"NEXT",true);
    C2D_Flush();
}
