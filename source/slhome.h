/* Authored lower splash menu, .35.16. Kept separate from gallery and top GPU world. */
#include "slhome_assets.h"
#include "slhome_vsh_shbin.h"
#define SLH_CLIP_TOP 68
#define SLH_CLIP_BOTTOM 207
#define SLH_PAGE_SPAN 139.f
#define SLH_MAX_VERTS 4096
static bool slh_debug=false,slh_sound=true,slh_videoFromHome=false;
static const int slh_count[3]={5,5,3};
static const int slh_title[3][5]={{SLH_CAM_TITLE,SLH_FIL_TITLE,SLH_LEN_TITLE,SLH_CAMC_TITLE,SLH_MM_TITLE},{SLH_GAL_TITLE,SLH_VID_TITLE,SLH_MESH_TITLE,SLH_CUT_TITLE,SLH_DEP_TITLE},{SLH_META_TITLE,SLH_WIG_TITLE,SLH_SET_TITLE}};
static const int slh_big[3][5]={{SLH_PLATTER_BLUE,SLH_PLATTER_GREEN,SLH_PLATTER_ORANGE,SLH_PLATTER_PURP,SLH_PLATTER_RED},{SLH_PLATTER_BLUE,SLH_PLATTER_PURP,SLH_PLATTER_YELLO,SLH_PLATTER_LIME,SLH_PLATTER_RASP},{SLH_PLATTER_GRAY,SLH_PLATTER_RED,SLH_PLATTER_TEAL}};
static const int slh_icons[4]={SLH_CAMERA_ICON,SLH_FILTERS_ICON,SLH_LENS_ICON,SLH_CAMC_ICON};
static const int slh_shadows[4]={SLH_CAMERA_SHADOW,SLH_FILTERS_SHADOW,SLH_LENS_SHADOW,SLH_CAMC_SHADOW};
static const int slh_text[3][2]={{SLH_PAGE1_UNSELECTED,SLH_PAGE1_SELECTED},{SLH_PAGE2_UNSELECTED,SLH_PAGE2_SELECTED},{SLH_PAGE3_UNSELECTED,SLH_PAGE3_SELECTED}};
/* Slice at transparent inter-row gaps, preserving exact authored baselines. */
static const int slh_rows[3][6]={{0,13,29,45,60,74},{0,13,29,45,61,76},{0,13,29,45,76,76}};
static const int slh_buttons[3][3]={{SLH_SPLASH_BUTTON_WORLD,SLH_SPLASH_BUTTON_WORLD_GLOW,SLH_SPLASH_BUTTON_WORLD_PRESSED},{SLH_SPLASH_BUTTON_SOUND,SLH_SPLASH_BUTTON_SOUND_GLOW,SLH_SPLASH_BUTTON_SOUND_PRESSED},{SLH_SPLASH_BUTTON_INBOX,SLH_SPLASH_BUTTON_INBOX_GLOW,SLH_SPLASH_BUTTON_INBOX_PRESSED}};
static int slh_pageTarget=0,slh_row[3]={0,0,0},slh_focus=-1;
static float slh_pagePos=0,slh_pageVel=0,slh_ribbon=0,slh_ribbonY=0,slh_ribbonVel=0,slh_ribbonYVel=0;
static bool slh_socialPending=false,slh_socialError=false;
static bool slh_initialized=false,slh_ready=false,slh_ribbonReleased=false;
static u64 slh_noticeUntil=0;
static float slh_returnAge=0;
static float slh_dragX=0,slh_dragY=0,slh_dragVX=0,slh_dragVY=0;
static const int slh_colors[3][5]={{0,1,2,3,4},{0,3,5,6,7},{8,4,9}};
static float slh_colorWeights[10]={1};
static u64 slh_last=0;
static int slh_touch=0,slh_touchIndex=-1,slh_tx=0,slh_ty=0,slh_lx=0,slh_ly=0,slh_aButton=-2;
static float slh_swipeStart=0;static bool slh_swiped=false;
/* Each category owns continuous state: no restart or hard-cut on rapid input. */
typedef struct {float platter,icon,iv,center,cv,pv,jelly,jv;} SLHAnim;
static SLHAnim slh_anim[3][5];
static float slh_clamp(float x,float a,float b){return fminf(b,fmaxf(a,x));}
static float slh_smooth(float x){x=slh_clamp(x,0,1);return x*x*(3-2*x);}
static int slh_mod(int p){return (p%3+3)%3;}
static int slh_page(void){return slh_mod(slh_pageTarget);}
static void slh_spring(float *x,float *v,float target,float k,float damping,float dt){
 *v+=(k*(target-*x)-damping*(*v))*dt;*x+=*v*dt;
 if(fabsf(target-*x)<.00015f&&fabsf(*v)<.001f){*x=target;*v=0;}
}
static void slh_resetClock(void){slh_last=0;slh_touch=0;slh_aButton=-2;slh_ribbonReleased=false;slh_returnAge=0;slh_ribbon=slh_ribbonY=slh_ribbonVel=slh_ribbonYVel=0;slh_dragX=slh_dragY=slh_dragVX=slh_dragVY=0;}
static void slh_tick(void){
 u64 now=osGetTime();float dt=slh_last?slh_clamp((now-slh_last)*.001f,0,.05f):1.f/60;slh_last=now;
 while(dt>0){float d=fminf(dt,1.f/120);dt-=d;
  if(!(slh_touch==3&&slh_swiped))slh_spring(&slh_pagePos,&slh_pageVel,(float)slh_pageTarget,260,32,d);
  if(slh_ribbonReleased)slh_returnAge=fminf(2,slh_returnAge+d);
  if(slh_touch!=1||slh_ribbonReleased){slh_spring(&slh_ribbon,&slh_ribbonVel,0,230,29,d);slh_spring(&slh_ribbonY,&slh_ribbonYVel,0,230,29,d);slh_ribbon=fmaxf(0,slh_ribbon);}
  if(slh_touch!=5){slh_spring(&slh_dragX,&slh_dragVX,0,170,18,d);slh_spring(&slh_dragY,&slh_dragVY,0,170,18,d);}
  int color=slh_colors[slh_page()][slh_row[slh_page()]];for(int i=0;i<10;i++)slh_colorWeights[i]+=((i==color?1.f:0.f)-slh_colorWeights[i])*(1-expf(-12*d));
  for(int p=0;p<3;p++)for(int i=0;i<slh_count[p];i++){
   SLHAnim *a=&slh_anim[p][i];float dest=i==slh_row[p]?1:0;
   float old=a->platter;slh_spring(&a->platter,&a->pv,dest,240,32,d);if(dest>0&&old<.94f&&a->platter>=.94f)a->jv+=1.65f;slh_spring(&a->jelly,&a->jv,0,125,15,d);
   slh_spring(&a->icon,&a->iv,dest,300,29,d);
   slh_spring(&a->center,&a->cv,a->icon,420,24,d);
  }
 }
 if(abs(slh_pageTarget)>300&&fabsf(slh_pagePos-slh_pageTarget)<.001f){int shift=slh_pageTarget-slh_page();slh_pageTarget-=shift;slh_pagePos-=shift;}
}
static void slh_goPage(int dir){slh_pageTarget+=dir;slh_focus=-1;slh_aButton=-2;}
static void slh_jumpPage(int p){int d=(p-slh_page()+3)%3;if(d==2)d=-1;slh_goPage(d);}
static void slc_inboxOpen(void);
static void slh_buttonAction(int b){if(b==0){sw_menu=1;sw_row=sw_fireworks?7:sw_lattice?6:sw_datamosh?5:sw_bubbles?4:sw_flake?3:sw_static?2:sw_enabled?1:0;slh_resetClock();}else if(b==1)slh_sound=!slh_sound;else if(b==2)slc_inboxOpen();}
static void slh_leaveVideo(void){
 videoStop();if(slh_videoFromHome){slh_videoFromHome=false;clearPreview();releaseHeldPreview();directVideoRestore();slh_resetClock();}
 else{clearPreview();releaseHeldPreview();for(int c=0;c<cellCount;c++)if(galleryCells[c]==selected){selectedCell=c;break;}
  if(cellCount>0&&(selectedCell<0||selectedCell>=cellCount||galleryCells[selectedCell]!=selected)){for(int c=0;c<cellCount;c++)if(galleryCells[c]>=0){selectedCell=c;selected=galleryCells[c];break;}}ensureVisible();gallerySyncScroll();}
}
static void slh_activate(void){
 int p=slh_page(),i=slh_row[p];if(p!=1||i>1)return;
 if(i==0){slh_resetClock();enterGallery();return;}
 if(directVideoOpen()){slh_videoFromHome=true;slh_resetClock();}
 else{slh_socialError=false;slh_noticeUntil=osGetTime()+3200;slh_resetClock();}
}
static int slh_buttonAt(int x,int y){if(y<16||y>=53)return -1;for(int i=0;i<3;i++)if(x>=18+i*49&&x<55+i*49)return i;return -1;}
static int slh_rowAt(int p,int x,int y){if(x<164||x>=300||y<109||y>=189)return -1;int local=y-111;for(int i=0;i<slh_count[p];i++)if(local>=slh_rows[p][i]-2&&local<slh_rows[p][i+1])return i;return -1;}
static void slh_input(u32 down,u32 held,u32 up){
 if(!slh_ready){sl3dInput(down,held);if(!slterrain_menu&&(down&KEY_A))enterGallery();return;}
 if(slh_debug){if(!slterrain_menu&&(down&KEY_B)){slh_debug=false;slh_resetClock();return;}sl3dInput(down,held);return;}
 if(down&KEY_SELECT){if(sw_fireworks){sw_menu=9;sw_row=0;return;}if(sw_observatory){sw_menu=8;sw_row=0;return;}if(sw_datamosh){sw_menu=6;sw_row=0;return;}if(sw_lattice){sw_menu=7;sw_row=0;return;}if(sw_bubbles){sw_menu=5;sw_row=0;return;}if(sw_flake){sw_menu=3;sw_row=0;return;}if(sw_static){sw_menu=4;sw_row=0;return;}if(sw_enabled){sw_menu=2;sw_row=0;return;}sw_menu=10;sw_row=0;return;}
 if((down&KEY_L)||((down&KEY_DLEFT)&&slh_focus<0))slh_goPage(-1);
 if((down&KEY_R)||((down&KEY_DRIGHT)&&slh_focus<0))slh_goPage(1);
 int p=slh_page();
 if(down&KEY_DUP){if(slh_focus<0){if(slh_row[p]>0)slh_row[p]--;else slh_focus=0;}}
 if(down&KEY_DDOWN){if(slh_focus>=0)slh_focus=-1;else slh_row[p]=(slh_row[p]+1)%slh_count[p];}
 if(down&KEY_DLEFT){if(slh_focus>=0)slh_focus=(slh_focus+2)%3;}
 if(down&KEY_DRIGHT){if(slh_focus>=0)slh_focus=(slh_focus+1)%3;}
 if(down&KEY_A)slh_aButton=slh_focus;
 if(up&KEY_A){int b=slh_aButton;slh_aButton=-2;if(b>=0&&b==slh_focus)slh_buttonAction(b);else if(b==-1&&slh_focus==-1)slh_activate();}
 if(inGallery||slh_debug)return;
 if(down&KEY_TOUCH){touchPosition t;hidTouchRead(&t);slh_tx=slh_lx=t.px;slh_ty=slh_ly=t.py;slh_swiped=false;slh_touchIndex=-1;
  int b=slh_buttonAt(t.px,t.py);slh_touch=0;
  if(t.px>=168&&t.py>=15&&t.py<51){slh_touch=1;slh_ribbonReleased=false;slh_returnAge=0;slh_tx+=(int)roundf(slh_ribbon);slh_ty-=(int)roundf(slh_ribbonY);slh_ribbonVel=slh_ribbonYVel=0;}
  else if(b>=0){slh_touch=2;slh_touchIndex=b;slh_focus=b;}
  else if(t.px>=151&&t.py>=68&&t.py<207){slh_touch=3;slh_touchIndex=slh_rowAt(p,t.px,t.py);slh_swipeStart=slh_pagePos;slh_focus=-1;}
  else if(t.px>=45&&t.px<145&&t.py>=98&&t.py<198){slh_touch=5;slh_tx-=(int)roundf(slh_dragX*2);slh_ty-=(int)roundf(slh_dragY*2);slh_dragVX=slh_dragVY=0;}
  else if(t.px>=26&&t.px<47&&t.py>=75&&t.py<114){slh_touch=4;slh_touchIndex=(t.py-75)/12;if(slh_touchIndex>2)slh_touchIndex=2;}
 }
 if((held&KEY_TOUCH)&&slh_touch){touchPosition t;hidTouchRead(&t);slh_lx=t.px;slh_ly=t.py;
  if(slh_touch==1&&!slh_ribbonReleased){slh_ribbon=slh_clamp(slh_tx-t.px,0,120);slh_ribbonY=slh_clamp(t.py-slh_ty,-fminf(65,14+slh_ribbon),fminf(95,14+slh_ribbon));if(slh_ribbon>=120){slh_ribbonReleased=true;slh_socialPending=true;slh_returnAge=0;slh_ribbonYVel=-105;slh_ribbonVel=-65;}}
  if(slh_touch==5){slh_dragX=slh_clamp((t.px-slh_tx)*.5f,-7,7);slh_dragY=slh_clamp((t.py-slh_ty)*.5f,-7,7);}
  if(slh_touch==3){float dy=t.py-slh_ty;if(fabsf(dy)>9)slh_swiped=true;
   if(slh_swiped){slh_pagePos=slh_swipeStart-slh_clamp(dy/SLH_PAGE_SPAN,-1.15f,1.15f);slh_pageVel=0;}}
 }
 if(up&KEY_TOUCH){int kind=slh_touch,idx=slh_touchIndex;slh_touch=0;
  if(kind==2&&idx==slh_buttonAt(slh_lx,slh_ly))slh_buttonAction(idx);
  if(kind==4&&abs(slh_lx-slh_tx)<12&&abs(slh_ly-slh_ty)<12)slh_jumpPage(idx);
  if(kind==3){if(slh_swiped){float dy=slh_ly-slh_ty;int base=(int)roundf(slh_swipeStart);slh_pageTarget=base+(dy>35?-1:dy< -35?1:0);}
   else if(idx>=0&&idx==slh_rowAt(slh_page(),slh_lx,slh_ly)&&fabsf(slh_pagePos-slh_pageTarget)<.15f){slh_row[slh_page()]=idx;slh_activate();}}
 }
 slh_tick();
}
/* One RGBA8 atlas, bilinear filtered and premultiplied. All UI triangles use
   a separate shader. Clip batches are explicitly submitted before state changes. */
typedef struct {float x,y,z,w,u,v,r,g,b,a;} SLHVertex;
#include "sltheme_assets.h"
#include "slasset_unpack.h"
#define SLT_BYTES ((size_t)SLT_W*SLT_H*4)
static C3D_Tex slh_themeTex;static bool slh_themeReady=false,slh_themeDrawing=false;
static unsigned char *slh_themePixels=NULL;
static int slh_themeLast[10]={-1};
static int slh_themeSlot(int id){if(id==SLH_RIBBON)return 0;for(int b=0;b<3;b++)for(int k=0;k<3;k++)if(id==slh_buttons[b][k])return 1+b*3+k;return -1;}
static void slh_loadTheme(void){
 slh_themePixels=malloc(10*SLT_BYTES);if(!slh_themePixels)return;
 if(!slasset_read("romfs:/splash_bottom/theme.bin",slh_themePixels,10*SLT_BYTES)||!C3D_TexInit(&slh_themeTex,SLT_W,SLT_H,GPU_RGBA8)){free(slh_themePixels);slh_themePixels=NULL;return;}
 C3D_TexSetFilter(&slh_themeTex,GPU_LINEAR,GPU_LINEAR);slh_themeReady=true;
}
/* Called after synchronized FrameBegin, before submitting the home draw.
   Blend premultiplied RGBA once, never stack semitransparent sprites. */
static void slh_updateTheme(void){
 int w[10],sum=0,best=0;for(int i=0;i<10;i++){w[i]=(int)roundf(slh_colorWeights[i]*64);sum+=w[i];if(w[i]>w[best])best=i;}
 w[best]+=64-sum;if(!memcmp(w,slh_themeLast,sizeof(w)))return;
 memcpy(slh_themeLast,w,sizeof(w));unsigned char *dst=slh_themeTex.data;
 int active[10],n=0;for(int i=0;i<10;i++)if(w[i]>0)active[n++]=i;
 if(n==1)memcpy(dst,slh_themePixels+active[0]*SLT_BYTES,SLT_BYTES);
 else for(size_t j=0;j<SLT_BYTES;j++){unsigned v=32;for(int k=0;k<n;k++){int i=active[k];v+=w[i]*slh_themePixels[i*SLT_BYTES+j];}dst[j]=(unsigned char)(v>>6);}
 C3D_TexFlush(&slh_themeTex);
}
static SLHVertex *slh_vertices=NULL;static int slh_n=0;
static C3D_Tex slh_tex;static bool slh_texReady=false;
static DVLB_s *slh_dvlb=NULL;static shaderProgram_s slh_program;static bool slh_programReady=false;static int slh_proj=-1;
static void slh_close(void){if(slh_themeReady)C3D_TexDelete(&slh_themeTex);slh_themeReady=false;free(slh_themePixels);slh_themePixels=NULL;if(slh_vertices)linearFree(slh_vertices);slh_vertices=NULL;if(slh_texReady)C3D_TexDelete(&slh_tex);slh_texReady=false;if(slh_programReady)shaderProgramFree(&slh_program);slh_programReady=false;if(slh_dvlb)DVLB_Free(slh_dvlb);slh_dvlb=NULL;slh_ready=false;}
static bool slh_init(void){
 if(slh_initialized)return slh_ready;
 slh_initialized=true;
 for(int p=0;p<3;p++)slh_anim[p][0]=(SLHAnim){1,1,0,1,0};
 if(C3D_TexInit(&slh_tex,SLH_ATLAS_W,SLH_ATLAS_H,GPU_RGBA8)){slh_texReady=true;
  slh_ready=slasset_read("romfs:/splash_bottom/atlas.bin",slh_tex.data,(size_t)SLH_ATLAS_W*SLH_ATLAS_H*4);}
 if(!slh_ready){slh_close();return false;}
 C3D_TexFlush(&slh_tex);
 C3D_TexSetFilter(&slh_tex,GPU_LINEAR,GPU_LINEAR);
 slh_dvlb=DVLB_ParseFile((u32*)slhome_vsh_shbin,slhome_vsh_shbin_size);if(!slh_dvlb){slh_close();return false;}
 shaderProgramInit(&slh_program);slh_programReady=true;shaderProgramSetVsh(&slh_program,&slh_dvlb->DVLE[0]);
 slh_proj=shaderInstanceGetUniformLocation(slh_program.vertexShader,"projection");
 slh_vertices=linearAlloc(SLH_MAX_VERTS*sizeof(*slh_vertices));if(slh_proj<0||!slh_vertices){slh_close();return false;}
 slh_loadTheme();return true;
}
static SLHVertex slh_vertex(int id,float sx,float sy,float x,float y,float w,float a){
 if(slh_themeDrawing){int k=slh_themeSlot(id);if(k>=0)return (SLHVertex){x*w,y*w,.5f*w,w,(slt_assets[k].x+sx)/SLT_W,1.f-(slt_assets[k].y+sy)/SLT_H,a,a,a,a};}
 return (SLHVertex){x*w,y*w,.5f*w,w,(slh_assets[id].x+sx)/SLH_ATLAS_W,1.f-(slh_assets[id].y+sy)/SLH_ATLAS_H,a,a,a,a};
}
static void slh_quad(SLHVertex a,SLHVertex b,SLHVertex c,SLHVertex d){if(slh_n+6>SLH_MAX_VERTS)return;slh_vertices[slh_n++]=a;slh_vertices[slh_n++]=b;slh_vertices[slh_n++]=c;slh_vertices[slh_n++]=a;slh_vertices[slh_n++]=c;slh_vertices[slh_n++]=d;}
static void slh_crop(int id,float sx,float sy,float sw,float sh,float x,float y,float w,float h,float a){
 if(a<=.001f||w<=0||h<=0||y>=240||y+h<=0)return;
 slh_quad(slh_vertex(id,sx,sy,x,y,1,a),slh_vertex(id,sx+sw,sy,x+w,y,1,a),slh_vertex(id,sx+sw,sy+sh,x+w,y+h,1,a),slh_vertex(id,sx,sy+sh,x,y+h,1,a));
}
static void slh_sprite(int id,float x,float y,float a){slh_crop(id,0,0,slh_assets[id].w,slh_assets[id].h,x,y,slh_assets[id].w,slh_assets[id].h,a);}
static void slh_icon(int id,float x,float y,float lag,float depth,float dx,float dy,float a){
 if(fabsf(lag)<.025f&&fabsf(depth)<.0005f&&fabsf(dx)<.025f&&fabsf(dy)<.025f){slh_sprite(id,roundf(x),roundf(y),a);return;}
 /* Inner corners (10,15) to (57,62), four trapezoids + center.
    W encodes perspective: positive depth brings only the inner panel forward. */
 const float sx[8]={0,73,73,0,10,57,57,10},sy[8]={0,0,77,77,15,15,62,62};SLHVertex v[8];
 for(int i=0;i<8;i++){float w=i<4?1.f:1.f-depth;float xx=i<4?sx[i]:36.5f+(sx[i]-36.5f)/w+dx;float yy=i<4?sy[i]:38.5f+(sy[i]-38.5f)/w+lag+dy;v[i]=slh_vertex(id,sx[i],sy[i],x+xx,y+yy,w,a);}
 slh_quad(v[0],v[1],v[5],v[4]);slh_quad(v[1],v[2],v[6],v[5]);slh_quad(v[2],v[3],v[7],v[6]);slh_quad(v[3],v[0],v[4],v[7]);slh_quad(v[4],v[5],v[6],v[7]);
}
static void slh_drawRange(int first,int end){if(end>first)C3D_DrawArrays(GPU_TRIANGLES,first,end-first);}
static float slh_pageOffset(int p){float d=(float)p-slh_pagePos;while(d>1.5f)d-=3;while(d< -1.5f)d+=3;return d;}
static float slh_pageAlpha(float d){return slh_smooth(1-fabsf(d));}
/* Shared curve across both textured end and stretchable middle. The right
   anchor is fixed; end retains its authored 118px width, including text. */
static float slh_ribbonCurve(float x,float left,float right,float dy){
 float t=slh_clamp((x-left)/(right-left),0,1),u=1-t;
 /* Blend an S into a one-sided C as the gesture becomes more vertical.
    End and middle share the same curve; the fixed base stays horizontal. */
 float c=slh_smooth(fabsf(dy)/(20.f+.22f*(168-left)));
 float shape=(1-c)*(1-slh_smooth(t))+c*u*u;
 float wave=0;
 if(slh_ribbonReleased){
  float a=slh_returnAge;
  float jump=-8.f*sinf(3.14159265f*slh_clamp(a/.18f,0,1))*u*u;
  float taper=sinf(3.14159265f*t);taper*=taper;
  wave=jump+11.f*expf(-6.5f*a)*sinf(27.f*a-6.f*t)*taper*slh_smooth(a/.045f);
 }
 return 15+dy*shape+wave;
}
/* Rotate each vertical cross-section along the centerline rather than
   shearing the lettering. Limit the local angle and taper the twist at
   the fixed base. The zero-displacement case is pixel-identical to .35.17. */
static void slh_ribbonSection(float x,float left,float right,float dy,float *tx,float *ty,float *bx,float *by){
 float y=slh_ribbonCurve(x,left,right,dy)+18.f;
 float x0=fmaxf(left,x-.25f),x1=fminf(right,x+.25f);
 float slope=(x1>x0)?(slh_ribbonCurve(x1,left,right,dy)-slh_ribbonCurve(x0,left,right,dy))/(x1-x0):0;
 slope=slh_clamp(slope,-.85f,.85f)*slh_smooth((right-x)/18.f);
 float normal=18.f/sqrtf(1+slope*slope);
 *tx=x+slope*normal;*ty=y-normal;*bx=x-slope*normal;*by=y+normal;
}
static void slh_drawRibbon(void){
 float pull=slh_clamp(slh_ribbon,0,120),dy=slh_ribbonY;
 /* Full authored ribbon is 134x36. Use a single source and identical
    cross-sections at every seam. No alpha-overlap or independent UV edges. */
 if(pull<.5f&&fabsf(dy)<.5f&&(!slh_ribbonReleased||slh_returnAge>.85f)){slh_sprite(SLH_RIBBON,168,15,1);return;}
 float left=168-pull,ex=left+118,bx=288;
 float tx0,ty0,bx0,by0;slh_ribbonSection(left,left,bx,dy,&tx0,&ty0,&bx0,&by0);
 float u0=0;
 for(int i=1;i<=49;i++){
  float x,u;
  if(i<=24){float t=i/24.f;x=left+118*t;u=118*t;}
  else if(i<=48){float t=(i-24)/24.f;x=ex+(bx-ex)*t;u=118+2*t;}
  else{x=302;u=134;}
  float tx1,ty1,bx1,by1;
  if(i==49){tx1=bx1=x;ty1=15;by1=51;}else slh_ribbonSection(x,left,bx,dy,&tx1,&ty1,&bx1,&by1);
  slh_quad(slh_vertex(SLH_RIBBON,u0,0,tx0,ty0,1,1),slh_vertex(SLH_RIBBON,u,0,tx1,ty1,1,1),slh_vertex(SLH_RIBBON,u,36,bx1,by1,1,1),slh_vertex(SLH_RIBBON,u0,36,bx0,by0,1,1));
  tx0=tx1;ty0=ty1;bx0=bx1;by0=by1;u0=u;
 }
}
static void slh_draw(void){
 if(!slh_init()){sl3dBottom();return;}
 slh_n=0;slh_sprite(SLH_SPLASH_BTM_BACK,0,0,1);int bgEnd=slh_n;
 /* 1: scrolling text is the lowest authored content; selected row only. */
 for(int p=0;p<3;p++){float d=slh_pageOffset(p),a=slh_pageAlpha(d);if(a<=.001f)continue;
  float y=111+d*SLH_PAGE_SPAN;
  for(int i=0;i<slh_count[p];i++){int id=slh_text[p][i==slh_row[p]&&(p!=slh_page()||slh_focus<0)],sy=slh_rows[p][i],h=slh_rows[p][i+1]-sy;slh_crop(id,0,sy,slh_assets[id].w,h,170,y+sy,slh_assets[id].w,h,a);}
 }
 int listEnd=slh_n;slh_sprite(SLH_SPLASHFADE,151,68,1);int fadeEnd=slh_n;
 /* 2: circle transfers. Draw the empty socket first, then moving color.
    Large source used throughout motion; crossfade only near the small endpoint. */
 for(int p=0;p<3;p++){float d=slh_pageOffset(p),a=slh_pageAlpha(d);if(a<=.001f)continue;
  for(int i=0;i<slh_count[p];i++)slh_sprite(SLH_SMALLPLATTER_EMPTY,169+i*22,76,a);
  for(int i=0;i<slh_count[p];i++){float t=slh_smooth(slh_anim[p][i].platter),s=20+80*t,x=169+i*22+(45-(169+i*22))*t,y=76+(98-76)*t;
   float big=slh_smooth(t*8),j=slh_clamp(slh_anim[p][i].jelly,-.035f,.045f)*t,dx=(p==slh_page()&&i==slh_row[p])?slh_dragX*.22f*t:0,dy=(p==slh_page()&&i==slh_row[p])?slh_dragY*.22f*t:0;slh_crop(slh_big[p][i],0,0,100,100,x+dx-s*j*.5f,y+dy+s*j*.5f,s*(1+j),s*(1-j),a*big);slh_crop(SLH_SMALLPLATTER_GRAY,0,0,20,20,x,y,s,s,a*(1-big));}
 }
 int platterEnd=slh_n;
 /* 3: flat shadows then relief icons, in the same y=68..207 clip band. */
 for(int pass=0;pass<2;pass++)for(int p=0;p<3;p++){float d=slh_pageOffset(p),a=slh_pageAlpha(d);if(a<=.001f)continue;
  for(int i=0;i<slh_count[p];i++){SLHAnim *v=&slh_anim[p][i];float k=slh_clamp(v->icon,0,1),alpha=a*slh_smooth(k*1.25f);if(alpha<=.001f)continue;
   int icon=(p==0&&i<4)?i:0;float y=105+100*(1-v->icon)+d*SLH_PAGE_SPAN;
   float lag=slh_clamp(100*(v->icon-v->center),-3.2f,3.2f),depth=slh_clamp(-lag*.012f,-.027f,.045f);
   float dx=(p==slh_page()&&i==slh_row[p])?slh_clamp(slh_dragX,-7,7):0,dy=(p==slh_page()&&i==slh_row[p])?slh_clamp(slh_dragY,-7,7):0;
   if(pass==0)slh_sprite(slh_shadows[icon],56+dx*.12f,y+dy*.12f,alpha);else slh_icon(slh_icons[icon],56,y,lag,depth,dx,dy,alpha);
  }
 }
 int iconEnd=slh_n;
 for(int p=0;p<3;p++){float a=slh_pageAlpha(slh_pageOffset(p));if(a<=.001f)continue;
  for(int i=0;i<slh_count[p];i++){float w=slh_anim[p][i].platter;if(w>.001f)slh_sprite(slh_title[p][i],55,77,a*w);}
 }
 for(int i=0;i<3;i++)slh_sprite(i==slh_page()?SLH_EMPTY_DOT:SLH_FULL_DOT,33,78+i*12,1);
 int buttonState[3];for(int i=0;i<3;i++){bool press=(slh_aButton==i)||(slh_touch==2&&slh_touchIndex==i&&slh_buttonAt(slh_lx,slh_ly)==i);buttonState[i]=press?2:slh_focus==i?1:0;}
 slh_sprite(SLH_SPLASH_BTM_BACK_SHADOW,156,0,1-slh_clamp(slh_ribbon/30.f,0,1));
 int themeStart=slh_n;
 if(slh_themeReady){slh_updateTheme();slh_themeDrawing=true;}
 for(int i=0;i<3;i++)slh_sprite(slh_buttons[i][buttonState[i]],18+i*49,16,1);
 slh_drawRibbon();slh_themeDrawing=false;
 if(!slh_themeReady)themeStart=slh_n;
 /* C2D is flushed before changing state. Direct draws have no hidden batch. */
 C2D_Flush();C3D_BindProgram(&slh_program);C3D_Mtx m;Mtx_OrthoTilt(&m,0,320,240,0,0,1,true);C3D_FVUnifMtx4x4(GPU_VERTEX_SHADER,slh_proj,&m);
 C3D_AttrInfo *at=C3D_GetAttrInfo();AttrInfo_Init(at);AttrInfo_AddLoader(at,0,GPU_FLOAT,4);AttrInfo_AddLoader(at,1,GPU_FLOAT,2);AttrInfo_AddLoader(at,2,GPU_FLOAT,4);
 C3D_BufInfo *buf=C3D_GetBufInfo();BufInfo_Init(buf);BufInfo_Add(buf,slh_vertices,sizeof(SLHVertex),3,0x210);
 GSPGPU_FlushDataCache(slh_vertices,slh_n*sizeof(*slh_vertices));
 C3D_TexBind(0,&slh_tex);C3D_TexEnv *env=C3D_GetTexEnv(0);C3D_TexEnvInit(env);C3D_TexEnvSrc(env,C3D_Both,GPU_TEXTURE0,GPU_PRIMARY_COLOR,GPU_PRIMARY_COLOR);C3D_TexEnvFunc(env,C3D_Both,GPU_MODULATE);for(int i=1;i<6;i++)C3D_TexEnvInit(C3D_GetTexEnv(i));
 C3D_DepthTest(false,GPU_ALWAYS,GPU_WRITE_COLOR);C3D_AlphaTest(false,GPU_ALWAYS,0);C3D_CullFace(GPU_CULL_NONE);C3D_AlphaBlend(GPU_BLEND_ADD,GPU_BLEND_ADD,GPU_ONE,GPU_ONE_MINUS_SRC_ALPHA,GPU_ONE,GPU_ONE_MINUS_SRC_ALPHA);
 C3D_SetScissor(GPU_SCISSOR_DISABLE,0,0,0,0);slh_drawRange(0,bgEnd);
 C3D_SetScissor(GPU_SCISSOR_NORMAL,240-SLH_CLIP_BOTTOM,0,240-SLH_CLIP_TOP,320);slh_drawRange(bgEnd,listEnd);
 C3D_SetScissor(GPU_SCISSOR_DISABLE,0,0,0,0);slh_drawRange(listEnd,fadeEnd);slh_drawRange(fadeEnd,platterEnd);
 C3D_SetScissor(GPU_SCISSOR_NORMAL,240-SLH_CLIP_BOTTOM,0,240-SLH_CLIP_TOP,320);slh_drawRange(platterEnd,iconEnd);
 C3D_SetScissor(GPU_SCISSOR_DISABLE,0,0,0,0);slh_drawRange(iconEnd,themeStart);if(slh_themeReady&&themeStart<slh_n){C3D_TexBind(0,&slh_themeTex);slh_drawRange(themeStart,slh_n);}
 C3D_AlphaBlend(GPU_BLEND_ADD,GPU_BLEND_ADD,GPU_SRC_ALPHA,GPU_ONE_MINUS_SRC_ALPHA,GPU_ONE,GPU_ONE_MINUS_SRC_ALPHA);C2D_Prepare();C2D_SceneBegin(bottomTarget);
 if(osGetTime()<slh_noticeUntil){C2D_DrawRectSolid(52,188,.98f,216,17,C2D_Color32(40,50,60,220));printTextZ(slh_socialError?"Social Feed assets unavailable":"No playable video found",60,190,.99f,.32f,C2D_Color32(255,255,255,255));}
}
