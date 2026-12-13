#pragma once
/* Render-thread events, no allocation or network I/O. The latest operation
   overlays the preceding ribbon. A normal completion holds for half a second; an error holds for at least three seconds after arrival. */
typedef struct {char text[80];bool active;bool error;bool arriving;unsigned long long until;float shown;} SLNotice;
static SLNotice slr_front,slr_back;
static struct {char text[80];bool running;bool error;} slr_events[8];
static unsigned slr_head,slr_count;
static unsigned long long slr_last,slr_lastBrowse;
static bool slr_browseShown=false;
static bool slr_canBrowse(unsigned long long now){return !slr_browseShown||now<slr_lastBrowse||now-slr_lastBrowse>=20000;}
static void slr_noteBrowse(unsigned long long now){slr_lastBrowse=now;slr_browseShown=true;}
/* Existing callers supply human-readable statuses. Recognize their error
 * vocabulary, and allow callers with explicit failure results to mark them. */
static unsigned char slr_lower(unsigned char c){return c>='A'&&c<='Z'?c+('a'-'A'):c;}
static bool slr_contains(const char *s,const char *part){for(;*s;s++){const char *a=s,*b=part;while(*a&&*b&&slr_lower((unsigned char)*a)==(unsigned char)*b){a++;b++;}if(!*b)return true;}return false;}
static bool slr_isError(const char *s){
 static const char *const words[]={"error","failed","failure","unavailable","could not","cannot","out of memory","no source file","no ip address","not found","invalid","timed out","timeout","interrupted","expired","network busy","denied","offline","no playable","not enough","unable to"};
 for(unsigned i=0;i<sizeof(words)/sizeof(words[0]);i++)if(slr_contains(s,words[i]))return true;
 return false;
}
static void slr_enqueue(const char *text,bool running,bool error){
 if(!text||!*text)return;
 if(slr_count==8){
  /* Prefer dropping an ordinary queued status over an unread error. */
  unsigned drop=0;while(drop<slr_count&&slr_events[(slr_head+drop)%8].error)drop++;
  if(drop==slr_count){if(!error)return;drop=0;}
  for(unsigned j=drop;j+1<slr_count;j++)slr_events[(slr_head+j)%8]=slr_events[(slr_head+j+1)%8];
  slr_count--;
 }
 unsigned i=(slr_head+slr_count++)%8;
 snprintf(slr_events[i].text,sizeof(slr_events[i].text),"%s",text);
 slr_events[i].error=error;slr_events[i].running=running&&!error;
}
static void slr_post(const char *text,bool running){if(text&&*text)slr_enqueue(text,running,slr_isError(text));}
static void slr_postError(const char *text){slr_enqueue(text,false,true);}
/* Quiet successful photo completion: retire its progress without a new banner. */
static void slr_dismiss(const char *text){if(!slr_front.error&&!strcmp(slr_front.text,text)){slr_front.active=false;slr_front.until=0;}if(!slr_back.error&&!strcmp(slr_back.text,text)){slr_back.active=false;slr_back.until=0;slr_back.shown=0;}unsigned keep=0;for(unsigned j=0;j<slr_count;j++){unsigned i=(slr_head+j)%8;if(slr_events[i].error||strcmp(slr_events[i].text,text)){unsigned out=(slr_head+keep++)%8;slr_events[out]=slr_events[i];}}slr_count=keep;}
static void slr_tick(unsigned long long now){float dt=slr_last&&now>=slr_last?fminf(.05f,(now-slr_last)*.001f):.016f;slr_last=now;
 /* Do not replace a visible error with a later progress/success event. */
 while(slr_count&&!(slr_front.error&&slr_front.until&&(slr_front.arriving||now<slr_front.until))){
  unsigned i=slr_head;slr_head=(slr_head+1)%8;slr_count--;
  if(strcmp(slr_front.text,slr_events[i].text)){
   if(slr_front.shown>.001f){slr_back=slr_front;slr_back.shown=1;slr_back.active=false;slr_back.until=now;}
   memset(&slr_front,0,sizeof(slr_front));snprintf(slr_front.text,sizeof(slr_front.text),"%s",slr_events[i].text);
  }
  slr_front.active=slr_events[i].running;slr_front.error=slr_events[i].error;slr_front.arriving=slr_front.shown<1;
  slr_front.until=slr_front.active?0:now+(slr_front.error?3000:500);
  if(slr_front.error)break;
 }
 /* Start the hold after the message is fully visible, even after a long frame. */
 if(!slr_front.active&&slr_front.shown<1&&slr_front.until&&(slr_front.error?slr_front.arriving:now<=slr_front.until))slr_front.until=now+(slr_front.error?3000:500);
 float target=slr_front.active||(slr_front.until&&now<slr_front.until)?1:0;
 float step=dt/.18f;
 slr_front.shown=target?fminf(1,slr_front.shown+step):fmaxf(0,slr_front.shown-step);
 if(slr_front.shown>=1){slr_front.arriving=false;slr_back.shown=0;}else if(!target)slr_back.shown=fmaxf(0,slr_back.shown-step);
 if(!slr_front.shown&&!target){slr_front.text[0]=0;slr_front.error=false;slr_front.until=0;}
}
