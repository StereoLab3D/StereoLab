#pragma once
/* Screen-space export framing, shared by the editor guide and sampler.
 * Both eyes use one rectangle; the physical stereo slider is not an input. */
enum { SL_CROP_BARS=0, SL_CROP_FLUSH=1, SL_CROP_SMEAR=2 };
enum { SL_EDGE_ALL=0, SL_EDGE_LR=1, SL_EDGE_UD=2, SL_EDGE_NONE=3 };
typedef struct { float x0,y0,x1,y1; } SLEditFrame;
static inline int sledit_cropFromDisk(int d) { return d==2?SL_CROP_SMEAR:d?SL_CROP_BARS:SL_CROP_FLUSH; }
static inline int sledit_cropToDisk(int mode) { return mode==SL_CROP_SMEAR?2:mode==SL_CROP_BARS?1:0; }
static inline SLEditFrame sledit_frame(float w,float h,float panX,float panY,
                                     float shift,float leftY,float rightY,
                                     int mode,bool cropY) {
    float x=(400.f-w)*.5f,y=(240.f-h)*.5f;
    SLEditFrame f={fmaxf(0,x),fmaxf(0,y),fminf(400,x+w),fminf(240,y+h)};
    if(mode==SL_CROP_FLUSH) {
        f.x0=fmaxf(f.x0,x+panX+fabsf(shift));
        f.x1=fminf(f.x1,x+w+panX-fabsf(shift));
    }
    if(cropY) {
        f.y0=fmaxf(f.y0,y+panY+fmaxf(leftY,rightY));
        f.y1=fminf(f.y1,y+h+panY+fminf(leftY,rightY));
    }
    return f;
}

/* The preview and encoder use the same camera-canvas fit and sample bounds. */
static inline void sledit_canvasFit(float w,float h,float aspect,float *fitW,float *fitH) {
    *fitW=w; *fitH=w/aspect;
    if(*fitH>h){*fitH=h;*fitW=h*aspect;}
}
static inline float sledit_canvasCoordinate(float pixel,float canvas,float fit,bool camera) {
    return camera?(pixel-(canvas-fit)*.5f)/fit:pixel/canvas;
}
static inline bool sledit_outside(float value,float center,float extent,int mode) {
    return mode!=SL_CROP_SMEAR && (value<center-extent*.5f || value>=center+extent*.5f);
}
