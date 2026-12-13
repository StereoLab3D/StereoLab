#ifndef SLUPDATE_MANIFEST_H
#define SLUPDATE_MANIFEST_H
/* Canonical signed manifest. No URLs or filesystem paths come from the server. */
#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include <string.h>
#define SLU_MAX_IMAGE (32u*1024u*1024u)
#define SLU_MAX_MANIFEST 2048u
#define SLU_VERSION_PARTS 6
#define SLU_SIG_MAX 512u
typedef struct {
    char version[48], channel[8];
    uint32_t parts[SLU_VERSION_PARTS], size;
    unsigned char hash[32], sig[SLU_SIG_MAX];
    size_t sigSize, signedSize;
    bool required; /* signed release policy; legacy manifests are optional */
} SLUManifest;
static bool slu_number(const char **p,const char *end,uint32_t max,uint32_t *out){
    const char *s=*p;uint32_t n=0;
    if(s==end||*s<'0'||*s>'9')return false;
    if(*s=='0'&&s+1<end&&s[1]>='0'&&s[1]<='9')return false;
    while(s<end&&*s>='0'&&*s<='9'){
        unsigned d=(unsigned)(*s-'0');if(n>max/10||(n==max/10&&d>max%10))return false;
        n=n*10+d;++s;
    }
    *p=s;*out=n;return true;
}
static bool slu_prefix(const char **p,const char *end,const char *s){
    size_t n=strlen(s);if((size_t)(end-*p)<n||memcmp(*p,s,n))return false;
    *p+=n;return true;
}
static bool slu_version(const char **p,const char *end,uint32_t out[SLU_VERSION_PARTS]){
    for(int i=0;i<SLU_VERSION_PARTS;i++){
        if(!slu_number(p,end,999999,&out[i]))return false;
        if(i+1<SLU_VERSION_PARTS&&!slu_prefix(p,end,"."))return false;
    }
    return true;
}
static int slu_hex(char c){if(c>='0'&&c<='9')return c-'0';if(c>='a'&&c<='f')return c-'a'+10;return -1;}
static bool slu_bytes(const char **p,const char *end,unsigned char *out,size_t n){
    if((size_t)(end-*p)<n*2)return false;
    for(size_t i=0;i<n;i++){int a=slu_hex((*p)[i*2]),b=slu_hex((*p)[i*2+1]);if(a<0||b<0)return false;out[i]=(unsigned char)(a*16+b);}
    *p+=n*2;return true;
}
static bool slu_parse(const char *data,size_t n,SLUManifest *out){
    if(!data||!out||!n||n>SLU_MAX_MANIFEST)return false;
    SLUManifest m={0};const char *p=data,*end=data+n;
    if(!slu_prefix(&p,end,"SLUPDATE1\nchannel="))return false;
    if(slu_prefix(&p,end,"beta\n"))memcpy(m.channel,"beta",5);
    else if(slu_prefix(&p,end,"stable\n"))memcpy(m.channel,"stable",7);
    else if(slu_prefix(&p,end,"test\n"))memcpy(m.channel,"test",5);
    else return false;
    if(!slu_prefix(&p,end,"version="))return false;
    const char *v=p;
    if(!slu_version(&p,end,m.parts)||(size_t)(p-v)>=sizeof(m.version))return false;
    memcpy(m.version,v,(size_t)(p-v));
    if(!slu_prefix(&p,end,"\nsize=")||!slu_number(&p,end,SLU_MAX_IMAGE,&m.size)||m.size<32||!slu_prefix(&p,end,"\nsha256=")||!slu_bytes(&p,end,m.hash,32)||!slu_prefix(&p,end,"\n"))return false;
    if(slu_prefix(&p,end,"required=1\n"))m.required=true;
    else (void)slu_prefix(&p,end,"required=0\n");
    m.signedSize=(size_t)(p-data);
    if(!slu_prefix(&p,end,"signature="))return false;
    size_t hex=(size_t)(end-p);if(hex<2||end[-1]!='\n'||(hex-1)%2)return false;
    m.sigSize=(hex-1)/2;
    if(m.sigSize!=256&&m.sigSize!=384&&m.sigSize!=512)return false;
    if(!slu_bytes(&p,end,m.sig,m.sigSize)||!slu_prefix(&p,end,"\n")||p!=end)return false;
    *out=m;return true;
}
/* Returns -1 on malformed running version, 0 when same/older, 1 for newer. */
static int slu_newer(const SLUManifest *m,const char *running){
    const char *p=running,*end=p+strlen(p);uint32_t parts[SLU_VERSION_PARTS];
    if(!slu_version(&p,end,parts)||p!=end)return -1;
    for(int i=0;i<SLU_VERSION_PARTS;i++){if(m->parts[i]>parts[i])return 1;if(m->parts[i]<parts[i])return 0;}
    return 0;
}
#endif
