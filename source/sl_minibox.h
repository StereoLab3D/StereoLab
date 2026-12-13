#pragma once
#include "slasset_unpack.h"
static C3D_Tex slmini_tex;
static bool slmini_ready=false;
static void slmini_load(void){
 if(slmini_ready||!C3D_TexInit(&slmini_tex,128,64,GPU_RGBA8))return;
 if(!slasset_read("romfs:/social/mini.bin",slmini_tex.data,128*64*4)){C3D_TexDelete(&slmini_tex);return;}
 C3D_TexFlush(&slmini_tex);C3D_TexSetFilter(&slmini_tex,GPU_NEAREST,GPU_NEAREST);slmini_ready=true;
}
static void slmini_draw(float x,float y,bool selected){
 if(!slmini_ready){C2D_DrawRectSolid(x,y,.1f,57,35,selected?C2D_Color32(114,135,145,255):cream);return;}
 int sx=selected?64:0;Tex3DS_SubTexture sub={57,35,sx/128.f,1,(sx+57)/128.f,1-35/64.f};C2D_Image im={&slmini_tex,&sub};C2D_DrawImageAt(im,x,y,.1f,NULL,1,1);
}
