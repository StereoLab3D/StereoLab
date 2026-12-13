/* Shared analytic projection. Adjacent quads use identical edge coordinates.
   Screen-space arc stays fixed; disparity is controlled by the slider. */
static void slfm_project(float x,float t,float y,float eye,int layer,float *sx,float *sy){
 float d=(x-200.f)/200.f;d=fminf(d*d,1.6f);
 float a=layer?120.f+.8f*(42.f-19.f*d-120.f):86.f-26.f*d,b=layer?120.f+.8f*(194.f+16.f*d-120.f):153.f+28.f*d;
 *sx=x+eye*(layer?-4.5f-2.f*d:1.5f+4.f*d);*sy=y+a+(b-a)*t;
}
/* Exactly 6 vertices per cell. Uniform subdivisions in local panel space. */
#define SLFM_SEG 10
#define SLFM_CAP 2304
#include "slfilm_state.h"
