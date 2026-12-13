/* Social list scene: curved textured mesh, two-eye projection.
   Only thumbnails are sampled. Microphone audio is never saved or sent. */
#include "slsettings_io.h"
#ifdef SLF_NATIVE_NETWORK
static u8*slfilm_mic=NULL;static bool slfilm_micTried=false;
static C3D_Tex slfilm_env;static bool slfilm_envReady=false;
#include "slfilm_mesh.h"
#ifdef SLFILM_GPU
static C3D_Tex slfilm_art;static bool slfilm_artReady=false;
static SLHVertex *slfilm_vertices[4];static int slfilm_n,slfilm_drawSlot;
#endif
static int slfilm_returnLib=-1;static double slfilm_phase=0;static float slfilm_speed=1;
static SLFMotion slfilm_motionState={.zoom=1,.view=-1};
static int slfilm_dustCount=18,slfilm_dustStrength=55,slfilm_boost=2,slfilm_depth=2,slfilm_idlePercent=100;
static bool slfilm_configLoaded=false;static float slfilm_time=0;
static void slfilm_configLoad(void){if(slfilm_configLoaded)return;slfilm_configLoaded=true;SLSScenePrefs p=slsettings_readScene();slfilm_dustCount=p.dust;slfilm_dustStrength=p.opacity;slfilm_boost=p.boost;slfilm_depth=p.depth;slfilm_idlePercent=p.idle;}
static void slfilm_configSave(void){SLSScenePrefs p=slsettings_readScene();p.dust=slfilm_dustCount;p.opacity=slfilm_dustStrength;p.boost=slfilm_boost;p.depth=slfilm_depth;p.idle=slfilm_idlePercent;slsettings_writeScene(&p);}
#ifdef SLFILM_GPU
static C3D_Tex slfilm_dustTex;static bool slfilm_dustReady=false;
static bool slfilm_loadDust(void){if(slfilm_dustReady)return true;if(!C3D_TexInit(&slfilm_dustTex,32,32,GPU_RGBA8))return false;for(int y=0;y<32;y++)for(int x=0;x<32;x++){float a=(x-15.5f)/15.5f,b=(y-15.5f)/15.5f,r=a*a+b*b;u8*p=(u8*)slfilm_dustTex.data+slf_tileOffset(x,y,32);p[0]=(u8)(255*fmaxf(0,expf(-r*3.7f)-.025f));p[1]=155;p[2]=211;p[3]=255;}C3D_TexFlush(&slfilm_dustTex);C3D_TexSetFilter(&slfilm_dustTex,GPU_LINEAR,GPU_LINEAR);slfilm_dustReady=true;return true;}
#endif
static void slfilm_stopMic(void){if(slfilm_mic){MICU_StopSampling();micExit();free(slfilm_mic);slfilm_mic=NULL;}slfilm_micTried=false;}
static void slfilm_free(void){slfilm_returnLib=-1;slfilm_stopMic();if(slfilm_envReady){C3D_TexDelete(&slfilm_env);slfilm_envReady=false;}
#ifdef SLFILM_GPU
if(slfilm_dustReady){C3D_TexDelete(&slfilm_dustTex);slfilm_dustReady=false;}if(slfilm_artReady){C3D_TexDelete(&slfilm_art);slfilm_artReady=false;}for(int i=0;i<4;i++){if(slfilm_vertices[i])linearFree(slfilm_vertices[i]);slfilm_vertices[i]=NULL;}
#endif
}
static void slfilm_tick(float dt){if(!slfilm_micTried){slfilm_micTried=true;u8*b=memalign(0x1000,0x4000);if(b){memset(b,0,0x4000);if(R_SUCCEEDED(micInit(b,0x4000))){if(R_SUCCEEDED(MICU_StartSampling(MICU_ENCODING_PCM16_SIGNED,MICU_SAMPLE_RATE_8180,0,micGetSampleDataSize(),true)))slfilm_mic=b;else micExit();}if(!slfilm_mic)free(b);}}
 float boost=0;if(slfilm_mic){unsigned size=micGetSampleDataSize()&~1u,off=micGetLastSampleOffset()&~1u;if(size>=512&&size<=0x4000&&off<size){double sum=0;const s16*p=(const s16*)slfilm_mic;for(unsigned i=0;i<256;i++){unsigned at=(off+size-2*(i+1))%size;float a=p[at/2]/32768.f;sum+=a*a;}boost=slh_clamp((sqrtf(sum/256)-.055f)*24,0,7);}}
 slfilm_speed+=(1+boost*slfilm_boost-slfilm_speed)*fminf(1,dt*3);if(slfilm_returnLib<0||slfilm_motionState.zoom<=1.02f)slfilm_phase=fmod(slfilm_phase+dt*13*slfilm_speed,80.0*232792560.0);slfilm_time=fmodf(slfilm_time+dt*(slfilm_idlePercent*.01f+(slfilm_speed-1)*.65f),10000.f);}
static bool slfilm_loadEnv(void){if(slfilm_envReady)return true;if(!C3D_TexInit(&slfilm_env,128,128,GPU_RGBA8))return false;u8*data=slfilm_env.data;for(int y=0;y<128;y++)for(int x=0;x<128;x++){float xx=(x-63.5f)/64,yy=y/127.f;float top=expf(-xx*xx*3.5f-yy*yy*65),bot=expf(-xx*xx*4.5f-(1-yy)*(1-yy)*95);float base=16+16*fabsf(2*yy-1);u8*p=data+slf_tileOffset(x,y,128);p[0]=255;p[1]=(u8)(base+top*16+bot*17);p[2]=(u8)(base+top*28+bot*17);p[3]=(u8)(base+top*42+bot*17);}C3D_TexFlush(&slfilm_env);C3D_TexSetFilter(&slfilm_env,GPU_LINEAR,GPU_LINEAR);slfilm_envReady=true;return true;}
#ifdef SLFILM_GPU
static bool slfilm_loadArt(void){if(slfilm_artReady)return true;if(!C3D_TexInit(&slfilm_art,128,128,GPU_RGBA8))return false;if(!slasset_read("romfs:/social/scene-art.bin",slfilm_art.data,128*128*4)){C3D_TexDelete(&slfilm_art);return false;}C3D_TexFlush(&slfilm_art);C3D_TexSetFilter(&slfilm_art,GPU_LINEAR,GPU_LINEAR);slfilm_artReady=true;return true;}
static SLHVertex slfilm_v(float x,float y,float u,float v,float alpha){return (SLHVertex){x,y,.5f,1,u,1-v,1,1,1,alpha};}
static void slfilm_quad(SLHVertex *out,SLHVertex a,SLHVertex b,SLHVertex c,SLHVertex d){if(slfilm_n+6>SLFM_CAP)return;out[slfilm_n++]=a;out[slfilm_n++]=b;out[slfilm_n++]=c;out[slfilm_n++]=a;out[slfilm_n++]=c;out[slfilm_n++]=d;}
static float slfilm_stripZoom=1,slfilm_entryDepth=1;
static bool slfilm_roomLayer=true,slfilm_dustLayer=true;
static SLHVertex slfilm_point(float x,float t,float y,float eye,int layer,float u,float v,float alpha){float xx,yy;slfm_project(x,t,y,eye,layer,&xx,&yy);if(!layer){xx=200+(xx-200)*slfilm_stripZoom;yy=y+120+(yy-y-120)*slfilm_stripZoom;}return slfilm_v(xx,yy,u,v,alpha);}
static void slfilm_band(SLHVertex *out,float left,float width,float t0,float t1,float y,float eye,int layer,float u,float v,float uw,float vh,float alpha){for(int j=0;j<SLFM_SEG;j++){float a=j/(float)SLFM_SEG,b=(j+1)/(float)SLFM_SEG;float x0=left+width*a,x1=left+width*b;slfilm_quad(out,slfilm_point(x0,t0,y,eye,layer,u+uw*a,v,alpha),slfilm_point(x1,t0,y,eye,layer,u+uw*b,v,alpha),slfilm_point(x1,t1,y,eye,layer,u+uw*b,v+vh,alpha),slfilm_point(x0,t1,y,eye,layer,u+uw*a,v+vh,alpha));}}
static void slfilm_drawMode(int lib,float y,float roomY,bool right,bool detail,bool showStrip){
 float eye=(right?-1:1)*osGet3DSliderState()*slfilm_entryDepth;
 bool returning=!detail&&slfilm_returnLib==lib&&slf_current==lib&&slf_atlasReady;
 int count=0;C3D_Tex *atlasTex=NULL;
 if(slf_current==lib&&(detail||returning||slf_page==0)&&slf_atlasReady){atlasTex=&slf_atlasTex;count=slf_feed.count;}
 else if(!detail)atlasTex=slf_recentStrip(lib,&count);
 bool atlas=atlasTex!=NULL,cover=!atlas&&!detail&&!returning&&slf_hasCover(lib);
 if(cover)count=(int)fminf(4,slf_index.libs[lib].count);
 if(!showStrip)count=0;
 slfilm_stripZoom=slfilm_motionState.zoom;
 if(!slfilm_loadEnv()||!slfilm_loadArt()||!slh_programReady){C2D_DrawRectSolid(0,roomY,.61f,400,240,C2D_Color32(24,24,24,255));if(count)slf_drawLibraryTop(lib,y,0);return;}
 int slot=(right?1:0)+2*slfilm_drawSlot;SLHVertex *out=slfilm_vertices[slot];if(!out)out=slfilm_vertices[slot]=linearAlloc(SLFM_CAP*sizeof(*out));if(!out)return;
 slfilm_n=0;
 /* Project a continuous ceiling/floor with depth extending towards the horizon.
    Overscan at both eyes avoids black bars. */
 if(slfilm_roomLayer)for(int j=0;j<24;j++){float t0=j/24.f,t1=(j+1)/24.f;float y0=roomY+t0*240,y1=roomY+t1*240;
 /* Separate perspective mappings above and below the horizon; stronger
    disparity far away, with overscan to prevent an exposed edge. */
 float d0=1-fabsf(2*t0-1),d1=1-fabsf(2*t1-1);
 float x0=-64+eye*(8-(8+slfilm_depth*12)*d0),x1=-64+eye*(8-(8+slfilm_depth*12)*d1);
 float v0=t0<.5f?.5f*powf(2*t0,1.55f):1-.5f*powf(2-2*t0,1.55f),v1=t1<.5f?.5f*powf(2*t1,1.55f):1-.5f*powf(2-2*t1,1.55f);
 slfilm_quad(out,slfilm_v(x0,y0,0,v0,1),slfilm_v(x0+528,y0,1,v0,1),slfilm_v(x1+528,y1,1,v1,1),slfilm_v(x1,y1,0,v1,1));}
 int envEnd=slfilm_n;
 float rear=detail?slfm_wrap(slfilm_motionState.dial*.55f,1)*80:fmodf((float)fmod(slfilm_phase*.55,80.0),80.f);if(showStrip)for(int k=-1;k<7;k++)slfilm_band(out,k*80-rear,80,0,1,y,eye,1,1.5f/128,1.5f/128,87.f/128,71.f/128,.04f);
 float phase=count?(detail?slfm_wrap(slfilm_motionState.dial-2.f,count)*80:(float)fmod(slfilm_phase,80.0*count)):0;int first=(int)(phase/80);float scroll=fmodf(phase,80);
 /* Frame cells touch exactly. No independently rounded rectangles. */
 if(count)for(int k=-1;k<7;k++)slfilm_band(out,k*80-scroll,80,0,1,y,eye,0,1.5f/128,1.5f/128,87.f/128,71.f/128,1);
 int frameEnd=slfilm_n;
 if(count)for(int k=-1;k<7;k++){int id=(first+k+count*10)%count;float u,v,uw,vh;if(atlas)slf_atlasUV(id,&u,&v,&uw,&vh);else if(count==1){u=v=0;uw=248/256.f;vh=184/256.f;}else{u=(id%2)*124/256.f;v=(id/2)*92/256.f;uw=124/256.f;vh=92/256.f;}float half=atlas?.5f/512:.5f/256;u+=half;v+=half;uw-=half*2;vh-=half*2;
 slfilm_band(out,k*80-scroll+4,72,5.f/72,66.f/72,y,eye,0,u,v,uw,vh,1);}
 int photoEnd=slfilm_n;bool dust=slfilm_dustLayer&&slfilm_dustCount>0&&slfilm_loadDust();
 if(dust)for(int i=0;i<slfilm_dustCount;i++){float seed=i*1.618f,time=slfilm_time;float depth=slh_clamp(.12f+.86f*((i*37%101)/100.f)+.08f*sinf(seed+time*.17f),.04f,.98f);float x=fmodf(430+fmodf(i*73.f+time*(4+depth*12)+sinf(time*.47f+seed)*(22+fminf(24,slfilm_speed-1)),430),430)-15+eye*((depth*2-1)*11+powf(depth,10.f)*20);float yy=roomY+120+sinf(seed+time*(.06f+depth*.055f))*105+cosf(time*.8f+seed)*fminf(13,slfilm_speed-1);/* Only the occasional near particle is large; most remain distant. */float near=powf(depth,10.f);float radius=1.1f+depth*depth*7.5f+near*34.f;float a=(.08f+depth*.20f)*(1-.45f*near)*slfilm_dustStrength/100.f;a*=.95f+.05f*sinf(seed*7.1f+time*(.65f+.07f*(i%7)));slfilm_quad(out,slfilm_v(x-radius,yy-radius,0,0,a),slfilm_v(x+radius,yy-radius,1,0,a),slfilm_v(x+radius,yy+radius,1,1,a),slfilm_v(x-radius,yy+radius,0,1,a));}
 int dustEnd=slfilm_n;
 /* The selected image straightens and expands from the center panel. The
    original image is never permanently warped. Both eyes use the same progress. */
 float morph=(detail||returning)?slfilm_motionState.morph:0;int view=slfilm_motionState.view;
 bool full=morph>0&&slf_texReady&&slf_loaded==view;bool flatten=full&&showStrip;
 if(flatten){SLHVertex a=slfilm_v(0,y,0,0,morph),b=slfilm_v(400,y,1,0,morph),c=slfilm_v(400,y+240,1,1,morph),d=slfilm_v(0,y+240,0,1,morph);a.r=a.g=a.b=b.r=b.g=b.b=c.r=c.g=c.b=d.r=d.g=d.b=0;slfilm_quad(out,a,b,c,d);}
 int fadeEnd=slfilm_n;
 if(flatten){float w=fminf(400,240*slf_aspect),h=fminf(240,400/slf_aspect);for(int j=0;j<SLFM_SEG;j++){float u0=j/(float)SLFM_SEG,u1=(j+1)/(float)SLFM_SEG;SLHVertex v[4];float us[4]={u0,u1,u1,u0},vs[4]={0,0,1,1};for(int k=0;k<4;k++){float xx=164+72*us[k],tt=(5+61*vs[k])/72;v[k]=slfilm_point(xx,tt,y,eye,0,us[k],vs[k],1);v[k].x+=(200-w*.5f+w*us[k]-v[k].x)*morph;v[k].y+=(y+120-h*.5f+h*vs[k]-v[k].y)*morph;}slfilm_quad(out,v[0],v[1],v[2],v[3]);}}
 C2D_Flush();C3D_BindProgram(&slh_program);C3D_Mtx m;Mtx_OrthoTilt(&m,0,400,240,0,0,1,true);C3D_FVUnifMtx4x4(GPU_VERTEX_SHADER,slh_proj,&m);
 C3D_AttrInfo*at=C3D_GetAttrInfo();AttrInfo_Init(at);AttrInfo_AddLoader(at,0,GPU_FLOAT,4);AttrInfo_AddLoader(at,1,GPU_FLOAT,2);AttrInfo_AddLoader(at,2,GPU_FLOAT,4);
 C3D_BufInfo*buf=C3D_GetBufInfo();BufInfo_Init(buf);BufInfo_Add(buf,out,sizeof(SLHVertex),3,0x210);GSPGPU_FlushDataCache(out,slfilm_n*sizeof(*out));
 C3D_TexEnv*env=C3D_GetTexEnv(0);C3D_TexEnvInit(env);C3D_TexEnvSrc(env,C3D_Both,GPU_TEXTURE0,GPU_PRIMARY_COLOR,GPU_PRIMARY_COLOR);C3D_TexEnvFunc(env,C3D_Both,GPU_MODULATE);for(int i=1;i<6;i++)C3D_TexEnvInit(C3D_GetTexEnv(i));C3D_DepthTest(false,GPU_ALWAYS,GPU_WRITE_COLOR);C3D_AlphaTest(false,GPU_ALWAYS,0);C3D_CullFace(GPU_CULL_NONE);C3D_AlphaBlend(GPU_BLEND_ADD,GPU_BLEND_ADD,GPU_SRC_ALPHA,GPU_ONE_MINUS_SRC_ALPHA,GPU_ONE,GPU_ONE_MINUS_SRC_ALPHA);C3D_SetScissor(GPU_SCISSOR_DISABLE,0,0,0,0);
 if(envEnd){C3D_TexBind(0,&slfilm_env);C3D_DrawArrays(GPU_TRIANGLES,0,envEnd);}if(frameEnd>envEnd){C3D_TexBind(0,&slfilm_art);C3D_DrawArrays(GPU_TRIANGLES,envEnd,frameEnd-envEnd);}if(count){C3D_TexBind(0,atlas?atlasTex:&slf_libCover[lib]);C3D_DrawArrays(GPU_TRIANGLES,frameEnd,photoEnd-frameEnd);}if(dust&&dustEnd>photoEnd){C3D_TexBind(0,&slfilm_dustTex);C3D_DrawArrays(GPU_TRIANGLES,photoEnd,dustEnd-photoEnd);}if(flatten){C3D_TexBind(0,&slfilm_env);C3D_DrawArrays(GPU_TRIANGLES,dustEnd,fadeEnd-dustEnd);C3D_TexBind(0,right&&slf_rightReady?&slf_rightTex:&slf_tex);C3D_DrawArrays(GPU_TRIANGLES,fadeEnd,slfilm_n-fadeEnd);}C2D_Prepare();C2D_SceneBegin(right?topRightTarget:topTarget);
}
#ifdef SL_LEGACY_RENDER_TEST
static void slfilm_draw(int lib,float y,bool right){slfilm_drawMode(lib,y,y,right,false,true);}
#endif
#else
/* Desktop shim: test analytic projection without a PICA GPU. */
#ifdef SL_LEGACY_RENDER_TEST
static void slfilm_draw(int lib,float y,bool right){float x,z;slfm_project(200,0,y,right?-1:1,0,&x,&z);if(slfilm_loadEnv())slf_quad(&slfilm_env,0,y,400,240,.61f,0,0,1,1);}
#endif
#endif
#else
static void slfilm_tick(float dt){(void)dt;}static void slfilm_stopMic(void){}static void slfilm_free(void){}
#endif
