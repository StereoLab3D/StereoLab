#pragma once
/* Wallpaper scheduling and resource visibility. Input, target clears and GPU
 * frame boundaries stay in main.c. Engine-specific math remains in its own
 * module; this is the shared render-thread lifecycle adapter. */
typedef struct {
    bool render, photo, lattice, observatory, signal, downloadPaused;
} SlWallpaperFrame;

/* Retire GPU objects between frames, before incoming allocation or decoding.
 * The top-screen refresh cap must never delay teardown. Keep the catalog and
 * validated shared photo cache, not the inactive engine's working buffers. */
static void slwall_retireInactive(bool visible){
    if(!visible)dm_forgetCatalog();
    bool swirl=visible&&sw_enabled, flake=visible&&sw_flake;
    bool bubbles=visible&&sw_bubbles, fireworks=visible&&sw_fireworks;
    bool signal=visible&&sw_static&&sw_staticSignal;
    bool photo=visible&&(sw_datamosh||(sw_bubbles&&bl_photo)||(sw_fireworks&&fw_photo)||signal);
    bool biome=visible&&!sw_enabled&&!sw_static&&!sw_flake&&!sw_bubbles&&!sw_datamosh&&!sw_lattice&&!sw_observatory&&!sw_fireworks;
    bool observatory=false;
    for(int i=0;i<OB_SLOTS;i++)if(ob_cache[i].ready)observatory=true;
    bool retireSwirl=(!swirl||sw_vector)&&(sw_ready||sw_pixels||sw_meshVerts[0]||sw_meshVerts[1]);
    bool retireFlake=!flake&&fl_ready;
    bool retireBubbles=!bubbles&&(bl_ready||bl_sensor);
    bool retirePhoto=!photo&&dm_storage;
    bool retireBiome=!biome&&slgpu_ready;
    bool retireObservatory=(!visible||!sw_observatory)&&(observatory||ob_skyReady);
    if(retireSwirl||retireFlake||retireBubbles||retirePhoto||retireBiome||retireObservatory){
        sl_gpu_idle();
        if(retireSwirl){sw_meshClose();sw_close();}
        if(retireFlake)fl_close();
        if(retireBubbles)bl_close();
        if(retirePhoto){SLBENCH_CALL(resource_release,dm_closeMode(visible&&!sls_active));dm_warmed=false;}
        if(retireBiome)slgpuClose();
        if(retireObservatory)ob_close();
        slmem_event("inactive_wallpaper_released");
    }
    if(!swirl)swv_close();
    if(!fireworks&&fw_last)fw_close();
    if(!visible||!sw_lattice)lf_close();
}
static void slwall_releaseForGallery(void){
    slwall_retireInactive(false);
    /* Static artwork is also used by loading/notification UI; leave it alone
     * here and let the existing loading-screen lifetime rules retire it. */
    slmem_event("gallery_entry_before_decode");
}

static float slwall_stickBoost(circlePosition cstick, bool horizontalFallback) {
    if (abs(cstick.dy) > 25) {
        float amount = 4.f * fminf(1.f, abs(cstick.dy) / 150.f);
        return cstick.dy < 0 ? -amount : 1.f + amount;
    }
    return horizontalFallback ? 1.f + 4.f * fminf(1.f, abs(cstick.dx) / 150.f) : 1.f;
}

static SlWallpaperFrame slwall_prepare(circlePosition cstick, u32 down, u32 held, u32 up) {
    static bool wasSplash = false;
    static float lastSlider = -1.f;
    static u64 photoSplashSince = 0, lastPhotoWork = 0, lastInput = 0;
    bool splash = !inGallery && !sls_active && !slh_debug;
    static bool wasDownloading=false;
    bool downloading=splash&&slf_updateBusy()&&slf_job==12;
    if(downloading){
        u64 now=osGetTime();
        /* No top submission, no simulation, no decode or Smart training during OTA. */
        sw_last=fl_last=bl_last=dm_clockAt=ob_last=lf_last=0;
        if(fw_last)fw_last=now;
        slbm_lastMs=now;
        wpu_adaptAt=wpu_renderAt=now;wpu_goodWindows=wpu_stableWindows=0;
        wasDownloading=true;
        return (SlWallpaperFrame){.downloadPaused=true};
    }
    if(wasDownloading){wasDownloading=false;wpu_forceFrame=true;}
    bool visible = !inGallery && (!sls_active || sls_age < 1.05f);
    slwall_retireInactive(visible);
    float slider = osGet3DSliderState();
    wpu_smartStereo = slider > .02f;
    bool force = (!wasSplash && splash) || fabsf(slider - lastSlider) > .02f || (slider>0.f)!=(lastSlider>0.f) ||
        slr_front.shown > 0 || slr_back.shown > 0 || slstatic_notice.shown > 0;
    bool render = wpu_due(osGetTime(), splash, force);
    wasSplash = splash;
    if (render) lastSlider = slider;

    bool signal = sw_static && sw_staticSignal;
    bool photoOnly = (sw_bubbles && bl_photo) || (sw_fireworks && fw_photo) || signal;
    SlWallpaperFrame f = {
        .render = render,
        .photo = visible && (sw_datamosh || photoOnly),
        .lattice = visible && sw_lattice,
        .observatory = visible && sw_observatory,
        .signal = signal,
    };
    bool fireworks = visible && sw_fireworks;

    /* Keep the original shared palette and biome clock semantics. */
    if (render) {
        if (visible) {
            if (sw_enabled || sw_flake || sw_bubbles) {
                if (!sls_active) {
                    float boost = slwall_stickBoost(cstick, true);
                    SLBENCH_CALL(sw_tick, sw_tick(sw_enabled ? boost : 1.f));
                    if (sw_flake) SLBENCH_CALL(fl_tick, fl_tick(boost));
                } else {
                    sw_last = fl_last = 0;
                }
            } else {
                sw_last = 0;
                if (!sw_static && !sw_datamosh) {
                    SLBENCH_CALL(slbm_tick, slbm_tick());
                    if (!sw_lattice && !sw_observatory && !sw_fireworks)
                        SLBENCH_CALL(slbm_simulationTick, slbm_simulationTick());
                }
            }
        } else {
            sw_last = fl_last = 0;
        }
        if (fireworks) {
            if (!sls_active || sls_leaving) SLBENCH_CALL(fw_tick, fw_tick(videoHardwareNew3DS));
            else SLBENCH_CALL(fw_advance, fw_advance(videoHardwareNew3DS, false));
        } else if (fw_last) {
            fw_close();
        }
        if (f.observatory && !sls_active) SLBENCH_CALL(ob_tick, ob_tick(slwall_stickBoost(cstick, false)));
        else ob_last = 0;
        if (f.lattice && !sls_active) SLBENCH_CALL(lf_tick, lf_tick(videoHardwareNew3DS, slwall_stickBoost(cstick, false)));
        else lf_last = 0;
    }

    /* Photo filesystem and JPEG work stays outside an open GPU frame. */
    u64 now = osGetTime();
    if (inGallery || sls_active) photoSplashSince = 0;
    else if (!photoSplashSince) photoSplashSince = now;
    if (down || held || up) lastInput = now;
    bool workAllowed = photoSplashSince && now - photoSplashSince >= 1800u &&
        now - lastInput >= 120u && now - lastPhotoWork >= (dm_discovered ? 45u : 180u) &&
        !sl_app_suspended && !sls_active;
    if (f.photo && (dm_photoOnly != photoOnly || dm_signalOnly != signal)) {
        /* A mode switch may free textures used by the preceding frame. */
        if (dm_photoAltN) sl_gpu_idle();
        SLBENCH_CALL(dm_setMode, dm_setMode(photoOnly, signal));
    }
    dm_warmOnly = false;
    if (f.photo && !wpu_paused(now)) SLBENCH_CALL(dm_clock, dm_clock());
    else dm_clockAt = 0;
    if (f.photo && workAllowed && render && !wpu_paused(now)) {
        lastPhotoWork = now;
        SLBENCH_CALL(dm_tick, dm_tick());
    }
    return f;
}

/* Called only inside a successfully opened GPU frame. Inactive engines
 * were retired before opening the frame; update only the active engine. */
static void slwall_updateGpu(SlWallpaperFrame f) {
    if(f.downloadPaused)return;
    /* Sliced Swirl jobs can advance on bottom-only frames in Smart mode.
     * This prevents a low submission cap starving the field generator. */
    if(!f.render){
        if(wpu_battery==1&&!inGallery&&!sls_active&&sw_enabled&&slsc_fps>=55.f&&!wpu_paused(osGetTime())){
            if(sw_vector&&swv_building)SLBENCH_CALL(swv_render,swv_render());
            else if(!sw_vector&&sw_job)SLBENCH_CALL(sw_render,sw_render());
        }
        return;
    }
    bool visible = !inGallery && (!sls_active || sls_age < 1.05f);
    if (visible && sw_enabled) {
        if (sw_vector) { SLBENCH_CALL(swv_render, swv_render()); }
        else { swv_close(); SLBENCH_CALL(sw_render, sw_render()); }
    }
    if (visible && sw_flake) SLBENCH_CALL(fl_render, fl_render(videoHardwareNew3DS));
    if (visible && sw_bubbles) {
        if (!sls_active) SLBENCH_CALL(bl_tick, bl_tick());
        else bl_last = 0;
    }
    if (f.photo) {
        if (f.signal) SLBENCH_CALL(dm_signalUpdate, dm_signalUpdate());
        else SLBENCH_CALL(dm_update, dm_update(videoHardwareNew3DS));
    }

}

/* Called after the application has drained the GPU on shutdown. */
static void slwall_releaseAll(void) {
    slstatic_free();
    swv_close(); sw_meshClose(); sw_close();
    fl_close(); bl_close(); dm_close(); lf_close(); ob_close(); fw_close();
    if (slpng_mixReady) { C3D_TexDelete(&slpng_mixTex); slpng_mixReady = false; }
    slgpuClose();
}
