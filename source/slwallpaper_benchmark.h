#pragma once
/* On-device benchmark. One second of aggregated CPU wall-time data per row.
 * A/B battery comparisons retain the user's configured limits and photos. */
#define SLBENCH_FILE SL_CACHE_ROOT "/diagnostics/wallpaper-benchmark.csv"
#define SLBENCH_DURATION 60000u
static FILE *slbench_file;
static int slbench_slot,slbench_savedEngine,slbench_savedBattery,slbench_savedMenu,slbench_savedSelection;
static bool slbench_savedObservatory;
static unsigned slbench_frames,slbench_topFrames,slbench_expected,slbench_completed;
static u64 slbench_since,slbench_sampleAt,slbench_lastFrame,slbench_maxFrame;
static int slbench_stereoStart;
static void slbench_resetSample(u64 now){
    slbench_sampleAt=now;slbench_frames=slbench_topFrames=0;
    slbench_maxFrame=0;slbench_lastFrame=now;slbench_clearMetrics();
}
static bool slbench_next(u64 now){
    while(++slbench_slot<24){
        int engine=slbench_slot/3;
        if(!wp_visible(engine))continue;
        sw_activateWallpaper(engine);wpu_selection=engine;wpu_battery=slbench_slot%3;
        wpu_smartKey=-1;wpu_qualityTier=0;wpu_forceFrame=true;
        wpu_pauseUntil=0;wpu_touching=wpu_sliderDrag=false;
        fprintf(slbench_file,"# begin %s / %s\n",wpu_names[engine],wpu_battery==0?"normal":wpu_battery==1?"smart":"saver");
        fflush(slbench_file);
        slbench_since=now;slbench_resetSample(now);return true;
    }
    return false;
}
static void slbench_stop(const char *reason){
    if(!slbench_active)return;
    fprintf(slbench_file,"# %s; completed=%u/%u\n",reason,slbench_completed,slbench_expected);
    fclose(slbench_file);slbench_file=NULL;slbench_active=false;
    sw_activateWallpaper(slbench_savedEngine);sw_observatory=slbench_savedObservatory;
    wpu_battery=slbench_savedBattery;sw_menu=slbench_savedMenu;wpu_selection=slbench_savedSelection;
    wpu_smartKey=-1;wpu_qualityTier=0;wpu_forceFrame=true;
}
static void slbench_start(void){
    if(slbench_active||wpu_modal||wpu_touching)return;
    wpu_enter();
    if(wpu_dirty)wpu_saveSettings();
    slbench_file=fopen(SLBENCH_FILE,"w");
    if(!slbench_file){slr_post("Benchmark log unavailable",false);return;}
    slbench_savedEngine=wpu_active();slbench_savedObservatory=sw_observatory;
    slbench_savedBattery=wpu_battery;slbench_savedMenu=sw_menu;slbench_savedSelection=wpu_selection;
    slbench_slot=-1;slbench_completed=slbench_expected=0;
    slbench_stereoStart=osGet3DSliderState()>.02f;
    for(int i=0;i<8;i++)if(wp_visible(i))slbench_expected+=3;
    fprintf(slbench_file,"# StereoLab %s; new3ds=%d; initial_stereo=%d; unlocked_mask=%u; 60s per combination; CPU timings inclusive\n",SL_VERSION,(int)videoHardwareNew3DS,slbench_stereoStart,(unsigned)wp_unlockMask);
    for(int i=0;i<8;i++)if(!wp_visible(i))fprintf(slbench_file,"# skipped locked wallpaper: %s\n",wpu_names[i]);
    fprintf(slbench_file,"wallpaper,battery,segment_ms,window_ms,bottom_submitted_fps,top_submitted_fps,reported_top_fps,max_frame_ms,stereo,quality_tier,smart_rate,normal_limit,saver_limit,signal_status,photo_current,photo_pending,photo_age,photo_blend_age,biome,swirl_noise_ms,swirl_mask_ms,swirl_upload_ms,linear_free_bytes");
    for(int i=0;i<SLB_COUNT;i++)fprintf(slbench_file,",%s_calls,%s_total_ms,%s_peak_ms",slbench_names[i],slbench_names[i],slbench_names[i]);
    fputc('\n',slbench_file);fflush(slbench_file);
    sw_menu=1;slbench_active=true;
    if(!slbench_next(osGetTime()))slbench_stop("no available wallpapers");
}
static void slbench_frame(bool top){
    if(!slbench_active)return;
    u64 now=osGetTime(),dt=now-slbench_lastFrame;slbench_lastFrame=now;
    if(dt>slbench_maxFrame)slbench_maxFrame=dt;
    ++slbench_frames;if(top)++slbench_topFrames;
    u64 window=now-slbench_sampleAt,elapsed=now-slbench_since;
    if(window<1000&&elapsed<SLBENCH_DURATION)return;
    if(!window)return;
    int engine=slbench_slot/3;
    fprintf(slbench_file,"%s,%s,%llu,%llu,%.2f,%.2f,%.2f,%llu,%d,%d,%d,%d,%d,%d,%d,%d,%.2f,%.2f,%d,%.2f,%.2f,%.2f",wpu_names[engine],wpu_battery==0?"normal":wpu_battery==1?"smart":"saver",(unsigned long long)elapsed,(unsigned long long)window,1000.0*slbench_frames/window,1000.0*slbench_topFrames/window,wpu_topFps(),(unsigned long long)slbench_maxFrame,(int)wpu_smartStereo,wpu_qualityTier,wpu_smartRate,wpu_fpsLimits[engine],wpu_saverLimits[engine],(int)sw_signalStatus,(int)dm_current,(int)dm_pending,dm_age,dm_blendAge,slbm_current,sw_lastFieldMs,sw_lastMaskMs,sw_uploadMs);
    fprintf(slbench_file,",%lu",(unsigned long)linearSpaceFree());
    /* ARM11 system timer runs at 268,123,480 ticks/s even in N3DS fast mode. */
    for(int i=0;i<SLB_COUNT;i++){
        SlBenchMetric *m=&slbench_metrics[i];
        fprintf(slbench_file,",%u,%.3f,%.3f",m->calls,m->sum/268123.48,m->peak/268123.48);
    }
    fputc('\n',slbench_file);
    if(fflush(slbench_file)!=0||ferror(slbench_file)){slbench_stop("write failed");return;}
    slbench_resetSample(now);
    if(elapsed>=SLBENCH_DURATION){++slbench_completed;if(!slbench_next(osGetTime()))slbench_stop("complete");}
}
static void slbench_draw(void){
    char line[80];
    C2D_DrawRectSolid(8,6,.999f,304,27,C2D_Color32(25,40,51,240));
    snprintf(line,sizeof line,"Benchmark %u/%u  %s  %s  %us",slbench_completed+1,slbench_expected,wpu_names[slbench_slot/3],wpu_battery==0?"Normal":wpu_battery==1?"Smart":"Saver",(unsigned)((osGetTime()-slbench_since)/1000));
    printTextZ(line,13,8,.999f,.32f,white);printTextZ("B: cancel  |  CSV saved each second",13,20,.999f,.29f,white);
}
