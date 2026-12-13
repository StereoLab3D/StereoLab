#pragma once
/* Versioned text bundle; existing version-specific parsers remain authoritative.
 * Each section starts at its original magic token. The next marker begins with
 * '@', so optional numeric reads cannot consume the next section. */
#define SL_BIOME_PACK SL_SETTINGS_ROOT "/biomes.cfg"
static inline FILE *slbiome_open(const char *name){
 const char *packs[]={SL_BIOME_PACK,SL_BIOME_PACK ".bak"};
 char marker[96],line[128];int n=snprintf(marker,sizeof marker,"@SLSECTION %s\n",name);
 if(n<0||n>=(int)sizeof marker)return NULL;
 for(unsigned i=0;i<2;i++){
  FILE*f=fopen(packs[i],"rb");if(!f)continue;
  if(fgets(line,sizeof line,f)&&!strcmp(line,"SLBIOMEPACK1\n")){
   long section=-1;bool complete=false;bool start=true;
   while(fgets(line,sizeof line,f)){
    if(start&&!strcmp(line,marker))section=ftell(f);
    if(start&&!strcmp(line,"@SLEND\n")){complete=true;break;}
    start=strchr(line,'\n')!=NULL;
   }
   if(complete&&section>=0&&fseek(f,section,SEEK_SET)==0)return f;
  }
  fclose(f);
 }
 char path[160];n=snprintf(path,sizeof path,SL_SETTINGS_ROOT "/%s",name);return n>=0&&n<(int)sizeof path?fopen(path,"r"):NULL;
}
