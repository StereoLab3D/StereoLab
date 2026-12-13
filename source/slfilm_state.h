#pragma once
/* One update per frame, shared by both eyes. */
static float slfm_ease(float a,float b,float dt,float speed){float v=a+(b-a)*(1-expf(-dt*speed));return fabsf(v-b)<.002f?b:v;}
static float slfm_wrap(float x,int n){if(n<=0)return 0;float v=fmodf(x,n);return v<0?v+n:v;}
static float slfm_near(float x,float target,int n){if(n<=0)return target;return x+slfm_wrap(target-x+n*.5f,n)-n*.5f;}
typedef struct {float dial,zoom,morph,readyAge;int view;bool detail;} SLFMotion;
static void slfm_motion(SLFMotion*m,bool detail,int selected,int count,bool requested,bool full,float idle,float dt){
 if(!detail){m->detail=false;m->readyAge=0;m->dial=idle;m->zoom=slfm_ease(m->zoom,1,dt,9);m->morph=slfm_ease(m->morph,0,dt,15);if(m->morph==0)m->view=-1;return;}
 if(!m->detail){m->detail=true;m->dial=slfm_wrap(idle,count);m->view=-1;m->morph=0;}
 if(!full||m->view!=selected)m->readyAge=0;else m->readyAge=fminf(.18f,m->readyAge+dt);
 /* Zoom the selected thumbnail before starting its full-photo request. */
 float targetZoom=(requested||m->morph>0)?2:1;
 m->zoom=slfm_ease(m->zoom,targetZoom,dt,8);
 if(m->view!=selected||!full)m->morph=slfm_ease(m->morph,0,dt,15);
 if(m->morph==0){m->view=selected;m->dial=slfm_ease(m->dial,slfm_near(m->dial,selected,count),dt,12);}
 if(requested&&full&&m->readyAge>=.18f&&m->zoom>=1.85f&&m->view==selected&&fabsf(slfm_near(m->dial,selected,count)-m->dial)<.035f){m->dial=slfm_near(m->dial,selected,count);m->morph=slfm_ease(m->morph,1,dt,16);}
}
static bool slfm_zoomReady(const SLFMotion*m,int selected,int count){
 return m->detail&&m->view==selected&&m->morph<=.002f&&m->zoom>=1.95f&&fabsf(slfm_near(m->dial,selected,count)-m->dial)<.035f;
}
