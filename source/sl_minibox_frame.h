#pragma once
/* Native pixel geometry measured from the supplied 57x35 mockup.
 * The outer and inner rectangles extend one pixel beyond the photo
 * on ALL four sides. Width/height are extents, not last pixel indices. */
enum { SLMB_W=57, SLMB_H=35, SLMB_X=6, SLMB_Y=6,
       SLMB_PW=46, SLMB_PH=24, SLMB_STEP_X=60, SLMB_STEP_Y=39 };
static inline void slmb_frame(float x,float y,float z){
    C2D_DrawRectSolid(x+SLMB_X-2,y+SLMB_Y-2,z,SLMB_PW+4,SLMB_PH+4,C2D_Color32(67,72,70,255));
    C2D_DrawRectSolid(x+SLMB_X-1,y+SLMB_Y-1,z+.01f,SLMB_PW+2,SLMB_PH+2,C2D_Color32(255,255,255,255));
}
