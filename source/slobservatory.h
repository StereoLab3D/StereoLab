/* Observatory: original miniature space diorama. Bounded projected geometry;
 * same positions, seed and time for both eyes. No per-eye simulation. */
static double ob_time=0;static u64 ob_last=0;static float ob_boost=1;
static float ob_hash01(unsigned n){return (wfx_hash(n)>>8)*(1.f/16777216.f);}
static void ob_tick(float boost){u64 now=osGetTime();float dt=ob_last?wfx_clamp((now-ob_last)*.001f,0,.12f):0;ob_last=now;ob_boost+=(boost-ob_boost)*wfx_clamp(dt*5,0,1);ob_time+=dt*ob_speed*ob_boost;}
static u32 ob_color(int pal,float shade,float alpha){float v=wfx_clamp(shade,0,1)*4;int k=(int)v;if(k>3)k=3;float f=v-k;int rgb[3];for(int c=0;c<3;c++)rgb[c]=(int)lroundf(slbm_palettes[pal][k][c]*(1-f)+slbm_palettes[pal][k+1][c]*f);return C2D_Color32(rgb[0],rgb[1],rgb[2],(int)(255*wfx_clamp(alpha,0,1)));}
/* Small gradient vignette with continuous alpha at the corners. */
static void bl_drawVignette(void){const float outer[4][2]={{0,0},{400,0},{400,240},{0,240}},inner[4][2]={{44,33},{356,33},{356,207},{44,207}};u32 a=C2D_Color32(255,255,255,85),b=C2D_Color32(255,255,255,0);for(int k=0;k<4;k++){int j=(k+1)%4;C2D_DrawTriangle(outer[k][0],outer[k][1],a,outer[j][0],outer[j][1],a,inner[k][0],inner[k][1],b,.021f);C2D_DrawTriangle(outer[j][0],outer[j][1],a,inner[j][0],inner[j][1],b,inner[k][0],inner[k][1],b,.021f);}}
#include "slswirl_math.h"
static float ob_noise(float x,float y,float z,unsigned seed){
 int ix=(int)floorf(x),iy=(int)floorf(y),iz=(int)floorf(z);float a=wfx_smooth(x-ix),b=wfx_smooth(y-iy),c=wfx_smooth(z-iz),v[2];
 for(int k=0;k<2;k++){float r[2];for(int j=0;j<2;j++){unsigned h=seed+(unsigned)ix*1973u+(unsigned)(iy+j)*7919u+(unsigned)(iz+k)*31337u;float l=ob_hash01(h),m=ob_hash01(h+1973u);r[j]=l+(m-l)*a;}v[k]=r[0]+(r[1]-r[0])*b;}return v[0]+(v[1]-v[0])*c;
}
/* Discrete surface materials, sampled on a sphere; lighting is applied only
 * after material selection. Smooth and pixel styles share the same map. */
#define OB_WORLD_COUNT 11
#define OB_SLOTS 5
#define OB_MAP_W 160
#define OB_MAP_H 80
#define OB_TEX 128
typedef struct {C3D_Tex tex[2];bool ready,mapReady,pixel,dither,life;unsigned seed;int world,pal,n,shade;float eyeAngle;u64 at;uint8_t material[OB_MAP_W*OB_MAP_H];} ObCache;
static ObCache ob_cache[OB_SLOTS];
#define ob_pixelReady (ob_cache[0].ready)
#define ob_pixelTex (ob_cache[0].tex)
#define ob_pixelRes (ob_cache[0].n)
static C3D_Tex ob_skyTex;static bool ob_skyReady=false;static unsigned ob_skySeed;static int ob_skyKind=-1,ob_skyPal=-1,ob_skyAmount=-1;static bool ob_skyPixel;
static void ob_close(void){for(int i=0;i<OB_SLOTS;i++){if(ob_cache[i].ready)for(int e=0;e<2;e++)C3D_TexDelete(&ob_cache[i].tex[e]);memset(&ob_cache[i],0,sizeof ob_cache[i]);}if(ob_skyReady)C3D_TexDelete(&ob_skyTex);ob_skyReady=false;ob_last=0;}
static float ob_craters[12][4];
static int ob_material(int world,unsigned seed,float x,float y,float z,float lon){
 float a=ob_noise(x*3.1f,y*3.1f,z*3.1f,seed),b=ob_noise(x*7,y*7,z*7,seed+41),c=ob_noise(x*15,y*15,z*15,seed+73),land=.66f*a+.25f*b+.09f*c;
 float warp=ob_noise(x*3+4,y*4,z*3,seed+117);int m=0;
 switch(world){
 case 1:case 11: /* Oceans, shelf, land, mountain, clouds */
  {float coast=world==11?.61f:.49f;m=land<coast-.045f?0:land<coast?1:land<coast+.11f?2:3;
   if(ob_noise(x*5+3,y*11,z*5,seed+131)>.69f)m=4;
   if(fabsf(y)>.90f+.08f*b)m=4;
   break;}
 case 2: /* Fragmented rocky body, deep fissures */
 case 3: /* Crystal */
  m=land<.37f?0:land<.46f?1:land<.55f?2:land<.64f?3:4;if(fabsf(sinf((x+y*.8f+z*.5f)*12+warp*4))<.09f)m=0;break;
 case 4:case 9:case 10:{ /* Gas, marbled, storm: distorted latitudinal bands */
  float sx=sinf(lon+(seed%100)*.0628f),sy=y-.25f*sinf((seed%37)*.17f),r2=sx*sx*2.5f+sy*sy*10;float vortex=0;
  if(r2<1.1f){float theta=atan2f(sy*3,sx*1.5f);vortex=world==10?2.7f*sinf(theta+5*r2)*(1-r2):.6f*(1-r2);}
  float v=y*(world==9?14:16)+(warp-.5f)*(world==4?2.2f:7.f)+vortex+.65f*sinf(lon*3+y*5);float f=sinf(v)+.18f*sinf(v*2+.5f);
  m=f<-.70f?0:f<-.22f?1:f<.32f?2:f<.80f?3:4;
  if(r2<.17f)m=r2<.075f?0:4;
  break;}
 case 5:m=0;break; /* anomaly rim is computed in projection */
 case 6: { /* Impact craters on a layered moon */
  m=land>.62f?3:land>.48f?2:1;
  for(int i=0;i<12;i++){float dot=x*ob_craters[i][0]+y*ob_craters[i][1]+z*ob_craters[i][2],edge=ob_craters[i][3];if(dot>edge){m=dot<edge+.018f?4:dot<edge+.034f?1:0;break;}}break;}
 case 7: {float vein=fabsf(a-.5f+.09f*sinf(17*x+11*y+warp*3));m=vein<.035f?4:vein<.065f?3:land>.57f?2:land>.43f?1:0;break;}
 case 8: {float seam=fabsf(b-.5f+.10f*sinf(9*y+6*z));m=seam<.035f?4:land<.4f?0:land<.52f?1:land<.64f?2:3;if(fabsf(y)>.72f+.15f*a)m=4;break;}
 default:m=(int)(land*4);break;
 }return wfx_ic(m,4);
}
static void ob_buildMap(ObCache*c,int world,unsigned seed){float lon[OB_MAP_W],sx[OB_MAP_W],sz[OB_MAP_W];for(int x=0;x<OB_MAP_W;x++){lon[x]=(x+.5f)*2*LF_PI/OB_MAP_W-LF_PI;sx[x]=sinf(lon[x]);sz[x]=cosf(lon[x]);}if(world==6)for(int i=0;i<12;i++){float h=2*ob_hash01(seed+i*239u+23)-1,ang=2*LF_PI*ob_hash01(seed+i*733u+77),rr=sqrtf(fmaxf(0,1-h*h));ob_craters[i][0]=rr*cosf(ang);ob_craters[i][1]=h;ob_craters[i][2]=rr*sinf(ang);ob_craters[i][3]=.95f-.07f*ob_hash01(seed+i*13u);}for(int y=0;y<OB_MAP_H;y++){float lat=((y+.5f)/OB_MAP_H-.5f)*LF_PI,v=sinf(lat),r=cosf(lat);for(int x=0;x<OB_MAP_W;x++)c->material[y*OB_MAP_W+x]=(uint8_t)ob_material(world,seed,r*sx[x],v,r*sz[x],lon[x]);}c->mapReady=true;}
static void ob_base(int world,int pal,int mat,int rgb[3]){
 int p=pal,k=mat; /* use other existing biome hues for physical materials */
 if(world==1||world==11){if(mat<2){p=(pal==7?8:7);k=mat?3:1;}else if(mat==4){p=pal;k=4;}else{k=mat==2?2:3;}}
 if(world==7){if(mat>=3){p=1;k=mat==4?4:2;}else k=mat;}
 if(world==8){if(mat>=3){p=7;k=4;}else k=mat+1;}
 for(int i=0;i<3;i++){rgb[i]=slbm_palettes[p][k][i];if((world==1||world==11)&&mat==4)rgb[i]=(rgb[i]+2*240)/3;}
}
static void ob_project(ObCache*c,int world,int pal,unsigned seed,float t,float half,float radius,int n,bool pixel){
 bool mapChange=!c->mapReady||c->seed!=seed||c->world!=world;
 if(mapChange)ob_buildMap(c,world,seed);
 if(!c->ready){if(!C3D_TexInit(&c->tex[0],OB_TEX,OB_TEX,GPU_RGBA8))return;if(!C3D_TexInit(&c->tex[1],OB_TEX,OB_TEX,GPU_RGBA8)){C3D_TexDelete(&c->tex[0]);return;}c->ready=true;}
 c->seed=seed;c->world=world;c->pal=pal;c->n=n;c->pixel=pixel;c->dither=ob_dither;c->life=ob_life;c->shade=ob_shading;c->eyeAngle=atan2f(half*.9f,fmaxf(1,radius));c->at=osGetTime();
 for(int e=0;e<2;e++)C3D_TexSetFilter(&c->tex[e],pixel?GPU_NEAREST:GPU_LINEAR,pixel?GPU_NEAREST:GPU_LINEAR);
 int base[5][3];for(int m=0;m<5;m++)ob_base(world,pal,m,base[m]);
 static const int bayer[4][4]={{0,8,2,10},{12,4,14,6},{3,11,1,9},{15,7,13,5}};
 float spin=fmodf(t*.11f,2*LF_PI);
 for(int eye=0;eye<2;eye++){
  uint8_t*out=c->tex[eye].data;if(eye&&fabsf(half)<.001f){memcpy(out,c->tex[0].data,OB_TEX*OB_TEX*4);C3D_TexFlush(&c->tex[eye]);continue;}
  memset(out,0,OB_TEX*OB_TEX*4);float angle=(eye?-1:1)*c->eyeAngle,co=cosf(angle),si=sinf(angle);
  for(int y=0;y<n;y++){float v=(2.f*y+1)/n-1;float myf=(asinf(v)/LF_PI+.5f)*OB_MAP_H-.5f;int my=wfx_ic((int)floorf(myf+.5f),OB_MAP_H-1),my0=wfx_ic((int)floorf(myf),OB_MAP_H-1),my1=wfx_ic(my0+1,OB_MAP_H-1);float fy=wfx_clamp(myf-my0,0,1);for(int x=0;x<n;x++){
   float U=(2.f*x+1)/n-1,r2=U*U+v*v;if(r2>1)continue;float Z=sqrtf(1-r2),u=U*co-Z*si,z=U*si+Z*co;
   float lon=atan2f(u,z)+spin,mxf=(lon/(2*LF_PI)+.5f)*OB_MAP_W-.5f;int mx=(int)floorf(mxf+.5f);mx=(mx%OB_MAP_W+OB_MAP_W)%OB_MAP_W;int m=c->material[my*OB_MAP_W+mx];int mx0=(int)floorf(mxf);float fx=mxf-mx0;mx0=(mx0%OB_MAP_W+OB_MAP_W)%OB_MAP_W;int mx1=(mx0+1)%OB_MAP_W;int m00=c->material[my0*OB_MAP_W+mx0],m10=c->material[my0*OB_MAP_W+mx1],m01=c->material[my1*OB_MAP_W+mx0],m11=c->material[my1*OB_MAP_W+mx1];
   float light=wfx_clamp(-.48f*u-.52f*v+.71f*z,0,1),rim=(1-Z);float lit=.48f+.52f*light;
   if(ob_shading==0)lit=1;else if(ob_shading==1)lit=light>.45f?1:.64f;else if(ob_shading==2)lit=light>.36f?.90f+.10f*light:.58f+.12f*light;
   if(pixel&&ob_shading!=0){float d=ob_dither?(bayer[y&3][x&3]-7.5f)/64.f:0;lit=wfx_clamp(floorf((lit+d)*5+.5f)/5,.35f,1);}
   unsigned idx=(((y>>3)*16+(x>>3))*64+dm_morton(x,y))*4;uint8_t*d=out+idx;d[0]=255;
   float fresnel=ob_shading==2?rim*rim*rim*.72f:0;if(pixel&&fresnel<.13f)fresnel=0;
   for(int k=0;k<3;k++){float color=base[m][k];if(!pixel&&(m00!=m10||m00!=m01||m00!=m11)){float top=base[m00][k]+(base[m10][k]-base[m00][k])*fx,bot=base[m01][k]+(base[m11][k]-base[m01][k])*fx;color=top+(bot-top)*fy;}color*=lit;float highlight=slbm_palettes[pal][4][k]*.7f+76;d[3-k]=(uint8_t)wfx_ic((int)(color+(highlight-color)*fresnel+.5f),255);}
   if(world==5){if(Z>.5f){d[1]=8;d[2]=5;d[3]=4;}else{int k=Z<.25f?4:2;for(int j=0;j<3;j++)d[3-j]=slbm_palettes[pal][k][j];}}
   if(ob_life&&(world==1||world==11)&&m==2&&light<.20f&&ob_hash01(seed+(unsigned)mx*991u+(unsigned)my*71u)>.94f){d[3]=255;d[2]=221;d[1]=151;}
  }}C3D_TexFlush(&c->tex[eye]);
 }
}

#ifdef SLWALLFX_LEGACY_TEST
static void ob_pixelBuild(int world,int pal,unsigned seed,float t,float half,float radius){ob_project(&ob_cache[0],world,pal,seed,t,half,radius,ob_pixelSize,true);}
#endif
/* Cached procedural sky; Swirl mode uses the exact existing domain-warped
 * Swirl field with a dark nebular palette. Rebuild only on seed/settings. */
#define OB_SKY_W 200
#define OB_SKY_H 120
static void ob_prepareSky(int pal){int kind=ob_sky?ob_sky:1+(int)(wfx_hash(ob_seed)%3);if(ob_skyReady&&ob_skySeed==ob_seed&&ob_skyKind==kind&&ob_skyPal==pal&&ob_skyPixel==ob_pixel&&ob_skyAmount==ob_skyStrength)return;
 if(!ob_skyReady){if(!C3D_TexInit(&ob_skyTex,256,128,GPU_RGBA8))return;ob_skyReady=true;}C3D_TexSetFilter(&ob_skyTex,ob_pixel?GPU_NEAREST:GPU_LINEAR,ob_pixel?GPU_NEAREST:GPU_LINEAR);ob_skySeed=ob_seed;ob_skyKind=kind;ob_skyPal=pal;ob_skyPixel=ob_pixel;ob_skyAmount=ob_skyStrength;uint8_t*d=ob_skyTex.data;memset(d,0,256*128*4);float seed=(ob_seed%10000)*.013f;SwNoiseCell cells[9]={{0}};sw_sin_init();
 for(int y=0;y<OB_SKY_H;y++)for(int x=0;x<OB_SKY_W;x++){float u=(x-100)/60.f,v=(y-60)/60.f,xx=u*.87f-v*.5f,yy=u*.5f+v*.87f,r=sqrtf(xx*xx+yy*yy);float f=0,noise=sw_fb(xx*2+seed,yy*2-seed,1.1f);
  if(kind==1){float band=yy-.25f*sinf(xx*3+seed)-.6f*(noise-.5f);f=expf(-band*band*3.6f)*(.28f+noise*.85f);}
  if(kind==2){float a=atan2f(yy*2,xx),rr=sqrtf(xx*xx+yy*yy*4);float spiral=.5f+.5f*cosf(a*2-rr*6+seed);f=expf(-rr*.9f)*(.24f+.75f*spiral)*(.6f+.6f*noise);f=fmaxf(f,expf(-rr*rr*10));}
  if(kind==3)f=sw_fieldCached(u*1.8f+seed,v*1.8f-seed,seed,1.2f,cells)*.9f;
  if(kind==5)f=wfx_smooth((noise-.30f)/.65f)*(.70f+.30f*sinf(r*2));
  if(ob_pixel||kind==3||kind==5)f=floorf(f*7)/7;
  float amount=f*ob_skyStrength*.01f;int k=wfx_ic((int)(f*5),4);unsigned i=(((y>>3)*32+(x>>3))*64+dm_morton(x,y))*4;d[i]=255;for(int c=0;c<3;c++)d[i+3-c]=(uint8_t)wfx_ic((int)(3+c*3+slbm_palettes[pal][k<4?k+1:4][c]*amount*.85f),255);
 }C3D_TexFlush(&ob_skyTex);
}
static void ob_skyDraw(float t,float half){half*=ob_skyDepth*.02f;C2D_DrawRectSolid(0,0,.01f,400,240,C2D_Color32(3,5,12,255));if(ob_skyReady){Tex3DS_SubTexture sub={OB_SKY_W,OB_SKY_H,0,1,OB_SKY_W/256.f,1-OB_SKY_H/128.f};C2D_Image im={&ob_skyTex,&sub};/* Overscan permits gentle parallax without exposing edges. */C2D_DrawImageAt(im,-10+wfx_clamp(half*-.4f+3*sinf(t*.025f),-10,10),-6,.011f,NULL,2.1f,2.1f);}
 float grid=ob_pixel?2.f:1.f;for(int i=0;i<106;i++){float z=-.6f-ob_hash01(ob_seed+i*3u)*.5f,x=ob_hash01(ob_seed+i*991u+7)*400+half*z,y=ob_hash01(ob_seed+i*533u+4)*240;float a=.3f+.6f*ob_hash01(ob_seed+i*523u+2);if(ob_pixel){x=floorf(x/grid+.5f)*grid;y=floorf(y/grid+.5f)*grid;}float r=i%23==0?grid*2:grid;u32 c=C2D_Color32(205,216,245,(int)(a*255));C2D_DrawRectSolid(x,y,.015f,r,r,c);if(i%23==0){C2D_DrawRectSolid(x-grid,y+grid*.5f,.015f,r+2*grid,grid,c);C2D_DrawRectSolid(x+grid*.5f,y-grid,.015f,grid,r+2*grid,c);}}
}
typedef struct {int slot,world,pal;unsigned seed;float x,y,r,depth,half;int n;bool foreground;} ObPose;
static ObPose ob_poses[OB_SLOTS];static int ob_poseN;
static int ob_slotFor(int64_t id){int k=(int)(id%OB_SLOTS);return k<0?k+OB_SLOTS:k;}
static void ob_pose(int64_t id,float distance,float half,ObPose*p){unsigned seed=ob_auto?wfx_hash(ob_seed^(unsigned)id^(unsigned)((uint64_t)id>>32)):ob_seed;float d=distance;int world=ob_world?ob_world:1+(int)(seed%OB_WORLD_COUNT);int pal=ob_palette>=0?ob_palette:(int)((seed>>8)%11);float r=64*expf(-d*.86f)*( .92f+.16f*ob_hash01(seed+77));float x=200,y=115;
 if(ob_travel&&ob_auto){y=d>=0?26+89*expf(-d*1.15f):115+300*powf(-d,1.65f);if(ob_travel==2)x+=sinf(d*2.7f+(float)(id%32)*2.1f)*ob_wave*.68f;}
 if(ob_travel&&ob_auto&&ob_visible>1&&d>ob_visible-1.5f)r*=wfx_smooth((ob_visible-1-d)*2);
 float depth=.10f-d*.75f;int n=ob_pixel?ob_pixelSize:112;if(d>.35f){int cap=ob_pixel?(int)fmaxf(16,roundf(2*r/(128.f/ob_pixelSize))): (int)fmaxf(20,r*1.5f);if(n>cap)n=cap;}n=wfx_ic(n,112);if(n<16)n=16;
 *p=(ObPose){ob_slotFor(id),world,pal,seed,x,y,r,depth,half,n,ob_foreground&&d<-.58f};
}
/* At most one expensive animated projection per frame. All visible worlds
 * are prepared at black startup, and far entries are prepared before arrival. */
static void ob_prepare(bool warm){float half=.5f*osGet3DSliderState()*slsocial_flatten*ob_depth;double cycles=ob_time/fmaxf(1,ob_interval);int64_t epoch=ob_auto?(int64_t)floor(cycles):0;float f=ob_auto?(float)(cycles-floor(cycles)):0;
 ob_poseN=0;int count=ob_travel&&ob_auto?ob_visible:1;for(int j=count-1;j>=0;j--){ObPose*p=&ob_poses[ob_poseN++];ob_pose(epoch+j,ob_travel&&ob_auto?j-f:0,half,p);}ob_effectivePalette=ob_poses[ob_poseN-1].pal;int skyPal=ob_palette>=0?ob_palette:(int)((wfx_hash(ob_seed)>>8)%11);ob_prepareSky(skyPal);
 float t=(float)fmod(ob_time,30000.0);u64 now=osGetTime();int budget=warm?OB_SLOTS:1;
 /* Prioritize missing worlds before animated refreshes; closest first. */
 for(int pass=0;pass<2;pass++)for(int i=ob_poseN-1;i>=0&&budget;i--){ObPose*p=&ob_poses[i];ObCache*c=&ob_cache[p->slot];bool missing=!c->ready||c->seed!=p->seed||c->world!=p->world||c->pal!=p->pal||c->pixel!=ob_pixel||c->dither!=ob_dither||c->life!=ob_life||c->shade!=ob_shading;float angle=atan2f(half*.9f,p->r);bool refresh=now-c->at>=(i==ob_poseN-1?180:600)&&(abs(c->n-p->n)>3||fabsf(angle-c->eyeAngle)>.008f||now-c->at>=(i==ob_poseN-1?180:900));if((pass==0&&missing)||(pass==1&&!missing&&refresh)){ob_project(c,p->world,p->pal,p->seed,t,half,p->r,p->n,ob_pixel);budget--;}}
}
static void ob_dot(float x,float y,float r,float z,u32 c,bool pixel,float grid){if(pixel){x=floorf(x/grid+.5f)*grid;y=floorf(y/grid+.5f)*grid;r=fmaxf(grid,roundf(r/grid)*grid);}C2D_DrawRectSolid(x,y,z,r,r,c);}
static void ob_moonDraw(float x,float y,float r,float z,int pal,float grid){if(r<1)return;int n=ob_pixel?(int)fmaxf(1,roundf(r/grid)):8;float step=ob_pixel?grid:r/n;if(!ob_pixel){/* flat-shaded disc bands with rounded silhouette */for(int i=0;i<24;i++){float a=i*2*LF_PI/24,b=(i+1)*2*LF_PI/24;u32 center=ob_color(pal,.76f,1),edge=ob_color(pal,.42f+.2f*cosf(a+1),1);C2D_DrawTriangle(x,y,center,x+r*cosf(a),y+r*sinf(a),edge,x+r*cosf(b),y+r*sinf(b),edge,z);}return;}for(int row=-n;row<=n;row++){int w=(int)sqrtf(n*n-row*row);for(int col=-w;col<=w;col++)ob_dot(x+col*step,y+row*step,step,z,ob_color(pal,floorf((.58f-.18f*col/n-.16f*row/n)*4)/4,1),true,grid);}}
static void ob_ringsDraw(const ObPose*p,float x,float y,float half,bool front,float t,float grid){float rot=.20f+.12f*sinf(t*.14f),co=cosf(rot),si=sinf(rot);int steps=ob_pixel?(int)fminf(100,ceilf(p->r*1.5f*LF_PI/grid)):42;for(int j=0;j<3;j++){float lx=0,ly=0;for(int i=0;i<=steps;i++){float a=(i/(float)steps+(front?0:1))*LF_PI,rad=p->r*(1.29f+j*.12f),ax=rad*cosf(a),ay=rad*.30f*sinf(a),px=x+ax*co-ay*si+half*.75f*sinf(a),py=y+ax*si+ay*co;u32 c=ob_color(p->pal,.52f+j*.17f,.84f);if(ob_pixel)ob_dot(px,py,grid,front?.12f:.025f,c,true,grid);else if(i)C2D_DrawLine(lx,ly,c,px,py,c,j==1?2.7f:1.2f,front?.12f:.025f);lx=px;ly=py;}}}
static void ob_drawWorld(const ObPose*p,bool right,float t){ObCache*c=&ob_cache[p->slot];if(!c->ready||c->seed!=p->seed||c->world!=p->world||p->r<1)return;float half=(right?-1:1)*p->half,x=p->x+half*p->depth,y=p->y,r=p->r,grid=ob_pixel?fmaxf(1,2*r/c->n):1;
 bool ring=ob_rings&&(p->world==4||p->world==5||p->world==9||p->seed%3==0);if(ring)ob_ringsDraw(p,x,y,half,false,t,grid);
 int moons=r<24?0:r<40?1:2;for(int front=0;front<2;front++){if(front){Tex3DS_SubTexture sub={(unsigned short)c->n,(unsigned short)c->n,0,1,c->n/128.f,1-c->n/128.f};C2D_Image im={&c->tex[right?1:0],&sub};if(p->world==2){for(int i=0;i<5;i++){float a=i*2*LF_PI/5+t*.10f;float rr=r*(.27f+(i%2)*.04f);C2D_DrawImageAt(im,x+cosf(a)*r*.63f-rr,y+sinf(a)*r*.48f-rr,.08f,NULL,2*rr/c->n,2*rr/c->n);}}else C2D_DrawImageAt(im,x-r,y-r,.08f,NULL,2*r/c->n,2*r/c->n);if(ring)ob_ringsDraw(p,x,y,half,true,t,grid);}
  for(int i=0;i<moons;i++){float a=t*(.22f+i*.055f)+i*2.1f+ob_hash01(p->seed+17)*6.28f,z=sinf(a);if((z>=0)!=front)continue;float orbit=r*(1.45f+i*.3f);ob_moonDraw(x+orbit*cosf(a)+half*z*.9f,y+r*(.31f+i*.1f)*z,fmaxf(2,r*(.07f+i*.02f)),front?.13f:.03f,p->pal,grid);}}
}
static void ob_draw(bool right){if(!right||!ob_poseN)ob_prepare(false);float t=(float)fmod(ob_time,30000.0),half=(right?-.5f:.5f)*osGet3DSliderState()*slsocial_flatten*ob_depth;ob_skyDraw(t,half);for(int i=0;i<ob_poseN;i++)if(!ob_poses[i].foreground)ob_drawWorld(&ob_poses[i],right,t);
 if(ob_travel==0&&ob_auto){double cycle=ob_time/fmaxf(1,ob_interval);float f=(float)(cycle-floor(cycle));float a=1-wfx_smooth(fminf(f,1-f)*25);if(a>.001f)C2D_DrawRectSolid(0,0,.20f,400,240,C2D_Color32(3,5,12,(int)(a*255)));}sw_drawBlackFade();}
static void ob_drawForeground(bool right){float t=(float)fmod(ob_time,30000.0);for(int i=0;i<ob_poseN;i++)if(ob_poses[i].foreground)ob_drawWorld(&ob_poses[i],right,t);}
