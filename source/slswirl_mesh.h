/* Experimental GPU warp: shared alpha masks on a continuously deforming
 * 12x8 grid. Uses the existing splash UI vertex shader. No new shader asset.
 * Both eyes share the same geometry except for horizontal layer disparity. */
#define SW_MX 12
#define SW_MY 8
#define SW_MV (SW_MX*SW_MY*6)
static SLHVertex *sw_meshVerts[2];
static void sw_meshClose(void){for(int i=0;i<2;i++){if(sw_meshVerts[i])linearFree(sw_meshVerts[i]);sw_meshVerts[i]=NULL;}}
static bool sw_drawMesh(bool right){
 if(sw_socialPhase>=1.f||sw_allocMode!=5||!sw_published||!slh_programReady)return false;
 int eye=right?1:0;
 SLHVertex *out=sw_meshVerts[eye];
 if(!out)out=sw_meshVerts[eye]=linearAlloc(3*SW_MV*sizeof(*out));
 if(!out)return false;
 /* Small smooth warp on top of the exact procedural mask. Fade at the
  * outer edges to keep overscan intact. Geometry is shared across layers. */
 SLHVertex grid[SW_MY+1][SW_MX+1];
 float t=sw_time;
 for(int y=0;y<=SW_MY;y++)for(int x=0;x<=SW_MX;x++){
  float u=x/(float)SW_MX,v=y/(float)SW_MY,dx,dy;
  sw_meshOffset(u,v,t,&dx,&dy);
  grid[y][x]=(SLHVertex){-2.f*SW_PAD+2.f*SW_FW*u+dx,240*v+dy,.5f,1,u*SW_FW/sw_tw,1-v*SW_H/sw_th,1,1,1,1};
 }
 float half=sw_liveDepth*.25f*(right?-1:1);
 for(int layer=0;layer<3;layer++){
  u32 rgb=sw_drawColors[layer];float r=(rgb>>24)/255.f,g=((rgb>>16)&255)/255.f,b=((rgb>>8)&255)/255.f;
  int n=layer*SW_MV;
  for(int y=0;y<SW_MY;y++)for(int x=0;x<SW_MX;x++){
   SLHVertex v[6]={grid[y][x],grid[y][x+1],grid[y+1][x+1],grid[y][x],grid[y+1][x+1],grid[y+1][x]};
   for(int k=0;k<6;k++){v[k].x+=half*(layer-1);v[k].r=r;v[k].g=g;v[k].b=b;out[n++]=v[k];}
  }
 }
 C2D_DrawRectSolid(0,0,.01f,400,240,C2D_Color32(sw_drawBase>>24,(sw_drawBase>>16)&255,(sw_drawBase>>8)&255,255));
 C2D_Flush();C3D_BindProgram(&slh_program);
 C3D_Mtx m;Mtx_OrthoTilt(&m,0,400,240,0,0,1,true);C3D_FVUnifMtx4x4(GPU_VERTEX_SHADER,slh_proj,&m);
 C3D_AttrInfo *at=C3D_GetAttrInfo();AttrInfo_Init(at);AttrInfo_AddLoader(at,0,GPU_FLOAT,4);AttrInfo_AddLoader(at,1,GPU_FLOAT,2);AttrInfo_AddLoader(at,2,GPU_FLOAT,4);
 C3D_BufInfo *buf=C3D_GetBufInfo();BufInfo_Init(buf);BufInfo_Add(buf,out,sizeof(*out),3,0x210);GSPGPU_FlushDataCache(out,3*SW_MV*sizeof(*out));
 C3D_TexEnv *env=C3D_GetTexEnv(0);C3D_TexEnvInit(env);
 C3D_TexEnvSrc(env,C3D_RGB,GPU_PRIMARY_COLOR,0,0);C3D_TexEnvFunc(env,C3D_RGB,GPU_REPLACE);
 C3D_TexEnvSrc(env,C3D_Alpha,GPU_TEXTURE0,0,0);C3D_TexEnvFunc(env,C3D_Alpha,GPU_REPLACE);
 for(int i=1;i<6;i++)C3D_TexEnvInit(C3D_GetTexEnv(i));
 C3D_DepthTest(false,GPU_ALWAYS,GPU_WRITE_COLOR);C3D_AlphaTest(false,GPU_ALWAYS,0);C3D_CullFace(GPU_CULL_NONE);
 C3D_AlphaBlend(GPU_BLEND_ADD,GPU_BLEND_ADD,GPU_SRC_ALPHA,GPU_ONE_MINUS_SRC_ALPHA,GPU_ONE,GPU_ONE_MINUS_SRC_ALPHA);C3D_SetScissor(GPU_SCISSOR_DISABLE,0,0,0,0);
 for(int i=0;i<3;i++){C3D_TexBind(0,&sw_tex[i]);C3D_DrawArrays(GPU_TRIANGLES,i*SW_MV,SW_MV);}
 C2D_Prepare();C2D_SceneBegin(right?topRightTarget:topTarget);sw_drawBlackFade();return true;
}
