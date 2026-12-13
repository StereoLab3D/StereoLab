/* Bounded message parser shared by 3DS worker and desktop regression tests. */
#ifndef SLC_DATA_H
#define SLC_DATA_H
#define SLC_MAX 60
#define SLC_BODY 801
typedef struct {char id[37],title[81],body[SLC_BODY],state[12];unsigned created;bool accepted;} SLCItem;
typedef struct {SLCItem items[SLC_MAX];int count;unsigned page,pages;} SLCList;
static bool slc_item(SLFJson*j,SLCItem*i,bool accepted){char k[40];memset(i,0,sizeof(*i));if(!slfj_take(j,'{'))return false;do{if(!slfj_str(j,k,sizeof(k))||!slfj_take(j,':'))return false;
 if(!strcmp(k,"id")){if(!slfj_str(j,i->id,sizeof(i->id)))return false;}
 else if(!strcmp(k,"title")){if(!slfj_str(j,i->title,sizeof(i->title)))return false;}
 else if(!strcmp(k,"body")){if(!slfj_str(j,i->body,sizeof(i->body)))return false;}
 else if(!strcmp(k,"state")){if(!slfj_str(j,i->state,sizeof(i->state)))return false;}
 else if(!strcmp(k,"created")){if(!slfj_num(j,&i->created))return false;}
 else if(!slfj_skip(j))return false;
 }while(slfj_take(j,','));if(!slfj_take(j,'}')||strlen(i->id)!=36||strspn(i->id,"0123456789abcdef-")!=36||!i->created)return false;
 i->accepted=accepted;if(accepted){strcpy(i->title,"SUBMISSION ACCEPTED!");strcpy(i->body,"Your photo submission has been accepted. Thank you for sharing your 3D photography with the StereoLab community!");}return i->title[0]&&i->body[0];}
static bool slc_parse(const char*s,size_t n,SLCList*out,bool inbox){SLFJson j={s,s+n,0};char k[40];bool items=false;memset(out,0,sizeof(*out));out->pages=1;if(!slfj_take(&j,'{'))return false;do{if(!slfj_str(&j,k,sizeof(k))||!slfj_take(&j,':'))return false;
 if(!strcmp(k,"items")||(inbox&&!strcmp(k,"accepted"))){bool a=!strcmp(k,"accepted");if(!a){if(items)return false;items=true;}if(!slfj_take(&j,'['))return false;if(!slfj_take(&j,']')){do{if(out->count>=SLC_MAX||!slc_item(&j,&out->items[out->count],a))return false;out->count++;}while(slfj_take(&j,','));if(!slfj_take(&j,']'))return false;}}
 else if(!strcmp(k,"page")){if(!slfj_num(&j,&out->page))return false;}
 else if(!strcmp(k,"pages")){if(!slfj_num(&j,&out->pages))return false;}
 else if(!slfj_skip(&j))return false;
 }while(slfj_take(&j,','));if(!slfj_take(&j,'}'))return false;slfj_ws(&j);if(!items||j.p!=j.end||!out->pages||out->page>=out->pages||(!inbox&&out->count>SLC_MAX))return false;
 if(inbox)for(int i=1;i<out->count;i++){SLCItem v=out->items[i];int p=i;while(p>0&&out->items[p-1].created<v.created){out->items[p]=out->items[p-1];p--;}out->items[p]=v;}
 return true;}
/* Page metadata is shared with the atlas manifest. Only open comments for the same account. */
static bool slc_batch(const char*s,size_t n,const char*id,const char*owner,SLCList*out){SLFJson j={s,s+n,0};char k[80],user[9]={0};bool found=false,haveOwner=false;if(!slfj_take(&j,'{'))return false;do{if(!slfj_str(&j,k,sizeof(k))||!slfj_take(&j,':'))return false;if(!strcmp(k,"comment_owner")){if(!slfj_str(&j,user,sizeof(user)))return false;haveOwner=true;}else if(!strcmp(k,"comment_sets")){if(!slfj_take(&j,'{'))return false;if(!slfj_take(&j,'}')){do{if(!slfj_str(&j,k,sizeof(k))||!slfj_take(&j,':'))return false;slfj_ws(&j);const char*start=j.p;if(!slfj_skip(&j))return false;if(!strcmp(k,id)){if(!slc_parse(start,j.p-start,out,false))return false;found=true;}}while(slfj_take(&j,','));if(!slfj_take(&j,'}'))return false;}}else if(!slfj_skip(&j))return false;}while(slfj_take(&j,','));return slfj_take(&j,'}')&&haveOwner&&found&&!strcmp(user,owner);}
#endif
