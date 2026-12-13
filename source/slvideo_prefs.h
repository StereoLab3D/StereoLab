#pragma once
/* Persistent settings, independent of gallery and image-editor preferences. */
enum {VP_RES,VP_PREVIEW,VP_INFO,VP_ASPECT,VP_FPS,VP_REPEAT,VP_SCRUB,VP_CROP,VP_EDGES,VP_ZOOM,VP_COUNT};
static const int vp_max[VP_COUNT]={3,2,2,5,1,3,2,1,3,2};
static int vp_values[VP_COUNT]={0,1,1,0,1,0,1,0,1,0};
static int vp_clamp(int id,int v){return v<0?0:v>vp_max[id]?vp_max[id]:v;}
static int vp_divisor(int value,bool new3ds){return value==0?(new3ds?1:2):1<<(value-1);}
static float vp_aspect(float original,int v){static const float a[]={0,4.f/3,16.f/9,3.f/2,1.f,21.f/9};return v>0&&v<=5?a[v]:original;}
/* Center-crop source without stretching it. Frame box is in screen pixels. */
static void vp_box(float aspect,int choice,float *w,float *h,float *crop){float a=vp_aspect(aspect,choice);*w=240*a;*h=240;if(*w>400){*w=400;*h=400/a;}*crop=fmaxf(*w/(240*aspect),*h/240);}
