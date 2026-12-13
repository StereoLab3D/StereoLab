/* v1.5.9.3.35.0 skyline, City 1/2 and stable clouds.
   Based on original user-supplied GLTF geometry. */
/* Experimental v1.5.9.3.34.7 additive skyline, top and City 1/2 renderer.
   All new mesh data is original user-supplied GLTF geometry. */
#ifndef SL_BIOME_BACKGROUND_H
#define SL_BIOME_BACKGROUND_H
#include "sl_biome_new_meshes.h"
#define SLNEW_VTX_TOTAL ((int)(sizeof(sl3d_xyz)/sizeof(sl3d_xyz[0])/3)+SL_TERRAIN_MAX_VERTS+SL_SCENERY_MAX_VERTS)
static int slnew_frameVerts=0;
static float slnew_bgAnchor=0.f;
/* Each background layer receives a separate stereo projection. The nearest
   silhouette is fixed in convergence; farther layers get increasing disparity. */
static int slnew_depthStart[16],slnew_depthEnd[16],slnew_depthCount=0;
static int slnew_celestialFirst=-1,slnew_celestialLast=-1;
static float slnew_depthWeight[16];
static void slnew_depthMark(int start,int end,float weight){
 if(end>start&&slnew_depthCount<16){
  int i=slnew_depthCount++;
  slnew_depthStart[i]=start;slnew_depthEnd[i]=end;
  slnew_depthWeight[i]=weight;
 }
}

static float slnew_phase(void){
 if(!slbm_auto && slbm_future<0)return slbm_smooth(slbm_elapsed/7.f);
 float t=slterrain_clamp(slbm_elapsed/fmaxf(1.f,slbm_cycleSeconds),0.f,1.f);
 if(t<.25f)return slbm_smooth(t*4.f);
 if(t>.75f)return slbm_smooth((1.f-t)*4.f);
 return 1.f;
}
static float slnew_rand(unsigned x){return slbm_seedFloat(x*7919u+0x31A721u);}
static bool slnew_room(int id,int *n){
 return id>=0&&id<SLNEW_COUNT&&*n+slnew_meshes[id].count<SLNEW_VTX_TOTAL&&slnew_frameVerts+slnew_meshes[id].count<12000;
}
static void slnew_draw(int id,float x,float y,float z,float sx,float sy,float r,float g,float b,bool mirror,int *n){
 if(!slnew_room(id,n))return;
 const SLNewMesh *m=&slnew_meshes[id];
 for(int k=0;k<m->count;k++){
  int at=(m->first+k)*3;
  float xx=slnew_xyz[at]*.0001f*sx*(mirror?-1.f:1.f)+x;
  float yy=slnew_xyz[at+1]*.0001f*sy+y;
  float zz=slnew_xyz[at+2]*.0001f*sx+z;
  slbm_pushWorld(xx,yy,zz,r,g,b,n);
 }
 slnew_frameVerts+=m->count;
}
/* Hue/saturation offset applied to the second-brightest terrain stop for the front. */
/* Frontmost skyline tint is defined by the SELECTED GRADIENT, not the
   biome label. A Snow palette chosen for Autumn must use Snow's color. */
static void slnew_frontColorForPalette(int palette,float *r,float *g,float *b){
 if(palette==0||palette==9){*r=197.f/255.f;*g=40.f/255.f;*b=126.f/255.f;return;}
 if(palette==2){*r=178.f/255.f;*g=148.f/255.f;*b=0.f;return;}
 if(palette==3){*r=188.f/255.f;*g=113.f/255.f;*b=13.f/255.f;return;}
 if(palette==1){*r=243.f/255.f;*g=198.f/255.f;*b=0.f;return;}
 /* For all other gradients preserve the HSL-derived foremost silhouette tint. */
 float R=slbm_palettes[palette][2][0]/255.f;
 float G=slbm_palettes[palette][2][1]/255.f;
 float B=slbm_palettes[palette][2][2]/255.f;
 float mx=fmaxf(R,fmaxf(G,B)),mn=fminf(R,fminf(G,B)),d=mx-mn;
 float hue=0.f,sat=0.f,light=(mx+mn)*.5f;
 if(d>1e-5f){
  float denom=1.f-fabsf(2.f*light-1.f);
  sat=denom>1e-5f?d/denom:0.f;
  if(mx==R)hue=fmodf((G-B)/d+6.f,6.f);
  else if(mx==G)hue=(B-R)/d+2.f;
  else hue=(R-G)/d+4.f;
  hue*=60.f;
 }
 hue=fmodf(hue+30.f,360.f);
 sat=slterrain_clamp(sat+.30f,0.f,1.f);
 light=slterrain_clamp(light-.05f,0.f,1.f);
 float chroma=(1.f-fabsf(2.f*light-1.f))*sat;
 float v=hue/60.f,x=chroma*(1.f-fabsf(fmodf(v,2.f)-1.f));
 float q=light-chroma*.5f,rr=0.f,gg=0.f,bb=0.f;
 if(v<1.f){rr=chroma;gg=x;}else if(v<2.f){rr=x;gg=chroma;}
 else if(v<3.f){gg=chroma;bb=x;}else if(v<4.f){gg=x;bb=chroma;}
 else if(v<5.f){rr=x;bb=chroma;}else{rr=chroma;bb=x;}
 *r=rr+q;*g=gg+q;*b=bb+q;
}
static void slnew_frontColor(float *r,float *g,float *b){
 float r0,g0,b0,r1,g1,b1;
 slnew_frontColorForPalette(slbm_fromPal,&r0,&g0,&b0);
 slnew_frontColorForPalette(slbm_toPal,&r1,&g1,&b1);
 *r=slbm_lerp(r0,r1,slbm_mix);
 *g=slbm_lerp(g0,g1,slbm_mix);
 *b=slbm_lerp(b0,b1,slbm_mix);
}
static void slnew_layer(int mesh,int layer,int total,float anim,float xshift,int *n){
 if(mesh<0)return;
 float front[3],back[3];slnew_frontColor(&front[0],&front[1],&front[2]);
 slbm_rgbAt(3,&back[0],&back[1],&back[2]);for(int k=0;k<3;k++)back[k]/=255.f;
 float t=total>1?(float)layer/(float)(total-1):0.f;
 float r=slbm_lerp(front[0],back[0],t),g=slbm_lerp(front[1],back[1],t),b=slbm_lerp(front[2],back[2],t);
 int biome=slbm_current;
 float sx=slbm_bgScale[biome]*slbm_bgLayerWidth[biome][layer];
 float sy=slbm_bgScale[biome]*slbm_bgLayerHeight[biome][layer];
 /* Grow vertically from the bottom of the FIRST background layer, instead
    of moving the whole mesh upward with a constant scale. 25/50/25 cycle. */
 float peak=.76f+slbm_bgShift[biome];
 float depth=.83f+.77f*t;
 if(!slnew_room(mesh,n))return;
 const SLNewMesh *m=&slnew_meshes[mesh];
 /* Background GLTF positions are artist-authored at the apex. Scale only X/Y
    about the visible silhouette's center: never scale local Z / camera depth. */
 float centerX=(m->minx+m->maxx)*.00005f;
 float centerY=(m->miny+m->maxy)*.00005f;
 /* Every layer uses the first layer's bottom anchor; no depth scaling. */
 for(int k=0;k<m->count;k++){
  int at=(m->first+k)*3;
  float xx=xshift+centerX+(slnew_xyz[at]*.0001f-centerX)*sx;
  float localY=slnew_xyz[at+1]*.0001f;
  float fullY=peak+centerY+(localY-centerY)*sy;
  float yy=slbm_lerp(slnew_bgAnchor,fullY,anim);
  slbm_pushWorld(xx,yy,depth,r,g,b,n);
 }
 slnew_frameVerts+=m->count;
}
/* Celestial transitions use the resolved object type (including CLOCK),
   not biome identity. A shared SUN or MOON stays fully opaque through a
   biome change; disappearance / appearance fades only if the type changes.
   Alpha is blended in slgpuDraw() and NEVER writes to the depth buffer. */
static int slnew_celestialType(int biome,int hour,unsigned cycleSeed){
 if(biome<0||biome>=SLBM_COUNT||biome==SLBM_UNDERWATER)return 0;
 int mode=slbm_celestialChoice[biome];
 if(mode==0)return 0;
 if(slbm_previewHour<0 && slnew_rand(cycleSeed*137u+(unsigned)biome*909u)<slbm_celestialSkip[biome])return 0;
 if(mode==1)return 9;
 if(mode==2)return 10;
 return hour>=6&&hour<18?9:10;
}
static void slnew_celestial(float anim,int *n){
 (void)anim;
 int b=slbm_current;
 int hour=slbm_previewHour;
 if(hour<0){time_t epoch=time(NULL);struct tm *clock=localtime(&epoch);hour=clock?clock->tm_hour:12;}
 int type=slnew_celestialType(b,hour,slbm_bgCycleSeed);
 if(!type)return;
 float alpha=1.f;
 bool sharedOutro=false;
 if(slbm_transitions){
  float transition=fminf(slbm_transitionSeconds,slbm_cycleSeconds*.45f);
  if(transition>.001f && slbm_elapsed<transition){
   /* Previous cycle's seed was used for the previous celestial selection. */
   int prev=slnew_celestialType(slbm_prev,hour,slbm_bgCycleSeed-1u);
   if(prev!=type)alpha=slbm_smooth(slbm_elapsed/transition);
  }
  if(transition>.001f && (slbm_auto||slbm_future>=0) &&
     slbm_elapsed>=slbm_cycleSeconds-transition){
   /* Resolve the next biome using the seed it will actually receive. */
   int next=slbm_future>=0?slbm_future:b;
   int nextType=slnew_celestialType(next,hour,slbm_bgCycleSeed+1u);
   if(nextType!=type)alpha=1.f-slbm_mix;
   else sharedOutro=true;
  }
 }
 if(alpha<.004f)return;
 bool day=hour>=6&&hour<18;
 float span=day?(hour-6)/12.f:((hour+6)%24)/12.f;
 float arc=sinf(3.14159265359f*span);
 float bottom=slbm_celestialBottom[b],top=slbm_celestialTop[b];
 /* Shared celestial keeps its position continuous across a biome boundary.
    The sunrise/moonrise time and horizontal path are global. */
 if(sharedOutro && slbm_future>=0){
  bottom=slbm_lerp(bottom,slbm_celestialBottom[slbm_future],slbm_mix);
  top=slbm_lerp(top,slbm_celestialTop[slbm_future],slbm_mix);
 }
 float y=slbm_lerp(bottom,top,arc);
 float x=(span-.5f)*1.6f;
 float sky[3],bg[3];slbm_rgbAt(4,&bg[0],&bg[1],&bg[2]);
 for(int k=0;k<3;k++)sky[k]=.5f*(bg[k]/255.f+1.f);
 int first=*n;
 /* Always use the same depth for every biome, including Savannah/Desert. */
 slnew_draw(type,x,y,1.81f,slbm_globalSunMoonScale,slbm_globalSunMoonScale,
            sky[0],sky[1],sky[2],false,n);
 for(int k=first;k<*n;k++)slgpu_vtx[k].a=alpha;
}
/* Fixed sizes, independent speeds, and stable per-cloud spawn positions.
   Each cloud travels offscreen before respawning; fade is color interpolation
   approximating 50% over the sky in the opaque GPU scene pass. */
static void slnew_clouds(int *n){
 int b=slbm_current;if(b==SLBM_UNDERWATER||!slbm_cloudEnabled[b])return;
 float r,g,bb,sr,sg,sb;slbm_rgbAt(3,&r,&g,&bb);slbm_rgbAt(4,&sr,&sg,&sb);
 r/=255.f;g/=255.f;bb/=255.f;sr/=255.f;sg/=255.f;sb/=255.f;
 const int count=slbm_cloudCount[b];
 /* One shared wind direction for the biome cycle; speed varies by cloud. */
 float heading=(180.f+180.f*slnew_rand(slbm_bgCycleSeed*181u+(unsigned)b*31u))*3.14159265359f/180.f;
 float windX=cosf(heading);
 for(int k=0;k<count;k++){
  int mesh=31+((b+k)%4);const SLBiomeMesh *m=&slbm_meshes[mesh];
  if(*n+m->count>=SLNEW_VTX_TOTAL || slnew_frameVerts+m->count>6800)break;
  /* Wind heading is sampled 180..360 degrees (downward semicircle).
     Only its horizontal component drives clouds; each cloud has its own speed. */
  float gust=.45f+.55f*slnew_rand((unsigned)k*431u+slbm_bgCycleSeed*7u);
  float speed=(.03f+slnew_rand((unsigned)k*419u+13u)*.13f)*gust;
  float signedSpeed=windX*speed;
  /* Center wraps from a slightly offscreen position to offscreen other side.
     Different phases ensure up to ten clouds do not enter in lockstep. */
  float phase=slnew_rand((unsigned)(k+1)*1753u+b*19u+slbm_bgCycleSeed*47u);
  float travel=fmodf(phase+slbm_visibleTime*fmaxf(.15f,fabsf(slbm_wind))*fabsf(signedSpeed),1.f);
  float x=signedSpeed>=0.f?(-2.05f+travel*4.10f):(2.05f-travel*4.10f);
  float seed=slnew_rand((unsigned)b*701u+(unsigned)k*409u+slbm_bgCycleSeed*43u);
  float y=slbm_cloudHeight[b]+slbm_cloudHeightRandom[b]*(seed*2.f-1.f);
  /* The cloud can appear anywhere inside its entry band but its center
     always reaches the edge before its exit fade can begin. */
  float entry=slterrain_clamp((2.05f-x)/1.55f,0.f,1.f);
  float exit=slterrain_clamp((x+2.05f)/1.55f,0.f,1.f);
  float reveal=slbm_smooth(fminf(entry,exit));
  if(reveal<.005f)continue;
  float factor=1.15f*slbm_globalCloudScale; /* Never scaled by fade. */
  /* 50% optical mix without changing the depth-buffer pipeline. */
  float opacity=.5f*reveal;
  float cr=r,cg=g,cb=bb;
  for(int j=0;j<m->count;j++){
   int at=(m->first+j)*3;
   slbm_pushWorld(x+slbm_mesh_xyz[at]*.0001f*factor,y+slbm_mesh_xyz[at+1]*.0001f*factor,.85f,cr,cg,cb,n);
   slgpu_vtx[*n-1].a=opacity;
  }
  slnew_frameVerts+=m->count;
 }
}
/* The retired dangling top-object renderer has been removed. */
/* Biome layer ordering explicitly specified by the artist. Front-to-back. */
static void slnew_background(int *n){
 int b=slbm_current;slnew_frameVerts=0;slnew_depthCount=0;slnew_celestialFirst=slnew_celestialLast=-1;
 if(b<0||b>=SLBM_COUNT||b==SLBM_UNDERWATER)return;
 float anim=slnew_phase();
 int layer[9],count=0;
 #define SLADD(ID) do{if(count<9)layer[count++]=(ID);}while(0)
 if(b==SLBM_DESERT){SLADD(27);SLADD(41);SLADD(42);SLADD(43);SLADD(44);SLADD(45);SLADD(46);}
 else if(b==SLBM_VOLCANO){SLADD(slnew_rand(slbm_bgCycleSeed+5u)<.28f?1:8);SLADD(17);SLADD(0);}
 else if(b==SLBM_SAVANNA){SLADD(11);SLADD(18);SLADD(19);}
 else if(b==SLBM_AUTUMN){SLADD(7);SLADD(15);SLADD(14);if(slnew_rand(slbm_bgCycleSeed+7u)<.30f)SLADD(19);}
 else if(b==SLBM_MOUNTAIN){SLADD(slnew_rand(slbm_bgCycleSeed+9u)<.33f?13:7);SLADD(15);SLADD(1);}
 else if(b==SLBM_JUNGLE){SLADD(8);SLADD(17);SLADD(16);if(slnew_rand(slbm_bgCycleSeed+3u)<.10f)SLADD(0);}
 else if(b==SLBM_FOREST){SLADD(13);SLADD(22);SLADD(23);SLADD(24);SLADD(25);SLADD(26);if(slnew_rand(slbm_bgCycleSeed+11u)<.32f)SLADD(16);}
 else if(b==SLBM_SNOW){SLADD(7);SLADD(15);SLADD(14);SLADD(1);}
 else if(b==SLBM_CITY||b==SLBM_CITY2){SLADD(12);SLADD(20);SLADD(21);}
 #undef SLADD
 if(slbm_bgEnabled[b]&&count>0){
  /* Shared animation origin is the lowest vertex of the FIRST foreground
     skyline layer at its full-height, user-authored horizon placement. */
  const SLNewMesh *first=&slnew_meshes[layer[0]];
  float minY=first->miny*.0001f;
  float centerY=(first->miny+first->maxy)*.00005f;
  float h=slbm_bgScale[b]*slbm_bgLayerHeight[b][0];
  slnew_bgAnchor=.76f+slbm_bgShift[b]+centerY+(minY-centerY)*h;
  for(int j=0;j<count;j++){
   int begin=*n;
   slnew_layer(layer[j],j,count,anim,0.f,n);
   /* The FIRST silhouette does not move in stereo. Others progress to full
      depth at the rearmost layer, retaining scale and horizon position. */
   float weight=count>1?(float)j/(float)(count-1):0.f;
   slnew_depthMark(begin,*n,weight);
  }
 }
 /* Celestial Y and depth must never depend on the skyline meshes being enabled. */
 int celestialStart=*n;
 slnew_celestial(anim,n);
 slnew_celestialFirst=celestialStart;slnew_celestialLast=*n;
 slnew_depthMark(celestialStart,*n,1.f); /* Moon/sun follow the last plane. */
 /* Clouds render later as transparent geometry over the completed scene. */
}
static void slnew_cityObject(int base,float x,float angle,float foot,float size,bool mirror,float birthFade,bool reverse,int *n){
 if(base<28||base>40)return;
 /* Match EXACT terrain plane gradient and move LIGHT/DARK 10% along the
    four-stop palette ramp (never multiply RGB brightness). */
 float z0=.5f*sinf(angle),y0=.5f*cosf(angle);
 float rotatedZ=y0*sinf(sl3d_spin)+z0*cosf(sl3d_spin);
 float grad=slterrain_clamp((rotatedZ+.55f)/1.10f,0.f,1.f);
 if(!slbm_reverseGradient)grad=1.f-grad;
 float baseRamp=grad*3.f;
 float skyRGB[3];slbm_rgbAt(4,&skyRGB[0],&skyRGB[1],&skyRGB[2]);
 for(int k=0;k<3;k++)skyRGB[k]/=255.f;
 /* Flat local city meshes are tangent to the rotating cylinder. */
 int meshes[3]={base,-1,-1};
 switch(base){
  case 28:meshes[1]=47;meshes[2]=48;break;
  case 29:meshes[1]=49;break;
  case 30:meshes[1]=51;meshes[2]=50;break;
  case 31:meshes[1]=52;meshes[2]=53;break;
  case 32:meshes[1]=54;meshes[2]=55;break;
  case 35:meshes[1]=56;meshes[2]=57;break;
  case 36:meshes[1]=58;break;
 }
 int idx=base-28,b=slbm_current;
 if(slbm_cityMeshRate[b][idx]<=0.f)return;
 x+=slbm_cityMeshOffset[b][idx];foot-=slbm_cityMeshEmbed[b][idx];
 float cityWidth=slbm_cityMeshWidth[b][idx];
 float ca=cosf(angle),sa=sinf(angle);
 float fadeColor[3];
 if(reverse)slterrain_darkColor(&fadeColor[0],&fadeColor[1],&fadeColor[2]);
 else if(slbm_bgEnabled[slbm_current])slnew_frontColor(&fadeColor[0],&fadeColor[1],&fadeColor[2]);
 else for(int t=0;t<3;t++)fadeColor[t]=skyRGB[t];
 const float visible=slbm_smooth(slterrain_clamp(birthFade*slbm_objects,0.f,1.f));
 for(int l=0;l<3;l++){
  int id=meshes[l];if(id<0||!slnew_room(id,n))continue;
  float col[3];
  /* 10% of the entire 0..3 non-sky ramp = 0.30 stop positions. */
  float ramp=slterrain_clamp(baseRamp+(l==1?.30f:(l==2?-.30f:0.f)),0.f,3.f);
  int stop=(int)ramp;if(stop>2)stop=2;
  float frac=ramp-stop;
  float c0[3],c1[3];slbm_rgbAt(stop,&c0[0],&c0[1],&c0[2]);
  slbm_rgbAt(stop+1,&c1[0],&c1[1],&c1[2]);
  for(int t=0;t<3;t++){
   float value=(l==1&&base==36)?skyRGB[t]:slbm_lerp(c0[t],c1[t],frac)/255.f;
   value=slbm_lerp(fadeColor[t],value,visible);
   col[t]=(slterrain_menu&&slsc_page==5&&slbm_meshEditorMesh==SLBM_MESH_COUNT+idx)?fminf(1.f,value*.5f+.5f):value;
  }
  const SLNewMesh *m=&slnew_meshes[id];
  for(int j=0;j<m->count;j++){
   int at=(m->first+j)*3;
   float vx=slnew_xyz[at]*.0001f*size*cityWidth*(mirror?-1.f:1.f);
   float vy=slnew_xyz[at+1]*.0001f*size*slbm_cityMeshHeight[b][idx];
   float vz=slnew_xyz[at+2]*.0001f*size+(l==1?-.007f:(l==2?-.004f:0.f));
   float rad=foot+vy+(l==1?.0045f:(l==2?.0065f:0.f));
   slterrain_push(x+vx,rad*ca-vz*sa,rad*sa+vz*ca,col[0],col[1],col[2],n);
  }
  slnew_frameVerts+=m->count;
 }
}
static void slnew_city(int *n){
 int b=slbm_current;if((b!=SLBM_CITY&&b!=SLBM_CITY2)||slbm_objects<.05f)return;
 slnew_frameVerts=0;
 int count=slhemi_count();
 for(int v=0;v<count;v++){
  if(*n>SLNEW_VTX_TOTAL-2600||slnew_frameVerts>9800)break;
  int slot=slhemi_slot(v);unsigned travel=slhemi_cycle+(unsigned)v;
  float a=slhemi_angle(v);float foot=slterrain_heightAt(slot,0,0);
  float edge=slterrain_bankMid(v);
  bool cross=slnew_cityIntersection(v);
  float age=(float)(osGetTime()-slterrain_birth[slot])/1000.f;
  float appear=slbm_smooth(slterrain_clamp(age/fmaxf(.15f,slbm_planeFadeSeconds),0.f,1.f));
  unsigned seed=travel*1759u+(unsigned)b*11u;
  /* Stable world-ID building distribution: no visible-slot-dependent randomness.
     City 2 never uses the retired repeating chunk system. */
  float pick=slnew_rand(seed+61u);
  int building;
  if(b==SLBM_CITY2){building=pick<.30f?28:pick<.58f?30:pick<.84f?31:29;}
  else if(pick<.12f)building=28;
  else if(pick<.30f)building=30;
  else if(pick<.48f)building=31;
  else if(pick<.53f)building=29;
  else building=pick<.765f?32:35;
  unsigned within=travel%11u;
  bool nearCross=(within==2u||within==8u) &&
   slcity_crossGroup(travel/11u,v);
  bool placed[2]={false,false};
  int chosenSide=slnew_rand(seed+20u)>.5f?1:0;
  bool create=!cross && !nearCross && within!=1u && within!=9u && slnew_rand(seed+19u)<slbm_cityDensity[b]
   &&slnew_rand(seed+713u)<fminf(1.f,slbm_cityMeshRate[b][building-28]);
  if(create){
   float x=(chosenSide?1.f:-1.f)*fmaxf(.38f,edge+.22f);
   /* House 2 is .10 further OUT from road center on either side. */
   if(building==32)x+=(chosenSide?.10f:-.10f);
   slnew_cityObject(building,x,a,foot,slbm_objects*.65f,slnew_rand(seed+8u)<.5f,appear,slterrain_reverseBirth[slot],n);
   placed[chosenSide]=true;
  }
  /* Tower at outer cylinder edges acts like the City's edge/cliff. */
  if(!cross && !nearCross && within!=1u && within!=9u && travel%3u==0u && slbm_edgeEnabled[b] && slnew_rand(seed+18u)<slbm_edgeCoverage[b]*fminf(1.f,slbm_cityMeshRate[b][1])){
   for(int side=0;side<2;side++)slnew_cityObject(29,(side?1.f:-1.f)*(1.05f+slbm_edgeX[b]),a,.505f+slbm_edgeY[b],.75f*slbm_edgeHeight[b]*slbm_objects,side==1,appear,slterrain_reverseBirth[slot],n);
  }
  /* Lightpost runs 5-15 planes, with regular 1-5 plane skips. */
  int lightBlock=(int)(travel/18u);
  int active=5+(int)(slnew_rand((unsigned)lightBlock*137u)*11.f);
  int spacing=1+(int)(slnew_rand((unsigned)lightBlock*211u+11u)*5.f);
  if(!cross && !nearCross && within!=1u && within!=9u && (int)(travel%18u)<active && (travel%spacing)==0 && slnew_rand(seed+891u)<fminf(1.f,slbm_cityMeshRate[b][8])){
   for(int side=0;side<2;side++)if(!placed[side])slnew_cityObject(36,(side?1.f:-1.f)*(edge+.085f),a,foot,.8f*slbm_objects,side==0,appear,slterrain_reverseBirth[slot],n);
  }
  if(nearCross){
   for(int side=0;side<2;side++){
    float x=(side?1.f:-1.f)*(edge+.15f);
    if(slnew_rand(seed+40u+side)<.70f*fminf(1.f,slbm_cityMeshRate[b][6]))slnew_cityObject(34,x,a,foot,.75f*slbm_objects,side==0,appear,slterrain_reverseBirth[slot],n);
    if(slnew_rand(seed+60u+side)<.55f*fminf(1.f,slbm_cityMeshRate[b][9]))slnew_cityObject(37,x*1.12f,a,foot,.80f*slbm_objects,side!=0,appear,slterrain_reverseBirth[slot],n);
    int streetItem=slnew_rand(seed+70u+side)<.33f?33:(slnew_rand(seed+72u+side)<.5f?39:40);
    if(slnew_rand(seed+130u+side)<fminf(1.f,slbm_cityMeshRate[b][streetItem-28]))
     slnew_cityObject(streetItem,(side?1.f:-1.f)*.78f,a,foot,.8f*slbm_objects,side!=0,appear,slterrain_reverseBirth[slot],n);
   }
  }else if(!cross && !nearCross && slnew_rand(seed+87u)<.10f*fminf(1.f,slbm_cityMeshRate[b][11]))slnew_cityObject(39,(slnew_rand(seed+88u)>.5f?1.f:-1.f)*.81f,a,foot,.8f*slbm_objects,false,appear,slterrain_reverseBirth[slot],n);
  /* Distinct imported dry tree joins the existing oak and birth-tree pool. */
  if(!cross && !nearCross && slnew_rand(seed+91u)<.11f*fminf(1.f,slbm_cityMeshRate[b][10]))slnew_cityObject(38,(slnew_rand(seed+93u)>.5f?1.f:-1.f)*.70f,a,foot,.55f*slbm_objects,slnew_rand(seed+94u)>.5f,appear,slterrain_reverseBirth[slot],n);
 }
}
#endif
