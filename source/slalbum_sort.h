/* Album snapshots: canonical source slots are never changed on disk.
 * One active and one pending bounded metadata snapshot; one composed GPU atlas.
 * The worker owns pending metadata and pixel data until joined. */
typedef struct {
 int lib,mode,count,pages;
 unsigned revision,missingBytes,missingCount;
 SLFPost atlas[20],posts[400];
 unsigned short order[400];
} SLAlbumSort;
static SLAlbumSort *slas_active=NULL,*slas_plan=NULL;
static unsigned char *slas_pixels=NULL;
static int slas_serial=0,slas_lastJob=0;
static bool slas_ok=false;
static int slas_progress=0;
static unsigned slas_offset(unsigned x,unsigned y){return (((y/8)*64+x/8)*64+(x&1)+((y&1)<<1)+((x&2)<<1)+((y&2)<<2)+((x&4)<<2)+((y&4)<<3))*4;}
static bool slas_before(const SLAlbumSort*p,int a,int b){if(p->mode==1)return a>b;if(p->mode>=2){unsigned x=p->mode==2?p->posts[a].likes:p->posts[a].comment_count,y=p->mode==2?p->posts[b].likes:p->posts[b].comment_count;if(x!=y)return x>y;}return a<b;}
static void slas_order(SLAlbumSort*p){for(int i=0;i<p->count;i++){int j=i;while(j&&slas_before(p,i,p->order[j-1])){p->order[j]=p->order[j-1];j--;}p->order[j]=i;}}
static void slas_path(char path[256],const SLAlbumSort*p,int page){snprintf(path,256,SLF_DIR "/atlas-%s-%d.jpg",slf_index.libs[p->lib].id,page);}
static bool slas_cancelled(void){return __atomic_load_n(&slf_cancel,__ATOMIC_ACQUIRE)!=0;}
static void slas_progressSet(int n){__atomic_store_n(&slas_progress,n,__ATOMIC_RELEASE);}
static bool slas_atlas(CURL*c,const SLAlbumSort*p,int page,bool download){char path[256];slas_path(path,p,page);const SLFPost*a=&p->atlas[page];SLFSink b={malloc(a->bytes),0,a->bytes};if(!b.data)return false;bool ok=slf_read(path,&b)&&slf_hash(&b,a);if(!ok&&download&&c&&!slas_cancelled())ok=slf_get(c,a->image,&b)&&slf_hash(&b,a)&&slf_write(path,&b);free(b.data);return ok;}
static bool slas_scan(CURL*c,SLFSink*b){SLAlbumSort*p=slas_plan;if(!p||!c)return false;const SLFLibrary*l=&slf_index.libs[p->lib];p->count=0;p->missingCount=p->missingBytes=0;for(int i=0;i<p->pages;i++){if(slas_cancelled())return false;char rel[230];snprintf(rel,sizeof(rel),"api/v2/page?library=%s&page=%d&revision=%u",l->id,i,p->revision);int count=(int)l->count-i*20;if(count>20)count=20;if(!slf_get(c,rel,b)||!slf_parse((char*)b->data,b->n,&slf_pending)||slf_pending.revision!=p->revision||slf_pending.count!=count||!slf_pending.hasAtlas)return false;p->atlas[i]=slf_pending.atlas;for(int k=0;k<count;k++){SLFPost*v=&slf_pending.posts[k];if(p->mode==3&&!v->hasCommentCount)return false;for(int j=0;j<p->count;j++)if(!strcmp(p->posts[j].id,v->id))return false;p->posts[p->count++]=*v;}if(!slas_atlas(NULL,p,i,false)){p->missingCount++;p->missingBytes+=p->atlas[i].bytes;}slas_progressSet(100*(i+1)/p->pages);}slas_order(p);return true;}
/* Decode one source atlas at a time directly into the output tiles. Copy the
 * full padded cells, preserving gutters and the original 124x92 UVs. */
static bool slas_copy(const SLAlbumSort*p,int src,int page,unsigned char*out){char path[256];slas_path(path,p,src);FILE*f=fopen(path,"rb");if(!f)return false;struct jpeg_decompress_struct j={0};ShareJpegError e={0};volatile bool made=false,ok=false;int map[20];for(int i=0;i<20;i++)map[i]=-1;for(int i=0;i<20&&page*20+i<p->count;i++){int k=p->order[page*20+i];if(k/20==src)map[k%20]=i;}j.err=jpeg_std_error(&e.pub);e.pub.error_exit=shareJpegFatal;e.pub.emit_message=shareJpegMessage;if(setjmp(e.jump))goto done;jpeg_create_decompress(&j);made=true;jpeg_stdio_src(&j,f);if(jpeg_read_header(&j,TRUE)!=JPEG_HEADER_OK||j.image_width!=512||j.image_height!=512)goto done;j.out_color_space=JCS_RGB;if(!jpeg_start_decompress(&j)||j.output_components!=3)goto done;unsigned char row[512*3];while(j.output_scanline<512){unsigned y=j.output_scanline;JSAMPROW r=row;if(slas_cancelled()||jpeg_read_scanlines(&j,&r,1)!=1)goto done;if(y>=480)continue;for(int col=0;col<4;col++){int dst=map[(y/96)*4+col];if(dst<0)continue;unsigned dy=(dst/4)*96+y%96,dx=(dst%4)*128;for(unsigned x=0;x<128;x++){const unsigned char*s=row+3*(col*128+x);unsigned char*d=out+slas_offset(dx+x,dy);d[0]=255;d[1]=s[2];d[2]=s[1];d[3]=s[0];}}}ok=jpeg_finish_decompress(&j)&&!e.warnings;done:if(made)jpeg_destroy_decompress(&j);fclose(f);return ok;}
static bool slas_compose(const SLAlbumSort*p,int page){if(!p||page<0||page>=p->pages)return false;unsigned mask=0;for(int i=page*20;i<p->count&&i<(page+1)*20;i++)mask|=1u<<(p->order[i]/20);slas_pixels=malloc(512*512*4);if(!slas_pixels)return false;memset(slas_pixels,0,512*512*4);for(int i=0;i<p->pages;i++)if(mask&(1u<<i)){if(!slas_atlas(NULL,p,i,false)||!slas_copy(p,i,page,slas_pixels)){free(slas_pixels);slas_pixels=NULL;return false;}}memset(&slf_pending,0,sizeof(slf_pending));slf_pending.revision=p->revision;slf_pending.hasAtlas=true;for(int i=page*20;i<p->count&&i<(page+1)*20;i++)slf_pending.posts[slf_pending.count++]=p->posts[p->order[i]];return true;}
static bool slas_download(CURL*c){SLAlbumSort*p=slas_plan;if(!p)return false;for(int i=0;i<p->pages;i++){if(slas_cancelled()||!slas_atlas(c,p,i,true))return false;slas_progressSet(100*(i+1)/p->pages);}return true;}

/* Keep reactions consistent when visiting the same sorted slot later. Ordering
 * remains a snapshot until the user applies a fresh sort. */
static void slas_syncPost(const SLFPost*post){if(!slas_active)return;for(int i=0;i<slas_active->count;i++)if(!strcmp(slas_active->posts[i].id,post->id)){slas_active->posts[i].likes=post->likes;slas_active->posts[i].liked=post->liked;slas_active->posts[i].commented=post->commented;return;}}
