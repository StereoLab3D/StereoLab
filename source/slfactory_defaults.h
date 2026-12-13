#pragma once
#include <dirent.h>
#include "slsettings_io.h"
#define SL_FACTORY_PENDING SL_SETTINGS_ROOT "/factory-pending.cfg"
#define SL_FACTORY_DONE SL_SETTINGS_ROOT "/welcome-done.cfg"
static bool slwelcome_open=false;
static int slwelcome_page=0;
static bool slwelcome_localCache=true,slwelcome_socialCache=true;
static bool slfactory_exists(const char *p){FILE*f=fopen(p,"rb");if(!f)return false;fclose(f);return true;}
static bool slfactory_empty(const char *path){DIR*d=opendir(path);if(!d)return false;struct dirent*e;bool empty=true;while((e=readdir(d))){if(strcmp(e->d_name,".")&&strcmp(e->d_name,"..")){empty=false;break;}}closedir(d);return empty;}
static bool slfactory_mark(const char *p){FILE*f=slsettings_begin(p);if(!f)return false;fputs("1\n",f);return slsettings_finish(f,p);}
static bool slfactory_copy(const char *name){char path[192],from[192],bak[192];snprintf(path,sizeof path,SL_SETTINGS_ROOT "/%s",name);snprintf(from,sizeof from,"romfs:/factory/%s",name);snprintf(bak,sizeof bak,SL_SETTINGS_ROOT "/%s.bak",name);if(slfactory_exists(path)||slfactory_exists(bak))return true;FILE*in=fopen(from,"rb");if(!in)return false;FILE*out=slsettings_begin(path);if(!out){fclose(in);return false;}unsigned char buf[1024];size_t n;bool ok=true;while((n=fread(buf,1,sizeof buf,in))>0){if(fwrite(buf,1,n,out)!=n){ok=false;break;}}if(ferror(in))ok=false;fclose(in);if(!ok){fclose(out);char tmp[192];snprintf(tmp,sizeof tmp,SL_SETTINGS_ROOT "/%s.tmp",name);remove(tmp);return false;}return slsettings_finish(out,path);}
static void slfactory_boot(void){
 if(slfactory_exists(SL_FACTORY_DONE)){remove(SL_FACTORY_PENDING);return;}
 if(!slfactory_exists(SL_FACTORY_PENDING)){
  if(!slfactory_empty(SL_SETTINGS_ROOT)||!slfactory_empty(SL_DATA_ROOT "/social")||!slfactory_empty(SL_GALLERY_ROOT)||!slfactory_empty(SL_DATA_ROOT "/edits"))return;
  if(!slfactory_mark(SL_FACTORY_PENDING))return;
 }
 static const char*const files[]={"biomes.cfg","export.cfg","gallery_ui.bin","heart_physics_v1.cfg","preview_mode_v1.cfg","reveal_v1.cfg","scenery_settings.txt","share.cfg","splash_clip_v1.cfg","splash_transforms.txt","splash_v33_settings.txt","swirl.cfg","terrain_settings.txt","thumb_cache_mode.txt","timeformat.cfg","video_player_v1.cfg","wallpaper-ui.cfg","social_scene.cfg"};
 for(unsigned i=0;i<sizeof files/sizeof *files;i++)if(!slfactory_copy(files[i]))return;
 slwelcome_open=true;
}
