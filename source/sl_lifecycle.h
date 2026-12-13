#ifndef SL_LIFECYCLE_H
#define SL_LIFECYCLE_H
/* Main-thread APT state. Citro3D drains its render queue on ONSUSPEND,
   then disables VBlank callbacks. A close can arrive without ONRESTORE.
   Never wait for VBlank in that state. Do not do I/O in APT hooks. */
static bool sl_app_suspended=false,sl_app_closing=false,sl_app_restored=false;
static aptHookCookie sl_app_hook;
static void sl_app_event(APT_HookType event,void *unused){
    (void)unused;
    if(event==APTHOOK_ONSUSPEND)sl_app_suspended=true;
    else if(event==APTHOOK_ONRESTORE){sl_app_suspended=false;sl_app_restored=true;}
}
static void sl_app_install(void){aptHook(&sl_app_hook,sl_app_event,NULL);}
static void sl_app_uninstall(void){aptUnhook(&sl_app_hook);}
static bool sl_app_poll(void){
    if(sl_app_closing)return false;
    if(!aptMainLoop()){sl_app_closing=true;return false;}
    return true;
}
/* Between frames only. FrameBegin(0) drains the previous GPU queue without
   waiting for display VBlank; pair with FrameEnd to leave no frame open.
   When suspended the Citro3D APT hook already drained that queue. */
static void sl_gpu_idle(void){
    if(sl_app_suspended)return;
    if(C3D_FrameBegin(0))C3D_FrameEnd(0);
}
/* Bounded diagnostic file, overwritten on each shutdown, no per-frame writes.
   Close after each stage so a hang can be located on the next boot. */
static void sl_shutdown_log(const char *stage,bool first){
    FILE *f=fopen("sdmc:/3ds/StereoLab/cache/diagnostics/shutdown.txt",first?"w":"a");
    if(!f)return;
    fprintf(f,"%llu %s suspended=%d\n",(unsigned long long)osGetTime(),stage,sl_app_suspended?1:0);
    fclose(f);
}
#endif
