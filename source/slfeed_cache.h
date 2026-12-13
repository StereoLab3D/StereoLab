/* Cache metadata is limited to verified remote JPEGs; never touches DCIM. */
#define SLFC_MAX 512
static const int slfc_limits[]={20,50,100,0};
static const char *slfc_names[]={"Last 20","Last 50","Last 100","Favorites only"};
typedef struct {char id[65],hash[65];unsigned bytes,rightBytes;bool present,favorite;} SLFCItem;
static SLFCItem slfc_items[SLFC_MAX];
static int slfc_count=0,slfc_policy=0;
static bool slfc_dirty=false;
static int slfc_find(const char *hash){for(int i=0;i<slfc_count;i++)if(!strcmp(slfc_items[i].hash,hash))return i;return -1;}
static bool slfc_favorite(const char *id){for(int i=0;i<slfc_count;i++)if(slfc_items[i].favorite&&!strcmp(slfc_items[i].id,id))return true;return false;}
static int slfc_record(const SLFPost*p,bool present){int i=slfc_find(p->sha256);SLFCItem v={0};if(i>=0){v=slfc_items[i];memmove(slfc_items+i,slfc_items+i+1,(slfc_count-i-1)*sizeof(v));slfc_count--;}else{if(slfc_count==SLFC_MAX)return -1;snprintf(v.id,sizeof(v.id),"%s",p->id);snprintf(v.hash,sizeof(v.hash),"%s",p->sha256);v.bytes=p->bytes;v.favorite=slfc_favorite(p->id);}v.present|=present;slfc_items[slfc_count]=v;slfc_dirty=true;return slfc_count++;}
static void slfc_mark(const SLFPost*p,bool on){if(slfc_find(p->sha256)<0)slfc_record(p,false);for(int i=0;i<slfc_count;i++)if(!strcmp(slfc_items[i].id,p->id))slfc_items[i].favorite=on;slfc_dirty=true;}
static bool slfc_keep(int i){if(slfc_policy==3)return slfc_items[i].favorite;int newer=0;for(int j=i+1;j<slfc_count;j++)newer+=slfc_items[j].present;return newer<slfc_limits[slfc_policy];}
static void slfc_stats(int*count,unsigned long long*bytes,int*target,unsigned long long*estimate,const SLFFeed*f){*count=0;*bytes=0;*target=0;*estimate=0;for(int i=0;i<slfc_count;i++){if(slfc_items[i].present){(*count)++;*bytes+=(unsigned long long)slfc_items[i].bytes+slfc_items[i].rightBytes;}if(slfc_policy==3&&slfc_items[i].favorite){bool newer=false;for(int j=i+1;j<slfc_count;j++)if(!strcmp(slfc_items[i].id,slfc_items[j].id)&&slfc_items[j].favorite)newer=true;if(!newer){(*target)++;*estimate+=(unsigned long long)slfc_items[i].bytes+slfc_items[i].rightBytes;}}}if(slfc_policy!=3){*target=slfc_limits[slfc_policy];unsigned long long total=0;for(int i=0;i<f->count;i++)total+=(unsigned long long)f->posts[i].bytes+f->posts[i].right_bytes;unsigned long long avg=f->count?total/f->count:*count?*bytes/ *count:100*1024;*estimate=avg* *target;}}
