#!/usr/bin/env python3
"""Compile actual new popup UI using host GPU/network stubs; exercise modal state."""
from pathlib import Path
import subprocess,tempfile
root=Path(__file__).resolve().parents[1]
pre=(root/'tools/test_social_host.py').read_text().split("pre=r'''",1)[1].split("'''",1)[0]
s=(root/'source/slsocial.h').read_text()
extra=r'''
#include <time.h>
typedef uint16_t u16;
static u32 dark=0,white=0;static u64 slh_last,slh_noticeUntil;
static bool uiReady[20];static C3D_Tex uiTex[20];
#define printCentered(...) ((void)0)
#define drawFilterWindow(...) ((void)0)
#define drawPopupTile(...) ((void)0)
#define SP_POP_LEFT_PILL_RED 0
#define SP_POP_CENTER_PILL_RED 1
#define SP_POP_RIGHT_PILL_RED 2
#define SLF_DIR "."
typedef struct{unsigned char*data;size_t n,cap;}SLFSink;
static bool slf_read(const char*p,SLFSink*b){FILE*f=fopen(p,"rb");if(!f)return false;b->n=fread(b->data,1,b->cap,f);fclose(f);return true;}
static bool slf_write(const char*p,SLFSink*b){FILE*f=fopen(p,"wb");if(!f)return false;bool ok=fwrite(b->data,1,b->n,f)==b->n;fclose(f);return ok;}
static void slf_authLoad(void){}
static SLCList slc_inbox,slc_comments,slc_pending;static int slc_completed,slc_success;static int slf_wanted;static char slc_target[65];
static bool slc_cachedComments(const char*id,SLCList*out){return false;}
static bool slc_fetchInbox(const char*n){return true;}static bool slc_fetchComments(const char*k,const char*i,unsigned p){return true;}static bool slc_sendComment(const char*k,const char*i,const char*b,const char*n){return true;}
#define SLF_NATIVE_NETWORK 1
#include "slnotification_state.h"
'''
s=s.replace('#include "slcommunity_ui.h"',extra+'\n#include "slcommunity_ui.h"')
post=r'''
int main(void){
 const char*j="{\"items\":[{\"id\":\"11111111-1111-1111-1111-111111111111\",\"title\":\"Hello\",\"body\":\"News\",\"created\":1}],\"accepted\":[{\"id\":\"22222222-2222-2222-2222-222222222222\",\"created\":2}]}";
 assert(slc_parse(j,strlen(j),&slc_inbox,true));assert(slc_inbox.count==2&&slc_inbox.items[0].accepted);
 strcpy(slf_userId,"12345678");slc_loadSeen();slc_rebuildInbox();assert(slc_visibleCount==2);slc_mode=1;slc_activate(1);assert(slc_read==0&&slc_focus==9);assert(slc_flags(slc_inbox.items[0].id)==1);assert(slc_enabled(3)&&slc_hit(120,135)==3);slc_activate(3);assert(slc_read==1&&slc_bodyPage==0);slc_activate(1);assert(slc_read==0);slc_activate(9);slc_activate(0);assert(slc_visibleCount==1);slc_seenOwner[0]=0;slc_loadSeen();assert(slc_flags(slc_inbox.items[0].id)==3);
 assert(slc_allowRefresh());assert(!slc_allowRefresh());slc_lastAttempt=(unsigned)time(NULL)-301;slc_refreshTimes[0]=slc_lastAttempt;assert(slc_allowRefresh());assert(!slc_allowRefresh());
 const char*batch="{\"comment_owner\":\"12345678\",\"comment_sets\":{\"photo\":{\"page\":0,\"pages\":1,\"items\":[{\"id\":\"11111111-1111-1111-1111-111111111111\",\"title\":\"A\",\"body\":\"Body\",\"created\":1}]}}}";assert(slc_batch(batch,strlen(batch),"photo","12345678",&slc_allComments));assert(slc_allComments.count==1);assert(!slc_batch(batch,strlen(batch),"photo","87654321",&slc_allComments));slc_mode=2;slc_comments.count=1;slc_comments.pages=1;strcpy(slc_comments.items[0].body,"This is a long comment with many words. It needs enough text to wrap across three lines and expand into a second popup when selected.");assert(slc_lines(slc_comments.items[0].body,135)>3);slc_activate(0);assert(slc_expanded==0);slc_activate(7);assert(slc_expanded==-1);slc_focus=0;slc_input(KEY_DDOWN,0,0);assert(slc_focus==3);slc_close();assert(!slc_mode);
 unsigned before=wp_unlockMask,seen=slc_seenCount;SLCList old=slc_inbox;slc_previewRewards();assert(slc_mode==3);slc_previewOpen(3);assert(slc_mode==1&&slc_previewSaved&&slc_visibleCount==3);assert(!strcmp(slc_inbox.items[0].title,"TEST: Datamosh"));assert(strstr(slc_inbox.items[0].body,"approved comments"));slc_activate(1);assert(slc_flags(slc_inbox.items[0].id)==1);slc_activate(9);slc_activate(0);assert(slc_visibleCount==2);slc_close();assert(!slc_previewSaved&&!memcmp(&old,&slc_inbox,sizeof(old))&&wp_unlockMask==before&&seen==slc_seenCount);slc_previewRewards();slc_previewOpen(3);assert(slc_visibleCount==3);slc_close();wp_unlockMask=7;strcpy(slf_rewardNotes.reason[0],"having 5 approved photos");slf_rewardNotes.date[0]=100;slc_rebuildInbox();assert(slc_inbox.count==old.count+3);assert(strstr(slc_inbox.items[0].body,"having 5 approved photos"));slc_rebuildInbox();assert(slc_inbox.count==old.count+3);wp_unlockMask=before;
 puts("PASS: actual popup compilation, inbox ordering, local read/delete persistence, five-minute cooldown, long comment expansion and focus");
}
'''
with tempfile.TemporaryDirectory() as d:
 p=Path(d)/'test.c';p.write_text(pre+s+post);exe=Path(d)/'test'
 subprocess.run(['cc','-std=c11','-O2','-I',str(root/'source'),str(p),'-lm','-o',str(exe)],check=True)
 subprocess.run([str(exe)],cwd=d,check=True)
