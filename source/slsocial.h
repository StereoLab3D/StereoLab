/* Community catalog. Local example artwork remains only for the host UI regression tests. */
#include "slsocial_assets.h"
#include "slsettings_io.h"
#include "slfeed_net.h"
static C3D_Tex sls_tex,sls_fontTex;
/* A local installation profile, not a hardware serial or authentication token.
   The backend must reserve a collision-free number when registration exists. */
static char sls_localNick[21]="Anonymous";
static u32 sls_localId=0;
static bool sls_profileLoaded=false,sls_profileError=false;
static bool sls_profileSave(void){
#ifdef __3DS__
 mkdir("sdmc:/3ds",0777);mkdir("sdmc:/3ds/StereoLab",0777);
#endif
 const char *path="sdmc:/3ds/StereoLab/data/settings/social_profile_v1.txt",*tmp="sdmc:/3ds/StereoLab/data/settings/social_profile_v1.tmp",*bak="sdmc:/3ds/StereoLab/data/settings/social_profile_v1.bak";
 FILE*f=fopen(tmp,"wb");if(!f)return false;
 bool ok=fprintf(f,"SLP1\n%08lu\n%s\n",(unsigned long)sls_localId,sls_localNick)>0;if(fclose(f)!=0)ok=false;
 if(ok){remove(bak);bool moved=rename(path,bak)==0;if(rename(tmp,path)==0){remove(bak);return true;}if(moved)rename(bak,path);}remove(tmp);return false;
}
static void sls_profileLoad(void){
 if(sls_profileLoaded)return;
 sls_profileLoaded=true;
 FILE*f=fopen("sdmc:/3ds/StereoLab/data/settings/social_profile_v1.txt","rb");if(!f)f=fopen("sdmc:/3ds/StereoLab/data/settings/social_profile_v1.bak","rb");
 if(f){unsigned long id=0;char nick[21]={0};bool ok=fscanf(f,"SLP1\n%lu\n%20[^\r\n]",&id,nick)==2&&id>=10000000&&id<=99999999&&nick[0];fclose(f);if(ok){sls_localId=(u32)id;memcpy(sls_localNick,nick,sizeof(nick));sls_localNick[16]=0;return;}}
 u64 seed=osGetTime();
#ifdef __3DS__
 seed^=svcGetSystemTick();
#endif
 seed^=seed>>30;seed*=0xbf58476d1ce4e5b9ULL;seed^=seed>>27;seed*=0x94d049bb133111ebULL;seed^=seed>>31;
 sls_localId=10000000u+(u32)(seed%90000000u);sls_profileError=!sls_profileSave();
}
static bool sls_editNick(void){
#ifdef __3DS__
 SwkbdState kbd;char buf[81]={0};swkbdInit(&kbd,SWKBD_TYPE_NORMAL,2,16);swkbdSetHintText(&kbd,"Your nickname (letters/numbers)");swkbdSetInitialText(&kbd,sls_localNick);
 if(swkbdInputText(&kbd,buf,sizeof(buf))==SWKBD_BUTTON_RIGHT){char clean[21]={0};int n=0;for(int i=0;buf[i]&&n<16;i++){unsigned char c=buf[i];if((c>='A'&&c<='Z')||(c>='a'&&c<='z')||(c>='0'&&c<='9')||c==' '||c=='_'||c=='-'){if(n||c!=' ')clean[n++]=c;}}while(n&&clean[n-1]==' ')clean[--n]=0;if(n){memcpy(sls_localNick,clean,sizeof(clean));sls_profileError=!sls_profileSave();return !sls_profileError;}}
#endif
 return false;
}
static u32 sls_textColor;
static bool sls_ready=false,sls_active=false,sls_leaving=false,sls_detailFailed=false;
static u64 sls_clock=0,sls_refreshUntil=0;
static bool sls_preparing=false;static unsigned sls_prepareRevision=0;static int sls_prepareTried=0;static bool sls_initialPrepare=false,sls_entryRefresh=false;static float sls_cardsAge=1.05f;static u64 sls_listSelectedAt=0,sls_entrySettledAt=0;
static float sls_age=0,sls_scroll=0,sls_scrollTarget=0,sls_velocity=0,sls_div=0,sls_zoom=0;
static bool sls_scrollAnimating=false;
static SLDpadRepeat sls_dpad;
static int sls_selected=0,sls_touch=0,sls_startY=0,sls_lastY=0,sls_startX=0,sls_candidate=-1;
static bool sls_dragged=false,sls_settings=false;
/* Separate from the cache policy: automatic full-resolution photo confirmation. */
static bool sls_autoLoad=true;
static void sls_loadAuto(void){sls_autoLoad=slsettings_readScene().autoload!=0;}
static void sls_toggleAuto(void){SLSScenePrefs p=slsettings_readScene();p.autoload=!sls_autoLoad;if(slsettings_writeScene(&p))sls_autoLoad=p.autoload!=0;}
static int sls_cacheDraft=0;
static int sls_statDraft=-1,sls_statCount=0,sls_statTarget=0;
static unsigned long long sls_statBytes=0,sls_statEstimate=0;
static u64 sls_statAt=0;
static void sls_updateStats(u64 now){if(sls_statDraft==sls_cacheDraft&&now>=sls_statAt&&now-sls_statAt<1000)return;int old=slfc_policy;slfc_policy=sls_cacheDraft;slf_cacheStats(&sls_statCount,&sls_statBytes,&sls_statTarget,&sls_statEstimate,&slf_feed);slfc_policy=old;sls_statDraft=sls_cacheDraft;sls_statAt=now;}

/* Local dummy metadata. Each entry points to its most-liked sample photo. */
static const struct {const char *nick,*title,*line2,*count,*date;int photo,likes;} sls_entries[]={
 {"Anonymous","Launch Gallery","Line 2","20 photos","December 2026",0,48},
 {"Anonymous","Little Encounters","","20 photos","December 2026",2,35},
 {"Marina","After Hours","","20 photos","November 2026",1,27},
 {"Pixel","Everyday Moments","","20 photos","November 2026",0,19},
 {"Anonymous","City Lights","","20 photos","October 2026",1,15},
 {"Luna","Small Adventures","","20 photos","October 2026",2,12},
 {"Alex","Through the Lens","","20 photos","September 2026",0,8},
 {"Anonymous","Memories","","20 photos","August 2026",1,5}
};
#define SLS_N ((int)(sizeof(sls_entries)/sizeof(sls_entries[0])))
#ifdef SLF_HOST_TEST
#define SLS_VISIBLE_COUNT SLS_N
#else
#define SLS_VISIBLE_COUNT (slf_index.count)
#endif
#define SLS_MAX_SCROLL (fmaxf(0,(SLS_VISIBLE_COUNT-1)*80.f+87.f-190.f))
static u64 sls_pageRetry=0;
static int sls_retryLib=-1,sls_openWanted=-1;static bool sls_openStarted=false;
static float sls_wheelRatio(void){return SLS_MAX_SCROLL>0?sls_scroll/SLS_MAX_SCROLL:0;}
static int sls_featured(int i){
 /* A gallery contains three local example photos; its assigned featured
    candidate has the highest dummy like count. Later replace with feed data. */
 int best=0,bestLikes=-1;for(int p=0;p<3;p++){int likes=p==sls_entries[i].photo?sls_entries[i].likes:2+p;if(likes>bestLikes){best=p;bestLikes=likes;}}return best;
}
static bool sls_load(void){
 if(sls_ready)return true;
 if(!C3D_TexInit(&sls_tex,SLS_W,SLS_H,GPU_RGBA8))return false;
 if(!slasset_read("romfs:/social/atlas.bin",sls_tex.data,(size_t)SLS_W*SLS_H*4)){C3D_TexDelete(&sls_tex);return false;}
 if(!C3D_TexInit(&sls_fontTex,SLS_FW,SLS_FH,GPU_A8)){C3D_TexDelete(&sls_tex);return false;}
 if(!slasset_read("romfs:/social/font.bin",sls_fontTex.data,(size_t)SLS_FW*SLS_FH)){C3D_TexDelete(&sls_fontTex);C3D_TexDelete(&sls_tex);return false;}
 C3D_TexFlush(&sls_tex);C3D_TexFlush(&sls_fontTex);
 C3D_TexSetFilter(&sls_tex,GPU_NEAREST,GPU_NEAREST);C3D_TexSetFilter(&sls_fontTex,GPU_LINEAR,GPU_LINEAR);sls_ready=true;return true;
}
#if defined(__3DS__) && defined(SLF_NATIVE_NETWORK) && !defined(SLF_HOST_TEST)
#define SLFILM_GPU 1
#endif
#include "slfilmstrip.h"
static bool sls_sceneSettings=false;static int sls_sceneFocus=0;
#ifdef SLFILM_GPU
static int sls_slideFrom=-1,sls_slideDir=1;static float sls_sceneSlide=1;
static void sls_transition(int previous,int next){if(previous==next||previous<0||next<0)return;sls_slideFrom=previous;sls_slideDir=next>previous?1:-1;sls_sceneSlide=0;}
static int *sls_sceneValue(int i){switch(i){case 0:return &slfilm_dustCount;case 1:return &slfilm_dustStrength;case 2:return &slfilm_boost;case 3:return &slfilm_depth;case 4:return &slfilm_idlePercent;default:return NULL;}}
static const int sls_sceneMin[]={0,0,1,1,0},sls_sceneMax[]={32,100,4,4,100},sls_sceneStep[]={2,10,1,1,10};
static bool sls_sceneSet(int i,int v){int*p=sls_sceneValue(i);if(!p)return false;v=slsettings_clip(v,sls_sceneMin[i],sls_sceneMax[i]);if(*p==v)return false;*p=v;return true;}
static void sls_sceneAdjust(int dir){int i=sls_sceneFocus;int*p=sls_sceneValue(i);if(p&&sls_sceneSet(i,*p+dir*sls_sceneStep[i]))slfilm_configSave();}

#endif
static void ss84_release(void);
static void sls_close(void){ss84_release();slfilm_free();slf_suspend();if(sls_ready){C3D_TexDelete(&sls_tex);C3D_TexDelete(&sls_fontTex);}sls_ready=false;}
static void sls_glyph(SLSRect r,float x,float y,float z){
 if(!r.w||!r.h)return;
 Tex3DS_SubTexture sub={r.w,r.h,(float)r.x/SLS_FW,1.f-(float)r.y/SLS_FH,(float)(r.x+r.w)/SLS_FW,1.f-(float)(r.y+r.h)/SLS_FH};
 C2D_Image im={&sls_fontTex,&sub};C2D_ImageTint tint;C2D_PlainImageTint(&tint,sls_textColor,1.f);C2D_DrawImageAt(im,x,y,z,&tint,1,1);
}
static void sls_drawRect(SLSRect r,float x,float y,float z,float scale){
 if(!sls_ready||!r.w||!r.h||y+r.h*scale<=0||y>=240)return;
 Tex3DS_SubTexture sub={r.w,r.h,(float)r.x/SLS_W,1.f-(float)r.y/SLS_H,(float)(r.x+r.w)/SLS_W,1.f-(float)(r.y+r.h)/SLS_H};
 C2D_Image im={&sls_tex,&sub};C2D_DrawImageAt(im,x,y,z,NULL,scale,scale);
}
static void sls_sprite(int id,float x,float y,float z){sls_drawRect(sls_rects[id],x,y,z,1);}
static unsigned int sls_utf8(const unsigned char **p){
 const unsigned char *s=*p;unsigned int c=*s++;int n=0;
 if(c<128){*p=s;return c;}if(c>=0xc2&&c<=0xdf){c&=31;n=1;}else if(c>=0xe0&&c<=0xef){c&=15;n=2;}else if(c>=0xf0&&c<=0xf4){c&=7;n=3;}else{*p=s;return 0xfffd;}
 for(int i=0;i<n;i++){if((*s&0xc0)!=0x80){*p=s;return 0xfffd;}c=(c<<6)|(*s++&63);}*p=s;return c;
}
static const SLSGlyph *sls_find(int font,unsigned int cp){
 const SLSGlyph *g=font==0?sls_font_medium:font==1?sls_font_bold:sls_font_title;
 int lo=0,hi=font==0?sizeof(sls_font_medium)/sizeof(*g):font==1?sizeof(sls_font_bold)/sizeof(*g):sizeof(sls_font_title)/sizeof(*g);
 while(lo<hi){int m=lo+(hi-lo)/2;if(g[m].cp==cp)return &g[m];if(g[m].cp<cp)lo=m+1;else hi=m;}return NULL;
}
#include "slcommunity_kerning.h"
static float sls_kern(int font,unsigned prev,unsigned cp){return font<2&&prev>=32&&prev<127&&cp>=32&&cp<127?slc_kern[font][prev-32][cp-32]/64.f:0;}
static void sls_text(int font,const char *text,float x,float baseline,float right,float z){
 const unsigned char *p=(const unsigned char*)text;unsigned prev=0;
 while(*p){const unsigned char *start=p;unsigned int cp=sls_utf8(&p);const SLSGlyph *g=sls_find(font,cp);x+=sls_kern(font,prev,cp);prev=cp;
  if(!g){char fallback[5]={0};size_t n=p-start;if(n>4)n=4;memcpy(fallback,start,n);float w=font==2?13:8;if(x+w>right)break;printTextZ(fallback,x,baseline-w,z,font==2?.45f:.28f,sls_textColor);x+=w;continue;}
  if(x+g->advance>right)break;
  sls_glyph(g->r,x+g->ox,baseline+g->oy,z);x+=g->advance;
 }
}
static int sls_titleWrap(const char*title,char a[81],char b[81]){const unsigned char*start=(const unsigned char*)title,*p=start,*last=start,*space=NULL;float width=0;while(*p){const unsigned char*q=p;unsigned cp=sls_utf8(&p);const SLSGlyph*g=sls_find(2,cp);float w=g?g->advance:13;if(width+w>128){p=q;break;}width+=w;last=p;if(cp==32)space=q;}if(!*p){snprintf(a,81,"%s",title);b[0]=0;return 1;}const unsigned char*split=space&&space>start?space:last;size_t n=split-start;if(n>80)n=80;memcpy(a,start,n);a[n]=0;while(*split==' ')split++;snprintf(b,81,"%s",split);return *b?2:1;}
static float sls_bounce(float t){t=slh_clamp(t,0,1);if(t>=1)return 0;/* door: accelerated fall, then two small damped rebounds */
 if(t<.68f){float u=t/.68f;return 1-u*u*u;}float u=(t-.68f)/.32f;return -.026f*expf(-3*u)*sinf(3.14159265f*2*u);}
static bool sls_begin(void){if(!sls_load()){clearThumbs();if(!sls_load()){clearPreview();releaseHeldPreview();galleryPreviewRequest=-1;if(!sls_load())return false;}}sls_profileLoad();sls_loadAuto();sls_active=true;sls_leaving=false;sls_age=0;sls_preparing=true;sls_initialPrepare=true;sls_prepareRevision=0;sls_prepareTried=0;sls_listSelectedAt=osGetTime();sls_clock=osGetTime();sls_touch=0;sls_velocity=0;sls_scrollTarget=sls_scroll;sls_scrollAnimating=false;sls_dpad=(SLDpadRepeat){0};sls_settings=false;sls_pageRetry=0;sls_retryLib=-1;sls_openWanted=-1;sls_detailFailed=false;sls_cardsAge=0;sls_entryRefresh=false;sls_entrySettledAt=0;
#ifdef SLF_NATIVE_NETWORK
 slfilm_configLoad();
#ifdef SLFILM_GPU
 sls_sceneSettings=false;sls_sceneSlide=1;sls_slideFrom=-1;slfilm_motionState=(SLFMotion){.zoom=1,.view=-1};
#endif
#else
 slf_refreshEntry();sls_cardsAge=1.05f;
#endif
 return true;}
static void sls_reveal(void){if(SLS_MAX_SCROLL<=0)return;int previous=sls_selected;sls_selected=SLS_VISIBLE_COUNT<=1?0:sls_scroll>=SLS_MAX_SCROLL-.5f?SLS_VISIBLE_COUNT-1:(int)slh_clamp(roundf(sls_scroll/80),0,SLS_VISIBLE_COUNT-1);if(previous!=sls_selected){sls_listSelectedAt=osGetTime();
#ifdef SLFILM_GPU
 slfilm_returnLib=-1;sls_transition(previous,sls_selected);
#endif
 }}
static void sls_choose(int i){
 int previous=sls_selected;sls_selected=(int)slh_clamp(i,0,fmaxf(0,SLS_VISIBLE_COUNT-1));if(previous!=sls_selected){sls_listSelectedAt=osGetTime();
#ifdef SLFILM_GPU
 slfilm_returnLib=-1;sls_transition(previous,sls_selected);
#endif
 }
 float y=sls_selected*80.f,target=sls_scrollAnimating?sls_scrollTarget:sls_scroll;
 /* Keep selected card within the header/footer band, moving only as far as needed. */
 if(y<target)target=y;
 else if(y+87>target+190)target=y+87-190;
 sls_scrollTarget=slh_clamp(target,0,SLS_MAX_SCROLL);sls_velocity=0;
 sls_scrollAnimating=fabsf(sls_scrollTarget-sls_scroll)>.01f;
}
static void sls_slide(float dt){
 if(!sls_scrollAnimating)return;
 sls_scroll+=(sls_scrollTarget-sls_scroll)*(1-expf(-16.f*dt));
 if(fabsf(sls_scrollTarget-sls_scroll)<.35f){sls_scroll=sls_scrollTarget;sls_scrollAnimating=false;}
}

#include "slsocial_settings_assets.h"
static C3D_Tex ss84_tex;
static bool ss84_ready=false;
static int ss84_focus=0;
#ifdef SL_SOCIAL_CACHE_UI
static int ss99_page=0,ss99_focus=0,ss99_mode=0,ss99_count=10;
static bool ss99_applyPending=false;
static void ss99_change(int p);
#endif
static bool ss84_cacheDrag=false;
static int ss84_side=0,ss84_pressed=-1;
static bool ss84_sceneDrag=false;
#ifdef SL_SOCIAL_CACHE_UI
static void ss99_change(int p){ss99_page=(p+3)%3;sls_sceneSettings=ss99_page==2;ss99_focus=0;ss84_focus=0;ss84_pressed=-1;ss84_cacheDrag=false;ss84_side=0;}
#endif
#ifdef SLFILM_GPU
static bool ss84_sceneChanged=false;
#endif
static bool ss84_load(void){if(ss84_ready)return true;if(!C3D_TexInit(&ss84_tex,256,128,GPU_RGBA8))return false;if(!slasset_read("romfs:/social/settings84.bin",ss84_tex.data,256*128*4)){C3D_TexDelete(&ss84_tex);return false;}C3D_TexFlush(&ss84_tex);C3D_TexSetFilter(&ss84_tex,GPU_NEAREST,GPU_NEAREST);return ss84_ready=true;}
static void ss84_crop(int id,int sx,int sy,int sw,int sh,float x,float y,float w,float h,float z){if(!ss84_ready||sw<=0||sh<=0||w<=0||h<=0)return;const short*r=ss84_rect[id];Tex3DS_SubTexture sub={(unsigned short)sw,(unsigned short)sh,(r[0]+sx)/256.f,1-(r[1]+sy)/128.f,(r[0]+sx+sw)/256.f,1-(r[1]+sy+sh)/128.f};C2D_Image im={&ss84_tex,&sub};C2D_DrawImageAt(im,x,y,z,NULL,w/sw,h/sh);}
static void ss84_sprite(int id,int x,int y,float z){const short*r=ss84_rect[id];ss84_crop(id,0,0,r[2],r[3],x,y,r[2],r[3],z);}
static void ss84_frame(float x,float y,float w,float h){if(!ss84_load()){C2D_DrawRectSolid(x,y,.92f,w,h,C2D_Color32(250,250,247,204));return;}const int sx[]={0,16,136,152},sy[]={0,16,43,72};float dx[]={x,x+16,x+w-16,x+w},dy[]={y,y+16,y+h-29,y+h};for(int j=0;j<3;j++)for(int i=0;i<3;i++)ss84_crop(SS84_FRAME,sx[i],sy[j],sx[i+1]-sx[i],sy[j+1]-sy[j],dx[i],dy[j],dx[i+1]-dx[i],dy[j+1]-dy[j],.92f);}
static void ss84_label(const char*text,float x,float y,float right,bool focus){u32 col=focus?C2D_Color32(67,135,169,255):C2D_Color32(37,37,37,255);
#ifdef SL_SHARED_FONT12
 sl12_draw(text,x,y,right,col,.96f);
#else
 sls_textColor=col;sls_text(1,text,x,y,right,.96f);
#endif
}
static float ss84_fontWidth(int font,const char*text){float w=0;unsigned prev=0;const unsigned char*p=(const unsigned char*)text;while(*p){unsigned cp=sls_utf8(&p);const SLSGlyph*g=sls_find(font,cp);w+=sls_kern(font,prev,cp)+(g?g->advance:8);prev=cp;}return w;}
static float ss84_textWidth(const char*text){return ss84_fontWidth(0,text);}
static void ss84_nick(char out[48]){char id[10];if(slf_userId[0])snprintf(id,sizeof id,"#%.8s",slf_userId);else id[0]=0;char nick[21];snprintf(nick,sizeof nick,"%.16s",sls_localNick);size_t n=strlen(nick);while(n&&ss84_textWidth(nick)+ss84_textWidth(id)>217)nick[--n]=0;snprintf(out,48,"%s%s",nick,id);}
#ifdef SL_SOCIAL_CACHE_UI
/* Citro2D draw of the same home atlas sprite; slh_sprite uses a separate GPU batch. */
static void ss99_dots(void){
 int y=ss99_page==0?96:105;
 for(int i=0;i<3;i++){
#ifndef SLF_HOST_TEST
  if(slh_texReady){int id=i==ss99_page?SLH_EMPTY_DOT:SLH_FULL_DOT;Tex3DS_SubTexture sub={7,7,slh_assets[id].x/(float)SLH_ATLAS_W,1.f-slh_assets[id].y/(float)SLH_ATLAS_H,(slh_assets[id].x+7)/(float)SLH_ATLAS_W,1.f-(slh_assets[id].y+7)/(float)SLH_ATLAS_H};C2D_Image im={&slh_tex,&sub};C2D_DrawImageAt(im,27,y+i*12,.99f,NULL,1,1);continue;}
#endif
  C2D_DrawCircleSolid(30.5f,y+3.5f+i*12,.99f,3.f,i==ss99_page?blue:dark);
 }
}
static void ss99_labelValue(const char*label,const char*value,int x,int y,int right,bool focus){
 ss84_label(label,x,y,right,focus);
#ifdef SL_SHARED_FONT12
 float w=sl12_width(label);
#else
 float w=ss84_fontWidth(1,label);
#endif
 sls_textColor=focus?C2D_Color32(67,135,169,255):C2D_Color32(37,37,37,255);sls_text(0,value,x+w+3,y,right,.96f);
}
static int ss99_recentIndex(void){static const int n[]={3,5,10,20};int i=0;while(i<3&&n[i]<ss99_count)i++;return i;}
#endif
static void ss84_arrow(int x,int y,bool right,bool focus,bool pressed){
 int id=right?(pressed?SS84_RIGHTPRESS:focus?SS84_RIGHTSEL:SS84_RIGHT):(pressed?SS84_LEFTPRESS:focus?SS84_LEFTSEL:SS84_LEFT);
 ss84_sprite(id,x,y,.96f);
}
static void ss84_arrows(int x,int y,int right,int focus){ss84_arrow(x,y,false,focus&&ss84_side==0,focus&&ss84_pressed==0);ss84_arrow(right,y,true,focus&&ss84_side==1,focus&&ss84_pressed==1);}
/* Same native artwork and 7/3/7 track slices as the Image Editor. */
static void ss84_trackPart(int id,int n,int x,int y,float z){if(n>0)ss84_crop(id,0,0,n,11,x,y,n,11,z);}
static void ss84_slider(int x,int y,int w,float f){
 f=slh_clamp(f,0,1);int fill=(int)roundf(f*w);
 ss84_trackPart(SS84_BACKL,7,x,y+4,.94f);
 for(int i=7;i<w-7;i+=3)ss84_trackPart(SS84_BACKM,w-7-i<3?w-7-i:3,x+i,y+4,.94f);
 ss84_trackPart(SS84_BACKR,7,x+w-7,y+4,.94f);
 ss84_trackPart(SS84_FRONTL,fill<7?fill:7,x,y+4,.945f);
 int end=fill<w-7?fill:w-7;
 for(int i=7;i<end;i+=3)ss84_trackPart(SS84_FRONTM,end-i<3?end-i:3,x+i,y+4,.945f);
 if(fill>w-7)ss84_trackPart(SS84_FRONTR,fill-(w-7),x+w-7,y+4,.945f);
 ss84_sprite(SS84_KNOB,x+(int)roundf(f*(w-22)),y-1,.95f);
}
#include "slui_filter_button.h"
#if defined(SLF_NATIVE_NETWORK) && !defined(SLF_HOST_TEST)
/* Frozen backdrop: same rotated BGR framebuffer convention as the existing loading snapshot.
 * Separable binomial blur on half-resolution samples approximates 2px sigma on screen. */
static C3D_Tex ss84_blur;static bool ss84_blurReady=false;
static void ss84_releaseBlur(void){if(ss84_blurReady){C3D_TexDelete(&ss84_blur);ss84_blurReady=false;}}
static unsigned ss84_tile(int x,int y){unsigned m=0;for(int b=0;b<3;b++)m|=(((x>>b)&1)<<(2*b))|(((y>>b)&1)<<(2*b+1));return ((y/8)*32+x/8)*64+m;}
static void ss84_capture(void){ss84_releaseBlur();u16 w=0,h=0;u8*fb=gfxGetFramebuffer(GFX_BOTTOM,GFX_LEFT,&w,&h);if(!fb||w!=240||h!=320)return;unsigned char*tmp=malloc(160*120*3*2);if(!tmp)return;if(!C3D_TexInit(&ss84_blur,256,128,GPU_RGB565)){free(tmp);return;}GSPGPU_InvalidateDataCache(fb,(u32)w*h*3);unsigned char*hor=tmp+160*120*3;for(int y=0;y<120;y++)for(int x=0;x<160;x++)for(int c=0;c<3;c++){unsigned v=0;for(int dy=0;dy<2;dy++)for(int dx=0;dx<2;dx++)v+=fb[((x*2+dx)*240+239-y*2-dy)*3+c];tmp[(y*160+x)*3+c]=(v+2)/4;}static const int k[5]={1,4,6,4,1};for(int y=0;y<120;y++)for(int x=0;x<160;x++)for(int c=0;c<3;c++){unsigned v=0;for(int i=-2;i<=2;i++){int xx=x+i;if(xx<0)xx=0;if(xx>159)xx=159;v+=k[i+2]*tmp[(y*160+xx)*3+c];}hor[(y*160+x)*3+c]=(v+8)/16;}u16*out=ss84_blur.data;memset(out,0,256*128*2);for(int y=0;y<120;y++)for(int x=0;x<160;x++){unsigned v[3]={0};for(int i=-2;i<=2;i++){int yy=y+i;if(yy<0)yy=0;if(yy>119)yy=119;for(int c=0;c<3;c++)v[c]+=k[i+2]*hor[(yy*160+x)*3+c];}out[ss84_tile(x,y)]=(u16)((((v[2]+8)/16>>3)<<11)|(((v[1]+8)/16>>2)<<5)|((v[0]+8)/16>>3));}free(tmp);C3D_TexFlush(&ss84_blur);C3D_TexSetFilter(&ss84_blur,GPU_LINEAR,GPU_LINEAR);ss84_blurReady=true;}
static void ss84_blurRect(int x,int y,int w,int h){if(!ss84_blurReady)return;Tex3DS_SubTexture sub={(u16)w,(u16)h,x/512.f,1-y/256.f,(x+w)/512.f,1-(y+h)/256.f};C2D_Image im={&ss84_blur,&sub};C2D_DrawImageAt(im,x,y,.91f,NULL,1,1);}
static void ss84_backdrop(void){ss84_blurRect(25,35,270,144);}
#else
static void ss84_releaseBlur(void){}static void ss84_capture(void){}static void ss84_backdrop(void){}
#endif
static void ss84_openSettings(void){
#ifdef SL_SOCIAL_CACHE_UI
 slf_prefLoad();ss99_mode=slf_prefMode;ss99_count=slf_prefCount;ss99_change(0);
#endif
 sls_settings=true;sls_sceneSettings=false;ss84_focus=0;sls_sceneFocus=0;ss84_side=0;ss84_pressed=-1;sls_cacheDraft=slfc_policy;sls_statDraft=-1;ss84_cacheDrag=false;ss84_capture();}
static void ss84_finishSceneDrag(void){
#ifdef SLFILM_GPU
 if(ss84_sceneChanged){slfilm_configSave();}
 ss84_sceneChanged=false;
#endif
 ss84_sceneDrag=false;
}
static void ss84_closeSettings(void){ss84_finishSceneDrag();sls_settings=false;sls_sceneSettings=false;ss84_cacheDrag=false;ss84_releaseBlur();}
static void ss84_release(void){ss84_releaseBlur();if(ss84_ready){C3D_TexDelete(&ss84_tex);ss84_ready=false;}}

#include "slcommunity_ui.h"
#include "slsdetail.h"
static bool sls_requestOpen(void){if(sld_enter()){sls_openWanted=-1;return true;}
 if(sld_entryError){sls_openWanted=-1;
#ifdef SLF_NATIVE_NETWORK
 slr_post(sld_entryError,false);
#endif
 return false;}
#ifndef SLF_HOST_TEST
 if(sls_selected>=0&&sls_selected<slf_index.count){sls_openWanted=sls_selected;sls_openStarted=false;if(!slf_busy())sls_openStarted=slf_openPage(sls_selected,0);}
#endif
 return false;}

static void sls_input(u32 down,u32 held,u32 up){
 u64 now=osGetTime();float dt=slh_clamp((now-sls_clock)*.001f,0,.05f);sls_clock=now;
 sls_age=slh_clamp(sls_age+(sls_leaving?-dt:dt),0,1.05f);if(!sls_preparing||!sls_initialPrepare)sls_cardsAge=slh_clamp(sls_cardsAge+(sls_leaving?-dt:dt),0,1.05f);
 if(sls_leaving){if(sls_age<=0){sls_active=false;sls_leaving=false;sls_close();slh_resetClock();}return;}
 /* Handle close before any potentially expensive cache or network completion. */
 if(sls_settings&&!sld_open&&(down&KEY_B)){
#ifdef SL_SOCIAL_CACHE_UI
 if(ss99_page!=0){ss84_finishSceneDrag();ss99_change(0);return;}
#endif
 if(sls_sceneSettings){
ss84_finishSceneDrag();
 sls_sceneSettings=false;return;}ss84_closeSettings();sls_touch=0;return;}
 slf_poll(sld_open&&sld_live);
#ifdef SL_SOCIAL_CACHE_UI
 if(slf_thread&&slf_job==16&&(down||held||up)&&!sls_settings)slf_requestStop();
#endif
#ifdef SLF_NATIVE_NETWORK
 if(sls_settings)slfilm_stopMic();else if(!sls_leaving)slfilm_tick(dt);
#ifdef SLFILM_GPU
 sls_sceneSlide=fminf(1,sls_sceneSlide+dt/.42f);
 int sid=sld_count?sld_order[sld_selected]:-1;bool full=sld_open&&sid>=0&&sid==sld_confirmed&&slf_loaded==sid&&slf_texReady;
 if(!sls_settings)slfm_motion(&slfilm_motionState,sld_open,sid,slf_feed.count,sid>=0&&sid==sld_confirmed,full,(float)fmod(slfilm_phase/80+2,fmaxf(1,slf_feed.count)),dt);
#endif
 if(!sld_open&&sls_preparing){if(sls_initialPrepare)slf_restoreCover(sls_selected);if(down&KEY_B){sls_leaving=true;sls_preparing=false;return;}if(sls_initialPrepare&&!sls_entryRefresh){if(sls_age<1.05f)return;if(!sls_entrySettledAt)sls_entrySettledAt=now;if(now-sls_entrySettledAt<500)return;sls_entryRefresh=true;slf_refreshEntry();}if(slf_busy())return;if(sls_prepareRevision!=slf_index.revision){sls_prepareRevision=slf_index.revision;sls_prepareTried=0;}int n=slf_index.count<3?slf_index.count:3;for(int i=0;i<n;i++){if(slf_restoreCover(i))continue;if(!(sls_prepareTried&(1<<i))){sls_prepareTried|=1<<i;if(slf_openCachedPage(i,0))return;}}sls_preparing=false;if(sls_initialPrepare){sls_cardsAge=0;bool complete=true;for(int i=0;i<n;i++)if(slf_index.libs[i].count&&!slf_hasCover(i))complete=false;slr_post(!slf_index.count?slf_status:complete?"Libraries ready":"Some library covers unavailable",false);}sls_initialPrepare=false;return;}
#endif
#ifndef SLF_HOST_TEST
 if(!sld_open){if(!sls_settings&&!down&&!held&&!up&&!sls_touch){slf_restoreCover(sls_selected);slf_restoreCover(sls_selected-1);slf_restoreCover(sls_selected+1);}sls_selected=(int)slh_clamp(sls_selected,0,fmaxf(0,SLS_VISIBLE_COUNT-1));sls_scroll=slh_clamp(sls_scroll,0,SLS_MAX_SCROLL);sls_scrollTarget=slh_clamp(sls_scrollTarget,0,SLS_MAX_SCROLL);if(!sls_settings&&sls_openWanted<0&&SLS_VISIBLE_COUNT>0&&!slf_busy()&&(!slf_hasCover(sls_selected)||now>=sls_listSelectedAt+500)&&(slf_current!=sls_selected||!slf_atlasReady||(slf_page!=0
#ifdef SLFILM_GPU
 &&slfilm_returnLib!=sls_selected
#endif
 ))&&(sls_retryLib!=sls_selected||now>=sls_pageRetry)){sls_retryLib=sls_selected;sls_pageRetry=now+5000;slf_openBrowsePage(sls_selected,0,now);}}
#endif
 if(!sls_settings&&!down&&!held&&!up
#ifdef SLFILM_GPU
 &&(slfilm_motionState.morph<=.002f||slfilm_motionState.morph>=.998f)
#endif
 )slf_cacheTick();
#ifdef SL_SOCIAL_CACHE_UI
 if(ss99_applyPending&&!slf_busy()){ss99_applyPending=false;slf_prefApply(ss99_mode,ss99_count);slf_cacheCycle(sls_cacheDraft-slfc_policy);slf_cacheTick();}
 if(!ss99_applyPending&&!down&&!held&&!up&&!sld_open&&sls_openWanted<0&&sls_age>=1.05f&&(!sls_settings||ss99_page==1)&&now-sls_listSelectedAt>=1200)slf_prefTick();
#endif
 if(sls_age<1.05f||sls_cardsAge<.68f)return;
#ifndef SLF_HOST_TEST
 if(sls_openWanted>=0&&!sld_open){if((down&KEY_B)||sls_openWanted!=sls_selected){sls_openWanted=-1;}else if(!slf_busy()){if(slf_current==sls_openWanted&&slf_page==0){if(sld_enter()){sls_openWanted=-1;sls_detailFailed=false;return;}if(sld_entryError){sls_openWanted=-1;sls_detailFailed=true;sls_refreshUntil=now+8000;
#ifdef SLF_NATIVE_NETWORK
 slr_post(sld_entryError,false);
#endif
 return;}}if(!sls_openStarted){sls_openStarted=slf_openPage(sls_openWanted,0);}else{sls_openWanted=-1;sls_detailFailed=true;sls_refreshUntil=now+1800;}}}
#endif
 if(sld_open){sld_input(down,held,up,dt,now);return;}
 if(down&KEY_B){if(sls_settings){sls_settings=false;return;}sls_leaving=true;sls_touch=0;return;}
 if(sls_settings){
  sls_dpad=(SLDpadRepeat){0};
#ifdef SL_SOCIAL_CACHE_UI
  if(down&(KEY_L|KEY_R|KEY_Y)){ss84_finishSceneDrag();ss99_change(ss99_page+((down&KEY_L)?-1:1));return;}
  if(down&KEY_TOUCH){touchPosition q;hidTouchRead(&q);int y=ss99_page==0?96:105;if(q.px>=23&&q.px<39&&q.py>=y-3&&q.py<y+33){ss84_finishSceneDrag();ss99_change((q.py-y+3)/12);return;}}
  if(ss99_page==1){
   if(down&KEY_DUP)ss99_focus=(ss99_focus+3)%4;
   if(down&KEY_DDOWN)ss99_focus=(ss99_focus+1)%4;
   if(up&(KEY_A|KEY_TOUCH))ss84_pressed=-1;
   if(down&KEY_DLEFT)ss84_side=0;
   if(down&KEY_DRIGHT)ss84_side=1;
   int dir=(down&KEY_A)&&ss99_focus<3?(ss84_side?1:-1):0;bool apply=(down&KEY_A)&&ss99_focus==3;
   if(down&KEY_X)apply=true;
   if(down&KEY_TOUCH){touchPosition q;hidTouchRead(&q);if(q.px>=40&&q.px<165&&q.py>=55&&q.py<158){int row=(q.py-55)/41;if(row<3&&q.py<55+row*41+22){ss99_focus=row;if(q.px<62||q.px>=145){ss84_side=q.px>=145;dir=ss84_side?1:-1;}else{float f=slh_clamp((q.px-73)/57.f,0,1);static const int n[]={3,5,10,20};if(row==0)ss99_mode=(int)roundf(f*2);else if(row==1)ss99_count=n[(int)roundf(f*3)];else sls_cacheDraft=(int)roundf(f*3);}}}else if(q.px>=40&&q.px<160&&q.py>=160&&q.py<182){ss99_focus=3;apply=true;}else if(q.py>=217&&q.px<81){ss84_closeSettings();return;}}
   if(dir){ss84_pressed=ss84_side;if(ss99_focus==0)ss99_mode=(ss99_mode+3+dir)%3;else if(ss99_focus==1){static const int n[]={3,5,10,20};ss99_count=n[(ss99_recentIndex()+4+dir)%4];}else if(ss99_focus==2)sls_cacheDraft=(sls_cacheDraft+4+dir)%4;}
   if(apply){ss99_applyPending=true;if(slf_thread&&slf_job==16)slf_requestStop();}
   sls_updateStats(now);
   return;
  }
#else
  if(down&KEY_Y){ss84_finishSceneDrag();sls_sceneSettings=!sls_sceneSettings;ss84_cacheDrag=false;ss84_side=0;return;}
#endif
  if(sls_sceneSettings){
#ifdef SLFILM_GPU
   const int rows=6;
#else
   const int rows=1;
#endif
   if(!ss84_sceneDrag&&(down&KEY_DUP)){sls_sceneFocus=(sls_sceneFocus+rows-1)%rows;}
   if(!ss84_sceneDrag&&(down&KEY_DDOWN)){sls_sceneFocus=(sls_sceneFocus+1)%rows;}
   if(down&KEY_DLEFT)ss84_side=0;
   if(down&KEY_DRIGHT)ss84_side=1;
   int dir=(down&KEY_A)?(ss84_side?1:-1):0;
   if(up&(KEY_A|KEY_TOUCH))ss84_pressed=-1;
   if(down&KEY_TOUCH){touchPosition q;hidTouchRead(&q);
    if(q.py>=193&&q.px<110){ss84_finishSceneDrag();sls_sceneSettings=false;
#ifdef SL_SOCIAL_CACHE_UI
 ss99_change(0);
#endif
 return;}
    for(int i=0;i<rows;i++){int x=40+(i%2)*130,y=42+(i/2)*52;
     if(q.px>=x&&q.px<x+122&&q.py>=y+25&&q.py<y+46){sls_sceneFocus=i;if(q.px<x+20||q.px>=x+103){ss84_side=q.px>=x+103;dir=ss84_side?1:-1;}
#ifdef SLFILM_GPU
     else if(i<rows-1){ss84_sceneDrag=true;ss84_sceneChanged=false;}
#endif
     else dir=1;
     break;}}
   }
#ifdef SLFILM_GPU
   if(ss84_sceneDrag&&(held&KEY_TOUCH)){touchPosition q;hidTouchRead(&q);int i=sls_sceneFocus,x=40+(i%2)*130;float f=slh_clamp((q.px-x-33)/57.f,0,1);int v=sls_sceneMin[i]+(int)roundf(f*(sls_sceneMax[i]-sls_sceneMin[i])/sls_sceneStep[i])*sls_sceneStep[i];if(sls_sceneSet(i,v))ss84_sceneChanged=true;}
   if(ss84_sceneDrag&&(up&KEY_TOUCH)){ss84_finishSceneDrag();}
#endif
   if(dir)ss84_pressed=ss84_side;
   if(sls_sceneFocus==rows-1){if(dir)sls_toggleAuto();}
#ifdef SLFILM_GPU
   else if(dir)sls_sceneAdjust(dir);
#endif
   return;
  }
  bool edit=false,apply=false;
  #ifdef SL_SOCIAL_CACHE_UI
  if(down&(KEY_DUP|KEY_DDOWN))ss84_focus=1-ss84_focus;
#else
  if(down&KEY_DUP){ss84_focus=(ss84_focus+2)%3;}
  if(down&KEY_DDOWN){ss84_focus=(ss84_focus+1)%3;}
#endif
  if(up&(KEY_A|KEY_TOUCH))ss84_pressed=-1;
  if(ss84_focus==1){if(down&KEY_DLEFT)ss84_side=0;if(down&KEY_DRIGHT)ss84_side=1;}
  if(down&KEY_A){if(ss84_focus==0)edit=true;else if(ss84_focus==1){ss84_pressed=ss84_side;sls_cacheDraft=(sls_cacheDraft+(ss84_side?1:3))%4;apply=true;}else{sls_sceneSettings=true;ss84_side=0;
#ifdef SL_SOCIAL_CACHE_UI
 ss99_change(2);
#endif
 return;}}
  if(down&KEY_X)apply=true;
  if(down&KEY_TOUCH){touchPosition q;hidTouchRead(&q);if(q.py>=217&&q.px<81){ss84_closeSettings();return;}else if(q.px>=28&&q.px<291&&q.py>=57&&q.py<93){ss84_focus=0;edit=true;}else if(q.px>=40&&q.px<148&&q.py>=109&&q.py<136){ss84_focus=1;if(q.px<61){ss84_side=ss84_pressed=0;sls_cacheDraft=(sls_cacheDraft+3)%4;apply=true;}else if(q.px>=125){ss84_side=ss84_pressed=1;sls_cacheDraft=(sls_cacheDraft+1)%4;apply=true;}else {ss84_cacheDrag=true;sls_cacheDraft=(int)roundf(slh_clamp((q.px-64)/60.f,0,1)*3);}}
#ifndef SL_SOCIAL_CACHE_UI
 else if(q.px>=198&&q.px<292&&q.py>=144&&q.py<181){ss84_focus=2;sls_sceneSettings=true;return;}
#endif
 else if(q.px<18||q.px>302||q.py<29||q.py>186){ss84_closeSettings();return;}}
  if(ss84_cacheDrag&&(held&KEY_TOUCH)){touchPosition q;hidTouchRead(&q);sls_cacheDraft=(int)roundf(slh_clamp((q.px-64)/60.f,0,1)*3);}if(up&KEY_TOUCH){if(ss84_cacheDrag)apply=true;ss84_cacheDrag=false;}
  if(apply&&sls_cacheDraft!=slfc_policy)slf_cacheCycle(sls_cacheDraft-slfc_policy);
  if(edit){if(sls_editNick())slf_setNick(sls_localNick);sls_clock=osGetTime();sls_refreshUntil=sls_clock+5000;}
  sls_updateStats(now);return;
 }
 u32 nav=slDpadRepeat(&sls_dpad,down,held,now);
 if(nav&(KEY_DUP|KEY_DLEFT))sls_choose(sls_selected-1);
 if(nav&(KEY_DDOWN|KEY_DRIGHT))sls_choose(sls_selected+1);
 if(down&KEY_L)sls_choose(sls_selected-2);
 if(down&KEY_R)sls_choose(sls_selected+2);
 if(down&KEY_X){sls_pageRetry=0;slf_refresh();sls_preparing=true;sls_prepareRevision=0;sls_prepareTried=0;sls_detailFailed=false;sls_refreshUntil=now+1200;}
 if(down&KEY_A){if(!sls_requestOpen()){sls_detailFailed=true;sls_refreshUntil=now+(sld_entryError?8000:1800);}else sls_detailFailed=false;return;}
 circlePosition cp;hidCircleRead(&cp);if(osGet3DSliderState()<=.02f)sls_div=0; if(abs(cp.dx)>=abs(cp.dy)&&abs(cp.dx)>40&&osGet3DSliderState()>.02f)sls_div=slh_clamp(sls_div+(cp.dx>0?1:-1)*dt*10,-18,18);else if(abs(cp.dy)>40&&abs(cp.dy)>abs(cp.dx))sls_zoom=slh_clamp(sls_zoom+(cp.dy>0?1:-1)*dt*.6f,0,.25f);
 if(down&KEY_TOUCH){touchPosition t;hidTouchRead(&t);sls_startX=t.px;sls_startY=sls_lastY=t.py;sls_dragged=false;sls_velocity=0;sls_touch=0;sls_scrollAnimating=false;sls_scrollTarget=sls_scroll;
  float knob=41+162*sls_wheelRatio();
  if(t.px>=292&&t.py>=25&&t.py<=216&&fabsf(t.py-knob)<=12)sls_touch=1;
  else if(t.px>=8&&t.px<283&&t.py>=28&&t.py<217){sls_touch=2;sls_candidate=(int)floorf((t.py-27+sls_scroll)/80.f);}
  else if(t.py>=217)sls_touch=3;
 }
 if((held&KEY_TOUCH)&&sls_touch){touchPosition t;hidTouchRead(&t);
  if(sls_touch==1){sls_scroll=slh_clamp((t.py-41)/162.f,0,1)*SLS_MAX_SCROLL;sls_reveal();}
  else if(sls_touch==2){int dy=t.py-sls_lastY;if(abs(t.py-sls_startY)>5)sls_dragged=true;if(sls_dragged){sls_scroll=slh_clamp(sls_scroll-dy,0,SLS_MAX_SCROLL);sls_velocity=dt>.001f?slh_clamp(-dy/dt,-1200,1200):0;sls_reveal();}}
  sls_lastY=t.py;
 }
 if(up&KEY_TOUCH){if(sls_touch==2&&!sls_dragged&&sls_candidate>=0&&sls_candidate<SLS_VISIBLE_COUNT){sls_choose(sls_candidate);sls_touch=0;if(!sls_requestOpen()){sls_detailFailed=true;sls_refreshUntil=now+(sld_entryError?8000:1800);}else sls_detailFailed=false;return;}
  if(sls_touch==3&&sls_lastY>=217){if(sls_startX<81){ss84_openSettings();sls_updateStats(now);}else if(sls_startX>=246){slf_refresh();sls_preparing=true;sls_prepareRevision=0;sls_prepareTried=0;sls_refreshUntil=now+1200;}else{sls_zoom=0;sls_div=0;}}
  sls_touch=0;
 }
 if(!sls_touch)sls_slide(dt);
 if(!sls_touch&&!sls_scrollAnimating&&fabsf(sls_velocity)>2){sls_scroll=slh_clamp(sls_scroll+sls_velocity*dt,0,SLS_MAX_SCROLL);sls_velocity*=expf(-7*dt);if(sls_scroll==0||sls_scroll==SLS_MAX_SCROLL)sls_velocity=0;sls_reveal();}
}
static void sls_bottom(void){
 if(sld_open){sld_bottom();return;}
 float bgOff=roundf(240*sls_bounce(sls_age/.68f));
 sls_sprite(SLS_BG,0,bgOff,.10f);
 float off=fmaxf(bgOff,roundf(240*sls_bounce(sls_cardsAge/.68f)));
#ifdef SLF_NATIVE_NETWORK
 if(sls_preparing&&sls_initialPrepare){sls_sprite(SLS_FOOTER,0,bgOff,.70f);return;}
#endif
 C2D_Flush();int clipTop=(int)fmaxf(0,bgOff+28),clipBottom=(int)fminf(240,bgOff+217);
 if(clipTop<clipBottom){C3D_SetScissor(GPU_SCISSOR_NORMAL,240-clipBottom,0,240-clipTop,320);
  for(int i=0;i<SLS_VISIBLE_COUNT;i++){float y=roundf(27+80*i-sls_scroll+off);if(y+87<=clipTop||y>=clipBottom)continue;
#ifndef SLF_HOST_TEST
   sls_sprite(SLS_CARD_BOTTOM,8,y,.20f);if(!slf_drawLibraryCover(i,22,y+8,.25f)&&i==slf_current&&slf_page==0)slf_drawCover(22,y+8,.25f);sls_sprite(SLS_CARD_TOP,8,y,.30f);
   sls_textColor=i==sls_selected?C2D_Color32(66,138,179,255):C2D_Color32(71,70,64,255);
   char count[32];snprintf(count,sizeof(count),"%u photos",slf_index.libs[i].count);sls_text(1,count,118,y+24,267,.40f);sls_text(2,slf_index.libs[i].name,118,y+38,267,.40f);if(slf_index.libs[i].subtitle[0])sls_text(0,slf_index.libs[i].subtitle,118,y+53,267,.40f);
#else
   sls_sprite(SLS_CARD_BOTTOM,8,y,.20f);if(i==0&&slf_online){if(!slf_drawCover(22,y+8,.25f)){/* use card artwork, no unmasked photo */}}else sls_sprite(SLS_THUMB0+sls_featured(i),22,y+8,.25f);sls_sprite(SLS_CARD_TOP,8,y,.30f);
   sls_textColor=i==sls_selected?C2D_Color32(66,138,179,255):C2D_Color32(71,70,64,255);
   if(i==0&&slf_online){char count[24];snprintf(count,sizeof(count),"%d photos",slf_feed.count);sls_text(1,count,118,y+24,267,.40f);sls_text(2,"Online Gallery",118,y+38,267,.40f);sls_text(0,"Cloudflare feed",118,y+53,267,.40f);continue;}sls_text(1,sls_entries[i].count,118,y+24,267,.40f);sls_text(2,sls_entries[i].title,118,y+38,267,.40f);if(sls_entries[i].line2[0])sls_text(2,sls_entries[i].line2,118,y+51,267,.40f);sls_text(0,sls_entries[i].date,118,y+(sls_entries[i].line2[0]?63:50),267,.40f);
#endif
  }
  C2D_Flush();C3D_SetScissor(GPU_SCISSOR_DISABLE,0,0,0,0);
 }
 sls_sprite(SLS_FOOTER,0,bgOff,.70f);
#ifdef SL_SHARED_FONT12
 sl12_draw("SETTINGS",43-sl12_width("SETTINGS")*.5f,234+bgOff,80,C2D_Color32(37,37,37,255),.94f);
#endif
 sls_sprite(SLS_TRACK,302,32+bgOff,.75f);sls_sprite(SLS_WHEEL,296,32+bgOff+162*sls_wheelRatio(),.80f);
 char headerNick[21];snprintf(headerNick,sizeof(headerNick),"%s",sls_localNick);for(int i=0;headerNick[i];i++)if(headerNick[i]>='a'&&headerNick[i]<='z')headerNick[i]-=32;printHeaderDate(headerNick,98,8+bgOff,.90f,C2D_Color32(255,255,255,255));
 char counter[20];snprintf(counter,sizeof(counter),"%d/%d",SLS_VISIBLE_COUNT?sls_selected+1:0,SLS_VISIBLE_COUNT);printCounter(counter,309,8+bgOff,.90f,1,C2D_Color32(255,255,255,255));
 sls_textColor=C2D_Color32(71,70,64,255);
 char line[80];snprintf(line,sizeof(line),"CONVERGENCE:%+d  ZOOM:%d%%",(int)roundf(sls_div),(int)roundf(sls_zoom*100));
 printTextZ(line,90,223+bgOff,.94f,.35f,sls_textColor);printTextZ("REFRESH",255,223+bgOff,.95f,.35f,sls_textColor);
 if(sls_age>=1.05f&&sls_settings){
  ss84_load();
#ifdef SL_SOCIAL_CACHE_UI
  if(ss99_page==1){
#if defined(SLF_NATIVE_NETWORK) && !defined(SLF_HOST_TEST)
   ss84_blurRect(25,35,270,170);
#endif
   ss84_frame(18,29,284,183);ss99_dots();
   char line[80],count[16];const char* modes[]={"When viewed","First atlas","All atlases"};
   snprintf(count,sizeof count,"%d",ss99_count);
   const char* labels[]={"Offline atlas:","Recent galleries:","Photo cache:"};const char* vals[]={modes[ss99_mode],count,slfc_names[sls_cacheDraft]};
   float f[]={ss99_mode/2.f,ss99_recentIndex()/3.f,sls_cacheDraft/3.f};
   for(int i=0;i<3;i++){int y=50+i*41;ss99_labelValue(labels[i],vals[i],40,y,290,ss99_focus==i);ss84_arrows(41,y+6,145,ss99_focus==i);ss84_slider(63,y+6,79,f[i]);}
   ss84_label("APPLY CACHE",40,173,175,ss99_focus==3);
   sls_textColor=C2D_Color32(37,37,37,255);
   snprintf(line,sizeof line,"Saved: %d / %.2f MB",sls_statCount,sls_statBytes/1000000.0);sls_text(0,line,169,105,290,.96f);
   snprintf(line,sizeof line,"Target: %d",sls_statTarget);sls_text(0,line,169,139,290,.96f);
   snprintf(line,sizeof line,"~%.2f MB",sls_statEstimate/1000000.0);sls_text(0,line,169,153,290,.96f);
   snprintf(line,sizeof line,"%d/%d  %.1f MB %s",slf_prefDone,slf_prefTotal,slf_prefBytes/1000000.0,slf_prefRun?"Caching":"Idle");ss99_labelValue("Atlases:",line,40,199,290,false);
   return;
  }
  #endif
  if(sls_sceneSettings){
#if defined(SLF_NATIVE_NETWORK) && !defined(SLF_HOST_TEST)
 ss84_blurRect(25,35,270,170);
#endif
 ss84_frame(18,29,284,183);
 }else{ss84_backdrop();ss84_frame(18,29,284,157);}
#ifdef SL_SOCIAL_CACHE_UI
 ss99_dots();
#endif
  if(sls_sceneSettings){
#ifdef SLFILM_GPU
   const char* labels[]={"Dust Amount","Dust Opacity","Blow Speed","Room Depth","Dust Idle Speed","Autoload"};int values[]={slfilm_dustCount,slfilm_dustStrength,slfilm_boost,slfilm_depth,slfilm_idlePercent,sls_autoLoad};int rows=6;
#else
   const char* labels[]={"Autoload"};int values[]={sls_autoLoad};int rows=1;
#endif
   for(int i=0;i<rows;i++){
    int x=40+(i%2)*130,y=42+(i/2)*52;char label[40],value[20];snprintf(label,sizeof label,"%s:",labels[i]);
    if(i==rows-1)snprintf(value,sizeof value,"%s",values[i]?"ON":"OFF");else snprintf(value,sizeof value,"%d%s",values[i],i==1||i==4?"%":i==2?"x":"");
    float lw;
#ifdef SL_SHARED_FONT12
    lw=sl12_width(label);
#else
    lw=ss84_fontWidth(1,label);
#endif
    float vw=ss84_textWidth(value);bool wrap=lw+3+vw>124;
    ss84_label(label,x,y+11,x+124,false);sls_textColor=C2D_Color32(37,37,37,255);sls_text(0,value,wrap?x+124-vw:x+lw+3,wrap?y+24:y+11,x+125,.96f);
    float f=i==rows-1?(float)values[i]:i==0?values[i]/32.f:i==1||i==4?values[i]/100.f:(values[i]-1)/3.f;
    ss84_arrows(x,y+26,x+105,i==sls_sceneFocus);ss84_slider(x+22,y+26,79,f);
   }
   ss84_label("BACK",40,202,110,false);return;
  }
  ss84_label("NICKNAME",40,55,288,false);
  ss84_sprite(SS84_PLATTER,38,61,.94f);ss84_sprite(ss84_focus==0?SS84_PENCILSEL:SS84_PENCIL,42,62,.96f);
  char nick[48];ss84_nick(nick);sls_textColor=C2D_Color32(37,37,37,255);sls_text(0,nick,74,80,287,.96f);
  if(!slf_userId[0])sls_text(0,"Online account uses app-only console ID",74,91,290,.96f);
  #ifdef SL_SOCIAL_CACHE_UI
  ss99_labelValue("PHOTO CACHE:",slfc_names[sls_cacheDraft],40,107,290,false);
#else
  ss84_label("PHOTO CACHE:",40,107,141,false);sls_textColor=C2D_Color32(37,37,37,255);sls_text(0,slfc_names[sls_cacheDraft],137,107,290,.96f);
#endif
  ss84_arrows(41,113,127,ss84_focus==1);ss84_slider(63,114,60,sls_cacheDraft/3.f);
  char stats[64];snprintf(stats,sizeof stats,"Saved: %d / %.2f MB",sls_statCount,sls_statBytes/1000000.0);sls_text(0,stats,40,152,200,.96f);snprintf(stats,sizeof stats,"Target: %d / ~%.2f MB",sls_statTarget,sls_statEstimate/1000000.0);sls_text(0,stats,40,168,204,.96f);
#ifndef SL_SOCIAL_CACHE_UI
  ss84_label("SCENE",225,151,286,false);ss84_label("SETTINGS",207,166,273,false);ss84_sprite(ss84_focus==2?SS84_RIGHTSEL:SS84_RIGHT,272,149,.96f);
#endif
 }
 /* Network status is rendered on the top-screen ribbon. */
}
/* Fixed-size quads with UV crop: no hardware scissor needed per cell.
   Horizontal convergence uses automatic overscan just when necessary to avoid gaps. */
static void sls_photoCrop(float zoom,float shift,float *u0,float *v0,float *u1,float *v1){
 float sc=fmaxf(1+zoom,1+fabsf(shift)/80.f);
 float uw=1/sc,center=.5f-shift/(160.f*sc);
 *u0=slh_clamp(center-.5f*uw,0,1);*u1=slh_clamp(center+.5f*uw,0,1);
 *v0=.5f-.5f*uw;*v1=.5f+.5f*uw;
}
#ifdef SLFILM_GPU
static void sls_filmTitle(const char*name,float y,bool right){float w=0;const unsigned char*p=(const unsigned char*)name;while(*p){const SLSGlyph*g=sls_find(2,sls_utf8(&p));w+=g?g->advance:8;}float scale=fminf(2,360/fmaxf(1,w));float eye=(right?-1:1)*osGet3DSliderState()*slfilm_entryDepth;float x=200-w*scale*.5f+eye*2;float base=y+54;p=(const unsigned char*)name;while(*p){const SLSGlyph*g=sls_find(2,sls_utf8(&p));if(!g){x+=8*scale;continue;}SLSRect r=g->r;if(r.w&&r.h){Tex3DS_SubTexture sub={r.w,r.h,(float)r.x/SLS_FW,1.f-r.y/(float)SLS_FH,(float)(r.x+r.w)/SLS_FW,1.f-(r.y+r.h)/(float)SLS_FH};C2D_Image im={&sls_fontTex,&sub};C2D_ImageTint tint;C2D_PlainImageTint(&tint,C2D_Color32(255,255,255,255),1);C2D_DrawImageAt(im,x+g->ox*scale,base+g->oy*scale,.85f,&tint,scale,scale);}x+=g->advance*scale;}}
#endif
static void sls_top(bool right){
 if(sld_open){sld_top(right);return;}
 /* Bottom lands first, then a short accelerated top-screen drop. */
 float t=slh_clamp((sls_age-.46f)/.40f,0,1),y=-roundf(240*sls_bounce(t));
 if(t<=0||!sls_ready)return;
 C2D_Flush();C3D_SetScissor(GPU_SCISSOR_DISABLE,0,0,0,0);
 C3D_DepthTest(false,GPU_ALWAYS,GPU_WRITE_COLOR);C3D_CullFace(GPU_CULL_NONE);
 C2D_DrawRectSolid(0,y,.6f,400,240,C2D_Color32(0,0,0,255));
 bool stereo=osGet3DSliderState()>0.f&&t>=.98f;
 float shift=stereo?(right?-sls_div:sls_div):0;
 static const int eyes[4][2]={{SLS_PHOTO0_0,SLS_PHOTO0_1},{SLS_PHOTO1_0,SLS_PHOTO1_1},{SLS_PHOTO2_0,SLS_PHOTO2_0},{SLS_PHOTO3_0,SLS_PHOTO3_1}};
#ifndef SLF_HOST_TEST
 #ifdef SLF_NATIVE_NETWORK
 #ifdef SLFILM_GPU
 slfilm_entryDepth=slh_clamp(1-sls_bounce(t),0,1);
 float cardsOff=-240*sls_bounce(sls_cardsAge/.68f);bool cached=slf_hasCover(sls_selected)||(slf_current==sls_selected&&slf_atlasReady);bool show=cached||!(sls_preparing&&sls_initialPrepare);
 float base=show?y+((sls_leaving||cached)?0:cardsOff):y;
 if(show&&!sls_leaving&&sls_sceneSlide<1&&sls_slideFrom>=0&&sls_slideFrom<slf_index.count){
  float p=sls_sceneSlide;p=p*p*(3-2*p);float oldY=y-sls_slideDir*240*p,newY=y+sls_slideDir*240*(1-p);
  /* Shared stationary room; only the two strips slide. Dust is drawn once. */
  slfilm_roomLayer=true;slfilm_dustLayer=false;slfilm_drawSlot=0;slfilm_drawMode(sls_slideFrom,oldY,y,right,false,true);
  slfilm_roomLayer=false;slfilm_dustLayer=true;slfilm_drawSlot=1;slfilm_drawMode(sls_selected,newY,y,right,false,true);slfilm_drawSlot=0;slfilm_roomLayer=true;
  sls_filmTitle(slf_index.libs[sls_slideFrom].name,oldY,right);
  if(sls_selected>=0&&sls_selected<slf_index.count)sls_filmTitle(slf_index.libs[sls_selected].name,newY,right);
 }else {slfilm_drawMode(sls_selected,base,y,right,false,show);if(show&&sls_selected>=0&&sls_selected<slf_index.count)sls_filmTitle(slf_index.libs[sls_selected].name,base,right);}
#else
 slfilm_draw(sls_selected,y,right);
#endif
#ifdef SLFILM_GPU

#endif
 C2D_Flush();return;
#else
 if(slf_drawLibraryTop(sls_selected,y,sls_zoom)||(slf_current==sls_selected&&slf_page==0&&slf_coverTop(y,sls_zoom))){C2D_Flush();return;}
#endif
 printTextZ(slf_status,20,105,.8f,.40f,C2D_Color32(255,255,255,255));C2D_Flush();return;
#endif
 if(sls_selected==0&&slf_online){if(!slf_coverTop(y,sls_zoom))printTextZ(slf_status,42,110,.8f,.4f,C2D_Color32(255,255,255,255));return;}
 if(sls_selected==0&&!slf_online)printTextZ(slf_status,42,218,.95f,.32f,C2D_Color32(255,255,255,255));
 int start=sls_featured(sls_selected);
 for(int j=0;j<4;j++){
  int photo=(start+j)%4,id=eyes[photo][right&&stereo];int x=40+(j%2)*160,yy=(int)y+(j/2)*120;
  SLSRect r=sls_rects[id];float u0,v0,u1,v1;sls_photoCrop(sls_zoom,photo==2?0:shift,&u0,&v0,&u1,&v1);
  Tex3DS_SubTexture sub={160,120,(r.x+r.w*u0)/SLS_W,1.f-(r.y+r.h*v0)/SLS_H,(r.x+r.w*u1)/SLS_W,1.f-(r.y+r.h*v1)/SLS_H};
  C2D_Image im={&sls_tex,&sub};C2D_DrawImageAt(im,x,yy,.8f,NULL,1,1);
 }
 C2D_Flush();
}
