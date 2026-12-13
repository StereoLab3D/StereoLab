#ifndef SLUPDATE_CLIENT_H
#define SLUPDATE_CLIENT_H
/* Included by the existing network worker: one SOC/curl owner, no community auth. */
#include "slupdate_manifest.h"
#include "slupdate_trust.h"
#include <mbedtls/pk.h>
#define SLU_DIR "sdmc:/3ds/StereoLab/cache/updates"
static char slu_notice[80];
static bool slu_available=false;
static SLUManifest slu_candidate;
static unsigned char slu_envelope[SLU_MAX_MANIFEST];
static size_t slu_envelopeSize;
static uint32_t slu_progressBytes,slu_progressTotal;
enum { SLU_PHASE_PREPARE, SLU_PHASE_PATCH, SLU_PHASE_REBUILD, SLU_PHASE_FULL, SLU_PHASE_VERIFY, SLU_PHASE_CHECK_MANIFEST, SLU_PHASE_CHECK_BETA, SLU_PHASE_CHECK_BASE };
static unsigned slu_transferPhase;
static void slu_phase(unsigned phase,uint32_t total){
    __atomic_store_n(&slu_progressBytes,0,__ATOMIC_RELEASE);
    __atomic_store_n(&slu_progressTotal,total,__ATOMIC_RELEASE);
    __atomic_store_n(&slu_transferPhase,phase,__ATOMIC_RELEASE);
}
/* Long, slow 3DS transfers are valid; bound total time and stalled connections separately. */
#define SLU_DOWNLOAD_TIMEOUT 2700L
static CURLcode slu_transportCode;
static long slu_httpStatus;
static void slu_downloadReport(const char *reason,size_t bytes,size_t expected){
    FILE *f=fopen(SLU_DIR "/last-download.txt","w");
    if(f){fprintf(f,"result=%s\ncurl=%d\nhttp=%ld\nreceived=%lu\nexpected=%lu\n",reason,(int)slu_transportCode,slu_httpStatus,(unsigned long)bytes,(unsigned long)expected);fclose(f);}
}
static bool slu_configured(void){return !strncmp(SLU_ORIGIN,"https://",8)&&SLU_TRUST_PEM[0];}
static bool slu_verify(const unsigned char *data,size_t n,SLUManifest *m){
    if(!slu_parse((const char*)data,n,m)||(strcmp(m->channel,SLU_CHANNEL)&&strcmp(m->channel,"test")))return false;
    unsigned char digest[32];
    if(mbedtls_sha256_ret(data,m->signedSize,digest,0))return false;
    mbedtls_pk_context pk;mbedtls_pk_init(&pk);
    int r=mbedtls_pk_parse_public_key(&pk,(const unsigned char*)SLU_TRUST_PEM,strlen(SLU_TRUST_PEM)+1);
    bool ok=r==0&&mbedtls_pk_can_do(&pk,MBEDTLS_PK_RSA)&&mbedtls_pk_get_bitlen(&pk)>=2048&&
        mbedtls_pk_verify(&pk,MBEDTLS_MD_SHA256,digest,sizeof(digest),m->sig,m->sigSize)==0;
    mbedtls_pk_free(&pk);return ok;
}
static bool slu_https(CURL *c,const char *path,curl_write_callback write,void *sink,long timeout){
    slu_transportCode=CURLE_FAILED_INIT;slu_httpStatus=0;
    const char *ca="sdmc:/config/ssl/cacert.pem";FILE *f=fopen(ca,"rb");
    if(!f){ca="sdmc:/3ds/StereoLabNetTest/cacert.pem";f=fopen(ca,"rb");}
    if(!f)return false;
    fclose(f);char url[256];int n=snprintf(url,sizeof(url),"%s%s",SLU_ORIGIN,path);
    if(n<0||(size_t)n>=sizeof(url)||__atomic_load_n(&slf_cancel,__ATOMIC_ACQUIRE))return false;
    curl_easy_reset(c);long status=0;
#define SU_SET(k,v) do{if(curl_easy_setopt(c,k,v)!=CURLE_OK)return false;}while(0)
    SU_SET(CURLOPT_URL,url);SU_SET(CURLOPT_HTTPGET,1L);SU_SET(CURLOPT_CAINFO,ca);
    SU_SET(CURLOPT_SSL_VERIFYPEER,1L);SU_SET(CURLOPT_SSL_VERIFYHOST,2L);
    SU_SET(CURLOPT_SSLVERSION,(long)CURL_SSLVERSION_TLSv1_2);SU_SET(CURLOPT_FOLLOWLOCATION,0L);
    SU_SET(CURLOPT_PROXY,"");SU_SET(CURLOPT_NOSIGNAL,1L);SU_SET(CURLOPT_IPRESOLVE,(long)CURL_IPRESOLVE_V4);
    SU_SET(CURLOPT_HTTP_VERSION,(long)CURL_HTTP_VERSION_1_1);SU_SET(CURLOPT_CONNECTTIMEOUT,12L);SU_SET(CURLOPT_TIMEOUT,timeout);
    if(timeout==SLU_DOWNLOAD_TIMEOUT){SU_SET(CURLOPT_LOW_SPEED_LIMIT,1L);SU_SET(CURLOPT_LOW_SPEED_TIME,90L);}
    SU_SET(CURLOPT_WRITEFUNCTION,write);SU_SET(CURLOPT_WRITEDATA,sink);
    SU_SET(CURLOPT_NOPROGRESS,0L);SU_SET(CURLOPT_XFERINFOFUNCTION,slf_progress);
    CURLcode r=curl_easy_perform(c);curl_easy_getinfo(c,CURLINFO_RESPONSE_CODE,&status);
    slu_transportCode=r;slu_httpStatus=status;
    return r==CURLE_OK&&status==200&&!__atomic_load_n(&slf_cancel,__ATOMIC_ACQUIRE);
#undef SU_SET
}
#ifdef __3DS__
static bool slf_betaAllowed(CURL *c);
static uint32_t slu_patchHint;
static void slu_probePatch(CURL *c,const SLUManifest *m);
#endif
static bool slu_check(CURL *c){
    slu_phase(SLU_PHASE_CHECK_MANIFEST,0);
    SLFSink b={slu_envelope,0,sizeof(slu_envelope)};
    slu_available=false;slu_envelopeSize=0;
    if(!slu_https(c,"updates/" SLU_CHANNEL "/latest.slu",slf_recv,&b,25)){
        snprintf(slu_notice,sizeof(slu_notice),"Update check failed (network or TLS)");return false;
    }
    if(!slu_verify(b.data,b.n,&slu_candidate)||strcmp(slu_candidate.channel,SLU_CHANNEL)||slu_newer(&slu_candidate,SL_VERSION)<0){
        snprintf(slu_notice,sizeof(slu_notice),"Update manifest rejected");return false;
    }
#ifdef __3DS__
    slu_phase(SLU_PHASE_CHECK_BETA,0);
    slu_patchHint=0;
    /* Required public updates take precedence; tester failure is fail-closed. */
    if(!(slu_candidate.required&&slu_newer(&slu_candidate,SL_VERSION))&&slf_betaAllowed(c)){
        unsigned char test[SLU_MAX_MANIFEST];SLFSink t={test,0,sizeof test};SLUManifest m;
        if(slu_https(c,"updates/test/latest.slu",slf_recv,&t,25)&&slu_verify(test,t.n,&m)&&!strcmp(m.channel,"test")&&slu_newer(&m,SL_VERSION)==1&&slu_newer(&m,slu_candidate.version)==1){
            slu_candidate=m;memcpy(slu_envelope,test,t.n);b.n=t.n;
        }
    }
#endif
    if(!slu_newer(&slu_candidate,SL_VERSION)){snprintf(slu_notice,sizeof(slu_notice),"No newer signed update");return true;}
    slu_envelopeSize=b.n;slu_available=true;
#ifdef __3DS__
    slu_phase(SLU_PHASE_CHECK_BASE,0);
    slu_probePatch(c,&slu_candidate);
#endif
    snprintf(slu_notice,sizeof(slu_notice),"Update %.38s available",slu_candidate.version);return true;
}
typedef struct {FILE *file;size_t bytes,limit;mbedtls_sha256_context hash;unsigned char magic[4];} SLUStream;
static size_t slu_writeImage(char *d,size_t s,size_t n,void *arg){
    SLUStream *b=arg;if(b->bytes>b->limit||(s&&n>(b->limit-b->bytes)/s))return 0;
    size_t len=s*n;if(!len)return 0;
    for(size_t i=0;i<len&&b->bytes+i<4;i++)b->magic[b->bytes+i]=(unsigned char)d[i];
    if(fwrite(d,1,len,b->file)!=len||mbedtls_sha256_update_ret(&b->hash,(const unsigned char*)d,len))return 0;
    b->bytes+=len;__atomic_store_n(&slu_progressBytes,(uint32_t)b->bytes,__ATOMIC_RELEASE);return len;
}
#include "slupdate_delta.h"
static bool slu_stage(CURL *c){
    slu_transportCode=CURLE_FAILED_INIT;slu_httpStatus=0;
    slu_phase(SLU_PHASE_PREPARE,0);
    SLUManifest m;
    if(!slu_available||!slu_verify(slu_envelope,slu_envelopeSize,&m)||slu_newer(&m,SL_VERSION)!=1){snprintf(slu_notice,sizeof(slu_notice),"Check for a signed update first");return false;}
#ifdef __3DS__
    if(!strcmp(m.channel,"test")&&!slf_betaAllowed(c)){slu_available=false;snprintf(slu_notice,sizeof slu_notice,"Beta access unavailable");return false;}
#endif
    mkdir(SLU_DIR,0777);
    /* A fixed staging location, never the currently running executable. */
    const char *part=SLU_DIR "/download.part",*final=SLU_DIR "/candidate.3dsx",*manifest=SLU_DIR "/candidate.slu";
    FILE *existing=fopen(final,"rb");if(existing){fclose(existing);snprintf(slu_notice,sizeof(slu_notice),"Candidate exists; archive it before staging");return false;}
    existing=fopen(manifest,"rb");if(existing){fclose(existing);snprintf(slu_notice,sizeof(slu_notice),"Archive existing update manifest first");return false;}
    bool ok=slu_tryDelta(c,&m,part);
    if(!ok&&__atomic_load_n(&slf_cancel,__ATOMIC_ACQUIRE)){slu_downloadReport("Update cancelled",0,m.size);snprintf(slu_notice,sizeof(slu_notice),"Update cancelled");return false;}
    if(!ok){
        slu_phase(SLU_PHASE_FULL,m.size);
        SLUStream b={0};b.limit=m.size;b.file=fopen(part,"wb");
        if(!b.file){slu_downloadReport("Cannot open update staging file",0,m.size);snprintf(slu_notice,sizeof(slu_notice),"Cannot open update staging file");return false;}
        char path[96];snprintf(path,sizeof(path),"updates/%s/%s.3dsx",m.channel,m.version);
        mbedtls_sha256_init(&b.hash);ok=mbedtls_sha256_starts_ret(&b.hash,0)==0;
        if(ok)ok=slu_https(c,path,slu_writeImage,&b,SLU_DOWNLOAD_TIMEOUT);
        if(ok)__atomic_store_n(&slu_transferPhase,SLU_PHASE_VERIFY,__ATOMIC_RELEASE);
        unsigned char digest[32]={0};if(ok)ok=mbedtls_sha256_finish_ret(&b.hash,digest)==0;
        mbedtls_sha256_free(&b.hash);
        bool diskOK=fflush(b.file)==0;
        if(fclose(b.file))diskOK=false;
        const char *failure=NULL;
        if(__atomic_load_n(&slf_cancel,__ATOMIC_ACQUIRE))failure="Update cancelled";
        else if(!diskOK)failure="SD flush or close failed";
        else if(slu_transportCode==CURLE_OPERATION_TIMEDOUT)failure="Download timed out or stalled";
        else if(slu_httpStatus&&slu_httpStatus!=200)failure="Update server returned an HTTP error";
        else if(slu_transportCode==CURLE_WRITE_ERROR)failure="SD write or response size rejected";
        else if(slu_transportCode!=CURLE_OK)failure="Download network or TLS error";
        else if(b.bytes!=m.size)failure="Download length mismatch";
        else if(memcmp(b.magic,"3DSX",4))failure="Invalid executable header";
        else if(!ok||memcmp(digest,m.hash,32))failure="Download SHA-256 verification failed";
        if(failure){slu_downloadReport(failure,b.bytes,m.size);remove(part);snprintf(slu_notice,sizeof(slu_notice),"%s",failure);return false;}
        ok=true;
    }
    if(__atomic_load_n(&slf_cancel,__ATOMIC_ACQUIRE)){
        remove(part);slu_downloadReport("Update cancelled",m.size,m.size);snprintf(slu_notice,sizeof(slu_notice),"Update cancelled");return false;
    }
    if(ok)__atomic_store_n(&slu_transferPhase,SLU_PHASE_VERIFY,__ATOMIC_RELEASE);
    const char *manifestPart=SLU_DIR "/manifest.part";
    if(ok){
        FILE *f=fopen(manifestPart,"wb");
        if(!f)ok=false;
        else{ok=fwrite(slu_envelope,1,slu_envelopeSize,f)==slu_envelopeSize;if(fclose(f))ok=false;}
        if(ok){ok=rename(part,final)==0;if(ok&&rename(manifestPart,manifest)){remove(final);ok=false;}}
        if(!ok)remove(manifestPart);
    }
    if(!ok){remove(part);slu_downloadReport("Staging manifest or rename failed",m.size,m.size);snprintf(slu_notice,sizeof(slu_notice),"Update staging write failed");return false;}
    slu_downloadReport("Verified and staged",m.size,m.size);
    slu_available=false;snprintf(slu_notice,sizeof(slu_notice),"Verified update staged; not installed");return true;
}
#endif
