/* Experimental vector contours. Only a coarse scalar field and clipped triangles,
 * no procedural masks or texture uploads. Published geometry is shared by eyes. */
#define SWV_NX 18
#define SWV_NY 12
#define SWV_MAX (SWV_NX*SWV_NY*2*4*3)
typedef struct {float x,y,v;} SwvPoint;
typedef struct {SwvPoint p[3];unsigned char mask;} SwvTri;
static SwvTri swv_tri[2][SWV_MAX];
static int swv_count[2],swv_front=0,swv_row=0;
static bool swv_building=false,swv_ready=false;
static float swv_grid[SWV_NY+1][SWV_NX+1],swv_cuts[5],swv_t,swv_scale,swv_detail;
static int swv_bands[4],swv_nband;
static u32 swv_col[2][4];
static SwNoiseCell swv_cells[9];
static int swv_clip(const SwvPoint*in,int n,SwvPoint*out,float cut,bool above){
 int count=0;for(int i=0;i<n;i++){SwvPoint a=in[i],b=in[(i+1)%n];bool ai=above?a.v>=cut:a.v<=cut,bi=above?b.v>=cut:b.v<=cut;if(ai)out[count++]=a;if(ai!=bi){float t=(cut-a.v)/(b.v-a.v);out[count++]=(SwvPoint){a.x+(b.x-a.x)*t,a.y+(b.y-a.y)*t,cut};}}return count;
}
static void swv_close(void){swv_building=swv_ready=false;swv_count[0]=swv_count[1]=0;}
static void swv_start(void){
 swv_building=true;swv_row=0;swv_count[1-swv_front]=0;swv_t=sw_time;swv_scale=(sw_variation?sw_drift(sw_scale,sw_driftAge,4,.5f,2):sw_scale)/fmaxf(1,sw_zoom);swv_detail=sw_variation?sw_drift(sw_detail,sw_driftAge,5,0,2):sw_detail;
 float sum=0,weights[4];swv_nband=0;for(int i=0;i<4;i++){float w=sw_variation?sw_drift(sw_weights[i],sw_driftAge,i,0,100):sw_weights[i];if(w>0){swv_bands[swv_nband]=i;weights[swv_nband++]=w;sum+=w;}unsigned a=sw_paletteRGB(sw_palette,i,sw_currentRoll),b=sw_paletteRGB(sw_next,i,sw_nextRoll);unsigned rgb=0;for(int c=0;c<3;c++){int shift=16-8*c;rgb|=(unsigned)roundf(sw_mix((a>>shift)&255,(b>>shift)&255,sw_mixPalette))<<shift;}swv_col[1-swv_front][i]=C2D_Color32(rgb>>16,(rgb>>8)&255,rgb&255,255);}
 swv_cuts[0]=-1e6f;float acc=0;for(int i=1;i<swv_nband;i++){acc+=weights[i-1];swv_cuts[i]=.23f+.54f*acc/sum;}swv_cuts[swv_nband]=1e6f;memset(swv_cells,0,sizeof swv_cells);sw_dirty=false;
}
static void swv_emit(const SwvPoint *triangle){int back=1-swv_front;float lo=fminf(triangle[0].v,fminf(triangle[1].v,triangle[2].v)),hi=fmaxf(triangle[0].v,fmaxf(triangle[1].v,triangle[2].v));for(int i=0;i<swv_nband;i++){int band=swv_bands[i];if(!band||hi<swv_cuts[i]||lo>swv_cuts[i+1])continue;SwvPoint a[8],b[8];int n=swv_clip(triangle,3,a,swv_cuts[i],true);if(n<3)continue;n=swv_clip(a,n,b,swv_cuts[i+1],false);for(int j=1;j+1<n&&swv_count[back]<SWV_MAX;j++){SwvTri*t=&swv_tri[back][swv_count[back]++];t->p[0]=b[0];t->p[1]=b[j];t->p[2]=b[j+1];t->mask=band==3?7:band==2?2:1;}}}
static void swv_render(void){
 sw_countFrame(osGetTime());sw_sin_init();if(sw_ready)sw_close();if(!swv_building||sw_dirty)swv_start();
 /* Four rows per app update cap the field work. The old contour remains visible. */
 for(int end=swv_row+4;swv_row<=SWV_NY&&swv_row<end;swv_row++){int y=swv_row;for(int x=0;x<=SWV_NX;x++){float sx=-16+432*x/(float)SWV_NX,sy=240*y/(float)SWV_NY;swv_grid[y][x]=sw_fieldCached((sx/400-.5f)*3.4f*swv_scale,(.5f-sy/240)*2.04f*swv_scale,swv_t,swv_detail,swv_cells);}if(y)for(int x=0;x<SWV_NX;x++){float x0=-16+432*x/(float)SWV_NX,x1=-16+432*(x+1)/(float)SWV_NX,y0=240*(y-1)/(float)SWV_NY,y1=240*y/(float)SWV_NY;SwvPoint a={x0,y0,swv_grid[y-1][x]},b={x1,y0,swv_grid[y-1][x+1]},c={x1,y1,swv_grid[y][x+1]},d={x0,y1,swv_grid[y][x]};SwvPoint t0[3]={a,b,c},t1[3]={a,c,d};swv_emit(t0);swv_emit(t1);}}
 if(swv_row>SWV_NY){swv_front=1-swv_front;swv_building=false;swv_ready=true;++sw_updates;}
}
static bool swv_draw(bool right){if(!sw_vector)return false;if(!swv_ready){C2D_DrawRectSolid(0,0,.01f,400,240,sw_baseColor());return true;}int f=swv_front;C2D_DrawRectSolid(0,0,.01f,400,240,swv_col[f][0]);float half=slpng_logoDepth*osGet3DSliderState()*slsocial_flatten*.25f*(right?-1:1);float collapse=1-sw_smooth(sw_socialPhase);for(int layer=0;layer<3;layer++){u32 col=swv_col[f][layer+1];float shift=half*(layer-1);for(int i=0;i<swv_count[f];i++){const SwvTri*t=&swv_tri[f][i];if(!(t->mask&(1u<<layer)))continue;if(collapse==1.f){C2D_DrawTriangle(t->p[0].x+shift,t->p[0].y,col,t->p[1].x+shift,t->p[1].y,col,t->p[2].x+shift,t->p[2].y,col,.02f+layer*.01f);continue;}float cx=(t->p[0].x+t->p[1].x+t->p[2].x)/3,cy=(t->p[0].y+t->p[1].y+t->p[2].y)/3;C2D_DrawTriangle(cx+(t->p[0].x-cx)*collapse+shift,cy+(t->p[0].y-cy)*collapse,col,cx+(t->p[1].x-cx)*collapse+shift,cy+(t->p[1].y-cy)*collapse,col,cx+(t->p[2].x-cx)*collapse+shift,cy+(t->p[2].y-cy)*collapse,col,.02f+layer*.01f);}}sw_drawBlackFade();return true;}
