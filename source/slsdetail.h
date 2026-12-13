/* Opened library: local examples or verified read-only remote JPEGs. */
#ifdef SLF_HOST_TEST
#include "slsdetail_assets.h"
#define SLD_ART_PATH "romfs:/social/detail.bin"
#else
#include "slsdetail_live_assets.h"
#define SLD_ART_PATH "romfs:/social/detail-live.bin"
#endif
#include "sl_minibox_frame.h"
#define SLD_N 20
#define SLD_PITCH 148.f
static C3D_Tex sld_tex;
static bool sld_ready=false,sld_open=false,sld_live=false;
static unsigned char sld_liveReactions[SLD_N];
static char sld_liveComments[SLD_N][121];
#define SLD_BITS(id) (sld_live?sld_liveReactions+(id):sld_reactions[sld_album]+(id))
#define SLD_COMMENT(id) (sld_live?sld_liveComments[(id)]:sld_comments[sld_album][(id)])
static unsigned char sld_reactions[SLS_N][SLD_N];
static char sld_comments[SLS_N][SLD_N][121];
static bool sld_loaded=false,sld_dirty=false;
static int sld_generation=-1;static u64 sld_feedbackUntil=0;
static u64 sld_saveAfter=0;
static int sld_album=0,sld_selected=0,sld_order[SLD_N],sld_count=0,sld_filter=0,sld_modal=0;
static int sld_filterPressed=-1;
static int sld_sort=0,sld_draftFilter=0,sld_draftSort=0,sld_filterFocus=0;
static const char *const sld_sortNames[]={"NEWEST FIRST","OLDEST FIRST","MOST LIKED","MOST COMMENTED"};
static int sld_old=0,sld_mid=-1,sld_pred=-1,sld_dx=0,sld_dy=1;
static u64 sld_hoverAt=0;
#ifdef SLFILM_GPU
static int sld_deferred=-1;
#endif
static int sld_hoverId=-1;
static int sld_confirmed=-1,sld_animDir=1,sld_below=-1;
static float sld_scroll=0,sld_target=0,sld_anim=1;
static int sld_touch=0,sld_x=0,sld_y=0,sld_hit=-1,sld_pressed=-1,sld_lastX=0,sld_lastY=0;
static bool sld_drag=false;
static float sld_dragOrigin=0;
static const char *sld_titles[]={"Small Adventures","Through the Lens","Coyote Sam","After Hours"};
static const char *sld_subtitles[]={"A little moment","","An unexpected encounter",""};
static void sld_read(void){
 if(sld_loaded)return;
 sld_loaded=true;
 FILE*f=fopen("sdmc:/3ds/StereoLab/data/settings/social_local_v1.bin","rb");if(!f)f=fopen("sdmc:/3ds/StereoLab/data/settings/social_local_v1.bak","rb");if(!f)return;
 char magic[4];bool ok=fread(magic,1,4,f)==4&&!memcmp(magic,"SLD1",4)&&fread(sld_reactions,1,sizeof(sld_reactions),f)==sizeof(sld_reactions)&&fread(sld_comments,1,sizeof(sld_comments),f)==sizeof(sld_comments);fclose(f);
 if(!ok){memset(sld_reactions,0,sizeof(sld_reactions));memset(sld_comments,0,sizeof(sld_comments));}
 for(int a=0;a<SLS_N;a++)for(int i=0;i<SLD_N;i++){sld_reactions[a][i]&=7;sld_comments[a][i][120]=0;}
}
static void sld_save(void){
 if(!sld_dirty)return;
#ifdef __3DS__
 mkdir("sdmc:/3ds",0777);mkdir("sdmc:/3ds/StereoLab",0777);
#endif
 const char *path="sdmc:/3ds/StereoLab/data/settings/social_local_v1.bin",*tmp="sdmc:/3ds/StereoLab/data/settings/social_local_v1.tmp",*bak="sdmc:/3ds/StereoLab/data/settings/social_local_v1.bak";
 FILE*f=fopen(tmp,"wb");if(!f)return;
 bool ok=fwrite("SLD1",1,4,f)==4&&fwrite(sld_reactions,1,sizeof(sld_reactions),f)==sizeof(sld_reactions)&&fwrite(sld_comments,1,sizeof(sld_comments),f)==sizeof(sld_comments);if(fclose(f)!=0)ok=false;
 if(ok){remove(bak);bool moved=rename(path,bak)==0;if(rename(tmp,path)==0){remove(bak);sld_dirty=false;}else if(moved)rename(bak,path);}remove(tmp);
}
static void sld_scheduleSave(void){sld_dirty=true;sld_saveAfter=osGetTime()+1000;}
static int sld_photo(int id){return (sls_featured(sld_album%SLS_N)+id)%4;}
static float sld_maxScroll(void){return fmaxf(0,((sld_count+1)/2)*39.f-156.f);}
static int sld_move(int p,int dx,int dy){
 if(p<0||p>=sld_count)return -1;
 int n=p+dx+dy*2;return n>=0&&n<sld_count?n:-1;
}
static void sld_predict(void){
 sld_pred=sld_move(sld_selected,sld_dx,sld_dy);
 if(sld_pred<0)sld_pred=sld_move(sld_selected,0,1);
 if(sld_pred<0)sld_pred=sld_move(sld_selected,sld_selected%2?-1:1,0);
 if(sld_pred<0)sld_pred=sld_move(sld_selected,0,-1);
}
/* On the live photostrip, confirmation first centers and enlarges the
 * atlas image. The download (and its Loading photo ribbon) follows. */
static void sld_requestPhoto(int id){
#ifdef SLFILM_GPU
 if(slf_atlasReady){sld_deferred=id;return;}
#endif
 slf_select(id);
}
/* Server page is in published newest-first order. Keep canonical indices for
 * atlas UVs, reactions and the network; only reorder the display index. */
static bool sld_commentSortReady(void){if(!sld_live)return true;for(int i=0;i<slf_feed.count;i++)if(!slf_feed.posts[i].hasCommentCount)return false;return true;}
static unsigned sld_sortMetric(int id,int sort){if(sld_live)return sort==2?slf_feed.posts[id].likes:slf_feed.posts[id].comment_count;return !!(*SLD_BITS(id)&(sort==2?4:2));}
static bool sld_before(int a,int b){
#ifdef SLAS_NATIVE
 if(sld_live&&slas_active)return a<b;
#endif
    if (sld_sort == 1) {
        return a > b;
    }
    if (sld_sort == 2 ||
        (sld_sort == 3 && sld_commentSortReady())) {
        unsigned x = sld_sortMetric(a, sld_sort);
        unsigned y = sld_sortMetric(b, sld_sort);
        if (x != y) {
            return x > y;
        }
    }
    return a < b;
}
static void sld_filterOpen(void){sld_modal=1;sld_draftFilter=sld_filter;sld_draftSort=sld_sort;sld_filterFocus=0;sld_filterPressed=-1;sld_touch=0;}
static void sld_filterSelect(int v){sld_draftFilter=sld_draftFilter==v?0:v;}
static void sld_filterStep(int dir){sld_draftSort=(sld_draftSort+4+dir)%4;}
static void sld_filterApply(void);
static void sld_rebuild(int keep){
 sld_count=0;sld_selected=0;
 for(int i=0;i<(sld_live?slf_feed.count:SLD_N);i++){
  if(!sld_filter||(*SLD_BITS(i)&(1<<(sld_filter-1)))){
   int j=sld_count++;
   while(j>0&&sld_before(i,sld_order[j-1])){
    sld_order[j]=sld_order[j-1];
    --j;
   }
   sld_order[j]=i;
  }
 }
 for(int i=0;i<sld_count;i++){
  if(sld_order[i]==keep){sld_selected=i;break;}
 }
 sld_anim=1;sld_mid=-1;sld_animDir=1;sld_scroll=sld_target=slh_clamp((sld_selected/2)*39.f,0,sld_maxScroll());sld_predict();sld_below=sld_pred>=0?sld_order[sld_pred]:-1;
 if(!sld_count)sld_confirmed=-1;else if(sld_confirmed!=-2) {bool found=false;for(int i=0;i<sld_count;i++)if(sld_order[i]==sld_confirmed)found=true;if(!found){sld_confirmed=sld_order[sld_selected];if(sld_live)sld_requestPhoto(sld_confirmed);}}
}
#ifdef SLAS_NATIVE
static int sld_sortSerial;
static void sld_sortCommit(void){sld_filter=sld_draftFilter;sld_sort=sld_draftSort;sld_modal=0;sld_hoverAt=osGetTime();sld_hoverId=-1;}
#endif
static void sld_filterApply(void){
#ifdef SLAS_NATIVE
 if(sld_live&&(slf_index.libs[sld_album].pages>1||slas_active)){
  if(slas_begin(sld_album,sld_draftSort)){sld_sortSerial=slas_serial;sld_modal=5;}else slr_postError("Network busy; try sorting again");return;
 }
#endif
 int keep=sld_count?sld_order[sld_selected]:0;sld_filter=sld_draftFilter;sld_sort=sld_draftSort;sld_rebuild(keep);sld_hoverAt=osGetTime();sld_hoverId=-1;sld_modal=0;}
static void sld_filterAction(int f){if(f<3)sld_filterSelect(f+1);else if(f==3)sld_filterStep(-1);else if(f==4)sld_filterStep(1);else if(f==5){sld_draftFilter=0;sld_draftSort=0;}else if(f==6)sld_filterApply();}
static int sld_filterHit(int x,int y){if(x<163||x>=313||y<31||y>=175)return -2;if(y>=59&&y<90){if(x>=218&&x<244)return 0;if(x>=245&&x<273)return 1;if(x>=274&&x<303)return 2;}if(y>=109&&y<135){if(x<194)return 3;if(x>=282)return 4;if(x>=198&&x<282)return 10+(int)roundf(slh_clamp((x-205)/68.f,0,1)*3);}if(y>=139&&y<169)return x<238?5:6;return -1;}
static void sld_filterInput(u32 down,u32 up){if(up&(KEY_A|KEY_TOUCH))sld_filterPressed=-1;int f=sld_filterFocus;if(down&KEY_DLEFT){if(f>=0&&f<=2)f=(f+2)%3;else if(f==4||f==6)--f;}if(down&KEY_DRIGHT){if(f>=0&&f<=2)f=(f+1)%3;else if(f==3||f==5)++f;}if(down&KEY_DUP){if(f>=5)f=f==5?3:4;else if(f>=3)f=f==3?0:2;}if(down&KEY_DDOWN){if(f<3)f=f==2?4:3;else if(f<5)f=f==3?5:6;}sld_filterFocus=f;if(down&KEY_A){sld_filterPressed=f;sld_filterAction(f);}if(down&KEY_TOUCH){touchPosition q;hidTouchRead(&q);int v=sld_filterHit(q.px,q.py);if(v==-2)sld_modal=0;else if(v>=10){int sort=v-10;sld_draftSort=sort;}else if(v>=0){sld_filterFocus=v;sld_filterPressed=v;sld_filterAction(v);}}}
/* Entry errors are independent of the last successful network status. */
static const char *sld_entryError=NULL;
static bool sld_loadArt(void){
 sld_entryError=NULL;if(sld_ready)return true;
 if(!C3D_TexInit(&sld_tex,SLD_W,SLD_H,GPU_RGBA8)){
  clearThumbs();clearPreview();releaseHeldPreview();galleryPreviewRequest=-1;
  if(!C3D_TexInit(&sld_tex,SLD_W,SLD_H,GPU_RGBA8)){
   slf_clearCovers(); /* SD cover cache is retained. */
   if(!C3D_TexInit(&sld_tex,SLD_W,SLD_H,GPU_RGBA8)){sld_entryError="Library UI: out of texture memory";return false;}
  }
 }
 if(!slasset_read(SLD_ART_PATH,sld_tex.data,(size_t)SLD_W*SLD_H*4)){C3D_TexDelete(&sld_tex);sld_entryError="Library UI: art could not load";return false;}
 C3D_TexFlush(&sld_tex);C3D_TexSetFilter(&sld_tex,GPU_NEAREST,GPU_NEAREST);sld_ready=true;return true;
}
static void sld_releaseArt(void){if(sld_ready){C3D_TexDelete(&sld_tex);sld_ready=false;}}
static bool sld_enter(void){
 sld_entryError=NULL;
#ifndef SLF_HOST_TEST
 if(sls_selected<0||sls_selected>=slf_index.count||slf_current!=sls_selected||slf_page!=0||slf_manifestBusy()||!slf_feed.count)return false;
#else
 if(sls_selected==0&&slf_manifestBusy())return false;
#endif
 if(!sld_loadArt())return false;
 sld_read();sld_confirmed=-1;sld_album=sls_selected;sld_live=slf_online;
#ifdef SLF_HOST_TEST
 sld_live=sld_album==0&&slf_online;
#endif
 sld_generation=slf_generation;if(sld_live){memset(sld_liveReactions,0,sizeof(sld_liveReactions));memset(sld_liveComments,0,sizeof(sld_liveComments));for(int i=0;i<slf_feed.count;i++){if(slf_isFavorite(i))sld_liveReactions[i]|=1;if(slf_feed.posts[i].liked)sld_liveReactions[i]|=4;if(slf_feed.posts[i].commented)sld_liveReactions[i]|=2;}if(slf_atlasReady)sld_confirmed=-2;}sld_open=true;
#ifdef SLFILM_GPU
 sld_deferred=-1;
#endif
 sld_hoverAt=osGetTime();sld_hoverId=-1;sld_filter=0;sld_sort=0;sld_modal=0;sld_touch=0;sld_pressed=-1;sld_dx=0;sld_dy=1;sls_div=sls_zoom=0;sls_dpad=(SLDpadRepeat){0};sld_rebuild(0);if(sld_live&&sld_confirmed>=0)sld_requestPhoto(sld_confirmed);return true;
}
static void sld_leave(void){
#ifdef SLFILM_GPU
 if(sld_live&&slf_atlasReady&&sld_count){slfilm_returnLib=sld_album;slfilm_phase=80.0*slfm_wrap(slfilm_motionState.dial-2.f,slf_feed.count);}
#endif
 sld_save();
#ifdef SLAS_NATIVE
 if(slas_active)slas_exit();
#endif
#ifdef SLFILM_GPU
 sld_deferred=-1;
#endif
 sld_open=false;sld_modal=0;sld_pressed=-1;sld_touch=0;sls_dpad=(SLDpadRepeat){0};if(sld_ready){C3D_TexDelete(&sld_tex);sld_ready=false;}}
static void sld_choose(int p,int dx,int dy){
 if(p<0||p>=sld_count||p==sld_selected)return;
 int previous=sld_selected; sld_old=sld_order[previous];
 sld_animDir=p>previous?1:-1;
 sld_mid=(sld_animDir>0&&sld_below>=0&&sld_below!=sld_order[p]&&sld_below!=sld_old)?sld_below:-1;
 sld_selected=p;sld_hoverAt=osGetTime();
#ifdef SLFILM_GPU
 sld_deferred=-1;
#endif
#ifdef SLF_NATIVE_NETWORK
 slf_wanted=-1;
#endif
 sld_hoverId=-1;sld_anim=0;if(dx||dy){sld_dx=dx;sld_dy=dy;}
 float y=(p/2)*39.f;if(y<sld_target)sld_target=y;else if(y+35>sld_target+152)sld_target=y+35-152;sld_target=slh_clamp(sld_target,0,sld_maxScroll());sld_predict();
 sld_below=sld_animDir<0?sld_old:(sld_pred>=0?sld_order[sld_pred]:-1);
}
static void sld_confirm(void){if(sld_count){if(sld_confirmed!=sld_order[sld_selected]){sld_confirmed=sld_order[sld_selected];sls_div=sls_zoom=0;}if(sld_live){
#ifdef SLFILM_GPU
 if(slf_atlasReady){if(slf_loaded!=sld_confirmed||!slf_texReady)sld_requestPhoto(sld_confirmed);else sld_deferred=-1;}else{sld_deferred=-1;slf_select(sld_confirmed);}
#else
 slf_select(sld_confirmed);
#endif
 }}}
static void sld_comment(void){
 if(!sld_count)return;
 int id=sld_order[sld_selected];
#ifdef __3DS__
 SwkbdState kbd;char buf[121]={0};swkbdInit(&kbd,SWKBD_TYPE_NORMAL,2,120);swkbdSetHintText(&kbd,"Write a local comment");swkbdSetInitialText(&kbd,SLD_COMMENT(id));
 if(swkbdInputText(&kbd,buf,sizeof(buf))==SWKBD_BUTTON_RIGHT&&buf[0]){snprintf(SLD_COMMENT(id),121,"%s",buf);*SLD_BITS(id)|=2;if(!sld_live)sld_scheduleSave();}
 sls_clock=osGetTime();
#else
 (void)id;
#endif
 sld_modal=0;
}
static void sld_react(int icon){if(!sld_count)return;int id=sld_order[sld_selected];if(icon==1){if(sld_live){slc_openPhoto(slf_feed.posts[id].id);}else sld_modal=2;return;}if(sld_live&&icon==2){if(!slf_like(id,sls_localNick)&&!slf_busy())snprintf(slf_status,sizeof(slf_status),"Like unavailable");sld_feedbackUntil=osGetTime()+30000;return;}*SLD_BITS(id)^=(1<<icon);if(sld_live&&icon==0)slf_markFavorite(id,!!(*SLD_BITS(id)&1));if(!sld_live)sld_scheduleSave();if(sld_filter&&! (*SLD_BITS(id)&(1<<(sld_filter-1))))sld_rebuild(id);}
static float sld_currentY(void){float t=sld_anim*sld_anim*(3-2*sld_anim);return roundf(42+sld_animDir*SLD_PITCH*(sld_mid>=0?2:1)*(1-t));}
static int sld_iconAt(int x,int y){float top=sld_currentY()+80;if(y<28||y>=217||y<top||y>=top+17||x<22||x>=77)return -1;int p=x-22;return p<14?0:p>=19&&p<34?1:p>=41?2:-1;}
static int sld_gridAt(int x,int y){if(x<156||x>=273||y<32||y>=217)return -1;int col=(x-156)/60;float py=y-32+sld_scroll;int row=(int)floorf(py/39.f);if((x-156)%60>=57||py-row*39.f>=35)return -1;int p=row*2+col;return p<sld_count?p:-1;}
static void sld_input(u32 down,u32 held,u32 up,float dt,u64 now){
#ifdef SLAS_NATIVE
 if(sld_modal>=5){
  if(sld_sortSerial!=slas_serial){sld_sortSerial=slas_serial;if(!slas_ok){sld_modal=1;return;}if(slas_lastJob==13){if(slas_plan->missingCount)sld_modal=6;else if(slas_confirm())sld_modal=7;else{sld_modal=1;slas_discard();}}else if(slas_lastJob==14){sld_sortCommit();} }
  if(sld_modal==5||sld_modal==7){if(down&KEY_B)slas_discard();return;}
  if(sld_modal==6){bool yes=down&KEY_A,no=down&KEY_B;if(down&KEY_TOUCH){touchPosition t;hidTouchRead(&t);if(t.py>=139&&t.py<175){yes=t.px>=160;no=t.px<160;}}if(no){slas_discard();sld_modal=1;}else if(yes){if(slas_confirm())sld_modal=7;else{slas_discard();sld_modal=1;}}return;}
 }
 if(slf_thread&&slf_job==15){if(down&KEY_B)slas_discard();return;}
#endif
#ifdef SLFILM_GPU
 if(sld_deferred>=0&&!(down&KEY_B)){int id=sld_deferred;if(!sld_count||id!=sld_order[sld_selected]||id!=sld_confirmed)sld_deferred=-1;else if(!slf_atlasReady||slfm_zoomReady(&slfilm_motionState,id,slf_feed.count)){sld_deferred=-1;slf_select(id);}}
#endif
#ifndef SLF_HOST_TEST
 if(sld_live&&sld_generation!=slf_generation){sld_generation=slf_generation;
#ifdef SLFILM_GPU
 sld_deferred=-1;slfilm_motionState.morph=0;slfilm_motionState.view=-1;
#endif
 sld_hoverAt=now;sld_hoverId=-1;memset(sld_liveReactions,0,sizeof(sld_liveReactions));memset(sld_liveComments,0,sizeof(sld_liveComments));for(int i=0;i<slf_feed.count;i++){if(slf_isFavorite(i))sld_liveReactions[i]|=1;if(slf_feed.posts[i].liked)sld_liveReactions[i]|=4;if(slf_feed.posts[i].commented)sld_liveReactions[i]|=2;}sld_confirmed=-2;sld_rebuild(0);sld_feedbackUntil=0;}
 if(sld_live){bool changed=false;for(int i=0;i<slf_feed.count;i++){unsigned char v=(sld_liveReactions[i]&~6)|(slf_feed.posts[i].liked?4:0)|(slf_feed.posts[i].commented?2:0);if(v!=sld_liveReactions[i])changed=true;sld_liveReactions[i]=v;}if(changed&&(sld_filter==2||sld_filter==3))sld_rebuild(sld_count?sld_order[sld_selected]:0);if(!sld_modal&&sld_sort>=2){for(int j=1;j<sld_count;j++)if(sld_before(sld_order[j],sld_order[j-1])){sld_rebuild(sld_order[sld_selected]);break;}}if(!sld_modal&&!sld_touch&&(down&(KEY_X|KEY_Y))){int page=slf_page+((down&KEY_X)?1:-1);if(slf_openPage(sld_album,page))sld_feedbackUntil=now+30000;return;}}
#endif
 if(sld_dirty&&!down&&!held&&!up&&!sld_touch&&sld_anim>=1&&now>=sld_saveAfter){sld_save();sld_saveAfter=now+1000;}
 if((down&KEY_B)&&slf_submitting())return;
 if(down&KEY_B){if(sld_modal)sld_modal=0;else sld_leave();return;}
 if(sld_modal){sld_pressed=-1;sls_dpad=(SLDpadRepeat){0};if(sld_modal==1){if(sld_live&&!down&&!held&&!up)slf_syncCommunity();sld_filterInput(down,up);return;}if(sld_modal==2&&(down&KEY_A)){sld_comment();return;}
  if(down&KEY_TOUCH){touchPosition t;hidTouchRead(&t);if(sld_modal==2&&t.py>=150&&t.py<180){if(t.px>=160)sld_comment();else sld_modal=0;}else if(sld_modal==3||sld_modal==4)sld_modal=0;}return;}
 u32 nav=slDpadRepeat(&sls_dpad,down,held,now);int dx=(nav&KEY_DRIGHT?1:nav&KEY_DLEFT?-1:0),dy=(nav&KEY_DDOWN?1:nav&KEY_DUP?-1:0);
 if((dx||dy)&&!sld_touch)sld_choose(sld_move(sld_selected,dx,dy),dx,dy);
 if((down&KEY_A)&&!sld_touch){sld_confirm();sld_hoverId=sld_confirmed;}
 if(sls_autoLoad&&sld_live&&sld_count&&!sld_touch&&!slf_busy()&&sld_hoverId!=sld_order[sld_selected]&&now>=sld_hoverAt+3000){sld_confirm();sld_hoverId=sld_confirmed;}
 if(sld_live&&!down&&!held&&!up&&!sld_touch&&now>=sld_hoverAt+6000)slf_syncCommunity();
 if((down&KEY_L)&&!sld_touch)sld_choose(sld_selected-2,0,-1);
 if((down&KEY_R)&&!sld_touch)sld_choose(sld_selected+2,0,1);
 circlePosition cp;hidCircleRead(&cp);if(osGet3DSliderState()<=.02f)sls_div=0;
 if(abs(cp.dx)>=abs(cp.dy)&&abs(cp.dx)>40&&osGet3DSliderState()>.02f)sls_div=slh_clamp(sls_div+(cp.dx>0?1:-1)*dt*10,-18,18);else if(abs(cp.dy)>40&&abs(cp.dy)>abs(cp.dx))sls_zoom=slh_clamp(sls_zoom+(cp.dy>0?1:-1)*dt*.6f,0,.25f);
 if(down&KEY_TOUCH){touchPosition t;hidTouchRead(&t);sld_x=sld_lastX=t.px;sld_y=sld_lastY=t.py;sld_drag=false;sld_touch=0;sld_hit=-1;sld_pressed=-1;sld_dragOrigin=sld_scroll;
  if(t.py<25&&t.px>=292){sld_filterOpen();return;}
  if(t.py>=217)sld_touch=4;
  else if(t.px>=292&&t.py>=25)sld_touch=3;
  else if(t.px>=156&&t.py>=28){sld_touch=2;sld_hit=sld_gridAt(t.px,t.py);}
  else if(sld_count&&(sld_hit=sld_iconAt(t.px,t.py))>=0){sld_touch=1;sld_pressed=sld_hit;}
  else if(t.px>=6&&t.px<150&&t.py>=28)sld_touch=5;
 }
 if((held&KEY_TOUCH)&&sld_touch){touchPosition t;hidTouchRead(&t);sld_lastX=t.px;sld_lastY=t.py;if(abs(t.py-sld_y)>5||abs(t.px-sld_x)>5)sld_drag=true;
  if(sld_touch==1)sld_pressed=!sld_drag&&sld_iconAt(t.px,t.py)==sld_hit?sld_hit:-1;
  if(sld_touch==3){sld_scroll=sld_target=slh_clamp((t.py-41)/162.f,0,1)*sld_maxScroll();}
  if(sld_touch==2&&sld_drag)sld_scroll=sld_target=slh_clamp(sld_dragOrigin+sld_y-t.py,0,sld_maxScroll());
 }
 if(up&KEY_TOUCH){if(sld_touch==1&&sld_pressed>=0)sld_react(sld_pressed);
  if(sld_touch==2&&!sld_drag&&sld_hit>=0){sld_choose(sld_hit,0,0);sld_confirm();}
  if(sld_touch==5&&!sld_drag&&sld_x>=22&&sld_x<142&&sld_y>=sld_currentY()&&sld_y<sld_currentY()+77)sld_confirm();
  if(sld_count&&(sld_touch==3||(sld_touch==2&&sld_drag))){float y=(sld_selected/2)*39.f;if(y+35>sld_scroll+152||y<sld_scroll){int row=(int)ceilf(sld_scroll/39.f);int p=row*2+sld_selected%2;if(p>=sld_count)p=sld_count-1;sld_choose(p,0,1);}}
  if(sld_touch==4&&!sld_drag){if(sld_x<81){
#if defined(__3DS__) && !defined(SLF_HOST_TEST)
 if(!slf_busy()){sld_touch=0;uploadPickerEnter();return;}else{sld_feedbackUntil=now+5000;snprintf(slf_status,sizeof(slf_status),"Network busy; try again");}
#else
 sld_modal=3;
#endif
 }else if(sld_x>=246)sls_div=sls_zoom=0;}
  if(sld_touch==5&&sld_drag&&abs(sld_lastY-sld_y)>15){int p=sld_lastY<sld_y?sld_pred:sld_selected-1;sld_choose(p,0,sld_lastY<sld_y?1:-1);}
  sld_touch=0;sld_pressed=-1;
 }
 if(sld_touch!=2&&sld_touch!=3){sld_scroll+=(sld_target-sld_scroll)*(1-expf(-16*dt));if(fabsf(sld_scroll-sld_target)<.25f)sld_scroll=sld_target;}
 if(sld_touch!=1&&sld_touch!=5)sld_anim=fminf(1,sld_anim+dt*(sld_mid>=0?3.0f:4.5f));
}
static void sld_quad(int id,float x,float y,float w,float h,float z,float u0,float v0,float u1,float v1){
 SLSRect r=sld_rects[id];Tex3DS_SubTexture sub={(unsigned short)w,(unsigned short)h,(r.x+r.w*u0)/SLD_W,1.f-(r.y+r.h*v0)/SLD_H,(r.x+r.w*u1)/SLD_W,1.f-(r.y+r.h*v1)/SLD_H};C2D_Image im={&sld_tex,&sub};C2D_DrawImageAt(im,x,y,z,NULL,1,1);
}
static void sld_sprite(int id,float x,float y,float z){SLSRect r=sld_rects[id];sld_quad(id,x,y,r.w,r.h,z,0,0,1,1);}
static int sld_eye(int id,bool right){static const int eyes[4][2]={{SLD_PHOTO0_0,SLD_PHOTO0_1},{SLD_PHOTO1_0,SLD_PHOTO1_1},{SLD_PHOTO2_0,SLD_PHOTO2_0},{SLD_PHOTO3_0,SLD_PHOTO3_1}};return eyes[sld_photo(id)][right];}
static void sld_card(int id,float y,bool current){
 if(id<0||y+135<28||y>=217)return;
 int p=sld_photo(id),eye=sld_eye(id,false);SLSRect r=sld_rects[eye];
 /* Fit height at y42..119, crop width at x142 rather than stretch. */
 float natural=77.f*r.w/r.h,w=fminf(120.f,roundf(natural)),u=fminf(1.f,120.f/natural);
 if(sld_live){if(!slf_draw(id,22,y,120,77,.24f,0)){C2D_DrawRectSolid(22,y,.24f,120,77,C2D_Color32(100,117,123,255));printTextZ("A: Load photo",28,y+30,.25f,.35f,C2D_Color32(255,255,255,255));}}else sld_quad(eye,22,y,w,77,.24f,.5f-.5f*u,0,.5f+.5f*u,1);
 unsigned char bits=*SLD_BITS(id);static const int xx[]={22,41,63};
 for(int i=0;i<3;i++){int state=current&&sld_pressed==i?SLD_PRESSED0:(bits&(1<<i))?SLD_ACTIVE0:SLD_IDLE0;sld_sprite(state+i,xx[i],y+80,.4f);}
 char likes[20];int n=sld_live?(int)fminf(slf_feed.posts[id].likes,1000000000u):1234-id*23+sld_album*7+!!(bits&4);snprintf(likes,sizeof(likes),"%d,%03d",n/1000,n%1000);if(n<1000)snprintf(likes,sizeof(likes),"%d",n);
 sls_textColor=C2D_Color32(71,70,64,255);sls_text(0,likes,83,y+92,150,.5f);
 char a[81],b[81];bool hasSub;if(sld_live){hasSub=sls_titleWrap(slf_feed.posts[id].title,a,b)==2;}else{snprintf(a,sizeof(a),"%s",sld_titles[p]);snprintf(b,sizeof(b),"%s",sld_subtitles[p]);hasSub=b[0]!=0;}sls_text(2,a,22,y+110,150,.5f);if(hasSub)sls_text(2,b,22,y+123,150,.5f);
 char by[64];snprintf(by,sizeof(by),"by %s",sld_live?slf_feed.posts[id].nickname:sls_entries[sld_album].nick);sls_text(0,by,22,hasSub?y+136:y+123,150,.5f);
}
static void sld_bottom(void){
 /* Discard any scissor inherited from the top preview or splash.
    Use the same full-width rotated framebuffer bounds as the list. */
 C2D_Flush();C3D_SetScissor(GPU_SCISSOR_DISABLE,0,0,0,0);
 C3D_DepthTest(false,GPU_ALWAYS,GPU_WRITE_COLOR);C3D_CullFace(GPU_CULL_NONE);
 sld_sprite(SLD_BG,0,0,.1f);
 C2D_Flush();C3D_SetScissor(GPU_SCISSOR_NORMAL,240-217,0,240-28,320);
 if(sld_count){int current=sld_order[sld_selected];float t=sld_anim*sld_anim*(3-2*sld_anim);float travel=SLD_PITCH*(sld_mid>=0?2:1);
  if(sld_anim<1){float offset=sld_animDir*travel*(1-t);
   sld_card(sld_old,roundf(42-sld_animDir*t*travel),false);
   if(sld_mid>=0)sld_card(sld_mid,roundf(42+SLD_PITCH-t*travel),false);
   sld_card(current,roundf(42+offset),true);
   if(sld_animDir>0&&sld_below>=0)sld_card(sld_below,roundf(42+offset+SLD_PITCH),false);
  }else{sld_card(current,42,true);if(sld_below>=0)sld_card(sld_below,190,false);}
  for(int i=0;i<sld_count;i++){
   float x=156+(i%2)*SLMB_STEP_X,y=roundf(32+(i/2)*SLMB_STEP_Y-sld_scroll);
   if(y+SLMB_H<=28||y>=217)continue;
   sld_sprite(i==sld_selected?SLD_SELECTED:SLD_NORMAL,x,y,.2f);
   slmb_frame(x,y,.3f);
   float px=x+SLMB_X,py=y+SLMB_Y;
   int id=sld_order[i];
   if(sld_live){if(!slf_draw(id,px,py,SLMB_PW,SLMB_PH,.32f,0))C2D_DrawRectSolid(px,py,.32f,SLMB_PW,SLMB_PH,C2D_Color32(102,117,124,255));}
   else {
    int eye=sld_eye(id,false);SLSRect r=sld_rects[eye];
    float a=(float)SLMB_PW/SLMB_PH,src=(float)r.w/r.h;
    float uw=fminf(1,a/src),vh=fminf(1,src/a);
    sld_quad(eye,px,py,SLMB_PW,SLMB_PH,.32f,.5f-.5f*uw,.5f-.5f*vh,.5f+.5f*uw,.5f+.5f*vh);
   }
  }
 }else{printTextZ("No matching photos",25,65,.4f,.45f,C2D_Color32(71,70,64,255));}
 C2D_Flush();C3D_SetScissor(GPU_SCISSOR_DISABLE,0,0,0,0);
 sld_sprite(SLD_FOOTER,0,0,.7f);
#ifdef SL_SHARED_FONT12
 sl12_draw("UPLOAD",43-sl12_width("UPLOAD")*.5f,234,80,C2D_Color32(37,37,37,255),.94f);
#endif
 sls_sprite(SLS_TRACK,302,32,.75f);sls_sprite(SLS_WHEEL,296,32+(sld_maxScroll()>0?162*sld_scroll/sld_maxScroll():0),.8f);
 char name[23];snprintf(name,sizeof(name),"%.22s",sld_live?slf_index.libs[sld_album].name:sls_entries[sld_album].title);for(int i=0;name[i];i++)if(name[i]>='a'&&name[i]<='z')name[i]-=32;printHeaderDate(name,105,8,.9f,C2D_Color32(255,255,255,255));
 char counter[20];snprintf(counter,sizeof(counter),"%d/%d",sld_count?sld_selected+1:0,sld_count);printCounter(counter,289,8,.9f,1,C2D_Color32(255,255,255,255));drawUiCrop(13,0,0,17,16,297,4,.95f);
 if(sld_filter||sld_sort)C2D_DrawRectSolid(297,20,.96f,17,2,C2D_Color32(255,194,69,255));
 char line[80];snprintf(line,sizeof(line),"CONVERGENCE:%+d  ZOOM:%d%%",(int)roundf(sls_div),(int)roundf(sls_zoom*100));sls_textColor=C2D_Color32(71,70,64,255);printTextZ(line,90,223,.94f,.35f,sls_textColor);printTextZ("RESET",266,223,.95f,.35f,sls_textColor);
 if(sld_live&&slf_index.libs[sld_album].pages>1){char pg[40];snprintf(pg,sizeof(pg),"Y/X: page %d/%u",slf_page+1,slf_index.libs[sld_album].pages);printTextZ(pg,84,233,.95f,.30f,sls_textColor);}
 /* Network status is rendered on the top-screen ribbon. */
 if(sld_modal){C2D_DrawRectSolid(0,0,.90f,320,240,C2D_Color32(0,0,0,85));sls_textColor=C2D_Color32(71,70,64,255);
  if(sld_modal==1){ss84_load();
#ifdef SL_SHARED_FONT12
   drawFilterWindow(163,31,150,144,.92f);
#else
   C2D_DrawRectSolid(163,31,.92f,150,144,C2D_Color32(248,248,243,255));
#endif
   sls_textColor=C2D_Color32(255,255,255,255);sls_text(1,"FILTER",174,48,307,.96f);ss84_label("FILTER:",173,77,218,false);
   const int sx[]={0,30,62},sw[]={21,22,21},dx[]={218,246,276};for(int i=0;i<3;i++){if(sld_filterFocus==i)C2D_DrawRectSolid(dx[i]-2,57,.94f,sw[i]+4,29,C2D_Color32(96,155,177,65));ss84_crop(sld_draftFilter==i+1?SS84_FILTERON:SS84_FILTEROFF,sx[i],0,sw[i],26,dx[i],59,sw[i],26,.96f);}
   ss84_label("ALBUM SORT:",173,99,227,false);sls_textColor=C2D_Color32(71,70,64,255);sls_text(0,sld_sortNames[sld_draftSort],228,99,309,.96f);
   ss84_arrow(173,113,false,sld_filterFocus==3,sld_filterPressed==3);ss84_arrow(288,113,true,sld_filterFocus==4,sld_filterPressed==4);ss84_slider(194,113,90,sld_draftSort/3.f);
   slui_filterButton(166,139,false,sld_filterFocus==5,sld_filterPressed==5);slui_filterButton(236,139,true,sld_filterFocus==6,sld_filterPressed==6);
  }else C2D_DrawRectSolid(55,39,.92f,210,146,C2D_Color32(248,248,243,255));
#ifdef SLAS_NATIVE
  if(sld_modal>=5){char msg[80];sls_text(2,"SORT ALBUM",66,57,255,.98f);if(sld_modal==6&&slas_plan){sls_text(0,"Download missing thumbnails?",66,81,255,.98f);snprintf(msg,sizeof(msg),"%u atlases - %.2f MB",slas_plan->missingCount,slas_plan->missingBytes/1000000.f);sls_text(0,msg,66,101,255,.98f);sls_text(0,"Cached atlases are reused.",66,121,255,.98f);drawUiCrop(7,0,0,70,30,75,139,.984f);drawUiCrop(7,0,0,70,30,176,139,.984f);printCentered("NO",112,148,.989f,.36f,dark);printCentered("YES",213,148,.989f,.36f,dark);}else{sls_text(0,sld_modal==5?"Checking cached atlases...":"Downloading / building...",66,85,255,.98f);int progress=__atomic_load_n(&slas_progress,__ATOMIC_ACQUIRE);C2D_DrawRectSolid(70,110,.97f,180,10,C2D_Color32(180,180,180,255));C2D_DrawRectSolid(70,110,.98f,180*progress/100.f,10,C2D_Color32(67,135,169,255));sls_text(0,"B: cancel",66,150,255,.98f);}}
#endif
  if(sld_modal==2){sls_text(2,"Comment",66,57,255,.98f);int id=sld_count?sld_order[sld_selected]:0;sls_text(0,SLD_COMMENT(id)[0]?SLD_COMMENT(id):"No local comment yet",66,85,255,.98f);printTextZ(sld_live?"Session only - not sent":"Local preview only",66,108,.98f,.4f,sls_textColor);printTextZ("CANCEL",70,156,.98f,.45f,sls_textColor);printTextZ("WRITE",185,156,.98f,.45f,sls_textColor);}
  if(sld_modal==4){sls_text(2,"Comments",66,57,255,.98f);int id=sld_count?sld_order[sld_selected]:0;const char*comment=sld_count?slf_feed.posts[id].first_comment:"";if(comment[0]){for(int off=0,row=0;comment[off]&&row<6;row++){char line[41];int n=0;while(n<36&&comment[off+n])n++;while(n>0&&((unsigned char)comment[off+n]&0xc0)==0x80)n--;if(!n)break;memcpy(line,comment+off,n);line[n]=0;sls_text(0,line,66,78+13*row,255,.98f);off+=n;}}else sls_text(0,"No first comment",66,85,255,.98f);sls_text(0,"B / tap to close",66,168,255,.98f);}
  if(sld_modal==3){sls_text(2,"Upload",66,57,255,.98f);sls_text(0,"Online upload not enabled.",66,85,255,.98f);sls_text(0,"Tap to close",66,111,255,.98f);}
 }
}
static void sld_top(bool right){
 C2D_Flush();C3D_SetScissor(GPU_SCISSOR_DISABLE,0,0,0,0);C3D_DepthTest(false,GPU_ALWAYS,GPU_WRITE_COLOR);C3D_CullFace(GPU_CULL_NONE);
 C2D_DrawRectSolid(0,0,.6f,400,240,C2D_Color32(0,0,0,255));if(sld_confirmed<0&&sld_confirmed!=-2)return;
 #ifdef SLFILM_GPU
 if(sld_live&&slf_atlasReady&&sld_count){int id=sld_order[sld_selected];if(slf_texReady&&slf_loaded==id&&sld_confirmed==id&&slfilm_motionState.morph>=1){slf_drawTopStereo(id,right&&osGet3DSliderState()>.02f,sls_zoom,osGet3DSliderState()>.02f?(right?-sls_div:sls_div):0);}else {slfilm_entryDepth=1;slfilm_drawMode(sld_album,0,0,right,true,true);}C2D_Flush();return;}
#endif
 if(sld_live){if(sld_count&&sld_confirmed!=sld_order[sld_selected]&&slf_drawAtlas(sld_order[sld_selected],40,0,320,240,.8f,0)){C2D_Flush();return;}if(sld_confirmed==-2){slf_coverTop(0,0);C2D_Flush();return;}if(!slf_drawTopStereo(sld_confirmed,right&&osGet3DSliderState()>.02f,sls_zoom,osGet3DSliderState()>.02f?(right?-sls_div:sls_div):0)){if(!slf_drawAtlas(sld_confirmed,40,0,320,240,.8f,0))printTextZ(slf_status,15,104,.8f,.37f,C2D_Color32(255,255,255,255));}C2D_Flush();return;}
 int id=sld_confirmed;bool stereo=osGet3DSliderState()>.02f&&sld_photo(id)!=2;float shift=stereo?(right?-sls_div:sls_div):0;
 float sc=fmaxf(1+sls_zoom,1+fabsf(shift)/160.f),uw=1/sc,c=.5f-shift/(320.f*sc);float u0=slh_clamp(c-.5f*uw,0,1),u1=slh_clamp(c+.5f*uw,0,1),v0=.5f-.5f*uw,v1=.5f+.5f*uw;
 sld_quad(sld_eye(id,right&&stereo),40,0,320,240,.8f,u0,v0,u1,v1);C2D_Flush();
}
