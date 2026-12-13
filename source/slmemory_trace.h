#pragma once
/* Main-thread-only diagnostics. No allocation, personal paths or per-frame SD
 * writes. Keep the previous session so an unexpected return to the loader can
 * be investigated on the next launch. Linear heap is not the C malloc heap. */
#define SLMEM_PATH SL_CACHE_ROOT "/diagnostics/memory-session.csv"
#define SLMEM_PREVIOUS SL_CACHE_ROOT "/diagnostics/memory-session.previous.csv"
#define SLMEM_MAX_ROWS 512u
static unsigned slmem_rows;
static bool slmem_enabled;
static void slmem_beginSession(void){
    slmem_rows=0;slmem_enabled=false;
    /* FAT rename cannot reliably replace a destination. Retain current log if
     * rotation fails rather than truncating a potentially useful crash trace. */
    if(access(SLMEM_PATH,F_OK)==0){
        remove(SLMEM_PREVIOUS);
        if(rename(SLMEM_PATH,SLMEM_PREVIOUS)!=0)return;
    }
    FILE *f=fopen(SLMEM_PATH,"w");
    if(!f)return;
    bool ok=fputs("time_ms,event,linear_free_bytes\n",f)>=0;
    if(fclose(f)!=0)ok=false;
    slmem_enabled=ok;
}
static void slmem_event(const char *event){
    if(!slmem_enabled||slmem_rows>=SLMEM_MAX_ROWS||sl_app_suspended)return;
    FILE *f=fopen(SLMEM_PATH,"a");
    if(!f){slmem_enabled=false;return;}
    bool ok=fprintf(f,"%llu,%s,%lu\n",(unsigned long long)osGetTime(),event,(unsigned long)linearSpaceFree())>=0;
    if(fclose(f)!=0)ok=false;
    if(!ok)slmem_enabled=false;
    else ++slmem_rows;
}
