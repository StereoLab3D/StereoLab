#pragma once
/* Shared settings persistence. Never delete a legacy input; only replace the
 * destination after a complete temporary file has been written and closed. */
#include <stdio.h>
#include <stdbool.h>
#include <string.h>
#include "slstorage_paths.h"
static inline bool slsettings_same(const char *a,const char *b){
 FILE *x=fopen(a,"rb"),*y=fopen(b,"rb");bool same=x&&y;
 if(same){unsigned char l[512],r[512];size_t n,m;do{n=fread(l,1,sizeof l,x);m=fread(r,1,sizeof r,y);if(n!=m||memcmp(l,r,n)||ferror(x)||ferror(y)){same=false;break;}}while(n);}
 if(x)fclose(x);
 if(y)fclose(y);
 return same;
}
static inline bool slsettings_finish(FILE *f,const char *path){
 char tmp[192],bak[192];int n=snprintf(tmp,sizeof tmp,"%s.tmp",path),m=snprintf(bak,sizeof bak,"%s.bak",path);
 if(n<0||m<0||n>=(int)sizeof tmp||m>=(int)sizeof bak){fclose(f);return false;}
 bool ok=!ferror(f);if(fclose(f)!=0)ok=false;
 if(!ok){remove(tmp);return false;}
 if(slsettings_same(path,tmp)){remove(tmp);return true;}
 /* FAT does not reliably replace an existing file with rename. Keep a
    rollback copy until the new file is in place. Do not remove a backup
    if the primary is absent (e.g. interruption during an earlier write). */
 FILE *old=fopen(path,"rb");bool moved=false;
 if(old){fclose(old);remove(bak);moved=rename(path,bak)==0;if(!moved){remove(tmp);return false;}}
 if(rename(tmp,path)==0){remove(bak);return true;}
 if(moved)rename(bak,path);
 remove(tmp);return false;
}
static inline FILE *slsettings_begin(const char *path){char tmp[192];int n=snprintf(tmp,sizeof tmp,"%s.tmp",path);return n>=0&&n<(int)sizeof tmp?fopen(tmp,"wb"):NULL;}
#define SL_SOCIAL_SCENE_PREF SL_SETTINGS_ROOT "/social_scene.cfg"
typedef struct {int dust,opacity,boost,depth,idle,autoload;} SLSScenePrefs;
static inline bool slsettings_sceneValid(const SLSScenePrefs *s){return s->dust>=0&&s->dust<=32&&s->opacity>=0&&s->opacity<=100&&s->boost>=1&&s->boost<=4&&s->depth>=1&&s->depth<=4&&s->idle>=0&&s->idle<=100&&(s->autoload==0||s->autoload==1);}
static inline int slsettings_clip(int v,int lo,int hi){return v<lo?lo:v>hi?hi:v;}
static inline SLSScenePrefs slsettings_readScene(void){
 SLSScenePrefs s={18,55,2,2,100,1};
 const char *paths[]={SL_SOCIAL_SCENE_PREF,SL_SOCIAL_SCENE_PREF ".bak"};
 for(unsigned i=0;i<2;i++){FILE*f=fopen(paths[i],"rb");if(!f)continue;SLSScenePrefs v;char tag[16];bool ok=fscanf(f,"%15s %d %d %d %d %d %d",tag,&v.dust,&v.opacity,&v.boost,&v.depth,&v.idle,&v.autoload)==7&&!strcmp(tag,"SLSCENE1")&&slsettings_sceneValid(&v);fclose(f);if(ok)return v;}
 FILE*f=fopen(SL_SETTINGS_ROOT "/social_scene.txt","r");if(f){int a,b,c,d,e=100;if(fscanf(f,"%d %d %d %d %d",&a,&b,&c,&d,&e)>=4){s.dust=slsettings_clip(a,0,32);s.opacity=slsettings_clip(b,0,100);s.boost=slsettings_clip(c,1,4);s.depth=slsettings_clip(d,1,4);s.idle=slsettings_clip(e,0,100);}fclose(f);}
 f=fopen(SL_SETTINGS_ROOT "/social_autoload.txt","r");if(f){int n;if(fscanf(f,"%d",&n)==1)s.autoload=n!=0;fclose(f);}return s;
}
static inline bool slsettings_writeScene(const SLSScenePrefs *s){if(!slsettings_sceneValid(s))return false;FILE*f=slsettings_begin(SL_SOCIAL_SCENE_PREF);if(!f)return false;fprintf(f,"SLSCENE1\n%d %d %d %d %d %d\n",s->dust,s->opacity,s->boost,s->depth,s->idle,s->autoload);return slsettings_finish(f,SL_SOCIAL_SCENE_PREF);}
