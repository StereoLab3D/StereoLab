#ifndef SLUPDATE_DELTA_H
#define SLUPDATE_DELTA_H
/* Untrusted delta commands are bounded by both base and signed output size.
 * No output is executable until the existing signed-manifest verification. */
static bool slu_deltaU32(FILE *f,uint32_t *v){unsigned char a[4];if(fread(a,1,4,f)!=4)return false;*v=(uint32_t)a[0]|((uint32_t)a[1]<<8)|((uint32_t)a[2]<<16)|((uint32_t)a[3]<<24);return true;}
static bool slu_deltaBase(FILE *f,uint32_t size,const unsigned char expected[32]){
    unsigned char buf[4096],hash[32];uint32_t total=0;bool ok=true;size_t n;
    mbedtls_sha256_context h;mbedtls_sha256_init(&h);ok=mbedtls_sha256_starts_ret(&h,0)==0;
    while(ok&&(n=fread(buf,1,sizeof buf,f))!=0){if(n>size-total||__atomic_load_n(&slf_cancel,__ATOMIC_ACQUIRE)){ok=false;break;}total+=(uint32_t)n;ok=mbedtls_sha256_update_ret(&h,buf,n)==0;}
    if(ferror(f)||total!=size)ok=false;
    if(ok)ok=mbedtls_sha256_finish_ret(&h,hash)==0&&!memcmp(hash,expected,32);
    mbedtls_sha256_free(&h);return ok;
}
static bool slu_deltaApply(const char *basePath,const char *patchPath,const char *outPath,const SLUManifest *m){
    FILE *base=fopen(basePath,"rb"),*patch=fopen(patchPath,"rb"),*out=NULL;
    unsigned char magic[4],bh[32],th[32],buf[4096],digest[32];uint32_t bs=0,ts=0,done=0;
    bool ok=base&&patch&&fread(magic,1,4,patch)==4&&!memcmp(magic,"SLP1",4)&&slu_deltaU32(patch,&bs)&&slu_deltaU32(patch,&ts)&&bs>=32&&bs<=SLU_MAX_IMAGE&&ts==m->size&&fread(bh,1,32,patch)==32&&fread(th,1,32,patch)==32&&!memcmp(th,m->hash,32)&&slu_deltaBase(base,bs,bh);
    if(ok){out=fopen(outPath,"wb");ok=out!=NULL;}
    mbedtls_sha256_context h;mbedtls_sha256_init(&h);if(ok)ok=mbedtls_sha256_starts_ret(&h,0)==0;
    while(ok){
        int op=fgetc(patch);uint32_t off=0,n=0;FILE *src=patch;
        if(op==255){ok=done==ts&&fgetc(patch)==EOF&&!ferror(patch);break;}
        if(op==0){ok=slu_deltaU32(patch,&off)&&slu_deltaU32(patch,&n)&&off<=bs&&n<=bs-off&&fseek(base,(long)off,SEEK_SET)==0;src=base;}
        else if(op==1)ok=slu_deltaU32(patch,&n);else ok=false;
        if(!ok||!n||n>ts-done){ok=false;break;}
        while(n&&ok){size_t take=n>sizeof buf?sizeof buf:n;if(__atomic_load_n(&slf_cancel,__ATOMIC_ACQUIRE)||fread(buf,1,take,src)!=take||fwrite(buf,1,take,out)!=take||mbedtls_sha256_update_ret(&h,buf,take)){ok=false;break;}done+=(uint32_t)take;n-=(uint32_t)take;__atomic_store_n(&slu_progressBytes,done,__ATOMIC_RELEASE);}
    }
    if(ok)ok=mbedtls_sha256_finish_ret(&h,digest)==0&&!memcmp(digest,m->hash,32);
    mbedtls_sha256_free(&h);
    if(base&&fclose(base))ok=false;
    if(patch&&fclose(patch))ok=false;
    if(out){if(fflush(out))ok=false;if(fclose(out))ok=false;}
    if(!ok&&out)remove(outPath);
    return ok;
}
typedef struct {FILE *f;size_t count,limit;} SLUDeltaSink;
static size_t slu_deltaWrite(char *d,size_t s,size_t n,void *arg){SLUDeltaSink*b=arg;if(b->count>b->limit||(s&&n>(b->limit-b->count)/s))return 0;size_t len=s*n;if(fwrite(d,1,len,b->f)!=len)return 0;b->count+=len;__atomic_store_n(&slu_progressBytes,(uint32_t)b->count,__ATOMIC_RELEASE);return len;}
#ifdef __3DS__
static uint32_t slu_hintU32(const unsigned char *a){return (uint32_t)a[0]|((uint32_t)a[1]<<8)|((uint32_t)a[2]<<16)|((uint32_t)a[3]<<24);}
static void slu_probePatch(CURL *c,const SLUManifest *m){
    slu_patchHint=0;unsigned char info[80];SLFSink b={info,0,sizeof info};char path[160];
    snprintf(path,sizeof path,"updates/%s/%s--%s.sli",m->channel,SL_VERSION,m->version);
    if(!slu_https(c,path,slf_recv,&b,25)||b.n!=sizeof info||memcmp(info,"SLP1",4))return;
    uint32_t bs=slu_hintU32(info+4),ts=slu_hintU32(info+8),ps=slu_hintU32(info+76);
    if(bs<32||bs>SLU_MAX_IMAGE||ts!=m->size||ps<77||ps>=ts||memcmp(info+44,m->hash,32))return;
    FILE *base=fopen("sdmc:/3ds/StereoLab/StereoLab.3dsx","rb");if(!base)return;
    bool ok=slu_deltaBase(base,bs,info+12);fclose(base);if(ok)slu_patchHint=ps;
}
#endif
static bool slu_tryDelta(CURL *c,const SLUManifest*m,const char *out){
#ifdef __3DS__
    if(!slu_patchHint)return false;
#endif
    const char *base="sdmc:/3ds/StereoLab/StereoLab.3dsx",*patch=SLU_DIR "/delta.part";
    FILE *f=fopen(base,"rb");if(!f)return false;fclose(f);
    f=fopen(patch,"wb");if(!f)return false;
    char path[160];int n=snprintf(path,sizeof path,"updates/%s/%s--%s.slp",m->channel,SL_VERSION,m->version);
#ifdef __3DS__
    slu_phase(SLU_PHASE_PATCH,slu_patchHint);
    SLUDeltaSink b={f,0,slu_patchHint};
#else
    slu_phase(SLU_PHASE_PATCH,0);
    SLUDeltaSink b={f,0,m->size-1};
#endif
    bool ok=n>0&&(size_t)n<sizeof path&&slu_https(c,path,slu_deltaWrite,&b,SLU_DOWNLOAD_TIMEOUT);
    if(fclose(f))ok=false;
    if(ok){slu_phase(SLU_PHASE_REBUILD,m->size);ok=slu_deltaApply(base,patch,out,m);}
    remove(patch);
    if(ok){__atomic_store_n(&slu_progressTotal,m->size,__ATOMIC_RELEASE);__atomic_store_n(&slu_progressBytes,m->size,__ATOMIC_RELEASE);}
    return ok;
}
#endif
