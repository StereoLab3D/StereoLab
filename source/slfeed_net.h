/* Read-only live feed. Worker owns curl/SOC and publishes results after completion. */
#include "slfeed_manifest.h"
#include "slwall67_settings.h"
#include "slcommunity_data.h"
#include "slfeed_cache.h"
static SLFFeed slf_feed;
static SLFIndex slf_index;
static int slf_current=-1,slf_page=0,slf_generation=0;
static char slf_userId[9],slf_token[65];
static bool slf_online=false;
#if defined(__3DS__) || defined(SLF_HOST_TEST)
typedef struct {char magic[4],owner[9];unsigned date[3];char reason[3][256];} SLFRewardNotes;
static SLFRewardNotes slf_rewardNotes;
#endif
static char slf_status[80]="X: Fetch online feed";
#if defined(__3DS__) && !defined(SLF_HOST_TEST)
#define SLF_NATIVE_NETWORK 1
#define SL_SOCIAL_CACHE_UI 1
#include "slsettings_io.h"
#define SLAS_NATIVE 1
#include "slnotification_state.h"
#include <curl/curl.h>
#include <mbedtls/sha256.h>
#ifndef SLF_BASE
#define SLF_BASE "https://stereolab-community-beta.arrokidd.workers.dev/"
#endif
#ifndef SLF_DIR
#define SLF_DIR "sdmc:/3ds/StereoLab/data/social"
#endif
static Thread slf_thread=NULL;
static int slf_done=0,slf_cancel=0,slf_job=0,slf_result=0;
static SLFFeed slf_pending;
static SLFIndex slf_pendingIndex;
static int slf_requestLib=-1,slf_requestPage=0;
static char slf_nick[21]="Anonymous",slf_likeId[65];static bool slf_likeWanted;
static unsigned slf_likeCount,slf_likeState;
static char slf_pendingId[9],slf_pendingToken[65];
static bool slf_profileReady=false;
static SLFPost slf_request;
static char slf_submitLibrary[65];
static SLCList slc_inbox,slc_comments,slc_pending;
static char slc_target[65],slc_kind[16],slc_writeBody[561];
static unsigned slc_requestPage;static int slc_completed=0,slc_success=0;
static char slf_submitPath[512],slf_submitTitle[129],slf_submitComment[561],slf_submitReceipt[65],slf_submitState[32];
static bool slf_submitEditedFlag,slf_submitTemp,slf_cacheFirst;
static bool slf_quietNext=false,slf_notifyJob=true;
#define SLF_PAGE_CAP (2u*1024u*1024u)
static bool slf_metaWanted=false;static bool slf_metaAttempted[SLF_LIB_MAX][20];
static bool slf_rightResult=false,slf_rightReady=false;
static C3D_Tex slf_rightTex;
static char slf_rightFile[256];
/* One compact cover/collage texture per library, at most 5 MiB in total. */
static C3D_Tex slf_libCover[SLF_LIB_MAX];static bool slf_libReady[SLF_LIB_MAX],slf_coverDiskTried[SLF_LIB_MAX];
static void slf_clearCovers(void){for(int i=0;i<SLF_LIB_MAX;i++){slf_coverDiskTried[i]=false;if(slf_libReady[i]){C3D_TexDelete(&slf_libCover[i]);slf_libReady[i]=false;}}}
static bool slf_hasCover(int i){return i>=0&&i<SLF_LIB_MAX&&slf_libReady[i];}

static char slf_error[80],slf_file[256];
static int slf_loaded=-1,slf_wanted=-1;
static C3D_Tex slf_atlasTex,slf_coverTex;static bool slf_atlasReady=false,slf_coverReady=false,slf_cacheLoaded=false;
/* Retain the two most recent inactive atlases (2 MiB maximum). Ownership
   is moved, never copied; invalidate on manifest revision change or exit. */
static struct {C3D_Tex tex;int lib,page,count;unsigned revision;bool ready;} slf_recentAtlas[2];
static void slf_dropRecentAtlases(void){for(int i=0;i<2;i++)if(slf_recentAtlas[i].ready){C3D_TexDelete(&slf_recentAtlas[i].tex);slf_recentAtlas[i].ready=false;}}
static C3D_Tex *slf_recentStrip(int lib,int *count){for(int i=0;i<2;i++)if(slf_recentAtlas[i].ready&&slf_recentAtlas[i].lib==lib&&slf_recentAtlas[i].page==0){*count=slf_recentAtlas[i].count;return &slf_recentAtlas[i].tex;}return NULL;}
static void slf_keepAtlas(void){if(!slf_atlasReady||slf_current<0||slf_page!=0)return;for(int i=0;i<2;i++)if(slf_recentAtlas[i].ready&&slf_recentAtlas[i].lib==slf_current&&slf_recentAtlas[i].page==slf_page){C3D_TexDelete(&slf_recentAtlas[i].tex);slf_recentAtlas[i].ready=false;}
 if(slf_recentAtlas[0].ready){if(slf_recentAtlas[1].ready)C3D_TexDelete(&slf_recentAtlas[1].tex);slf_recentAtlas[1]=slf_recentAtlas[0];}slf_recentAtlas[0].tex=slf_atlasTex;slf_recentAtlas[0].lib=slf_current;slf_recentAtlas[0].page=slf_page;slf_recentAtlas[0].count=slf_feed.count;slf_recentAtlas[0].revision=slf_feed.revision;slf_recentAtlas[0].ready=true;slf_atlasReady=false;}
static bool slf_takeAtlas(int lib,int page,int count){for(int i=0;i<2;i++)if(slf_recentAtlas[i].ready&&slf_recentAtlas[i].lib==lib&&slf_recentAtlas[i].page==page&&slf_recentAtlas[i].count==count&&slf_recentAtlas[i].revision==slf_feed.revision){slf_atlasTex=slf_recentAtlas[i].tex;slf_recentAtlas[i].ready=false;return true;}return false;}
static int slf_prefMode=0,slf_prefCount=10; /* 0 when viewed, 1 first, 2 all */
static bool slf_prefLoaded=false,slf_prefRun=false;
static int slf_prefLib=0,slf_prefPage=0,slf_prefDone=0,slf_prefTotal=0;
static unsigned slf_prefRevision=0;
static unsigned long long slf_prefBytes=0;
static void slf_prefLoad(void){if(slf_prefLoaded)return;slf_prefLoaded=true;FILE*f=fopen(SLF_DIR "/atlas-policy.cfg","r");if(!f)return;int m=0,n=10;if(fscanf(f,"%d %d",&m,&n)==2&&m>=0&&m<=2&&n>=1&&n<=20){slf_prefMode=m;slf_prefCount=n;}fclose(f);slf_prefRun=slf_prefMode!=0;}
static void slf_prefSave(void){FILE*f=slsettings_begin(SLF_DIR "/atlas-policy.cfg");if(f){fprintf(f,"%d %d\n",slf_prefMode,slf_prefCount);slsettings_finish(f,SLF_DIR "/atlas-policy.cfg");}}
static void slf_prefApply(int m,int n){slf_prefLoad();slf_prefMode=m;slf_prefCount=n;slf_prefSave();slf_prefRevision=0;slf_prefDone=slf_prefTotal=0;slf_prefBytes=0;slf_prefRun=m!=0;}
static int slf_atlasResult=0;static char slf_atlasFile[256];
#include "slfeed_cover_mask.h"
static C3D_Tex slf_tex;static bool slf_texReady=false;static float slf_aspect=1.333333f;
typedef struct {unsigned char *data;size_t n,cap;} SLFSink;
static size_t slf_recv(char*d,size_t s,size_t n,void*arg){SLFSink*b=arg;if(b->n>b->cap||(s&&n>(b->cap-b->n)/s))return 0;size_t len=s*n;memcpy(b->data+b->n,d,len);b->n+=len;return len;}
static int slf_progress(void*p,curl_off_t a,curl_off_t b,curl_off_t c,curl_off_t d){(void)p;(void)a;(void)b;(void)c;(void)d;return __atomic_load_n(&slf_cancel,__ATOMIC_ACQUIRE);}
#include "slupdate_client.h"
/* Stable app-scoped console digest. Do not read serial numbers or friend codes.
 * Keep this salt/domain unchanged across releases. Not hardware attestation. */
static bool slf_consoleHeader(char out[96]) {
    u64 consoleHash=0;
    if(R_FAILED(cfguInit()))return false;
    Result rc=CFGU_GenHashConsoleUnique(0x534c4231u & 0x000fffffu,&consoleHash);
    cfguExit();
    if(R_FAILED(rc)||!consoleHash)return false;
    unsigned char input[32]="StereoLab console v1";
    /* Fixed domain (24 bytes) followed by the console hash in big-endian order. */
    for(unsigned i=0;i<8;i++)input[24+i]=(unsigned char)(consoleHash>>(56-8*i));
    unsigned char digest[32];
    if(mbedtls_sha256_ret(input,sizeof(input),digest,0)!=0)return false;
    memcpy(out,"X-StereoLab-Console: ",21);
    for(unsigned i=0;i<32;i++)snprintf(out+21+2*i,3,"%02x",digest[i]);
    return true;
}
static bool slf_httpBytes(CURL*c,const char*rel,SLFSink*b,const void*post,size_t postLen,bool binary){if(__atomic_load_n(&slf_cancel,__ATOMIC_ACQUIRE))return false;const char*ca="sdmc:/config/ssl/cacert.pem";FILE*f=fopen(ca,"rb");if(!f){ca="sdmc:/3ds/StereoLabNetTest/cacert.pem";f=fopen(ca,"rb");}if(!f){snprintf(slf_error,sizeof(slf_error),"Missing cacert.pem");return false;}fclose(f);if(!c)return false;char url[256],err[CURL_ERROR_SIZE]={0};int urlLen=snprintf(url,sizeof(url),"%s%s",SLF_BASE,rel);if(urlLen<0||(size_t)urlLen>=sizeof(url)){snprintf(slf_error,sizeof(slf_error),"Request URL too long");return false;}long status=0;CURLcode r;struct curl_slist*headers=NULL;char auth[90];b->n=0;
 headers=curl_slist_append(NULL,videoHardwareNew3DS?"X-StereoLab-Device: new":"X-StereoLab-Device: old");if(!headers)return false;
 if(!strncmp(rel,"api/",4)&&(slf_pendingToken[0]||!strcmp(rel,"api/v2/register"))){
    char consoleHeader[96];
    if(!slf_consoleHeader(consoleHeader)){
        /* Read-only update discovery must survive an unavailable CFG service. */
        if(strcmp(rel,"api/v3/status")&&strcmp(rel,"api/v3/beta-access")){
            curl_slist_free_all(headers);snprintf(slf_error,sizeof(slf_error),"Console identity unavailable");return false;
        }
    }else{
        struct curl_slist*h=curl_slist_append(headers,consoleHeader);
        if(!h){curl_slist_free_all(headers);return false;}headers=h;
    }
 }
 if(slf_pendingToken[0]){snprintf(auth,sizeof(auth),"Authorization: Bearer %s",slf_pendingToken);struct curl_slist*h=curl_slist_append(headers,auth);if(!h){curl_slist_free_all(headers);return false;}headers=h;}if(post){struct curl_slist*h=curl_slist_append(headers,binary?"Content-Type: application/octet-stream":"Content-Type: application/json");if(!h){curl_slist_free_all(headers);return false;}headers=h;}
#define SF_SET(k,v) do{r=curl_easy_setopt(c,k,v);if(r!=CURLE_OK)goto end;}while(0)
 SF_SET(CURLOPT_URL,url);SF_SET(CURLOPT_ACCEPT_ENCODING,"");SF_SET(CURLOPT_HTTPHEADER,headers);if(post){SF_SET(CURLOPT_POST,1L);SF_SET(CURLOPT_POSTFIELDS,post);SF_SET(CURLOPT_POSTFIELDSIZE,(long)postLen);}else{SF_SET(CURLOPT_HTTPGET,1L);}SF_SET(CURLOPT_CAINFO,ca);SF_SET(CURLOPT_SSL_VERIFYPEER,1L);SF_SET(CURLOPT_SSL_VERIFYHOST,2L);SF_SET(CURLOPT_SSLVERSION,(long)CURL_SSLVERSION_TLSv1_2);SF_SET(CURLOPT_HTTP_VERSION,(long)CURL_HTTP_VERSION_1_1);SF_SET(CURLOPT_IPRESOLVE,(long)CURL_IPRESOLVE_V4);SF_SET(CURLOPT_FOLLOWLOCATION,0L);SF_SET(CURLOPT_PROXY,"");SF_SET(CURLOPT_NOSIGNAL,1L);SF_SET(CURLOPT_CONNECTTIMEOUT,slf_job==1&&slf_index.count?5L:12L);SF_SET(CURLOPT_TIMEOUT,slf_job==6?60L:slf_job==1&&slf_index.count?7L:25L);SF_SET(CURLOPT_USERAGENT,"StereoLab/" SL_VERSION);SF_SET(CURLOPT_ERRORBUFFER,err);SF_SET(CURLOPT_WRITEFUNCTION,slf_recv);SF_SET(CURLOPT_WRITEDATA,b);SF_SET(CURLOPT_NOPROGRESS,0L);SF_SET(CURLOPT_XFERINFOFUNCTION,slf_progress);uint64_t began=osGetTime();r=curl_easy_perform(c);curl_easy_getinfo(c,CURLINFO_RESPONSE_CODE,&status);
 if(!post&&!__atomic_load_n(&slf_cancel,__ATOMIC_ACQUIRE)&&(r==CURLE_COULDNT_CONNECT||r==CURLE_COULDNT_RESOLVE_HOST||r==CURLE_RECV_ERROR||r==CURLE_SEND_ERROR)){
  long budget=slf_job==1&&slf_index.count?7000L:25000L;
  uint64_t elapsed=osGetTime()-began;
  if(elapsed+1000u<(uint64_t)budget){long remaining=budget-(long)elapsed;b->n=0;err[0]=0;status=0;SF_SET(CURLOPT_TIMEOUT_MS,remaining);SF_SET(CURLOPT_CONNECTTIMEOUT_MS,remaining<5000?remaining:5000L);r=curl_easy_perform(c);curl_easy_getinfo(c,CURLINFO_RESPONSE_CODE,&status);}
 }
end:curl_easy_setopt(c,CURLOPT_HTTPHEADER,NULL);curl_slist_free_all(headers);curl_easy_setopt(c,CURLOPT_ERRORBUFFER,NULL);if(r!=CURLE_OK||(status!=200&&status!=201)){snprintf(slf_error,sizeof(slf_error),"HTTPS %d/%ld: %.45s",(int)r,status,err[0]?err:curl_easy_strerror(r));if(r==CURLE_OK&&b->n){SLFJson j={(const char*)b->data,(const char*)b->data+b->n,0};char key[32],msg[80];if(slfj_take(&j,'{')&&slfj_str(&j,key,sizeof(key))&&!strcmp(key,"error")&&slfj_take(&j,':')&&slfj_str(&j,msg,sizeof(msg)))snprintf(slf_error,sizeof(slf_error),"%s",msg);}return false;}return true;
#undef SF_SET
}
static bool slf_http(CURL*c,const char*rel,SLFSink*b,const char*post){return slf_httpBytes(c,rel,b,post,post?strlen(post):0,false);}
static bool slf_get(CURL*c,const char*rel,SLFSink*b){return slf_http(c,rel,b,NULL);}
static bool slf_betaAllowed(CURL *c){
    if(!slf_pendingToken[0])return false;
    unsigned char answer[8];SLFSink b={answer,0,sizeof answer};curl_easy_reset(c);
    bool ok=slf_get(c,"api/v3/beta-access",&b)&&b.n==4&&!memcmp(answer,"true",4);
    curl_easy_reset(c);return ok;
}
static bool slf_read(const char*path,SLFSink*b){FILE*f=fopen(path,"rb");if(!f)return false;b->n=fread(b->data,1,b->cap,f);bool ok=!ferror(f)&&fgetc(f)==EOF;fclose(f);return ok;}
static bool slf_write(const char*path,SLFSink*b){char tmp[270];snprintf(tmp,sizeof(tmp),"%s.tmp",path);FILE*f=fopen(tmp,"wb");if(!f)return false;bool ok=fwrite(b->data,1,b->n,f)==b->n;if(fclose(f))ok=false;if(ok){char bak[270];snprintf(bak,sizeof(bak),"%s.bak",path);remove(bak);bool moved=rename(path,bak)==0;ok=rename(tmp,path)==0;if(ok)remove(bak);else if(moved)rename(bak,path);}if(!ok)remove(tmp);return ok;}
static bool slf_jpeg_header(SLFSink*b,const SLFPost*p){
 struct jpeg_decompress_struct j={0};ShareJpegError e={0};volatile bool made=false,ok=false;j.err=jpeg_std_error(&e.pub);e.pub.error_exit=shareJpegFatal;e.pub.emit_message=shareJpegMessage;if(setjmp(e.jump))goto finish;jpeg_create_decompress(&j);made=true;jpeg_mem_src(&j,b->data,b->n);ok=jpeg_read_header(&j,TRUE)==JPEG_HEADER_OK&&j.image_width==p->width&&j.image_height==p->height&&e.warnings==0;finish:if(made)jpeg_destroy_decompress(&j);return ok;
}
static bool slf_hash(SLFSink*b,const SLFPost*p){unsigned char hash[32];char hex[65];if(b->n!=p->bytes||mbedtls_sha256_ret(b->data,b->n,hash,0))return false;for(int i=0;i<32;i++)snprintf(hex+i*2,3,"%02x",hash[i]);return !strcmp(hex,p->sha256)&&slf_jpeg_header(b,p);}
/* Metadata and file deletion on the main thread, only when the worker is idle. */
static void slf_cachePath(char *path,size_t n,const char*hash){snprintf(path,n,SLF_DIR "/%s.jpg",hash);}
/* Measure the right eye only when loading/importing/updating the cache, never in a draw call. */
static unsigned slf_cachedRightBytes(const char*hash){char path[256];struct stat st;snprintf(path,sizeof(path),SLF_DIR "/%s.right.jpg",hash);return stat(path,&st)==0&&st.st_size>0&&(unsigned long long)st.st_size<=SLF_IMAGE_MAX?(unsigned)st.st_size:0;}
static void slf_recordCached(const SLFPost*p){int i=slfc_record(p,true);if(i>=0)slfc_items[i].rightBytes=slf_cachedRightBytes(p->sha256);}
static bool slf_cacheIndexRead(const char*path){FILE*f=fopen(path,"rb");if(!f)return false;char magic[8]={0};int mode=0,n=0;bool ok=fscanf(f,"%7s %d %d",magic,&mode,&n)==3&&!strcmp(magic,"SLC1")&&mode>=0&&mode<4&&n>=0&&n<=SLFC_MAX;slfc_count=0;for(int i=0;ok&&i<n;i++){SLFCItem v={0};unsigned fav=0;ok=fscanf(f,"%64s %64s %u %u",v.id,v.hash,&v.bytes,&fav)==4&&slf_safe(v.id,false)&&strlen(v.hash)==64&&strspn(v.hash,"0123456789abcdef")==64&&v.bytes>0&&v.bytes<=SLF_IMAGE_MAX&&fav<=1&&slfc_find(v.hash)<0;if(ok){char p[256];struct stat st;slf_cachePath(p,sizeof(p),v.hash);v.present=stat(p,&st)==0&&(unsigned long long)st.st_size==v.bytes;v.favorite=fav;v.rightBytes=v.present?slf_cachedRightBytes(v.hash):0;slfc_items[slfc_count++]=v;}}fclose(f);if(ok)slfc_policy=mode;else slfc_count=0;return ok;}
static void slf_cacheLoad(void){if(slf_cacheLoaded)return;slf_cacheLoaded=true;if(!slf_cacheIndexRead(SLF_DIR "/index.txt"))slf_cacheIndexRead(SLF_DIR "/index.txt.bak");}
static void slf_cacheSave(void){if(!slfc_dirty||slf_thread)return;for(int i=0;i<slfc_count;i++)if(slfc_items[i].present&&!slfc_keep(i)){char p[256];slf_cachePath(p,sizeof(p),slfc_items[i].hash);if(remove(p)==0||errno==ENOENT){slfc_items[i].present=false;slfc_items[i].rightBytes=0;snprintf(p,sizeof(p),SLF_DIR "/%s.right.jpg",slfc_items[i].hash);remove(p);}}
 for(int i=0;i<slfc_count;){if(!slfc_items[i].present&&!slfc_items[i].favorite){memmove(slfc_items+i,slfc_items+i+1,(--slfc_count-i)*sizeof(*slfc_items));}else i++;}
 size_t cap=64+slfc_count*160;unsigned char*data=malloc(cap);if(!data)return;size_t n=snprintf((char*)data,cap,"SLC1 %d %d\n",slfc_policy,slfc_count);for(int i=0;i<slfc_count;i++){SLFCItem*v=slfc_items+i;n+=snprintf((char*)data+n,cap-n,"%s %s %u %u\n",v->id,v->hash,v->bytes,(unsigned)v->favorite);}mkdir("sdmc:/3ds/StereoLab",0777);mkdir(SLF_DIR,0777);SLFSink b={data,n,cap};if(slf_write(SLF_DIR "/index.txt",&b))slfc_dirty=false;free(data);}
static void slf_cacheImport(void){for(int i=0;i<slf_feed.count;i++){SLFPost*p=slf_feed.posts+i;if(slfc_find(p->sha256)>=0)continue;char path[256];struct stat st;slf_cachePath(path,sizeof(path),p->sha256);if(stat(path,&st)==0&&(unsigned long long)st.st_size==p->bytes)slf_recordCached(p);}}
static void slf_cacheCycle(int dir){int next=(slfc_policy+4+dir)%4;if(next!=slfc_policy){slfc_policy=next;slfc_dirty=true;}}
static void slf_markFavorite(int id,bool on){if(id>=0&&id<slf_feed.count)slfc_mark(&slf_feed.posts[id],on);}
static bool slf_isFavorite(int id){return id>=0&&id<slf_feed.count&&slfc_favorite(slf_feed.posts[id].id);}
static void slf_cacheStats(int*n,unsigned long long*bytes,int*target,unsigned long long*estimate,const SLFFeed*f){slfc_stats(n,bytes,target,estimate,f);}
static void slf_cacheTick(void){slf_cacheSave();}
/* Authentication secret belongs to this installation, never a hardware ID. */
static void slf_authLoad(void){if(slf_profileReady)return;slf_profileReady=true;char data[96];SLFSink b={(unsigned char*)data,0,sizeof(data)-1};if(!slf_read(SLF_DIR "/community_auth.txt",&b)&&!slf_read(SLF_DIR "/community_auth.txt.bak",&b))return;data[b.n]=0;char id[9]={0},token[65]={0};if(sscanf(data,"SLA1 %8s %64s",id,token)==2&&strlen(id)==8&&strspn(id,"0123456789")==8&&strlen(token)==64&&strspn(token,"0123456789abcdef")==64){memcpy(slf_userId,id,9);memcpy(slf_token,token,65);}}
static bool slf_authSave(void){char data[96];int n=snprintf(data,sizeof(data),"SLA1 %s %s\n",slf_pendingId,slf_pendingToken);SLFSink b={(unsigned char*)data,(size_t)n,sizeof(data)};return slf_write(SLF_DIR "/community_auth.txt",&b);}
static bool slf_jsonQuote(char *out,size_t cap,const char *in){size_t n=0;if(cap<3)return false;out[n++]='"';for(const unsigned char*p=(const unsigned char*)in;*p;p++){if(*p<32||*p==127)return false;if(*p=='"'||*p=='\\'){if(n+2>=cap)return false;out[n++]='\\';}if(n+1>=cap)return false;out[n++]=*p;}if(n+2>cap)return false;out[n++]='"';out[n]=0;return true;}
static bool slf_register(CURL*c,SLFSink*b){if(slf_pendingToken[0])return true;char body[64],name[44];if(!slf_jsonQuote(name,sizeof(name),slf_nick)){snprintf(slf_error,sizeof(slf_error),"Invalid nickname");return false;}snprintf(body,sizeof(body),"{\"nickname\":%s}",name);if(!slf_http(c,"api/v2/register",b,body))return false;if(!slf_parseAuth((char*)b->data,b->n,slf_pendingId,slf_pendingToken)){snprintf(slf_error,sizeof(slf_error),"Invalid registration response");return false;}if(!slf_authSave()){snprintf(slf_error,sizeof(slf_error),"Could not save account to SD");slf_pendingToken[0]=slf_pendingId[0]=0;return false;}return true;}
static bool slf_sendMpo(CURL*c,SLFSink*b){
 char title[260],comment[1124],meta[1600];if(!slf_jsonQuote(title,sizeof(title),slf_submitTitle)||!slf_jsonQuote(comment,sizeof(comment),slf_submitComment)){snprintf(slf_error,sizeof(slf_error),"Invalid title or comment");return false;}
 int n=snprintf(meta,sizeof(meta),"{\"title\":%s,\"first_comment\":%s,\"edited\":%s,\"library_id\":\"%s\"}",title,comment,slf_submitEditedFlag?"true":"false",slf_submitLibrary);if(n<=0||n>=(int)sizeof(meta))return false;
 FILE*f=fopen(slf_submitPath,"rb");if(!f){snprintf(slf_error,sizeof(slf_error),"MPO not found");return false;}long size=fseek(f,0,SEEK_END)==0?ftell(f):-1;if(size<=0||size>SLF_IMAGE_MAX){fclose(f);snprintf(slf_error,sizeof(slf_error),"MPO must be <= 2 MiB");return false;}size_t len=4+n+size;unsigned char*packet=malloc(len);if(!packet){fclose(f);return false;}packet[0]=n>>24;packet[1]=n>>16;packet[2]=n>>8;packet[3]=n;memcpy(packet+4,meta,n);rewind(f);bool ok=fread(packet+4+n,1,size,f)==(size_t)size&&fgetc(f)==EOF;fclose(f);if(ok)ok=slf_httpBytes(c,"api/v2/submit",b,packet,len,true);free(packet);if(!ok)return false;
 SLFJson j={(const char*)b->data,(const char*)b->data+b->n,0};char key[40];slf_submitReceipt[0]=slf_submitState[0]=0;
 if(slfj_take(&j,'{')){do{if(!slfj_str(&j,key,sizeof(key))||!slfj_take(&j,':'))goto invalid;if(!strcmp(key,"id")){if(!slfj_str(&j,slf_submitReceipt,sizeof(slf_submitReceipt)))goto invalid;}else if(!strcmp(key,"state")){if(!slfj_str(&j,slf_submitState,sizeof(slf_submitState)))goto invalid;}else if(!slfj_skip(&j))goto invalid;}while(slfj_take(&j,','));if(slfj_take(&j,'}')){slfj_ws(&j);if(j.p==j.end&&strlen(slf_submitReceipt)==36&&strspn(slf_submitReceipt,"0123456789abcdef-")==36&&(!strcmp(slf_submitState,"pending")||!strcmp(slf_submitState,"approved")||!strcmp(slf_submitState,"rejected")||!strcmp(slf_submitState,"already submitted")))return true;}}
 invalid:snprintf(slf_error,sizeof(slf_error),"Upload not confirmed; check Studio");return false;
}
/* Offline reward record is bound to the authenticated community ID. The
 * local file is convenience, not server authorization. */
static void slf_rewardLoad(void){slf_authLoad();wp_unlockMask=0;memset(&slf_rewardNotes,0,sizeof(slf_rewardNotes));if(!slf_userId[0])return;char data[48]={0},id[9]={0};unsigned mask=0;SLFSink b={(unsigned char*)data,0,sizeof(data)-1};if((slf_read(SLF_DIR "/rewards.txt",&b)||slf_read(SLF_DIR "/rewards.txt.bak",&b))){data[b.n]=0;if(sscanf(data,"SLR1 %8s %u",id,&mask)==2&&!strcmp(id,slf_userId)&&mask<=7)wp_unlockMask=mask;}char path[256];snprintf(path,sizeof(path),SLF_DIR "/reward-notes-%s.bin",slf_userId);SLFSink nb={(unsigned char*)&slf_rewardNotes,0,sizeof(slf_rewardNotes)};if(!slf_read(path,&nb)||nb.n!=sizeof(slf_rewardNotes)||memcmp(slf_rewardNotes.magic,"SLN1",4)||memcmp(slf_rewardNotes.owner,slf_userId,9))memset(&slf_rewardNotes,0,sizeof(slf_rewardNotes));for(int i=0;i<3;i++)slf_rewardNotes.reason[i][255]=0;}
static bool slf_rewardApply(unsigned mask){if(!slf_pendingId[0]||strcmp(slf_pendingId,slf_userId)||mask>7)return false;unsigned added=mask&~wp_unlockMask;wp_unlockMask|=mask;char data[48];int n=snprintf(data,sizeof(data),"SLR1 %s %u\n",slf_userId,wp_unlockMask);if(added&&n>0&&(size_t)n<sizeof(data)){SLFSink b={(unsigned char*)data,(size_t)n,(size_t)n};slf_write(SLF_DIR "/rewards.txt",&b);}bool changed=false;for(int i=0;i<3;i++)if(mask&(1u<<i)){if(slf_index.rewardReason[i][0]&&(strcmp(slf_rewardNotes.reason[i],slf_index.rewardReason[i])||slf_rewardNotes.date[i]!=slf_index.rewardDate[i])){snprintf(slf_rewardNotes.reason[i],sizeof(slf_rewardNotes.reason[i]),"%s",slf_index.rewardReason[i]);slf_rewardNotes.date[i]=slf_index.rewardDate[i];changed=true;}}if(changed){memcpy(slf_rewardNotes.magic,"SLN1",4);memcpy(slf_rewardNotes.owner,slf_userId,9);char path[256];snprintf(path,sizeof(path),SLF_DIR "/reward-notes-%s.bin",slf_userId);SLFSink b={(unsigned char*)&slf_rewardNotes,sizeof(slf_rewardNotes),sizeof(slf_rewardNotes)};slf_write(path,&b);}return added!=0;}
static void slf_loadRight(CURL*c){if(!slf_request.right_hash[0])return;SLFPost p=slf_request;p.bytes=p.right_bytes;memcpy(p.sha256,p.right_hash,65);snprintf(p.image,sizeof(p.image),"images/%s.jpg",p.sha256);snprintf(slf_rightFile,sizeof(slf_rightFile),SLF_DIR "/%s.right.jpg",slf_request.sha256);SLFSink b={malloc(p.bytes),0,p.bytes};if(!b.data)return;slf_rightResult=(slf_read(slf_rightFile,&b)&&slf_hash(&b,&p))||(c&&slf_get(c,p.image,&b)&&slf_hash(&b,&p)&&slf_write(slf_rightFile,&b));free(b.data);}
static bool slf_cachedCoverPage(SLFSink*b){const SLFLibrary*l=&slf_index.libs[slf_requestLib];char file[256];snprintf(file,sizeof(file),SLF_DIR "/page-%s-%d.json",l->id,slf_requestPage);if(!slf_read(file,b)||!slf_parse((char*)b->data,b->n,&slf_pending)||slf_pending.revision!=slf_index.revision||!slf_pending.hasAtlas)return false;int expected=(int)l->count-slf_requestPage*20;if(expected>20)expected=20;if(slf_pending.count!=expected)return false;SLFPost*a=&slf_pending.atlas;snprintf(slf_atlasFile,sizeof(slf_atlasFile),SLF_DIR "/atlas-%s-%d.jpg",l->id,slf_requestPage);SLFSink atlas={malloc(a->bytes),0,a->bytes};if(!atlas.data)return false;bool ok=slf_read(slf_atlasFile,&atlas)&&slf_hash(&atlas,a);free(atlas.data);if(ok){slf_atlasResult=1;slf_result=2;}return ok;}
#include "slfeed_decode.h"
#include "slalbum_sort.h"
static void slf_worker(void*arg){(void)arg;slf_result=0;slf_atlasResult=0;slf_rightResult=false;slf_error[0]=0;if(slf_job==11||slf_job==12)slu_notice[0]=0;mkdir("sdmc:/3ds/StereoLab",0777);mkdir(SLF_DIR,0777);SLFSink b={0};b.cap=slf_job==2?slf_request.bytes:(slf_job==3||slf_job==10||slf_job==13||slf_job==16?SLF_PAGE_CAP:65536);b.data=malloc(b.cap);if(!b.data){snprintf(slf_error,sizeof(slf_error),"Out of memory");goto done;}if(slf_job==2){slf_cachePath(slf_file,sizeof(slf_file),slf_request.sha256);if(slf_read(slf_file,&b)&&slf_hash(&b,&slf_request)){slf_result=1;slf_loadRight(NULL);if(!slf_request.right_hash[0]||slf_rightResult)goto done;}b.n=0;}
 if(slf_job==15){slf_result=slas_compose(slas_active,slf_requestPage);goto done;}
 if((slf_job==16||(slf_job==3&&slf_cacheFirst))&&slf_cachedCoverPage(&b))goto done;
 void*buf=memalign(0x1000,0x100000);bool soc=false,global=false;CURL*c=NULL;if(buf&&R_SUCCEEDED(socInit(buf,0x100000))){soc=true;if(curl_global_init(CURL_GLOBAL_DEFAULT)==CURLE_OK){global=true;c=curl_easy_init();}}else snprintf(slf_error,sizeof(slf_error),"Network unavailable");
 if(slf_job==11||slf_job==12){slu_notice[0]=0;if(c)slf_result=slf_job==11?slu_check(c):slu_stage(c);else snprintf(slu_notice,sizeof(slu_notice),"Network unavailable");}
 else if(slf_job==13){slf_result=slas_scan(c,&b);}
 else if(slf_job==14){slf_result=slas_download(c);}
 else if(slf_job==1){if(c&&slf_get(c,"api/v3/status",&b)&&slf_parseIndex((char*)b.data,b.n,&slf_pendingIndex)){if(slf_write(SLF_DIR "/community_index.json",&b)){char stamp[96];int n=snprintf(stamp,sizeof(stamp),"SLST1 %llu %s\n",(unsigned long long)osGetTime(),slf_pendingId[0]?slf_pendingId:"anonymous");if(n>0&&(size_t)n<sizeof(stamp)){SLFSink sb={(unsigned char*)stamp,(size_t)n,(size_t)n};slf_write(SLF_DIR "/status_check.txt",&sb);}}slf_result=1;}else if((slf_read(SLF_DIR "/community_index.json",&b)&&slf_parseIndex((char*)b.data,b.n,&slf_pendingIndex))||(slf_read(SLF_DIR "/community_index.json.bak",&b)&&slf_parseIndex((char*)b.data,b.n,&slf_pendingIndex)))slf_result=2;}
 else if(slf_job==3||slf_job==10||slf_job==16){char rel[230],file[256];const SLFLibrary*l=&slf_index.libs[slf_requestLib];snprintf(rel,sizeof(rel),"api/v2/page?library=%s&page=%d&revision=%u&community=1",l->id,slf_requestPage,slf_index.revision);snprintf(file,sizeof(file),SLF_DIR "/page-%s-%d.json",l->id,slf_requestPage);
  int expected=(int)l->count-slf_requestPage*20;if(expected>20)expected=20;
  if(c&&slf_get(c,rel,&b)&&slf_parse((char*)b.data,b.n,&slf_pending)&&slf_pending.revision==slf_index.revision&&slf_pending.count==expected&&slf_pending.hasAtlas){slf_write(file,&b);slf_result=1;}
  else if(slf_read(file,&b)&&slf_parse((char*)b.data,b.n,&slf_pending)&&slf_pending.revision==slf_index.revision&&slf_pending.count==expected&&slf_pending.hasAtlas)slf_result=2;
  if(slf_result&&(slf_job==3||slf_job==16)){SLFPost*a=&slf_pending.atlas;free(b.data);b.cap=a->bytes;b.n=0;b.data=malloc(b.cap);snprintf(slf_atlasFile,sizeof(slf_atlasFile),SLF_DIR "/atlas-%s-%d.jpg",l->id,slf_requestPage);if(b.data){if(slf_read(slf_atlasFile,&b)&&slf_hash(&b,a))slf_atlasResult=1;else if(c&&slf_get(c,a->image,&b)&&slf_hash(&b,a)&&slf_write(slf_atlasFile,&b))slf_atlasResult=1;}}
 }else if(slf_job==2&&!slf_result&&c&&slf_get(c,slf_request.image,&b)){if(slf_hash(&b,&slf_request)&&slf_write(slf_file,&b))slf_result=1;else snprintf(slf_error,sizeof(slf_error),"Image hash or cache write failed");}
 else if(slf_job==4&&c){bool had=slf_pendingToken[0]!=0;if(slf_register(c,&b)){char body[64],name[44];if(slf_jsonQuote(name,sizeof(name),slf_nick)){snprintf(body,sizeof(body),"{\"nickname\":%s}",name);if(!had||slf_http(c,"api/v2/nickname",&b,body))slf_result=1;}else snprintf(slf_error,sizeof(slf_error),"Invalid nickname");}}
 else if(slf_job==5&&c&&slf_register(c,&b)){char body[128];snprintf(body,sizeof(body),"{\"post_id\":\"%s\",\"liked\":%s}",slf_likeId,slf_likeWanted?"true":"false");if(slf_http(c,"api/v2/like",&b,body)&&slf_parseLike((char*)b.data,b.n,slf_likeId,&slf_likeCount,&slf_likeState))slf_result=1;}
 else if(slf_job==6&&c&&slf_register(c,&b)){if(slf_sendMpo(c,&b))slf_result=1;}
 else if(slf_job==7&&c&&slf_register(c,&b)){if(slf_get(c,"api/v2/inbox",&b)&&slc_parse((char*)b.data,b.n,&slc_pending,true)){char file[256];snprintf(file,sizeof(file),SLF_DIR "/inbox-%s.json",slf_pendingId);slf_write(file,&b);slf_result=1;}}
 else if(slf_job==8&&c){char rel[180];snprintf(rel,sizeof(rel),"api/v2/comments?kind=%s&id=%s&page=%u",slc_kind,slc_target,slc_requestPage);if(slf_get(c,rel,&b)&&slc_parse((char*)b.data,b.n,&slc_pending,false))slf_result=1;}
 else if(slf_job==9&&c&&slf_register(c,&b)){char text[1124],body[1400];if(slf_jsonQuote(text,sizeof(text),slc_writeBody)){snprintf(body,sizeof(body),"{\"kind\":\"%s\",\"id\":\"%s\",\"body\":%s}",slc_kind,slc_target,text);if(slf_http(c,"api/v2/comments",&b,body))slf_result=1;}}
 if(slf_job==2&&slf_result&&!slf_rightResult)slf_loadRight(c);
 if(c)curl_easy_cleanup(c);
 if(global)curl_global_cleanup();
 if(soc)socExit();
 free(buf);
done: free(b.data);b.data=NULL; /* release compressed network buffer before JPEG decode */
 if(slf_job==14&&slf_result&&!slas_cancelled())slf_result=slas_compose(slas_plan,0);
 if(slf_job==2&&slf_result&&!__atomic_load_n(&slf_cancel,__ATOMIC_ACQUIRE)){slf_decodeLeft=slf_decodePreview(slf_file,&slf_decodeAspect);if(slf_decodeLeft&&slf_rightResult)slf_decodeRight=slf_decodePreview(slf_rightFile,NULL);}
 if(slf_job==6&&slf_submitTemp)remove(slf_submitPath);
 free(b.data);__atomic_store_n(&slf_done,1,__ATOMIC_RELEASE);}
static bool slf_start(int job){if(slf_thread)return false;slf_authLoad();memcpy(slf_pendingId,slf_userId,9);memcpy(slf_pendingToken,slf_token,65);slf_job=job;if(job==12)slu_phase(SLU_PHASE_PREPARE,0);slf_notifyJob=!slf_quietNext;__atomic_store_n(&slf_done,0,__ATOMIC_RELEASE);__atomic_store_n(&slf_cancel,0,__ATOMIC_RELEASE);slf_thread=threadCreate(slf_worker,NULL,64*1024,0x30,-1,false);if(!slf_thread){snprintf(slf_status,sizeof(slf_status),"Could not start network worker");slr_post(slf_status,false);return false;}snprintf(slf_status,sizeof(slf_status),"%s",job==1?(slf_index.count?"Checking for updates...":"Fetching libraries..."):job==3?"Loading atlas...":job==4?"Saving nickname...":job==5?"Sending like...":job==6?"Submitting MPO...":job==7?"Refreshing inbox...":job==8?"Loading comments...":job==9?"Sending comment...":job==10?"Synchronizing comments and likes...":job==11?"Checking software version...":job==12?"Downloading signed update...":job==13?"Checking album atlases...":job==14?"Downloading album atlases...":job==15?"Building sorted page...":job==16?"Caching gallery atlas...":"Loading photo...");if(slf_notifyJob)slr_post(slf_status,true);return true;}
/* Start at most one SD-only prefetch when the UI is idle. The renderer
 * never acquires these JPEGs as textures. Existing validated files are reused. */
static void slf_prefTick(void){slf_prefLoad();if(slf_thread||!slf_index.count||!slf_prefMode)return;
 if(!slf_prefRun&&slf_prefRevision==slf_index.revision)return;
 if(slf_prefRevision!=slf_index.revision)slf_prefRun=true;
 int n=slf_index.count<slf_prefCount?slf_index.count:slf_prefCount;
 if(slf_prefRevision!=slf_index.revision||!slf_prefTotal){slf_prefRevision=slf_index.revision;slf_prefLib=slf_prefPage=slf_prefDone=slf_prefTotal=0;slf_prefBytes=0;for(int i=0;i<n;i++)slf_prefTotal+=slf_prefMode==1?1:(int)slf_index.libs[i].pages;}
 if(slf_prefLib>=n){slf_prefRun=false;return;}
 slf_requestLib=slf_prefLib;slf_requestPage=slf_prefPage;slf_quietNext=true;bool ok=slf_start(16);slf_quietNext=false;if(!ok)slf_prefRun=false;
}
/* Update result is published only after joining the worker. */
static unsigned slu_uiSerial;
static int slu_uiJob;
static bool slu_uiOK,slu_uiAvailable;
static SLUManifest slu_uiManifest;
static uint32_t slu_uiPatchHint;
static char slu_uiNotice[80];
static bool slf_updateBusy(void){return slf_thread&&(slf_job==11||slf_job==12);}
static void slf_updateCancel(void){if(slf_updateBusy())__atomic_store_n(&slf_cancel,1,__ATOMIC_RELEASE);}
static void slf_updateShortcut(void){if(slf_thread){slr_post("Network busy",false);return;}if(!slu_configured()){slr_post("Updater not configured",false);return;}slf_start(slu_available?12:11);}
static bool slf_submitEdited(const char*path,const char*title,const char*comment,const char*nick,bool edited,bool temp){if(slf_thread)return false;if(slf_current<0||slf_current>=slf_index.count)return false;snprintf(slf_submitLibrary,sizeof(slf_submitLibrary),"%s",slf_index.libs[slf_current].id);slf_submitEditedFlag=edited;slf_submitTemp=temp;snprintf(slf_submitPath,sizeof(slf_submitPath),"%s",path);snprintf(slf_submitTitle,sizeof(slf_submitTitle),"%s",title);snprintf(slf_submitComment,sizeof(slf_submitComment),"%s",comment);snprintf(slf_nick,sizeof(slf_nick),"%.16s",nick);return slf_start(6);}
static bool slf_syncCommunity(void){if(slas_active||slf_thread||!slf_metaWanted||slf_current<0||slf_page<0||slf_page>=20)return false;slf_metaWanted=false;slf_metaAttempted[slf_current][slf_page]=true;slf_requestLib=slf_current;slf_requestPage=slf_page;slf_quietNext=true;bool started=slf_start(10);slf_quietNext=false;return started;}
static bool slc_cachedComments(const char*id,SLCList*out){if(slas_active||slf_current<0||slf_current>=slf_index.count)return false;char file[256];snprintf(file,sizeof(file),SLF_DIR "/page-%s-%d.json",slf_index.libs[slf_current].id,slf_page);SLFSink b={malloc(SLF_PAGE_CAP),0,SLF_PAGE_CAP};if(!b.data)return false;bool ok=slf_read(file,&b)&&slc_batch((char*)b.data,b.n,id,slf_userId,out);free(b.data);return ok;}
static bool slc_fetchInbox(const char*nick){if(slf_thread)return false;snprintf(slf_nick,sizeof(slf_nick),"%.16s",nick);return slf_start(7);}
static bool slc_fetchComments(const char*kind,const char*id,unsigned page){if(slf_thread||!slf_safe(id,false))return false;snprintf(slc_kind,sizeof(slc_kind),"%s",kind);snprintf(slc_target,sizeof(slc_target),"%s",id);slc_requestPage=page;return slf_start(8);}
static bool slc_sendComment(const char*kind,const char*id,const char*body,const char*nick){if(slf_thread||!slf_safe(id,false)||!body[0]||strlen(body)>560)return false;snprintf(slc_kind,sizeof(slc_kind),"%s",kind);snprintf(slc_target,sizeof(slc_target),"%s",id);snprintf(slc_writeBody,sizeof(slc_writeBody),"%s",body);snprintf(slf_nick,sizeof(slf_nick),"%.16s",nick);return slf_start(9);}
static bool slf_manifestBusy(void){return slf_thread&&(slf_job==1||slf_job==3);}
static bool slf_busy(void){return slf_thread!=NULL;}
static uint64_t slf_lastUpdateCheck=0;
static unsigned slf_notifiedPolicy=0;
static bool slf_statusStampLoaded=false;
static void slf_loadStatusStamp(void){if(slf_statusStampLoaded)return;slf_statusStampLoaded=true;slf_authLoad();char data[96]={0},id[16]={0};SLFSink b={(unsigned char*)data,0,sizeof(data)-1};unsigned long long t=0;if(!slf_read(SLF_DIR "/status_check.txt",&b))return;data[b.n]=0;if(sscanf(data,"SLST1 %llu %15s",&t,id)==2&&!strcmp(id,slf_userId[0]?slf_userId:"anonymous")&&t<=osGetTime())slf_lastUpdateCheck=t;}

static bool slf_canCheckUpdate(uint64_t now){return !slf_lastUpdateCheck || now<slf_lastUpdateCheck || now-slf_lastUpdateCheck>=600000ULL;}
static void slf_refreshMode(bool force){slf_cacheLoad();if(slf_thread)return;if(!slf_index.count){SLFSink b={malloc(65536),0,65536};if(b.data){SLFIndex cached;if((slf_read(SLF_DIR "/community_index.json",&b)&&slf_parseIndex((char*)b.data,b.n,&cached))||(slf_read(SLF_DIR "/community_index.json.bak",&b)&&slf_parseIndex((char*)b.data,b.n,&cached))){slf_index=cached;slf_online=true;}free(b.data);}}if(slf_index.revision||slf_index.policy_revision)slf_loadStatusStamp();if(!force&&slf_index.count&&osGetWifiStrength()==0){snprintf(slf_status,sizeof(slf_status),"Cached libraries (offline)");return;}uint64_t now=osGetTime();if(!slf_canCheckUpdate(now)){snprintf(slf_status,sizeof(slf_status),"Update check on cooldown");return;}if(slf_start(1)){slf_lastUpdateCheck=now;memset(slf_metaAttempted,0,sizeof(slf_metaAttempted));}}
static void slf_refresh(void){slf_refreshMode(true);}
static void slf_refreshEntry(void){slf_refreshMode(false);}
static bool slas_begin(int lib,int mode){if(slf_thread||lib<0||lib>=slf_index.count||mode<0||mode>3)return false;free(slas_plan);slas_plan=calloc(1,sizeof(*slas_plan));if(!slas_plan)return false;slas_plan->lib=lib;slas_plan->mode=mode;slas_plan->pages=slf_index.libs[lib].pages;if(slas_plan->pages<1||slas_plan->pages>20){free(slas_plan);slas_plan=NULL;return false;}slas_plan->revision=slf_index.revision;slas_progressSet(0);if(!slf_start(13)){free(slas_plan);slas_plan=NULL;return false;}return true;}
static bool slas_confirm(void){if(!slas_plan||slf_thread)return false;slas_progressSet(0);return slf_start(14);}
static void slas_discard(void){if(slf_thread&&(slf_job>=13&&slf_job<=15)){__atomic_store_n(&slf_cancel,1,__ATOMIC_RELEASE);return;}free(slas_plan);slas_plan=NULL;}
static bool slas_page(int page){if(!slas_active||slf_thread||page<0||page>=slas_active->pages||page==slf_page)return false;slf_requestPage=page;return slf_start(15);}
static bool slf_openPageMode(int lib,int page,bool cacheFirst){if(slf_thread||lib<0||lib>=slf_index.count||page<0||(unsigned)page>=slf_index.libs[lib].pages)return false;if(lib==slf_current&&page==slf_page&&slf_atlasReady)return true;slf_requestLib=lib;slf_requestPage=page;slf_cacheFirst=cacheFirst;return slf_start(3);}
static bool slf_openPage(int lib,int page){if(slas_active&&lib==slas_active->lib)return slas_page(page);return slf_openPageMode(lib,page,true);}
static bool slf_openCachedPage(int lib,int page){return slf_openPageMode(lib,page,true);}
static bool slf_openBrowsePage(int lib,int page,unsigned long long now){bool quiet=!slr_canBrowse(now);slf_quietNext=quiet;bool started=slf_openPageMode(lib,page,true);slf_quietNext=false;if(started&&!quiet&&slf_thread&&slf_job==3)slr_noteBrowse(now);return started;}
static void slf_select(int id){slf_wanted=id;if(id<0||id>=slf_feed.count)return;if(slf_thread){if((slf_job==10||slf_job==16)&&slf_loaded!=id){slf_metaWanted=true;__atomic_store_n(&slf_cancel,1,__ATOMIC_RELEASE);}return;}if(id==slf_loaded&&(!slf_feed.posts[id].right_hash[0]||slf_rightReady)){int i=slfc_find(slf_feed.posts[id].sha256);if(i>=0&&slfc_items[i].present){slfc_record(&slf_feed.posts[id],true);return;}if(!slfc_favorite(slf_feed.posts[id].id))return;}slf_request=slf_feed.posts[id];slf_start(2);}
static void slf_setNick(const char*nick){if(slf_thread)return;snprintf(slf_nick,sizeof(slf_nick),"%.16s",nick);slf_start(4);}
static bool slf_like(int id,const char*nick){if(slf_thread||id<0||id>=slf_feed.count)return false;snprintf(slf_nick,sizeof(slf_nick),"%.16s",nick);snprintf(slf_likeId,sizeof(slf_likeId),"%s",slf_feed.posts[id].id);slf_likeWanted=!slf_feed.posts[id].liked;return slf_start(5);}
static int slf_featuredId(int rank){int ids[SLF_MAX];for(int i=0;i<slf_feed.count;i++){int j=i;while(j>0&&slf_feed.posts[ids[j-1]].likes<slf_feed.posts[i].likes){ids[j]=ids[j-1];j--;}ids[j]=i;}return slf_feed.count?ids[rank%slf_feed.count]:0;}
static void slf_atlasUV(int id,float*u,float*v,float*uw,float*vh){*u=((id%4)*128+2)/512.f;*v=((id/4)*96+2)/512.f;*uw=124/512.f;*vh=92/512.f;}
static unsigned slf_tileOffset(unsigned x,unsigned y,unsigned w){unsigned m=0;for(unsigned b=0;b<3;b++)m|=((x>>b)&1)<<(b*2),m|=((y>>b)&1)<<(b*2+1);return (((y/8)*(w/8)+(x/8))*64+m)*4;}
/* Decode into the final tiled texture, avoiding a duplicate 1 MiB allocation. */
static char slf_atlasFailure[80];
static bool slf_loadAtlas(const char*path){
 FILE*f=fopen(path,"rb");
 if(!f){snprintf(slf_atlasFailure,sizeof(slf_atlasFailure),"Atlas file open failed");return false;}
 struct jpeg_decompress_struct j={0};ShareJpegError e={0};
 volatile bool made=false,ok=false,allocated=false;
 const char *volatile stage="Atlas JPEG header failed";
 j.err=jpeg_std_error(&e.pub);e.pub.error_exit=shareJpegFatal;e.pub.emit_message=shareJpegMessage;
 if(setjmp(e.jump))goto done;
 jpeg_create_decompress(&j);made=true;jpeg_stdio_src(&j,f);
 if(jpeg_read_header(&j,TRUE)!=JPEG_HEADER_OK||j.image_width!=512||j.image_height!=512)goto done;
 stage="Atlas texture allocation failed";
 if(!C3D_TexInit(&slf_atlasTex,512,512,GPU_RGBA8))goto done;
 allocated=true;unsigned char *gpu=slf_atlasTex.data;
 stage="Atlas JPEG decode failed";
 j.out_color_space=JCS_RGB;
 if(!jpeg_start_decompress(&j)||j.output_components!=3)goto done;
 unsigned char row[512*3];
 while(j.output_scanline<512){unsigned y=j.output_scanline;JSAMPROW ptr=row;if(jpeg_read_scanlines(&j,&ptr,1)!=1)goto done;for(unsigned x=0;x<512;x++){unsigned char*d=gpu+slf_tileOffset(x,y,512);d[0]=255;d[1]=row[x*3+2];d[2]=row[x*3+1];d[3]=row[x*3];}}
 if(!jpeg_finish_decompress(&j)||e.warnings)goto done;
 C3D_TexFlush(&slf_atlasTex);C3D_TexSetFilter(&slf_atlasTex,GPU_LINEAR,GPU_LINEAR);ok=true;
 done:
 if(made)jpeg_destroy_decompress(&j);
 fclose(f);
 if(!ok){if(allocated)C3D_TexDelete(&slf_atlasTex);snprintf(slf_atlasFailure,sizeof(slf_atlasFailure),"%s",stage);}else slf_atlasFailure[0]=0;
 return ok;
}
static void slf_makeCover(void){if(slf_coverReady){C3D_TexDelete(&slf_coverTex);slf_coverReady=false;}if(!slf_atlasReady&&!slf_texReady)return;unsigned char*g=linearAlloc(128*128*4);if(!g)return;memset(g,0,128*128*4);const unsigned char*src=slf_atlasReady?slf_atlasTex.data:slf_tex.data;if(!src){linearFree(g);return;}
 for(int y=0;y<65;y++)for(int x=0;x<88;x++){float u=(x+.5f)/88.f,v=(y+.5f)/65.f;if(slf_atlasReady&&slf_feed.count>1){int row=y>=32,col=x>=44;float a,b,c,d;slf_atlasUV(slf_featuredId(row*2+col),&a,&b,&c,&d);u=a+c*(x-col*44+.5f)/44.f;v=b+d*(y-row*32+.5f)/(row?33.f:32.f);}else if(slf_atlasReady){float a,b,c,d;slf_atlasUV(0,&a,&b,&c,&d);u=a+c*u;v=b+d*v;}else{float a=88.f/65.f;u=.5f+(u-.5f)*fminf(1,a/slf_aspect);v=.5f+(v-.5f)*fminf(1,slf_aspect/a);}unsigned sw=slf_atlasReady?512:PREVIEW_W,sh=slf_atlasReady?512:PREVIEW_H;unsigned sx=fminf(sw-1,u*sw),sy=fminf(sh-1,v*sh);unsigned dst=slf_tileOffset(x,y,128);memcpy(g+dst,src+slf_tileOffset(sx,sy,sw),4);g[dst]=slf_coverMask[y*88+x];}
 if(C3D_TexInit(&slf_coverTex,128,128,GPU_RGBA8)){C3D_TexUpload(&slf_coverTex,g);C3D_TexSetFilter(&slf_coverTex,GPU_NEAREST,GPU_NEAREST);slf_coverReady=true;}linearFree(g);}
#define SLF_COVER_BYTES (256u*256u*4u)
static void slf_coverPath(int lib,char path[256]){snprintf(path,256,SLF_DIR "/cover-%s.bin",slf_index.libs[lib].id);}
static bool slf_restoreCover(int lib){if(lib<0||lib>=slf_index.count||lib>=SLF_LIB_MAX)return false;if(slf_libReady[lib])return true;if(slf_coverDiskTried[lib])return false;slf_coverDiskTried[lib]=true;unsigned char*g=linearAlloc(SLF_COVER_BYTES+8);if(!g)return false;char path[256];slf_coverPath(lib,path);SLFSink b={g,0,SLF_COVER_BYTES+8};unsigned revision=0;bool ok=slf_read(path,&b)&&b.n==SLF_COVER_BYTES+8&&!memcmp(g,"SLC2",4);if(ok){memcpy(&revision,g+4,4);ok=revision==slf_index.revision;}if(ok&&C3D_TexInit(&slf_libCover[lib],256,256,GPU_RGBA8)){C3D_TexUpload(&slf_libCover[lib],g+8);C3D_TexSetFilter(&slf_libCover[lib],GPU_LINEAR,GPU_LINEAR);slf_libReady[lib]=true;}linearFree(g);return slf_libReady[lib];}
static void slf_diskCover(int lib,const unsigned char*g){if(lib<0||lib>=slf_index.count||!slf_index.revision)return;unsigned char*record=malloc(SLF_COVER_BYTES+8);if(!record)return;memcpy(record,"SLC2",4);memcpy(record+4,&slf_index.revision,4);memcpy(record+8,g,SLF_COVER_BYTES);char path[256];slf_coverPath(lib,path);SLFSink b={record,SLF_COVER_BYTES+8,SLF_COVER_BYTES+8};slf_write(path,&b);free(record);}
static void slf_saveLibraryCover(int lib){if(lib<0||lib>=SLF_LIB_MAX||!slf_atlasReady||!slf_coverReady||!slf_feed.count)return;unsigned char*g=linearAlloc(256*256*4);if(!g)return;memset(g,0,256*256*4);unsigned char*src=slf_atlasTex.data,*mask=slf_coverTex.data;
 for(int y=0;y<184;y++)for(int x=0;x<248;x++){int rank=(y/92)*2+x/124,id=rank%slf_feed.count,sx,sy;if(slf_feed.count==1){sx=2+x*124/248;sy=2+y*92/184;}else{sx=(id%4)*128+2+x%124;sy=(id/4)*96+2+y%92;}memcpy(g+slf_tileOffset(x,y,256),src+slf_tileOffset(sx,sy,512),4);}
 for(int y=0;y<65;y++)for(int x=0;x<88;x++)memcpy(g+slf_tileOffset(x,y+188,256),mask+slf_tileOffset(x,y,128),4);
 if(!slf_libReady[lib])slf_libReady[lib]=C3D_TexInit(&slf_libCover[lib],256,256,GPU_RGBA8);
 if(slf_libReady[lib]){C3D_TexUpload(&slf_libCover[lib],g);C3D_TexSetFilter(&slf_libCover[lib],GPU_LINEAR,GPU_LINEAR);slf_diskCover(lib,g);}linearFree(g);}
static void slf_clearPage(void){if(slf_rightReady)C3D_TexDelete(&slf_rightTex);slf_rightReady=false;if(slf_texReady)C3D_TexDelete(&slf_tex);if(slf_atlasReady)C3D_TexDelete(&slf_atlasTex);if(slf_coverReady)C3D_TexDelete(&slf_coverTex);slf_texReady=slf_atlasReady=slf_coverReady=false;slf_loaded=slf_wanted=-1;}
static void slas_exit(void){free(slas_active);slas_active=NULL;slas_discard();slf_clearPage();slf_current=-1;}
static bool slas_publish(void){C3D_Tex tex;if(!slas_pixels)return false;if(!C3D_TexInit(&tex,512,512,GPU_RGBA8)){slf_dropRecentAtlases();if(!C3D_TexInit(&tex,512,512,GPU_RGBA8))return false;}memcpy(tex.data,slas_pixels,512*512*4);C3D_TexFlush(&tex);C3D_TexSetFilter(&tex,GPU_LINEAR,GPU_LINEAR);slf_clearPage();slf_atlasTex=tex;slf_atlasReady=true;slf_feed=slf_pending;if(slf_job==14){free(slas_active);slas_active=slas_plan;slas_plan=NULL;slf_page=0;}else slf_page=slf_requestPage;slf_current=slas_active->lib;slf_generation++;slf_cacheImport();slf_metaWanted=false;return true;}
static void slf_poll(bool detail){if(!slf_thread||!__atomic_load_n(&slf_done,__ATOMIC_ACQUIRE))return;threadJoin(slf_thread,U64_MAX);threadFree(slf_thread);slf_thread=NULL;
 if(slf_job==16){if(slf_result&&slf_atlasResult&&!__atomic_load_n(&slf_cancel,__ATOMIC_ACQUIRE)){slf_prefBytes+=slf_pending.atlas.bytes;slf_prefDone++;slf_prefPage++;if(slf_prefMode==1||slf_prefPage>=(int)slf_index.libs[slf_prefLib].pages){slf_prefLib++;slf_prefPage=0;}}else if(!__atomic_load_n(&slf_cancel,__ATOMIC_ACQUIRE)){slf_prefRun=false;slr_postError("Atlas cache stopped; Apply to retry");}return;}
 if(slf_job>=13&&slf_job<=15){slas_lastJob=slf_job;slas_ok=slf_result&&!slas_cancelled();if(slas_ok&&slf_job!=13)slas_ok=slas_publish();free(slas_pixels);slas_pixels=NULL;if(!slas_ok){free(slas_plan);slas_plan=NULL;}slas_serial++;slr_dismiss(slf_status);if(!slas_ok)slr_postError("Album sort cancelled or failed");else if(slf_job!=13)slr_post("Sorted album ready",false);return;}
 if(slf_job==11||slf_job==12){
  bool cancelled=__atomic_load_n(&slf_cancel,__ATOMIC_ACQUIRE)!=0;
  snprintf(slu_uiNotice,sizeof(slu_uiNotice),"%s",cancelled?"Update cancelled":slu_notice[0]?slu_notice:"Update operation failed");
  slu_uiJob=slf_job;slu_uiOK=slf_result&&!cancelled;slu_uiAvailable=slu_available;
  if(slu_available){slu_uiManifest=slu_candidate;slu_uiPatchHint=slu_patchHint;}
  slu_uiSerial++;
  if(slf_notifyJob){slr_dismiss(slf_status);if(slu_uiOK||cancelled)slr_post(slu_uiNotice,false);else slr_postError(slu_uiNotice);}
  return;
 }
 if(slf_pendingToken[0]){bool changed=strcmp(slf_userId,slf_pendingId)!=0;if(changed){slf_lastUpdateCheck=0;memset(slf_metaAttempted,0,sizeof(slf_metaAttempted));slf_metaWanted=slf_current>=0;}memcpy(slf_userId,slf_pendingId,9);memcpy(slf_token,slf_pendingToken,65);if(changed){slf_rewardLoad();if(!(wp_unlockMask&1))sw_datamosh=false;if(!(wp_unlockMask&2))sw_fireworks=false;if(!(wp_unlockMask&4))bl_hearts=false;}}
 if(slf_job==1&&slf_result){if(slf_index.revision!=slf_pendingIndex.revision){free(slas_active);slas_active=NULL;free(slas_plan);slas_plan=NULL;memset(slf_metaAttempted,0,sizeof(slf_metaAttempted));slf_clearCovers();slf_dropRecentAtlases();slf_current=-1;slf_clearPage();}slf_index=slf_pendingIndex;slf_online=true;snprintf(slf_status,sizeof(slf_status),slf_result==2?"Cached libraries":"Online libraries ready");if(slf_result==1&&slf_rewardApply(slf_index.reward_mask))snprintf(slf_status,sizeof(slf_status),"New wallpaper reward unlocked!");if(slf_result==1&&slf_index.update_notice[0]&&slf_index.policy_revision!=slf_notifiedPolicy){slf_notifiedPolicy=slf_index.policy_revision;snprintf(slf_status,sizeof(slf_status),"%s",slf_index.update_notice);}}
 else if(slf_job==3&&slf_result){slf_keepAtlas();slf_clearPage();slf_feed=slf_pending;slf_current=slf_requestLib;slf_page=slf_requestPage;slf_generation++;slf_metaWanted=slf_result==2;if(slf_result==1)slf_metaAttempted[slf_current][slf_page]=true;slf_cacheImport();if(slf_atlasResult){slf_atlasReady=slf_takeAtlas(slf_current,slf_page,slf_feed.count)||slf_loadAtlas(slf_atlasFile);if(!slf_atlasReady){slf_dropRecentAtlases();slf_atlasReady=slf_loadAtlas(slf_atlasFile);}if(slf_atlasReady){slf_makeCover();if(slf_page==0&&!slf_hasCover(slf_current))slf_saveLibraryCover(slf_current);}}snprintf(slf_status,sizeof(slf_status),slf_atlasReady?"Library ready":slf_atlasResult&&slf_atlasFailure[0]?slf_atlasFailure:"Atlas download unavailable");}
 else if(slf_job==2&&slf_result){slf_recordCached(&slf_request);int id=-1;for(int i=0;i<slf_feed.count;i++)if(!strcmp(slf_request.id,slf_feed.posts[i].id)){id=i;break;}if(id>=0&&id==slf_wanted){if(slf_rightReady)C3D_TexDelete(&slf_rightTex);slf_rightReady=false;if(slf_texReady)C3D_TexDelete(&slf_tex);slf_texReady=slf_uploadDecoded(&slf_tex,slf_decodeLeft);if(!slf_texReady&&slf_decodeLeft){slf_dropRecentAtlases();slf_texReady=slf_uploadDecoded(&slf_tex,slf_decodeLeft);}if(slf_texReady){slf_aspect=slf_decodeAspect;linearFree(slf_decodeLeft);slf_decodeLeft=NULL;}slf_loaded=slf_texReady?id:-1;if(slf_texReady&&slf_rightResult){slf_rightReady=slf_uploadDecoded(&slf_rightTex,slf_decodeRight);if(!slf_rightReady&&slf_decodeRight){slf_dropRecentAtlases();slf_rightReady=slf_uploadDecoded(&slf_rightTex,slf_decodeRight);}}}snprintf(slf_status,sizeof(slf_status),id!=slf_wanted?"Photo cached":slf_texReady?(slf_request.right_hash[0]&&!slf_rightReady?"Right eye unavailable":"Online photo ready"):slf_decodeLeft?"Photo texture allocation failed":slf_decodeFailure[0]?slf_decodeFailure:"JPEG decode failed");}
 else if(slf_job==6&&slf_result){snprintf(slf_status,sizeof(slf_status),"%s: %.12s",!strcmp(slf_submitState,"pending")?"Pending approval":slf_submitState,slf_submitReceipt);FILE*f=fopen(SLF_DIR "/submission_receipt.txt","w");if(f){fprintf(f,"%s\n%s\n",slf_submitReceipt,slf_submitState);fclose(f);}}
 else if(slf_job==10){if(slf_result==1&&slf_current==slf_requestLib&&slf_page==slf_requestPage&&slf_pending.count==slf_feed.count){for(int i=0;i<slf_feed.count;i++)if(!strcmp(slf_feed.posts[i].id,slf_pending.posts[i].id)){slf_feed.posts[i].likes=slf_pending.posts[i].likes;slf_feed.posts[i].liked=slf_pending.posts[i].liked;slf_feed.posts[i].commented=slf_pending.posts[i].commented;slf_feed.posts[i].comment_count=slf_pending.posts[i].comment_count;slf_feed.posts[i].hasCommentCount=slf_pending.posts[i].hasCommentCount;}}snprintf(slf_status,sizeof(slf_status),slf_result==1?"Community updated":"Cached community");}
 else if(slf_job>=7){slc_completed=slf_job;slc_success=slf_result;if(slf_result){if(slf_job==7){slc_inbox=slc_pending;snprintf(slf_status,sizeof(slf_status),"Inbox updated");}else if(slf_job==8){slc_comments=slc_pending;snprintf(slf_status,sizeof(slf_status),"Comments ready");}else{if(!strcmp(slc_kind,"photo"))for(int i=0;i<slf_feed.count;i++)if(!strcmp(slf_feed.posts[i].id,slc_target)){slf_feed.posts[i].commented=1;slas_syncPost(&slf_feed.posts[i]);}slf_metaWanted=true;snprintf(slf_status,sizeof(slf_status),"Comment pending approval");}}else snprintf(slf_status,sizeof(slf_status),"%.79s",slf_error[0]?slf_error:"Network request failed");}
 else if(slf_job==4&&slf_result)snprintf(slf_status,sizeof(slf_status),"Nickname saved online");
 else if(slf_job==5&&slf_result){slf_metaWanted=true;for(int i=0;i<slf_feed.count;i++)if(!strcmp(slf_likeId,slf_feed.posts[i].id)){slf_feed.posts[i].likes=slf_likeCount;slf_feed.posts[i].liked=slf_likeState;slas_syncPost(&slf_feed.posts[i]);}snprintf(slf_status,sizeof(slf_status),"Like synchronized");}
 else if(!slf_result)snprintf(slf_status,sizeof(slf_status),"%.79s",slf_error[0]?slf_error:"Network request failed");
 slf_releaseDecoded();if(slf_notifyJob){if(slf_job==2&&slf_result&&(!strcmp(slf_status,"Online photo ready")||!strcmp(slf_status,"Photo cached")))slr_dismiss("Loading photo...");else if(!slf_result)slr_postError(slf_status);else slr_post(slf_status,false);}
 if(detail&&slf_job!=6&&slf_job!=3&&slf_job!=1&&slf_wanted>=0&&slf_wanted<slf_feed.count&&slf_wanted!=slf_loaded&&(slf_job!=2||strcmp(slf_request.id,slf_feed.posts[slf_wanted].id)))slf_select(slf_wanted);}
static void slf_requestStop(void){__atomic_store_n(&slf_cancel,1,__ATOMIC_RELEASE);}
static void slf_suspend(void){slf_requestStop();slf_dropRecentAtlases();if(slf_thread){slr_post("Network operation stopped",false);threadJoin(slf_thread,U64_MAX);if(slf_job==2&&slf_result)slf_recordCached(&slf_request);if(slf_pendingToken[0]){bool changed=strcmp(slf_userId,slf_pendingId)!=0;memcpy(slf_userId,slf_pendingId,9);memcpy(slf_token,slf_pendingToken,65);if(changed){slf_rewardLoad();if(!(wp_unlockMask&1))sw_datamosh=false;if(!(wp_unlockMask&2))sw_fireworks=false;if(!(wp_unlockMask&4))bl_hearts=false;}}threadFree(slf_thread);slf_thread=NULL;}free(slas_active);slas_active=NULL;free(slas_plan);slas_plan=NULL;free(slas_pixels);slas_pixels=NULL;slf_releaseDecoded();slf_cacheSave();if(slf_rightReady)C3D_TexDelete(&slf_rightTex);slf_rightReady=false;if(slf_texReady)C3D_TexDelete(&slf_tex);if(slf_atlasReady)C3D_TexDelete(&slf_atlasTex);if(slf_coverReady)C3D_TexDelete(&slf_coverTex);slf_texReady=slf_atlasReady=slf_coverReady=false;slf_loaded=slf_wanted=-1;slf_current=-1;}
static void slf_stop(void){slf_suspend();free(slas_active);slas_active=NULL;free(slas_plan);slas_plan=NULL;free(slas_pixels);slas_pixels=NULL;slf_clearCovers();}
static bool slf_submitting(void){return slf_thread&&slf_job==6;}
static void slf_quad(C3D_Tex*tex,float x,float y,float w,float h,float z,float u,float v,float uw,float vh){Tex3DS_SubTexture sub={(unsigned short)w,(unsigned short)h,u,1-v,u+uw,1-v-vh};C2D_Image im={tex,&sub};C2D_DrawImageAt(im,x,y,z,NULL,1,1);}
static bool slf_drawAtlas(int id,float x,float y,float w,float h,float z,float zoom){if(!slf_atlasReady||id<0||id>=slf_feed.count)return false;float u,v,uw,vh;slf_atlasUV(id,&u,&v,&uw,&vh);float a=w/h,b=124.f/92.f,du=uw*fminf(1,a/b)/(1+zoom),dv=vh*fminf(1,b/a)/(1+zoom);slf_quad(&slf_atlasTex,x,y,w,h,z,u+(uw-du)*.5f,v+(vh-dv)*.5f,du,dv);return true;}
static bool slf_draw(int id,float x,float y,float w,float h,float z,float zoom){if(!slf_texReady||id!=slf_loaded)return slf_drawAtlas(id,x,y,w,h,z,zoom);float a=w/h,uw=fminf(1,a/slf_aspect)/(1+zoom),vh=fminf(1,slf_aspect/a)/(1+zoom);slf_quad(&slf_tex,x,y,w,h,z,.5f-.5f*uw,.5f-.5f*vh,uw,vh);return true;}
static bool slf_drawLibraryCover(int lib,float x,float y,float z){if(!slf_hasCover(lib))return false;slf_quad(&slf_libCover[lib],x,y,88,65,z,0,188/256.f,88/256.f,65/256.f);return true;}
static bool slf_drawLibraryTop(int lib,float y,float zoom){if(!slf_hasCover(lib))return false;float sc=1/(1+zoom);slf_quad(&slf_libCover[lib],40,y,320,240,.8f,(1-sc)*124/256.f,(1-sc)*92/256.f,248*sc/256.f,184*sc/256.f);return true;}
static bool slf_drawTopStereo(int id,bool right,float zoom,float convergence){if(!slf_texReady||id!=slf_loaded)return false;float w=fminf(400.f,240.f*slf_aspect),h=fminf(240.f,400.f/slf_aspect),shift=slf_rightReady?convergence:0;float sc=fmaxf(1+zoom,1+fabsf(shift)/fmaxf(1,w*.5f)),uw=1/sc,u=.5f-.5f*uw-shift/(w*sc);u=fmaxf(0,fminf(1-uw,u));slf_quad(right&&slf_rightReady?&slf_rightTex:&slf_tex,(400-w)*.5f,(240-h)*.5f,w,h,.8f,u,.5f-.5f*uw,uw,uw);return true;}
static bool slf_drawCover(float x,float y,float z){if(!slf_coverReady)return false;slf_quad(&slf_coverTex,x,y,88,65,z,0,0,88/128.f,65/128.f);return true;}
static bool slf_coverTop(float y,float zoom){if(slf_atlasReady){if(slf_feed.count==1)return slf_drawAtlas(0,40,y,320,240,.8f,zoom);for(int i=0;i<4;i++)slf_drawAtlas(slf_featuredId(i),40+(i%2)*160,y+(i/2)*120,160,120,.8f,zoom);return true;}if(slf_texReady&&slf_loaded==0){float w=fminf(400.f,240.f*slf_aspect),h=fminf(240.f,400.f/slf_aspect);return slf_draw(0,(400-w)*.5f,y+(240-h)*.5f,w,h,.8f,zoom);}return false;}
#else
static bool slf_atlasReady=false;
static bool slf_submitEdited(const char*p,const char*t,const char*c,const char*n,bool e,bool tmp){return false;}
static void slf_clearCovers(void){}
static bool slf_hasCover(int i){return false;}static bool slf_restoreCover(int i){return false;}
static bool slf_drawLibraryCover(int i,float x,float y,float z){return false;}
static bool slf_drawLibraryTop(int i,float y,float z){return false;}
static bool slf_drawTopStereo(int i,bool r,float z,float c){return false;}
static bool slf_syncCommunity(void){return false;}
static bool slf_drawAtlas(int i,float x,float y,float w,float h,float z,float zoom){return false;}
static bool slf_busy(void){return false;}static bool slf_submitting(void){return false;}static bool slf_openPage(int l,int p){return false;}static bool slf_openCachedPage(int l,int p){return false;}static bool slf_openBrowsePage(int l,int p,unsigned long long now){return false;}static void slf_setNick(const char*n){}static bool slf_like(int i,const char*n){return false;}
static void slf_rewardLoad(void){}
static bool slf_manifestBusy(void){return false;}static void slf_refresh(void){}static void slf_refreshEntry(void){}static void slf_select(int id){(void)id;}static void slf_poll(bool d){(void)d;}static void slf_stop(void){}static void slf_requestStop(void){}static void slf_suspend(void){}static bool slf_draw(int i,float x,float y,float w,float h,float z,float zoom){return false;}
static bool slf_drawCover(float x,float y,float z){return false;}static bool slf_coverTop(float y,float zoom){return false;}
static void slf_cacheCycle(int dir){slfc_policy=(slfc_policy+4+dir)%4;}static void slf_cacheTick(void){}static void slf_cacheStats(int*n,unsigned long long*b,int*t,unsigned long long*e,const SLFFeed*f){slfc_stats(n,b,t,e,f);}static void slf_markFavorite(int id,bool on){}static bool slf_isFavorite(int id){return false;}
#endif
