#pragma once
/* Authored 73x50 3x4 frames, stored in a small native tiled texture. */
static C3D_Tex slmedium_tex;
static bool slmedium_ready=false;
static void slmedium_load(void){
    if(slmedium_ready||!C3D_TexInit(&slmedium_tex,256,64,GPU_RGBA8))return;
    FILE *f=fopen("romfs:/social/medium-box.raw","rb");
    bool ok=f&&fread(slmedium_tex.data,1,256*64*4,f)==256*64*4;
    if(f)fclose(f);
    if(!ok){C3D_TexDelete(&slmedium_tex);return;}
    C3D_TexFlush(&slmedium_tex);C3D_TexSetFilter(&slmedium_tex,GPU_NEAREST,GPU_NEAREST);slmedium_ready=true;
}
static void slmedium_draw(float x,float y,bool selected){
    if(!slmedium_ready){C2D_DrawRectSolid(x,y,.1f,73,50,selected?C2D_Color32(115,133,145,255):cream);return;}
    int sx=selected?128:0;
    Tex3DS_SubTexture sub={73,50,sx/256.f,1,(sx+73)/256.f,1-50/64.f};
    C2D_Image im={&slmedium_tex,&sub};C2D_DrawImageAt(im,x,y,.1f,NULL,1,1);
}
