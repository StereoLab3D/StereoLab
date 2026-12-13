/* LAN sharing session, HTTP response and stereo export preparation.
 * Internal implementation: include from main.c in dependency order. */
/* v1.5.9.3.35.12: resilient, session-scoped local QR sharing.
   HTTP is LAN-only; no cloud endpoint or exposed internet service. */
#define SHARE_PORT 8080
#define SHARE_TIMEOUT_MS 300000ULL
#define SHARE_IDLE_MS 30000ULL
#define SHARE_DRAIN_MS 2000ULL
#define SHARE_2D_PATH "sdmc:/3ds/StereoLab/cache/share/share_2d.jpg"
#define SHARE_HEADER_IDLE_MS 8000ULL
#define SHARE_SBS_PATH "sdmc:/3ds/StereoLab/cache/share/share_sbs.jpg"
#define SHARE_SBS_TMP  "sdmc:/3ds/StereoLab/cache/share/share_sbs.part"
static u32 *shareSocBuffer=NULL;
static int shareListen=-1,shareClient=-1;
static FILE *shareFile=NULL;
static bool shareActive=false,sharePanel=false;
static int shareTouch=0;
/* Original MPO is served directly; only SBS requires an extra encode. */
static bool shareWantMpo=true,shareWantSbs=true,sharePrefsLoaded=false;
static void shareLoadPrefs(void){
    if(sharePrefsLoaded)return;
    sharePrefsLoaded=true;
    FILE *f=fopen("sdmc:/3ds/StereoLab/data/settings/share.cfg","r");
    if(f){int m=1,b=1;if(fscanf(f,"%d %d",&m,&b)==2){shareWantMpo=m!=0;shareWantSbs=b!=0;}fclose(f);}
}
static void shareSavePrefs(void){
    FILE *f=fopen("sdmc:/3ds/StereoLab/data/settings/share.cfg","w");
    if(f){fprintf(f,"%d %d\n",shareWantMpo,shareWantSbs);fclose(f);}
}
static int shareHit(int x,int y){
    if(x>=254&&x<279&&y>=20&&y<43)return 2;
    if(x>=204&&x<272&&y>=42&&y<66)return 1;
    if(x>=188&&x<255){if(y>=153&&y<174)return 3;if(y>=176&&y<197)return 4;}
    return 0;
}
static unsigned long long shareOriginalBytes=0;
/* Safari/Chrome can open speculative idle TCP connections alongside actual
   image/download requests. Keep a small nonblocking request queue so an idle
   first socket never prevents the browser's real GET from being served. */
#define SHARE_PENDING_MAX 6
#define SHARE_PENDING_IDLE_MS 15000ULL
typedef struct {
    int fd;
    char request[4096];
    int len;
    u64 activity,accepted;
    bool ready;
} SharePending;
static SharePending sharePending[SHARE_PENDING_MAX];
static bool sharePendingInitDone=false;
static void sharePendingInit(void){
    if(sharePendingInitDone)return;
    for(int i=0;i<SHARE_PENDING_MAX;i++)sharePending[i].fd=-1;
    sharePendingInitDone=true;
}
static void sharePendingClose(int i){
    if(sharePending[i].fd>=0)close(sharePending[i].fd);
    sharePending[i].fd=-1;sharePending[i].len=0;sharePending[i].ready=false;
}
static u64 shareStarted=0,shareLastActivity=0,shareActiveActivity=0;
static char shareToken[17]; /* 96 random bits, base64url, scoped to one share. */
static char sharePath[PATH_LEN],shareJpgPath[PATH_LEN],shareName[256],shareUrl[128],shareStatus[96];
static unsigned char shareChunk[8192];
static u64 shareDrainStart=0;
static int shareChunkLen=0,shareChunkPos=0;
static unsigned long shareBytesSent=0;
static char shareDetail[96]="";
static char shareRequest[4096];static int shareRequestLen=0;
static char shareHeader[2048];static int shareHeaderLen=0,shareHeaderPos=0;
static char sharePage[4096];static int sharePageLen=0,sharePagePos=0;
static long shareRemaining=0;
static bool shareHeadOnly=false,shareResponseFailed=false;
static bool shareQrReady=false,shareQrEncoded=false;
static u64 shareQrRevealAt=0,sharePrepareNotBefore=0;
static int sharePrepareStage=0;
static bool shareSbsAttempted=false;
static unsigned shareRequestCount=0,shareCompletedCount=0,shareErrorCount=0;
static char shareLastRoute[64]="-";
static bool shareSbsReady=false,share2dChecked=false,share2dValid=false;
static char share2dPath[PATH_LEN];
static long share2dSize=0;

static void shareCloseClient(void){
    if(shareFile){fclose(shareFile);shareFile=NULL;}
    if(shareClient>=0){close(shareClient);shareClient=-1;}
    shareChunkLen=shareChunkPos=0;shareRequestLen=0;
    shareHeaderLen=shareHeaderPos=0;sharePageLen=sharePagePos=0;
    shareRemaining=0;shareHeadOnly=false;shareResponseFailed=false;
    shareActiveActivity=0;shareDrainStart=0;
}
static void shareStop(void){
    sharePendingInit();
    for(int i=0;i<SHARE_PENDING_MAX;i++)sharePendingClose(i);
    shareCloseClient();
    if(shareListen>=0){close(shareListen);shareListen=-1;}
    if(shareSocBuffer){socExit();free(shareSocBuffer);shareSocBuffer=NULL;}
    memset(shareToken,0,sizeof(shareToken));
    shareActive=false;shareQrReady=false;shareSbsReady=false;sharePrepareStage=0;shareSbsAttempted=false;
    share2dChecked=false;share2dValid=false;
    /* Never leave the last shared image ready for a different selection. */
    remove(SHARE_SBS_PATH);remove(SHARE_SBS_TMP);remove(SHARE_2D_PATH);
    remove("sdmc:/3ds/StereoLab/cache/share/share_left.tmp");
    remove("sdmc:/3ds/StereoLab/cache/share/share_right.tmp");
}
static bool shareNewToken(void){
    static const char alphabet[]="ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_";
    unsigned char bytes[12];
    if(R_FAILED(psInit()))return false;
    Result rc=PS_GenerateRandomBytes(bytes,sizeof(bytes));
    psExit();
    if(R_FAILED(rc))return false;
    for(unsigned i=0,j=0;i<sizeof(bytes);i+=3,j+=4){
        unsigned value=((unsigned)bytes[i]<<16)|((unsigned)bytes[i+1]<<8)|bytes[i+2];
        for(unsigned k=0;k<4;k++)shareToken[j+k]=alphabet[(value>>(18-6*k))&63u];
    }
    shareToken[16]=0;
    return true;
}
static bool shareStart(int index){
    if(index<0||index>=photoCount)return false;
    shareLoadPrefs();shareStop();sharePanel=true;shareQrEncoded=false;shareQrRevealAt=0;shareOriginalBytes=0;sharePath[0]=0;shareName[0]=0;
    snprintf(shareUrl,sizeof(shareUrl),"NOT AVAILABLE");
    snprintf(shareStatus,sizeof(shareStatus),"INITIALIZING NETWORK...");
    snprintf(shareDetail,sizeof(shareDetail),"SAME TRUSTED WI-FI REQUIRED");
    shareBytesSent=0;shareRequestCount=shareCompletedCount=shareErrorCount=0;
    snprintf(shareLastRoute,sizeof(shareLastRoute),"-");
    const Photo *p=&photos[index];
    const char *src=p->isVideo?p->avi:(p->hasMpo?p->mpo:p->jpg);
    if(!src||!src[0]){snprintf(shareStatus,sizeof(shareStatus),"NO SOURCE FILE");return false;}
    FILE *probe=fopen(src,"rb");
    if(!probe){snprintf(shareStatus,sizeof(shareStatus),"CANNOT OPEN FILE");return false;}
    fclose(probe);
    struct stat info;if(stat(src,&info)==0)shareOriginalBytes=(unsigned long long)info.st_size;
    snprintf(sharePath,sizeof(sharePath),"%s",src);
    snprintf(shareJpgPath,sizeof(shareJpgPath),"%s",p->hasJpg?p->jpg:"");
    const char *slash=strrchr(src,'/');
    snprintf(shareName,sizeof(shareName),"%s",slash?slash+1:src);
    shareSocBuffer=(u32*)memalign(0x1000,0x100000);
    if(!shareSocBuffer){snprintf(shareStatus,sizeof(shareStatus),"OUT OF MEMORY");return false;}
    int socResult=socInit(shareSocBuffer,0x100000);
    if(socResult!=0){free(shareSocBuffer);shareSocBuffer=NULL;snprintf(shareStatus,sizeof(shareStatus),"SOC INIT FAILED %08lX",(unsigned long)(u32)socResult);return false;}
    shareListen=socket(AF_INET,SOCK_STREAM,0);
    if(shareListen<0){int e=errno;shareStop();snprintf(shareStatus,sizeof(shareStatus),"SOCKET FAILED %d",e);return false;}
    int yes=1;setsockopt(shareListen,SOL_SOCKET,SO_REUSEADDR,&yes,sizeof(yes));
    struct sockaddr_in addr;memset(&addr,0,sizeof(addr));addr.sin_family=AF_INET;
    addr.sin_port=htons(SHARE_PORT);addr.sin_addr.s_addr=INADDR_ANY;
    if(bind(shareListen,(struct sockaddr*)&addr,sizeof(addr))<0||listen(shareListen,8)<0){
        int e=errno;shareStop();snprintf(shareStatus,sizeof(shareStatus),"BIND/LISTEN FAILED %d",e);return false;
    }
    fcntl(shareListen,F_SETFL,O_NONBLOCK);
    struct in_addr ip;ip.s_addr=gethostid();
    if(ip.s_addr==0){shareStop();snprintf(shareStatus,sizeof(shareStatus),"NO IP ADDRESS - CHECK WI-FI");return false;}
    if(!shareNewToken()){
        shareStop();snprintf(shareStatus,sizeof(shareStatus),"SECURE SHARE KEY UNAVAILABLE");return false;
    }
    snprintf(shareUrl,sizeof(shareUrl),"http://%s:%d/%s/",inet_ntoa(ip),SHARE_PORT,shareToken);
    slqr_encode(shareUrl);shareQrEncoded=true;shareQrReady=false;
    shareStarted=shareLastActivity=osGetTime();shareActive=true;
    sharePrepareStage=1;sharePrepareNotBefore=osGetTime()+700;
    snprintf(shareStatus,sizeof(shareStatus),"PREPARING SHARE FILES...");return true;
}
static bool shareIsVideo(void){return strcasecmp(strrchr(shareName,'.')?strrchr(shareName,'.'):"",".avi")==0;}
static bool shareIsMpo(void){return strcasecmp(strrchr(shareName,'.')?strrchr(shareName,'.'):"",".mpo")==0;}

/* Scan JPEG marker structure, skipping APP1/APP2/EXIF payloads and JPEG scan
   byte stuffing. Raw FF D9 scanning incorrectly truncated some MPO previews
   at an EXIF-embedded thumbnail's end marker. Returns first image byte length. */
static long shareMpoFirstJpegSize(FILE *f){
    if(fseek(f,0,SEEK_END)!=0)return -1;
    long length=ftell(f);
    if(length<4||length>64L*1024L*1024L||fseek(f,0,SEEK_SET)!=0)return -1;
    if(fgetc(f)!=0xff||fgetc(f)!=0xd8)return -1;
    bool scan=false;
    while(ftell(f)<length){
        int marker=-1;
        if(scan){
            int c=fgetc(f);
            if(c==EOF)break;
            if(c!=0xff)continue;
            do{marker=fgetc(f);}while(marker==0xff);
            if(marker==EOF)break;
            if(marker==0x00||(marker>=0xd0&&marker<=0xd7))continue;
            scan=false;
        }else{
            int c=fgetc(f);
            if(c==EOF)break;
            if(c!=0xff)return -1;
            do{marker=fgetc(f);}while(marker==0xff);
            if(marker==EOF)break;
        }
        if(marker==0xd9){long end=ftell(f);rewind(f);return end;}
        if(marker==0x01||marker==0xd8||(marker>=0xd0&&marker<=0xd7))continue;
        if(marker==0x00)return -1;
        int high=fgetc(f),low=fgetc(f);
        if(high==EOF||low==EOF)return -1;
        long segment=((long)high<<8)|low;
        if(segment<2||segment-2>length-ftell(f))return -1;
        if(fseek(f,segment-2,SEEK_CUR)!=0)return -1;
        if(marker==0xda)scan=true;
    }
    rewind(f);return -1;
}

/* Decode at quarter size once per shared image and reject incomplete JPEG
   streams, including truncated entropy with a synthetic libjpeg grey footer. */
typedef struct {struct jpeg_error_mgr pub;jmp_buf jump;int warnings;} ShareJpegError;
static void shareJpegFatal(j_common_ptr c){longjmp(((ShareJpegError*)c->err)->jump,1);}
static void shareJpegMessage(j_common_ptr c,int level){
    if(level<0)((ShareJpegError*)c->err)->warnings++;
}
static bool shareValidateJpeg(FILE *f,long start,long length){
    if(!f||start<0||length<4)return false;
    unsigned char soi[2],eoi[2];
    if(fseek(f,start,SEEK_SET)!=0||fread(soi,1,2,f)!=2||soi[0]!=255||soi[1]!=216 ||
       fseek(f,start+length-2,SEEK_SET)!=0||fread(eoi,1,2,f)!=2||eoi[0]!=255||eoi[1]!=217){
        rewind(f);return false;
    }
    if(fseek(f,start,SEEK_SET)!=0)return false;
    struct jpeg_decompress_struct d;
    ShareJpegError e;
    memset(&d,0,sizeof(d));memset(&e,0,sizeof(e));
    d.err=jpeg_std_error(&e.pub);e.pub.error_exit=shareJpegFatal;e.pub.emit_message=shareJpegMessage;
    volatile bool created=false,good=false;
    if(setjmp(e.jump))goto done;
    jpeg_create_decompress(&d);created=true;
    jpeg_stdio_src(&d,f);
    if(jpeg_read_header(&d,TRUE)!=JPEG_HEADER_OK)goto done;
    d.scale_num=1;d.scale_denom=4;d.out_color_space=JCS_RGB;
    if(!jpeg_start_decompress(&d) || !d.output_width || !d.output_height ||
       d.output_width>8192 || d.output_height>8192 || d.output_components!=3)goto done;
    JSAMPARRAY scan=(*d.mem->alloc_sarray)((j_common_ptr)&d,JPOOL_IMAGE,d.output_width*3,1);
    good=true;
    while(d.output_scanline<d.output_height){
        if(jpeg_read_scanlines(&d,scan,1)!=1){good=false;break;}
    }
    if(good && !jpeg_finish_decompress(&d))good=false;
    if(e.warnings)good=false;
done:
    if(created)jpeg_destroy_decompress(&d);
    rewind(f);
    return good;
}
static long shareFileLength(FILE *f){
    if(!f||fseek(f,0,SEEK_END)!=0)return -1;
    long n=ftell(f);rewind(f);return n;
}
static long sharePathLength(const char *p){
    FILE *f=fopen(p,"rb");if(!f)return -1;
    long n=shareFileLength(f);fclose(f);return n;
}
static bool shareStandaloneJpeg(FILE *src,long length){
    if(length<4||fseek(src,0,SEEK_SET)!=0)return false;
    FILE *dst=fopen(SHARE_2D_PATH,"wb");if(!dst)return false;
    bool ok=false;unsigned char buf[4096];
    if(fread(buf,1,2,src)!=2||buf[0]!=255||buf[1]!=216||fwrite(buf,1,2,dst)!=2)goto done;
    while(ftell(src)<length){
        if(fgetc(src)!=255)goto done;
        int m;do{m=fgetc(src);}while(m==255);
        if(m==EOF||m==0||m==216||m==217)goto done;
        int hi=fgetc(src),lo=fgetc(src);
        if(hi==EOF||lo==EOF)goto done;
        long n=(hi<<8)|lo;
        if(n<2||n-2>length-ftell(src))goto done;
        long at=ftell(src);bool skip=false;
        if(m==226&&n>=6){
            if(fread(buf,1,4,src)!=4)goto done;
            skip=memcmp(buf,"MPF\0",4)==0;
            if(fseek(src,at,SEEK_SET)!=0)goto done;
        }
        if(skip){if(fseek(src,n-2,SEEK_CUR)!=0)goto done;continue;}
        if(fputc(255,dst)==EOF||fputc(m,dst)==EOF||fputc(hi,dst)==EOF||fputc(lo,dst)==EOF)goto done;
        long left=m==218?length-ftell(src):n-2;
        while(left>0){size_t take=left>(long)sizeof(buf)?sizeof(buf):(size_t)left;
            if(fread(buf,1,take,src)!=take||fwrite(buf,1,take,dst)!=take)goto done;
            left-=(long)take;
        }
        if(m==218){ok=true;break;}
    }
done:
    if(fclose(dst)!=0)ok=false;
    if(!ok)remove(SHARE_2D_PATH);
    return ok;
}
static bool sharePrepare2d(void){
    if(share2dChecked)return share2dValid;
    share2dChecked=true;share2dValid=false;share2dSize=0;
    if(shareIsVideo())return false;
    bool mpo=shareIsMpo();
    const char *first=mpo&&shareJpgPath[0]?shareJpgPath:sharePath;
    FILE *f=fopen(first,"rb");
    if(f){
        long n=shareFileLength(f);
        if(n>0)n=shareMpoFirstJpegSize(f);
        if(n>0&&shareValidateJpeg(f,0,n)&&shareStandaloneJpeg(f,n)){
            snprintf(share2dPath,sizeof(share2dPath),"%s",SHARE_2D_PATH);
            share2dSize=sharePathLength(SHARE_2D_PATH);share2dValid=share2dSize>0;
        }
        fclose(f);
    }
    if(!share2dValid&&mpo&&strcmp(first,sharePath)!=0){
        /* If the camera JPG sidecar is corrupt, safely extract the MPO eye. */
        f=fopen(sharePath,"rb");
        if(f){
            long n=shareMpoFirstJpegSize(f);
            if(n>0&&shareValidateJpeg(f,0,n)&&shareStandaloneJpeg(f,n)){
                snprintf(share2dPath,sizeof(share2dPath),"%s",SHARE_2D_PATH);
                share2dSize=sharePathLength(SHARE_2D_PATH);share2dValid=share2dSize>0;
                snprintf(shareDetail,sizeof(shareDetail),"2D FALLBACK: MPO LEFT EYE");
            }
            fclose(f);
        }
    }
    return share2dValid;
}

/* Spool full-resolution RGB to SD, keeping RAM use bounded. A finished SBS
   is validated before being promoted from .part to its final filename. */
static bool spoolJpegRGB(const char*,long,const char*,unsigned*,unsigned*);
static long secondJpegOffset(const char*);
static bool shareMakeSbs(void){
    shareSbsAttempted=true;
    if(!shareIsMpo())return false;
    const char *a="sdmc:/3ds/StereoLab/cache/share/share_left.tmp";
    const char *b="sdmc:/3ds/StereoLab/cache/share/share_right.tmp";
    long second=secondJpegOffset(sharePath);
    if(second<0)return false;
    FILE *src=fopen(sharePath,"rb");
    if(!src)return false;
    long total=shareFileLength(src),first=shareMpoFirstJpegSize(src);
    bool valid=total>second&&first>0&&
        shareValidateJpeg(src,0,first)&&shareValidateJpeg(src,second,total-second);
    fclose(src);
    if(!valid){snprintf(shareStatus,sizeof(shareStatus),"MPO JPEG CHECK FAILED");return false;}
    unsigned w=0,h=0,w2=0,h2=0;
    remove(a);remove(b);remove(SHARE_SBS_TMP);
    if(!spoolJpegRGB(sharePath,0,a,&w,&h)){remove(a);remove(b);return false;}
    if(!spoolJpegRGB(sharePath,second,b,&w2,&h2)||w!=w2||h!=h2||w==0||h==0||w>2048||h>2048){
        remove(a);remove(b);return false;
    }
    FILE *l=fopen(a,"rb"),*r=fopen(b,"rb"),*f=fopen(SHARE_SBS_TMP,"wb");
    volatile bool ok=false;unsigned char *row=NULL;
    struct jpeg_compress_struct c;ShareJpegError e;
    volatile bool started=false;
    if(!l||!r||!f)goto cleanup;
    row=malloc((size_t)w*6);if(!row)goto cleanup;
    memset(&c,0,sizeof(c));memset(&e,0,sizeof(e));
    c.err=jpeg_std_error(&e.pub);e.pub.error_exit=shareJpegFatal;
    if(setjmp(e.jump)){ok=false;goto cleanup;}
    jpeg_create_compress(&c);started=true;jpeg_stdio_dest(&c,f);
    c.image_width=w*2;c.image_height=h;c.input_components=3;c.in_color_space=JCS_RGB;
    jpeg_set_defaults(&c);jpeg_set_quality(&c,92,TRUE);jpeg_start_compress(&c,TRUE);
    ok=true;
    for(unsigned y=0;y<h;y++){
        if(fread(row,1,(size_t)w*3,l)!=(size_t)w*3 ||
           fread(row+w*3,1,(size_t)w*3,r)!=(size_t)w*3){ok=false;break;}
        JSAMPROW line=row;
        if(jpeg_write_scanlines(&c,&line,1)!=1){ok=false;break;}
    }
    if(ok)jpeg_finish_compress(&c);
cleanup:
    if(started)jpeg_destroy_compress(&c);
    free(row);if(l)fclose(l);if(r)fclose(r);
    if(f && fclose(f)!=0)ok=false;
    remove(a);remove(b);
    if(ok){
        FILE *check=fopen(SHARE_SBS_TMP,"rb");
        if(!check)ok=false;
        else {long n=shareFileLength(check);ok=shareValidateJpeg(check,0,n);fclose(check);}
    }
    if(ok){
        remove(SHARE_SBS_PATH);
        if(rename(SHARE_SBS_TMP,SHARE_SBS_PATH)!=0)ok=false;
    }
    if(!ok)remove(SHARE_SBS_TMP);
    shareSbsReady=ok;
    return ok;
}

static void shareSafeFilename(char safe[256],bool jpeg,bool sbs){
    snprintf(safe,256,"%s",shareName);
    if(jpeg||sbs){
        char *ext=strrchr(safe,'.');
        if(ext)snprintf(ext,256-(size_t)(ext-safe),sbs?"_SBS.jpg":".jpg");
    }
    for(int i=0;safe[i];i++){
        if((unsigned char)safe[i]<32||safe[i]=='"'||safe[i]=='\\'||safe[i]==127)safe[i]='_';
    }
}
static void shareHtmlFilename(char *out,size_t cap){
    char safe[256];shareSafeFilename(safe,false,false);
    size_t n=0;
    for(const char *p=safe;*p && n+8<cap;p++){
        const char *rep=NULL;
        if(*p=='&')rep="&amp;";else if(*p=='<')rep="&lt;";
        else if(*p=='>')rep="&gt;";else if(*p=='\'')rep="&#39;";
        if(rep){size_t l=strlen(rep);memcpy(out+n,rep,l);n+=l;}
        else out[n++]=*p;
    }
    out[n]=0;
}

/* Strict single-range parser for Safari/Chrome. Invalid or multiple ranges
   receive 416 rather than a mismatched Content-Length or corrupt JPEG. */
static bool shareParseRange(const char *req,long size,long *first,long *last,bool *partial){
    *first=0;*last=size>0?size-1:0;*partial=false;
    const char *p=strchr(req,'\n');
    while(p){
        p++;
        if(*p=='\r'||*p=='\n'||!*p)break;
        const char *end=strchr(p,'\n');if(!end)end=p+strlen(p);
        if((end-p)>=6 && strncasecmp(p,"Range:",6)==0){
            if(*partial||size<=0)return false;
            p+=6;while(*p==' '||*p=='\t')p++;
            if(strncasecmp(p,"bytes=",6)!=0)return false;
            p+=6;
            unsigned long a=0,b=0;
            char *after=NULL;
            if(*p=='-'){
                p++;if(*p<'0'||*p>'9')return false;
                errno=0;b=strtoul(p,&after,10);
                if(errno==ERANGE||b==0||b>(unsigned long)LONG_MAX)return false;
                *first=b>=(unsigned long)size?0:size-(long)b;
            }else{
                if(*p<'0'||*p>'9')return false;
                errno=0;a=strtoul(p,&after,10);
                if(errno==ERANGE||a>=(unsigned long)size)return false;
                if(*after!='-')return false;
                p=after+1;*first=(long)a;
                if(*p>='0'&&*p<='9'){
                    errno=0;b=strtoul(p,&after,10);
                    if(errno==ERANGE||b<a)return false;
                    *last=b>=(unsigned long)size?size-1:(long)b;
                }else after=(char*)p;
            }
            while(after<end&&(*after==' '||*after=='\t'||*after=='\r'))after++;
            if(after!=end)return false;
            *partial=true;
            /* Keep scanning for duplicate Range fields. */
        }
        p=strchr(end,'\n');
        if(end[0]=='\n')p=end;
    }
    return true;
}

static void shareMakeResponse(void){
    shareRequest[shareRequestLen]=0;
    bool head=strncmp(shareRequest,"HEAD ",5)==0;
    bool get=strncmp(shareRequest,"GET ",4)==0;
    shareHeadOnly=head;
    char route[64]={0}, target[128]={0};
    shareRequestCount++;
    /* Exact token prefix on every media request, not merely the landing page.
       Reject truncated paths, invalid methods and empty/revoked tokens. */
    const char *start=shareRequest+(head?5:4);
    size_t n=(get||head)?strcspn(start," \r\n\t"):0;
    if(n>=sizeof(target)||n<18||start[n]!=' '||!shareToken[0])goto denied;
    memcpy(target,start,n);target[n]=0;
    if(target[0]!='/'||strncmp(target+1,shareToken,16)||target[17]!='/'||
       strlen(target+17)>=sizeof(route))goto denied;
    memcpy(route,target+17,strlen(target+17)+1);
    snprintf(shareLastRoute,sizeof(shareLastRoute),"%s",route);
    if((get||head) && (strcmp(route,"/")==0||strcmp(route,"/index.html")==0)){
        bool video=shareIsVideo(),mpo=shareIsMpo();
        char fileLabel[512];shareHtmlFilename(fileLabel,sizeof(fileLabel));
        long originalBytes=sharePathLength(sharePath);
        /* The 2D preview is always one JPEG, not an MPO container. SBS is
           requested explicitly, never automatically during page load. */
        sharePageLen=snprintf(sharePage,sizeof(sharePage),
          "<!doctype html><html lang='en'><head><meta charset='utf-8'>"
          "<meta name='viewport' content='width=device-width,initial-scale=1'>"
          "<title>StereoLab Share</title>"
          "<style>body{font:16px -apple-system,BlinkMacSystemFont,system-ui,sans-serif;"
          "background:#f3efe3;color:#263950;max-width:540px;margin:0 auto;padding:20px}"
          "h1{font-size:28px;margin-bottom:5px}h2{font-size:19px;margin:28px 0 10px}"
          ".meta{color:#58697b;font-size:14px;overflow-wrap:anywhere}"
          "a{display:block;background:#327fa3;color:white;padding:14px;margin:10px 0;"
          "border-radius:12px;text-align:center;text-decoration:none;font-weight:600}"
          ".secondary{background:#e5ebed;color:#284a65}"
          "img{display:block;width:100%%;height:auto;border-radius:12px;background:#ddd}"
          "small{line-height:1.5;display:block;margin-top:24px}"
          "</style></head><body><h1>StereoLab Share</h1>"
          "<p class='meta'>%s &middot; original %ld bytes</p>"
          "%s%s%s%s%s%s"
          "<small>Keep StereoLab open and both devices on the same Wi-Fi. "
          "On iPhone, downloads appear in Safari's Downloads and the Files app. "
          "For Photos, open a JPEG preview, touch and hold the image, then choose "
          "Save to Photos. AVI and MPO originals are saved in Files. "
          "If a tap seems unresponsive, wait for the 3DS transfer indicator before retrying.</small>"
          "</body></html>",fileLabel,originalBytes,
          video?"<h2>Original video</h2><p>AVI file (no MP4 conversion).</p>":
                "<h2>2D photo</h2><img src='preview.jpg' alt='Photo preview'>",
          video?"":"<a href='download-2d.jpg' download>Download 2D JPEG</a>",
          video?"":"<a class='secondary' href='preview.jpg'>Open 2D preview for Photos</a>",
          mpo&&shareWantSbs?"<h2>Side-by-side 3D</h2><p class='meta'>Full resolution stereo JPEG.</p>"
              "<a class='secondary' href='sbs-preview.jpg'>View SBS preview</a>":"",
          mpo&&shareWantSbs?"<a href='download-sbs.jpg' download>Download SBS JPEG</a>":"",
          video?"<a href='download-original' download>Download Original AVI</a>":
          mpo?(shareWantMpo?"<a href='download-original' download>Download Original MPO</a>":""):
              "<a href='download-original' download>Download Original JPEG</a>");
        if(sharePageLen<0||sharePageLen>=(int)sizeof(sharePage)){sharePageLen=0;}
        shareHeaderLen=snprintf(shareHeader,sizeof(shareHeader),
          "HTTP/1.1 200 OK\r\nContent-Type: text/html; charset=utf-8\r\nContent-Length: %d\r\nConnection: close\r\nCache-Control: no-store\r\nX-Content-Type-Options: nosniff\r\nReferrer-Policy: no-referrer\r\nX-Frame-Options: DENY\r\nContent-Security-Policy: default-src 'none'; style-src 'unsafe-inline'; img-src 'self'; frame-ancestors 'none'; base-uri 'none'\r\n\r\n",sharePageLen);
        return;
    }
    if((get||head) && (strcmp(route,"/favicon.ico")==0||strncmp(route,"/apple-touch-icon",17)==0)){
        shareHeaderLen=snprintf(shareHeader,sizeof(shareHeader),
          "HTTP/1.1 204 No Content\r\nContent-Length: 0\r\nConnection: close\r\n\r\n");return;
    }
    bool original=strcmp(route,"/download-original")==0||strcmp(route,"/download")==0;
    bool preview=strcmp(route,"/preview.jpg")==0||strcmp(route,"/preview")==0||strcmp(route,"/jpeg")==0;
    bool jpegDownload=strcmp(route,"/download-2d.jpg")==0||strcmp(route,"/jpeg-download")==0;
    bool sbs=strcmp(route,"/download-sbs.jpg")==0||strcmp(route,"/sbs-preview.jpg")==0||strcmp(route,"/sbs")==0;
    if((get||head) && (original||preview||jpegDownload||sbs)){
        if((sbs&&(!shareIsMpo()||!shareWantSbs))||(original&&shareIsMpo()&&!shareWantMpo))goto not_found;
        bool download=original||jpegDownload||strcmp(route,"/download-sbs.jpg")==0||strcmp(route,"/sbs")==0;
        bool jpeg=!original&&!sbs;
        bool originalJpeg=original&&!shareIsMpo()&&!shareIsVideo();
        if(((jpeg||originalJpeg)&&!sharePrepare2d())||(sbs&&!shareSbsReady&& (shareSbsAttempted || !shareMakeSbs()))){
            shareErrorCount++;shareResponseFailed=true;
            if(jpeg||originalJpeg)snprintf(shareStatus,sizeof(shareStatus),"JPEG CHECK FAILED - NO DOWNLOAD");
            else if(!strstr(shareStatus,"FAILED"))snprintf(shareStatus,sizeof(shareStatus),"SBS GENERATION FAILED");
            shareHeaderLen=snprintf(shareHeader,sizeof(shareHeader),
              "HTTP/1.1 422 Unprocessable Content\r\nContent-Type: text/plain\r\n"
              "Content-Length: 0\r\nConnection: close\r\nCache-Control: no-store\r\n\r\n");return;
        }
        const char *path=sbs?SHARE_SBS_PATH:jpeg?share2dPath:sharePath;
        shareFile=fopen(path,"rb");
        if(!shareFile)goto not_found;
        long size=jpeg?share2dSize:shareFileLength(shareFile);
        if(size<0)goto not_found;
        if(jpeg && shareFileLength(shareFile)<size)goto not_found;
        long first=0,last=size?size-1:0;bool partial=false;
        if(!shareParseRange(shareRequest,size,&first,&last,&partial)){
            shareResponseFailed=true;shareErrorCount++;
            snprintf(shareStatus,sizeof(shareStatus),"INVALID RANGE - READY");
            fclose(shareFile);shareFile=NULL;
            shareHeaderLen=snprintf(shareHeader,sizeof(shareHeader),
              "HTTP/1.1 416 Range Not Satisfiable\r\nContent-Range: bytes */%ld\r\n"
              "Content-Length: 0\r\nAccept-Ranges: bytes\r\nConnection: close\r\n\r\n",size);
            return;
        }
        shareRemaining=size?(last-first+1):0;
        if(fseek(shareFile,first,SEEK_SET)!=0)goto not_found;
        const char *mime=jpeg||sbs?"image/jpeg":shareIsVideo()?"video/x-msvideo":shareIsMpo()?"image/mpo":"image/jpeg";
        char safe[256];shareSafeFilename(safe,jpeg,sbs);
        char rangeLine[120]="";
        if(partial)snprintf(rangeLine,sizeof(rangeLine),"Content-Range: bytes %ld-%ld/%ld\r\n",first,last,size);
        shareHeaderLen=snprintf(shareHeader,sizeof(shareHeader),
          "HTTP/1.1 %s\r\nContent-Type: %s\r\nContent-Disposition: %s; filename=\"%s\"\r\n"
          "Content-Length: %ld\r\nAccept-Ranges: bytes\r\n%s"
          "Connection: close\r\nCache-Control: no-store\r\nX-Content-Type-Options: nosniff\r\n\r\n",
          partial?"206 Partial Content":"200 OK",mime,download?"attachment":"inline",safe,
          shareRemaining,rangeLine);
        snprintf(shareStatus,sizeof(shareStatus),"SENDING TO PHONE...");
        snprintf(shareDetail,sizeof(shareDetail),"%s: %ld BYTES",
            sbs?"SBS JPEG":jpeg?"2D JPEG":"ORIGINAL",shareRemaining);
        return;
    }
denied:
    snprintf(shareLastRoute,sizeof(shareLastRoute),"[denied]");
not_found:
    shareResponseFailed=true;shareErrorCount++;
    snprintf(shareStatus,sizeof(shareStatus),"FILE/ROUTE NOT FOUND");
    if(shareFile){fclose(shareFile);shareFile=NULL;}
    shareHeaderLen=snprintf(shareHeader,sizeof(shareHeader),
      "HTTP/1.1 404 Not Found\r\nContent-Length: 0\r\nConnection: close\r\n\r\n");
}
static void sharePoll(void){
    if(!shareActive)return;
    u64 now=osGetTime();
    sharePendingInit();
    /* Publish the QR only after CPU/SD-heavy conversion, so a browser is
       never waiting on an in-flight SBS encode. Render status first. */
    if(sharePrepareStage==1){if(now<sharePrepareNotBefore)return;sharePrepareStage=2;return;}
    if(sharePrepareStage==2){
        if(!shareIsVideo())sharePrepare2d();
        if(shareIsMpo()&&shareWantSbs){
            sharePrepareStage=3;
            snprintf(shareStatus,sizeof(shareStatus),"PREPARING SBS JPEG...");
            return;
        }
        sharePrepareStage=4;
    }else if(sharePrepareStage==3){if(shareWantSbs)shareMakeSbs();sharePrepareStage=4;}
    if(sharePrepareStage==4){
        sharePrepareStage=0;shareQrReady=true;shareQrRevealAt=osGetTime();shareStarted=shareLastActivity=osGetTime();
        snprintf(shareStatus,sizeof(shareStatus),"READY - SCAN WITH PHONE");
        snprintf(shareDetail,sizeof(shareDetail),"2D %s / SBS %s",share2dValid?"OK":"N/A",shareSbsReady?"OK":"N/A");
        return;
    }
    if(shareClient<0 && now-shareLastActivity>=SHARE_TIMEOUT_MS){
        shareStop();snprintf(shareStatus,sizeof(shareStatus),"EXPIRED - REOPEN SHARE");return;
    }
    /* Accept connections into independent slots without waiting for headers.
       This is crucial for iOS Safari's parallel/idle connection behavior. */
    for(int k=0;k<SHARE_PENDING_MAX;k++){
        int slot=-1;
        for(int j=0;j<SHARE_PENDING_MAX;j++)if(sharePending[j].fd<0){slot=j;break;}
        if(slot<0)break;
        int fd=accept(shareListen,NULL,NULL);
        if(fd<0)break;
        fcntl(fd,F_SETFL,O_NONBLOCK);
        SharePending *q=&sharePending[slot];
        q->fd=fd;q->len=0;q->ready=false;q->activity=q->accepted=now;
        shareLastActivity=now;
    }
    for(int i=0;i<SHARE_PENDING_MAX;i++){
        SharePending *q=&sharePending[i];
        if(q->fd<0)continue;
        if(now-q->activity>(q->ready?60000ULL:SHARE_PENDING_IDLE_MS)||(!q->ready&&now-q->accepted>SHARE_PENDING_IDLE_MS)){sharePendingClose(i);continue;}
        if(q->ready)continue;
        int room=(int)sizeof(q->request)-1-q->len;
        if(room<=0){shareErrorCount++;sharePendingClose(i);continue;}
        int got=recv(q->fd,q->request+q->len,room,0);
        if(got<0){
            if(errno!=EWOULDBLOCK&&errno!=EAGAIN)sharePendingClose(i);
            continue;
        }
        if(got==0){sharePendingClose(i);continue;}
        q->len+=got;q->request[q->len]=0;
        q->activity=shareLastActivity=now;
        if(strstr(q->request,"\r\n\r\n")||strstr(q->request,"\n\n"))q->ready=true;
    }
    if(shareClient<0){
        /* Pick the first *complete* request. Never wait on an idle socket. */
        for(int i=0;i<SHARE_PENDING_MAX;i++)if(sharePending[i].fd>=0&&sharePending[i].ready){
            SharePending *q=&sharePending[i];
            shareClient=q->fd;
            shareRequestLen=q->len;
            memcpy(shareRequest,q->request,(size_t)q->len+1);
            q->fd=-1;q->len=0;q->ready=false;
            shareLastActivity=shareActiveActivity=now;
            shareMakeResponse();
            now=osGetTime();shareLastActivity=shareActiveActivity=now;
            if(shareHeaderLen<=0||shareHeaderLen>=(int)sizeof(shareHeader)){
                shareErrorCount++;shareCloseClient();return;
            }
            break;
        }
        if(shareClient<0)return;
    }
    if(shareDrainStart){
        unsigned char discard[256];int n=recv(shareClient,discard,sizeof(discard),0);
        bool reset=n<0&&errno!=EAGAIN&&errno!=EWOULDBLOCK&&errno!=EINTR;
        if((n==0&&now-shareDrainStart>=100)||reset||now-shareDrainStart>=SHARE_DRAIN_MS){
            bool failed=shareResponseFailed||reset;
            if(reset)shareErrorCount++;
            if(!failed)shareCompletedCount++;
            shareCloseClient();
            if(!failed)snprintf(shareStatus,sizeof(shareStatus),"TRANSFER COMPLETE - READY");
        }
        return;
    }
    if(now-shareActiveActivity>SHARE_IDLE_MS){
        shareErrorCount++;shareCloseClient();
        snprintf(shareStatus,sizeof(shareStatus),"CLIENT TIMED OUT - READY");return;
    }
    if(shareHeaderPos<shareHeaderLen){
        int n=send(shareClient,shareHeader+shareHeaderPos,shareHeaderLen-shareHeaderPos,0);
        if(n>0){shareHeaderPos+=n;shareLastActivity=shareActiveActivity=now;}
        else if(n==0||(n<0&&errno!=EWOULDBLOCK&&errno!=EAGAIN&&errno!=EINTR)){
            int code=n<0?errno:0;
            shareErrorCount++;shareCloseClient();
            snprintf(shareStatus,sizeof(shareStatus),"RESPONSE INTERRUPTED");
            snprintf(shareDetail,sizeof(shareDetail),"SEND ERROR %d / %s",code,shareLastRoute);
        }
        return;
    }
    if(shareHeadOnly){
        shutdown(shareClient,SHUT_WR);shareDrainStart=now;return;
    }
    if(sharePagePos<sharePageLen){
        int n=send(shareClient,sharePage+sharePagePos,sharePageLen-sharePagePos,0);
        if(n>0){sharePagePos+=n;shareLastActivity=shareActiveActivity=now;}
        else if(n==0||(n<0&&errno!=EWOULDBLOCK&&errno!=EAGAIN&&errno!=EINTR)){
            int code=n<0?errno:0;
            shareErrorCount++;shareCloseClient();
            snprintf(shareStatus,sizeof(shareStatus),"RESPONSE INTERRUPTED");
            snprintf(shareDetail,sizeof(shareDetail),"SEND ERROR %d / %s",code,shareLastRoute);
        }
        return;
    }
    for(int burst=0;burst<8 && shareFile&&shareRemaining>0;burst++){
        if(shareChunkPos>=shareChunkLen){
            int want=shareRemaining<(long)sizeof(shareChunk)?(int)shareRemaining:(int)sizeof(shareChunk);
            shareChunkLen=(int)fread(shareChunk,1,want,shareFile);shareChunkPos=0;
            if(shareChunkLen<=0){shareErrorCount++;shareCloseClient();
                snprintf(shareStatus,sizeof(shareStatus),"FILE READ ERROR");return;}
        }
        int n=send(shareClient,shareChunk+shareChunkPos,shareChunkLen-shareChunkPos,0);
        if(n>0){shareChunkPos+=n;shareRemaining-=n;shareBytesSent+=(unsigned long)n;shareLastActivity=shareActiveActivity=now;}
        else if(n==0||(n<0&&errno!=EWOULDBLOCK&&errno!=EAGAIN&&errno!=EINTR)){
            int code=n<0?errno:0;long left=shareRemaining;
            shareErrorCount++;shareCloseClient();
            snprintf(shareStatus,sizeof(shareStatus),"TRANSFER INTERRUPTED");
            snprintf(shareDetail,sizeof(shareDetail),"SEND %d / %ld BYTES LEFT",code,left);
            return;
        }else return;
    }
    if(shareRemaining>0)return;
    shutdown(shareClient,SHUT_WR);shareDrainStart=now;
}

