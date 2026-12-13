/* 1.5.9.3.28: C-side biome scenery / weather, no heap allocations per frame. */
#ifndef SL_BIOME_RENDER_H
#define SL_BIOME_RENDER_H
#include "sl_biome_new_meshes.h"
#define SLBM_EXTRA_VERTS 13500
#define SLBM_PARTICLE_POOL 150
/* CPU-only BIOME substage diagnostics, last frame. */
static float slbm_profWeatherMs=0.f,slbm_profPropsMs=0.f,slbm_profDebugMs=0.f;
static bool slbm_showProfile=false;
static int slbm_startVerts=0;
static int slbm_effectiveVertexLimit(void){return wpu_qualityTier>=2?slbm_vertexLimit*(100-12*(wpu_qualityTier-1))/100:slbm_vertexLimit;}
static int slbm_effectiveParticles(void){return wpu_qualityTier>=2?slbm_maxParticles*(100-15*(wpu_qualityTier-1))/100:slbm_maxParticles;}
static bool slbm_room(const int mesh,const int *n){
 return mesh>=0&&mesh<77&&*n+slbm_meshes[mesh].count<=SL_TERRAIN_MAX_VERTS+SL_SCENERY_MAX_VERTS+(int)(sizeof(sl3d_xyz)/sizeof(sl3d_xyz[0])/3) &&
  *n-slbm_startVerts+slbm_meshes[mesh].count<=slbm_effectiveVertexLimit();
}
static float slbm_seedFloat(unsigned x){x=slterrain_hash(x);return (float)(x&65535u)/65536.f;}
/* .35.10: Convert static GLTF coordinates once instead of three integer->float
   conversions for each scenery vertex of every recycled instance. Store
   coordinate tuples in native floats; original values and triangle order stay unchanged. */
#define SLBM_MESH_COORDS (sizeof(slbm_mesh_xyz)/sizeof(slbm_mesh_xyz[0]))
static float *slbm_meshFloat=NULL;
static void slbm_initMeshFloat(void){
 if(slbm_meshFloat)return;
 slbm_meshFloat=(float*)malloc(sizeof(float)*SLBM_MESH_COORDS);
 if(!slbm_meshFloat)return; /* Fall back to original short conversion on low memory. */
 for(size_t i=0;i<SLBM_MESH_COORDS;i++)slbm_meshFloat[i]=(float)slbm_mesh_xyz[i];
}
static float slbm_meshWidth(int mesh){return (slbm_meshes[mesh].maxx-slbm_meshes[mesh].minx)*.0001f;}
/* Camera-independent local model pose: face the radial plane, let Y grow outward.
   Animated roll rotates the silhouette about its authored local center. */
static void slbm_drawMeshCS(int mesh,float x,float ca,float sa,float foot,float sx,float heightScale,float spin,float cr,float cg,float cb,bool mirror,int *n){
 if(!slbm_room(mesh,n))return;
 /* Highlight the selected mesh in live editor using the lightest palette stop. */
 if(slterrain_menu&&slsc_page==5&&mesh==slbm_meshEditorMesh){
  float hr,hg,hb;slbm_rgbAt(3,&hr,&hg,&hb);
  cr=hr/255.f;cg=hg/255.f;cb=hb/255.f;
 }
 const SLBiomeMesh *m=&slbm_meshes[mesh];
 /* Compose the mesh's local pose with the already-cached camera transform
    ONCE per object, not once per vertex.  This preserves the authored mesh,
    cylinder angle, spin, mirroring, stereo and existing vertex count. */
 const float si=spin!=0.f?sinf(spin):0.f,co=spin!=0.f?cosf(spin):1.f;
 const float mirrorSign=mirror?-1.f:1.f;
 const float inv=0.0001f;
 const float miny=m->miny*inv;
 const float sw=sx*slbm_meshWidthScale[slbm_current][mesh];
 const float sh=sx*heightScale*slbm_meshHeightScale[slbm_current][mesh];
 /* Columns of local-to-world; local coordinates are in GLTF units/10000. */
 const float wx[3]={mirrorSign*co*sw,mirrorSign*si*sh*ca,mirrorSign*si*sh*sa};
 const float wy[3]={-si*sw,co*sh*ca,co*sh*sa};
 const float wz[3]={0.f,-sw*sa,sw*ca};
 const float base[3]={x,foot*ca,foot*sa};
 float axisX[3],axisY[3],axisZ[3],origin[3];
 for(int row=0;row<3;row++){
  const float *t=sl3d_fast2spin[row];
  axisX[row]=(t[0]*wx[0]+t[1]*wx[1]+t[2]*wx[2])*inv;
  axisY[row]=(t[0]*wy[0]+t[1]*wy[1]+t[2]*wy[2])*inv;
  axisZ[row]=(t[0]*wz[0]+t[1]*wz[1]+t[2]*wz[2])*inv;
  /* Authored mesh min-Y stays at the foot after local spin. */
  origin[row]=t[0]*base[0]+t[1]*base[1]+t[2]*base[2]+sl3d_fast2pos[row]-axisY[row]*(miny/inv);
 }
 const float rr=cr,gg=cg,bb=cb;
 for(int j=0;j<m->count;j++){
  const int at=(m->first+j)*3;
  const float vx=slbm_meshFloat?slbm_meshFloat[at]:(float)slbm_mesh_xyz[at];
  const float vy=slbm_meshFloat?slbm_meshFloat[at+1]:(float)slbm_mesh_xyz[at+1];
  const float vz=slbm_meshFloat?slbm_meshFloat[at+2]:(float)slbm_mesh_xyz[at+2];
  const float xx=origin[0]+axisX[0]*vx+axisY[0]*vy+axisZ[0]*vz;
  const float yy=origin[1]+axisX[1]*vx+axisY[1]*vy+axisZ[1]*vz;
  const float zz=origin[2]+axisX[2]*vx+axisY[2]*vy+axisZ[2]*vz;
  slgpu_vtx[(*n)++]=(SLGpuVertex){-xx,yy-.55f,-zz-2.9f,rr,gg,bb,1.f};
 }
}
/* Uncached call sites retain the previous API; the prop pass reuses angle
   sin/cos across every instance in a terrain sector. */
static void slbm_drawMesh(int mesh,float x,float angle,float foot,float sx,float heightScale,float spin,float cr,float cg,float cb,bool mirror,int *n){
 slbm_drawMeshCS(mesh,x,cosf(angle),sinf(angle),foot,sx,heightScale,spin,cr,cg,cb,mirror,n);
}
static void slbm_propColor(int slot,float angle,int category,float *r,float *g,float *b){
 (void)category;
 u32 col=sl3dGradient(.5f*cosf(angle),.5f*sinf(angle));
 *r=(col&255)/255.f;*g=((col>>8)&255)/255.f;*b=((col>>16)&255)/255.f;
 /* Reuse the terrain's secondary-sheet blend, not just its gradient sample. */
 if((slot&1)&&!slsc_mode32){
  float pr,pg,pb;slbm_rgbAt(0,&pr,&pg,&pb);
  float mix=slterrain_cylinderBlend;
  *r=*r*(1.f-mix)+(pr/255.f)*mix;
  *g=*g*(1.f-mix)+(pg/255.f)*mix;
  *b=*b*(1.f-mix)+(pb/255.f)*mix;
 }
 if(slterrain_reverseBirth[slot]){
  float a=slterrain_sectorFade(slot),dr,dg,db;slterrain_darkColor(&dr,&dg,&db);
  *r=slbm_lerp(dr,*r,a);*g=slbm_lerp(dg,*g,a);*b=slbm_lerp(db,*b,a);
 }else if(slbm_bgEnabled[slbm_current]){
  float a=slterrain_sectorFade(slot);if(a<.9999f){float fr,fg,fb;slnew_frontColor(&fr,&fg,&fb);*r=slbm_lerp(fr,*r,a);*g=slbm_lerp(fg,*g,a);*b=slbm_lerp(fb,*b,a);}
 }else slterrain_blendSky(slot,r,g,b);
}
static float slbm_visibleTime=0.f;
/* 30-second event timers; the object keeps the sampled terrain slot identity. */
typedef struct {bool active;int slot;unsigned generation;float age,lifetime,side;} SLBiomeEvent;
static SLBiomeEvent slbm_weed={0},slbm_coral={0};
static float slbm_weedTimer=0.f,slbm_coralTimer=0.f;
static void slbm_eventAdvance(SLBiomeEvent *e,float dt){
 if(e->active){e->age+=dt;if(e->age>=e->lifetime)e->active=false;}
}
static void slbm_beginEvent(SLBiomeEvent *e,float lifetime){
 int count=slhemi_count();if(count<3)return;
 int v=1+(int)(slbm_rng()%(unsigned)(count-2));
 e->slot=slhemi_slot(v);e->generation=slterrain_generation[e->slot];
 e->age=0.f;e->lifetime=lifetime;e->side=slbm_rand()>.5f?1.f:-1.f;e->active=true;
}
static void slbm_eventsTick(void){
 slbm_eventAdvance(&slbm_weed,slbm_delta);slbm_eventAdvance(&slbm_coral,slbm_delta);
 if(slbm_current!=SLBM_DESERT)slbm_weed.active=false;
 if(slbm_current!=SLBM_UNDERWATER)slbm_coral.active=false;
 /* Main phase only; do not reroll at every frame. */
 bool main=slbm_objects>.999f && slbm_elapsed>=slbm_transitionSeconds && slbm_elapsed<slbm_cycleSeconds-slbm_transitionSeconds;
 if(slbm_tumbleTestRequested && slbm_current==SLBM_DESERT){
  slbm_tumbleTestRequested=false;slbm_beginEvent(&slbm_weed,11.f);
 }
 if(slbm_current==SLBM_DESERT){
  slbm_weedTimer+=slbm_delta;
  if(slbm_weedTimer>=10.f){slbm_weedTimer-=10.f;if(!slbm_weed.active&&slbm_rand()<slbm_tumbleChance[SLBM_DESERT])slbm_beginEvent(&slbm_weed,11.f);}
 }else slbm_weedTimer=0.f;
 if(main && slbm_current==SLBM_UNDERWATER){
  slbm_coralTimer+=slbm_delta;
  if(slbm_coralTimer>=30.f){slbm_coralTimer-=30.f;if(!slbm_coral.active && slbm_rand()<.35f)slbm_beginEvent(&slbm_coral,24.f);}
 }else slbm_coralTimer=0.f;
}
static void slbm_renderEvent(SLBiomeEvent *e,int mesh,int *n){
 if(!e->active||slterrain_generation[e->slot]!=e->generation){e->active=false;return;}
 int v=-1;for(int i=0;i<slhemi_count();i++)if(slhemi_slot(i)==e->slot){v=i;break;}
 if(v<0){e->active=false;return;}
 float angle=slhemi_angle(v),u=slterrain_clamp(e->age/e->lifetime,0.f,1.f);
 if(mesh==7){
  /* X grows from left to right onscreen (GPU camera's X is mirrored). */
  float x=1.18f-2.36f*u;
  int side=x<0.f?0:1;
  float rr=slterrain_heightAt(e->slot,side,20)+.035f+.065f*fabsf(sinf(e->age*5.3f));
  float r,g,b;slbm_propColor(e->slot,angle,SLBM_SHRUB,&r,&g,&b);
  slbm_drawMesh(mesh,x,angle,rr,.95f,1.f,e->age*8.f,r,g,b,false,n);
 }else{
  float x=e->side*.79f;
  float rad=slterrain_heightAt(e->slot,e->side>0.f?1:0,27);
  float r,g,b;slbm_propColor(e->slot,angle,SLBM_SHRUB,&r,&g,&b);
  slbm_drawMesh(mesh,x,angle,rad,.85f,slbm_objects,0.f,r,g,b,false,n);
 }
}
/* Free camera-space weather. No cylinder rotation/recycling on these objects. */
typedef struct {bool live;int kind,mesh;float x,y,z,vx,vy,age,life,phase,rot,scale;int paletteIndex;} SLBiomeParticle;
static SLBiomeParticle slbm_particles[SLBM_PARTICLE_POOL];
static float slbm_spawnAccum[SLBM_WEATHER]={0};
static int slbm_drawnLast=0;
static int slbm_activeParticles(void){int k=0;for(int i=0;i<SLBM_PARTICLE_POOL;i++)if(slbm_particles[i].live)k++;return k;}
static void slbm_spawnParticle(int kind,float x,float y,bool fixedPosition){
 if(slbm_activeParticles()>=slbm_effectiveParticles())return;
 int id=-1;for(int i=0;i<SLBM_PARTICLE_POOL;i++)if(!slbm_particles[i].live){id=i;break;}
 if(id<0)return;
 SLBiomeParticle *p=&slbm_particles[id];
 memset(p,0,sizeof(*p));p->live=true;p->kind=kind;p->phase=slbm_rand()*6.2831853f;
 p->paletteIndex=(int)(slbm_rng()%4u);
 p->x=fixedPosition?x:((slbm_rand()*2.f-1.f)*slbm_particleBoxHalfWidth);
 p->y=fixedPosition?y:slbm_particleBoxBottom+slbm_rand()*(slbm_particleBoxTop-slbm_particleBoxBottom);
 p->z=slbm_particleBoxNear+slbm_rand()*(slbm_particleBoxFar-slbm_particleBoxNear);p->vx=slbm_wind*.35f;p->scale=.8f+slbm_rand()*.7f;
 switch(kind){
  case SLBM_RAIN:p->mesh=11;p->life=2.5f;p->vy=-.72f;p->vx-=.16f;p->rot=atan2f(-p->vx,-p->vy);p->y=slbm_particleBoxTop-.04f*slbm_rand();break;
  case SLBM_SNOW_NEAR:p->mesh=12;p->life=5.5f;p->vy=-.20f;p->scale*=1.7f;break;
  case SLBM_SNOW_FAR:p->mesh=slbm_rand()<.32f?14:13;p->life=6.5f;p->vy=-.13f;p->vx+=.08f;p->scale*=.95f;break;
  case SLBM_FALL_LEAF:p->mesh=(slbm_current==SLBM_AUTUMN && slbm_rand()<.5f)?SLBM_MESH_COUNT+3:8;p->life=5.f;p->vy=-.27f;p->scale*=1.35f;break;
  case SLBM_FALL_FLOWER:p->mesh=slbm_current==SLBM_JUNGLE?9:15+(int)(slbm_rng()%4u);p->life=6.f;p->vy=-.20f;p->scale*=1.35f;break;
  case SLBM_BUBBLE:p->mesh=slbm_rand()>.5f?5:6;p->life=5.f;p->vy=.25f;p->scale*=3.3f;p->y=slbm_particleBoxBottom+.03f*slbm_rand();break;
  default:p->mesh=10;p->life=.30f;p->vy=.65f;p->scale=.7f;break;
 }
 p->scale*=slbm_weatherScale[slbm_current][kind];
 p->life=slbm_lifeSeconds[slbm_current][kind];
 p->age=slbm_rand()*fminf(.35f,p->life*.20f);
}
static void slbm_particleTick(void){
 if(sl3d_paused)return;
 float dt=slbm_delta;
 slbm_visibleTime+=dt;
 const SLBiomePreset *cfg=&slbm_preset[slbm_current];
 /* v34: deterministic cadence; the target is informational only, never a burst fill.
    Existing live slots are never evicted. Every emitter has an independent timer. */
 for(int i=0;i<SLBM_WEATHER;i++){
  bool enabled=cfg->weather[i]>.001f;
  if(i==SLBM_RAIN)enabled=slbm_raining() && (enabled||slbm_rainMode[slbm_current]==1);
  if(!enabled||slbm_objects<.05f){slbm_spawnAccum[i]=0.f;continue;}
  float every=slbm_spawnEvery[slbm_current][i];
  if(every<.02f)every=.02f;
  slbm_spawnAccum[i]+=dt;
  int events=0;
  while(slbm_spawnAccum[i]>=every && events++<3){
   slbm_spawnAccum[i]-=every;
   int count=slbm_spawnCount[slbm_current][i];
   for(int j=0;j<count;j++){
    if(slbm_activeParticles()>=slbm_effectiveParticles())break;
    slbm_spawnParticle(i,0.f,0.f,false);
   }
  }
  if(slbm_spawnAccum[i]>every*3.f)slbm_spawnAccum[i]=every;
 }
 for(int j=0;j<SLBM_PARTICLE_POOL;j++){
  SLBiomeParticle *p=&slbm_particles[j];if(!p->live)continue;
  p->age+=dt;
  if(p->age>=p->life){p->live=false;continue;}
  float wobble=sinf(p->age*3.1f+p->phase);
  if(p->kind==SLBM_RAIN){p->x+=p->vx*dt;p->y+=p->vy*dt;p->rot=atan2f(-p->vx,-p->vy);
   /* Lightweight visual collision with cylinder/terrain height band.
      Exact triangle collision can be added after hardware profiling. */
   if(p->y<slbm_particleBoxBottom-.02f){
    /* A rain drop becomes a small impact particle in the SAME occupied slot. */
    p->kind=6;p->mesh=10;p->x=p->x;p->y=slbm_particleBoxBottom;
    p->vy=.45f;p->vx*=.35f;p->scale*=1.05f;p->rot=0.f;
    p->life=p->age+.35f; /* impact releases this slot promptly */
   }
  }else if(p->kind==SLBM_SNOW_NEAR){p->x+=(p->vx+wobble*.17f*slbm_turbulence)*dt;p->y+=p->vy*dt;}
  else if(p->kind==SLBM_SNOW_FAR){p->x+=(p->vx+wobble*.05f)*dt;p->y+=p->vy*dt;
   p->rot+=dt*slbm_wind*1.35f;}
  else if(p->kind==SLBM_FALL_LEAF){p->x+=(p->vx+wobble*.28f*slbm_turbulence)*dt;p->y+=(p->vy+fabsf(wobble)*.06f)*dt;p->rot+=dt*2.7f;}
  else if(p->kind==SLBM_FALL_FLOWER){p->x+=(p->vx+wobble*.12f*slbm_turbulence)*dt;p->y+=(p->vy+.03f*wobble)*dt;p->rot+=dt*1.2f;}
  else if(p->kind==SLBM_BUBBLE){p->x+=(p->vx*.3f+wobble*.12f)*dt;p->y+=p->vy*dt;}
  else{p->x+=p->vx*dt;p->y+=p->vy*dt;p->scale*=1.f-dt*.7f;}
  /* Slot remains occupied until lifetime expires; no offscreen early kill. */
 }
}
static void slbm_pushWorld(float x,float y,float z,float r,float g,float b,int *n){
 sl3d_transformFast2(&x,&y,&z);
 slgpu_vtx[(*n)++]=(SLGpuVertex){-x,y-.55f,-z-2.9f,r,g,b,1.f};
}
/* Weather spawn-box debugging: wireframe edges are small GPU triangles.
   Coordinates are in the same camera space as the particle emitter. */
static void slbm_wireLine(float ax,float ay,float az,float bx,float by,float bz,int *n){
 if(*n+6>SL_TERRAIN_MAX_VERTS+SL_SCENERY_MAX_VERTS+(int)(sizeof(sl3d_xyz)/sizeof(sl3d_xyz[0])/3))return;
 const float w=.0035f;
 float dx=bx-ax,dy=by-ay,dz=bz-az;
 float ox=fabsf(dx)>fabsf(dy)?0.f:w,oy=fabsf(dx)>fabsf(dy)?w:0.f;
 slbm_pushWorld(ax-ox,ay-oy,az,1.f,.96f,.30f,n);
 slbm_pushWorld(ax+ox,ay+oy,az,1.f,.96f,.30f,n);
 slbm_pushWorld(bx+ox,by+oy,bz,1.f,.96f,.30f,n);
 slbm_pushWorld(ax-ox,ay-oy,az,1.f,.96f,.30f,n);
 slbm_pushWorld(bx+ox,by+oy,bz,1.f,.96f,.30f,n);
 slbm_pushWorld(bx-ox,by-oy,bz,1.f,.96f,.30f,n);
 (void)dz;
}
static void slbm_drawParticleBox(int *n){
 if(!slterrain_menu||slsc_page!=4||!slbm_wireBox)return;
 float x[2]={-slbm_particleBoxHalfWidth,slbm_particleBoxHalfWidth};
 float y[2]={slbm_particleBoxBottom,slbm_particleBoxTop};
 float z[2]={slbm_particleBoxNear+slbm_particleBoxCameraOffset,slbm_particleBoxFar+slbm_particleBoxCameraOffset};
 for(int i=0;i<2;i++)for(int j=0;j<2;j++){
  slbm_wireLine(x[0],y[i],z[j],x[1],y[i],z[j],n);
  slbm_wireLine(x[i],y[0],z[j],x[i],y[1],z[j],n);
  slbm_wireLine(x[i],y[j],z[0],x[i],y[j],z[1],n);
 }
}
static void slbm_renderParticles(int *n){
 slbm_visibleLast=0;slbm_drawnLast=0;
 for(int k=0;k<SLBM_PARTICLE_POOL;k++){
  SLBiomeParticle *p=&slbm_particles[k];if(!p->live)continue;
  if(p->kind==SLBM_RAIN){
   /* Velocity-aligned streak: the pointed end is exactly where the drop travels.
      This avoids relying on authored PNG/GLTF mesh orientation. */
   if(*n+6>SL_TERRAIN_MAX_VERTS+SL_SCENERY_MAX_VERTS+(int)(sizeof(sl3d_xyz)/sizeof(sl3d_xyz[0])/3))continue;
   if(*n-slbm_startVerts+6>slbm_effectiveVertexLimit())continue;
   float dx=p->vx,dy=p->vy;
   float len=sqrtf(dx*dx+dy*dy);if(len<.001f)len=1.f;
   dx/=len;dy/=len;
   float depth=slterrain_clamp((p->z-slbm_particleBoxNear)/fmaxf(.01f,slbm_particleBoxFar-slbm_particleBoxNear),0.f,1.f);
   float dropSize=p->scale*slbm_lerp(1.f,slbm_particleFarRatio[slbm_current],depth);
   float longSide=.075f*dropSize,thick=.006f*dropSize;
   float x0=p->x-dx*longSide,y0=p->y-dy*longSide;
   float nx=-dy*thick,ny=dx*thick;
   float rr=0.f,gg=0.f,bb=0.f,best=-1.f;
   for(int stop=0;stop<4;stop++){
    float r0,g0,b0;slbm_rgbAt(stop,&r0,&g0,&b0);
    float lum=.2126f*r0+.7152f*g0+.0722f*b0;
    if(lum>best){best=lum;rr=r0/255.f;gg=g0/255.f;bb=b0/255.f;}
   }
   slbm_pushWorld(p->x+nx,p->y+ny,p->z+slbm_particleBoxCameraOffset,rr,gg,bb,n);
   slbm_pushWorld(p->x-nx,p->y-ny,p->z+slbm_particleBoxCameraOffset,rr,gg,bb,n);
   slbm_pushWorld(x0,y0,p->z+slbm_particleBoxCameraOffset,rr,gg,bb,n);
   slbm_pushWorld(p->x+nx,p->y+ny,p->z+slbm_particleBoxCameraOffset,rr,gg,bb,n);
   slbm_pushWorld(x0,y0,p->z+slbm_particleBoxCameraOffset,rr,gg,bb,n);
   slbm_pushWorld(p->x,p->y,p->z+slbm_particleBoxCameraOffset,rr,gg,bb,n);
   slbm_drawnLast++;
   if(p->x>-.90f&&p->x<.90f&&p->y>.30f&&p->y<1.65f&&p->z+slbm_particleBoxCameraOffset>=-.1f&&p->z+slbm_particleBoxCameraOffset<1.f)slbm_visibleLast++;
   continue;
  }
  bool fresh=p->mesh>=SLBM_MESH_COUNT;
  int newId=p->mesh-SLBM_MESH_COUNT;
  if(fresh){
   if(newId<0||newId>=SLNEW_COUNT)continue;
   if(*n+slnew_meshes[newId].count>SL_TERRAIN_MAX_VERTS+SL_SCENERY_MAX_VERTS+(int)(sizeof(sl3d_xyz)/sizeof(sl3d_xyz[0])/3))continue;
   if(*n-slbm_startVerts+slnew_meshes[newId].count>slbm_effectiveVertexLimit())continue;
  }else if(!slbm_room(p->mesh,n))continue;
  slbm_drawnLast++;
  const SLBiomeMesh *m=fresh?NULL:&slbm_meshes[p->mesh];
  if(p->x>-.90f&&p->x<.90f&&p->y>.30f&&p->y<1.65f&&p->z+slbm_particleBoxCameraOffset>=-.1f&&p->z+slbm_particleBoxCameraOffset<1.f)slbm_visibleLast++;
  /* One of the four currently blended terrain palette stops, stable per particle. */
  float colorR,colorG,colorB;
  if(slbm_depthGradient){
   /* p->z 0.18 = camera-near (stop 3), 0.85 = farther (stop 0). */
   float t=slterrain_clamp((p->z-slbm_particleBoxNear)/fmaxf(.01f,slbm_particleBoxFar-slbm_particleBoxNear),0.f,1.f)*3.f;
   int near=(int)t;if(near>2)near=2;
   float frac=t-near;
   float ar,ag,ab,br,bg,bb;
   slbm_rgbAt(3-near,&ar,&ag,&ab);
   slbm_rgbAt(2-near,&br,&bg,&bb);
   colorR=slbm_lerp(ar,br,frac);colorG=slbm_lerp(ag,bg,frac);colorB=slbm_lerp(ab,bb,frac);
  }else slbm_rgbAt(p->paletteIndex,&colorR,&colorG,&colorB);
  colorR/=255.f;colorG/=255.f;colorB/=255.f;
  float distance=slterrain_clamp((p->z-slbm_particleBoxNear)/fmaxf(.01f,slbm_particleBoxFar-slbm_particleBoxNear),0.f,1.f);
  float size=p->scale*slbm_lerp(1.f,slbm_particleFarRatio[slbm_current],distance);
  if(p->kind==SLBM_FALL_LEAF||p->kind==SLBM_FALL_FLOWER){
   float easeIn=slterrain_clamp(p->age/.30f,0.f,1.f);
   float easeOut=slterrain_clamp((p->life-p->age)/.30f,0.f,1.f);
   size*=slbm_smooth(easeIn)*slbm_smooth(easeOut);
  }
  float ss=sinf(p->rot),cc=cosf(p->rot);
  int num=fresh?slnew_meshes[newId].count:m->count;
  for(int j=0;j<num;j++){
   int at=(fresh?slnew_meshes[newId].first:m->first)+j;
   at*=3;
   float ox=(fresh?slnew_xyz[at]:slbm_mesh_xyz[at])*.0001f*size;
   float oy=(fresh?slnew_xyz[at+1]:slbm_mesh_xyz[at+1])*.0001f*size;
   float xx=p->x+ox*cc-oy*ss;
   float yy=p->y+ox*ss+oy*cc;
   float zz=p->z+slbm_particleBoxCameraOffset+(fresh?slnew_xyz[at+2]:slbm_mesh_xyz[at+2])*.0001f*size;
   slbm_pushWorld(xx,yy,zz,colorR,colorG,colorB,n);
  }
 }
}
/* Grounded leaves/flowers/flake shapes are stable per recycled sector generation.
   Uses the same particle target budget; never allocates live particle slots. */
/* Retired: ground-particle geometry, pool reservations and debug controls. */
static void slbm_renderPropsPass(int *n,int pass){
 if(!slsc_enabled||slbm_current==SLBM_DESERT||slbm_objects<.005f)return;
 const SLBiomePreset *cfg=&slbm_preset[slbm_current];
 int visibleCount=slhemi_count();
 /* Edge coverage is budget-aware and evenly distributed across the whole arc.
    Previously, sequential full-density edge pairs consumed the budget early,
    making the later sectors abruptly empty (especially with 64 planes). */
 int edgeStride=1;
 if(pass==0){
  if(!slbm_edgeEnabled[slbm_current] || slbm_edgeCoverage[slbm_current]<=0.f)return;
  int edgeMesh=slbm_pools[slbm_current][SLBM_EDGE][0];
  int worst=edgeMesh>=0?slbm_meshes[edgeMesh].count:180;
  for(int j=1;j<SLBM_POOL_SLOTS;j++){
   int id=slbm_pools[slbm_current][SLBM_EDGE][j];if(id<0)break;
   if(slbm_meshes[id].count>worst)worst=slbm_meshes[id].count;
  }
  int cost=worst*2;
  int maxPairs=(int)(slbm_effectiveVertexLimit()*.38f)/cost;
  if(maxPairs<1)maxPairs=1;
  if(maxPairs<visibleCount)edgeStride=(visibleCount+maxPairs-1)/maxPairs;
 }
 float frontR=0.f,frontG=0.f,frontB=0.f;
 if(slbm_bgEnabled[slbm_current])slnew_frontColor(&frontR,&frontG,&frontB);
 else{slbm_rgbAt(4,&frontR,&frontG,&frontB);frontR/=255.f;frontG/=255.f;frontB/=255.f;}
 float darkR,darkG,darkB;slterrain_darkColor(&darkR,&darkG,&darkB);
 const u64 now=osGetTime();
 for(int v=0;v<visibleCount;v++){
  if(pass==0 && ((slhemi_cycle+(unsigned)v)%(unsigned)edgeStride)!=0)continue;
  if(pass==0 && slbm_seedFloat((unsigned)slhemi_slot(v)*8191u+slterrain_generation[slhemi_slot(v)]*97u) >= slbm_edgeCoverage[slbm_current])continue;
  if(*n-slbm_startVerts>slbm_effectiveVertexLimit()-1300)break; /* Reserve weather/event budget. */
  int slot=slhemi_slot(v);
  /* No scenery of ANY class (including old-tree/rock pools) within an
     active transverse road footprint. Exclusion covers all five sectors. */
  if((slbm_current==SLBM_CITY||slbm_current==SLBM_CITY2) && slnew_cityIntersection(v))continue;
  /* Keep biome scenery attached to every active plane. */
  float ang=slhemi_angle(v),edge=slterrain_bankMid(v);
  const float slotCa=cosf(ang),slotSa=sinf(ang);
  unsigned generation=slterrain_generation[slot];
  /* Same palette sample for every prop anchored to this sector. */
  float slotR=0.f,slotG=0.f,slotB=0.f;
  bool slotColorReady=false;
  const float age=(float)(now-slterrain_birth[slot])/1000.f;
  const float reveal=slbm_smooth(slterrain_clamp(age/fmaxf(.15f,slbm_planeFadeSeconds),0.f,1.f));
  const float sideFactor=slbm_smooth(slterrain_clamp(fminf((float)(v+1),(float)(visibleCount-v))*.33f,0.f,1.f));
  for(int type=0;type<SLBM_CLASSES;type++){
   if((type==SLBM_EDGE)!=(pass==0))continue;
   unsigned seed=(unsigned)(slot*1901+type*7321)+generation*1777u;
   const float typeDensity=cfg->chance[type]*slbm_biomeDensity[slbm_current];
   if(typeDensity<=.00001f)continue;
   /* The pool is constant for this type within a frame. Resolve its length
      once instead of rescanning the sentinel for each candidate instance. */
   const signed char *pool=slbm_pools[slbm_current][type];
   int poolCount=0;
   while(poolCount<SLBM_POOL_SLOTS && pool[poolCount]>=0)poolCount++;
   if(!poolCount)continue;
   for(int instance=0;instance<10;instance++){
   unsigned scatter=seed+(unsigned)instance*9049u;
   int pick=(int)(slbm_seedFloat(scatter+9)*poolCount);
   if(pick>=poolCount)pick=poolCount-1;
   int mesh=pool[pick];
   float density=typeDensity*slbm_meshRate[slbm_current][mesh];
   if(density<=.0001f)continue;
   float attempts=type==SLBM_EDGE?1.f:density;
   if(attempts>10.f)attempts=10.f;
   if((float)instance>=attempts)continue;
   if(type!=SLBM_EDGE && slbm_seedFloat(scatter+53) >= slterrain_clamp(attempts-instance,0.f,1.f))continue;
   int tris=slbm_meshes[mesh].count/3;
   /* Triangle-weighted density automatically biases against expensive models. */
   float weight=1.f/(1.f+fmaxf(0.f,(float)tris-85.f)*.005f);
   float chance=weight;
   if(slbm_current==SLBM_AUTUMN && type==SLBM_TREE && mesh==52)chance*=.15f;
   if(type!=SLBM_EDGE && slbm_seedFloat(scatter)>=chance)continue;
   float rr=slbm_seedFloat(scatter+21),size=cfg->scale[type]*(.8f+.4f*slbm_seedFloat(scatter+40));
   if(!slotColorReady){slbm_propColor(slot,ang,type,&slotR,&slotG,&slotB);slotColorReady=true;}
   float r=slotR,g=slotG,b=slotB;
   float fadeR=slterrain_reverseBirth[slot]?darkR:frontR,fadeG=slterrain_reverseBirth[slot]?darkG:frontG,fadeB=slterrain_reverseBirth[slot]?darkB:frontB;
   /* Sector age/edge fades and the foreground palette are invariant across
      instances. Reuse the same sampled values for every prop on this slot. */
   if(type==SLBM_EDGE){
    const float fade=reveal*sideFactor;
    r=slbm_lerp(fadeR,r,fade);g=slbm_lerp(fadeG,g,fade);b=slbm_lerp(fadeB,b,fade);
   }else{
    r=slbm_lerp(fadeR,r,reveal);g=slbm_lerp(fadeG,g,reveal);b=slbm_lerp(fadeB,b,reveal);
   }
   bool mirror=slbm_seedFloat(scatter+61)>.5f;
   if(slbm_autoMeshSize){
    float meshHeight=(slbm_meshes[mesh].maxy-slbm_meshes[mesh].miny)*.0001f;
    if(meshHeight>.00001f)size*=slterrain_clamp(.30f/meshHeight,.1f,100.f);
   }
   /* Use physical scene perspective only; no automatic distant-object scaling. */
   if(type==SLBM_EDGE){
    if(*n-slbm_startVerts+2*slbm_meshes[mesh].count>slbm_effectiveVertexLimit()*.43f)continue;
    float drift=slsc_winding*.12f*sinf(ang*2.1f+.7f);
    float half=slbm_meshWidth(mesh)*size*slbm_edgeWidth[slbm_current]*.5f;
    float desired=(1.08f+slbm_biomeCliffOffset[slbm_current]*.5f+drift);
    float xdist=fmaxf(desired,half+edge*.35f+.04f);
    float pivot=(slbm_meshes[mesh].minx+slbm_meshes[mesh].maxx)*.00005f*size*slbm_edgeWidth[slbm_current];
    for(int side=0;side<2;side++){
     float sign=side?1.f:-1.f;
     float x=sign*(xdist+slbm_meshOffset[slbm_current][mesh]+slbm_edgeX[slbm_current])-pivot;
     float foot=.505f+slbm_edgeY[slbm_current]-slbm_edgeEmbed[slbm_current]-slbm_biomeEmbed[slbm_current]-slbm_meshEmbed[slbm_current][mesh];
     /* Edge width/height affect only this edge instance, never the interior mesh. */
     float oldWidth=slbm_meshWidthScale[slbm_current][mesh];
     float oldHeight=slbm_meshHeightScale[slbm_current][mesh];
     slbm_meshWidthScale[slbm_current][mesh]=oldWidth*slbm_edgeWidth[slbm_current];
     slbm_meshHeightScale[slbm_current][mesh]=oldHeight*slbm_edgeHeight[slbm_current];
     slbm_drawMeshCS(mesh,x,slotCa,slotSa,foot,size,slbm_objects*slsc_cliffHeight,0.f,r,g,b,slbm_edgeMirror[slbm_current]&&(slbm_seedFloat(scatter+61+side)>.5f),n);
     slbm_meshWidthScale[slbm_current][mesh]=oldWidth;
     slbm_meshHeightScale[slbm_current][mesh]=oldHeight;
    }
   }else{
    float side=slbm_seedFloat(scatter+13)>.5f?1.f:-1.f;
    float x=side*(edge+.06f+(fmaxf(.07f,.90f-edge))*rr);
    float absx=fabsf(x);
    x=side*fmaxf(absx,edge+.03f)+side*slbm_meshOffset[slbm_current][mesh];
    float t=slterrain_clamp((fabsf(x)-edge)/(1.f-edge),0.f,1.f);
    float foot=slterrain_heightSample(slot,side>0.f?1:0,t)-slbm_biomeEmbed[slbm_current]-slbm_meshEmbed[slbm_current][mesh];
    slbm_drawMeshCS(mesh,x,slotCa,slotSa,foot,size,slbm_objects,0.f,r,g,b,mirror,n);
   }
   }
  }
  /* Swimming animals: some follow a recycled terrain slot at adjustable height,
     others travel freely across the visible arc. Jellyfish never touch ground. */
  if(pass==1 && slbm_current==SLBM_UNDERWATER){
   unsigned seed=(unsigned)(slot*1277)+generation*1951u;
   float time=slbm_visibleTime;
   float fishAttempts=slterrain_clamp(.26f*slbm_fishDensity*slbm_fishBiomeDensity[slbm_current],0.f,8.f);
   for(int school=0;school<8;school++){
    if(fishAttempts<=(float)school || slbm_seedFloat(seed+school*193u)>=slterrain_clamp(fishAttempts-school,0.f,1.f))continue;
    unsigned fs=seed+school*11371u;
    int mesh=slbm_seedFloat(fs+3)<.10f?1:(slbm_seedFloat(fs+7)>.5f?3:4);
    bool freeSwim=slbm_seedFloat(fs+37)>.55f;
    float xpos=(slbm_seedFloat(fs+9)*1.5f-.75f)+.30f*sinf(time*.85f+fs%20);
    float gLeft=slterrain_heightAt(slot,0,SL_TERRAIN_STEPS/2);
    float gRight=slterrain_heightAt(slot,1,SL_TERRAIN_STEPS/2);
    float xBlend=slterrain_clamp((xpos+.24f)/.48f,0.f,1.f);
    xBlend=slbm_smooth(xBlend);
    float ground=slbm_lerp(gLeft,gRight,xBlend);
    float rad=(freeSwim?.69f:ground+slbm_fishHeight)+.12f*sinf(time*1.25f+fs%15);
    float r,g,b;slbm_propColor(slot,ang,SLBM_TREE,&r,&g,&b);
    slbm_drawMeshCS(mesh,xpos,slotCa,slotSa,rad,.80f*slbm_fishSize*slbm_fishBiomeScale[slbm_current]*slbm_objects,1.f,0.f,r,g,b,false,n);
   }
   if(slbm_seedFloat(seed+19)<.18f){
    float x=(slbm_seedFloat(seed+21)*1.7f-.85f)+.12f*sinf(time*.32f+seed%17);
    float rad=.58f+slbm_jellyHeight+.11f*sinf(time*.55f+seed%13);
    float r,g,b;slbm_propColor(slot,ang,SLBM_FLOWER,&r,&g,&b);
    float pulse=sinf(time*2.2f+seed%13);
    /* Vertical bell contraction and extension, with a subtle opposite width pulse. */
    float oldWidth=slbm_meshWidthScale[slbm_current][2];
    slbm_meshWidthScale[slbm_current][2]=oldWidth*(1.f-.12f*pulse);
    slbm_drawMesh(2,x,ang,rad,.75f*slbm_jellyBiomeScale[slbm_current]*slbm_objects,1.f+.24f*pulse,0.f,r,g,b,false,n);
    slbm_meshWidthScale[slbm_current][2]=oldWidth;
   }
  }
 }
}
static void slbm_renderProps(int *n){
 /* Edge tunnel coverage gets first refusal on vertex budget in every visible
    sector, regardless of how many near-ground trees and shrubs are present. */
 slbm_renderPropsPass(n,0);
 slbm_renderPropsPass(n,1);
}
static void slbm_simulationTick(void){
 slbm_eventsTick();slbm_particleTick();
}
static void slbm_renderAll(int *n){
 slbm_startVerts=*n;
 u64 t=slbm_showProfile?osGetTime():0;
 slbm_renderParticles(n); /* Reserve vertices for weather before dense scenery. */
 if(slbm_showProfile){slbm_profWeatherMs=(float)(osGetTime()-t);t=osGetTime();}
 slbm_renderProps(n);
 if(slbm_showProfile){slbm_profPropsMs=(float)(osGetTime()-t);t=osGetTime();}
 slbm_drawParticleBox(n);
 if(slbm_current==SLBM_DESERT)slbm_renderEvent(&slbm_weed,7,n);
 if(slbm_current==SLBM_UNDERWATER)slbm_renderEvent(&slbm_coral,76,n);
 if(slbm_showProfile)slbm_profDebugMs=(float)(osGetTime()-t);
}
#endif
