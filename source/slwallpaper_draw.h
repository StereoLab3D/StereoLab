#pragma once
/* Shared wallpaper eye composition. The caller clears the target and owns
 * frame begin/end; this routine owns per-eye GPU state and layer order. */
static void slwall_drawEye(bool right) {
    C3D_RenderTarget *target = right ? topRightTarget : topTarget;
    if (inGallery) {
        C2D_Prepare();
        C2D_SceneBegin(target);
        drawTop(right);
        return;
    }
    if (!sls_active || sls_age < 1.05f) {
        if (!sw_enabled && !sw_static && !sw_flake && !sw_bubbles &&
            !sw_datamosh && !sw_lattice && !sw_observatory && !sw_fireworks)
            sl3dDraw(right);
        if (right) slprof_frameDone();
        C3D_DepthTest(false, GPU_ALWAYS, GPU_WRITE_COLOR);
        C2D_Prepare();
        C2D_SceneBegin(target);
        if (sw_static) {
            slstatic_drawNoise(right, slsocial_flatten);
            if (sw_staticSignal) dm_signalDraw(right, sw_staticDepth);
        } else if (sw_flake) {
            fl_draw(right);
        } else if (sw_bubbles) {
            C2D_Flush();
            C3D_DepthTest(false, GPU_ALWAYS, GPU_WRITE_COLOR);
            if (bl_photo) dm_draw(right);
            else C2D_DrawRectSolid(0, 0, .01f, 400, 240, C2D_Color32(0,0,0,255));
            if (bl_vignette) bl_drawVignette();
            bl_draw(right);
        } else if (sw_datamosh) {
            if (dm_current && dm_texN == 2) dm_draw(right);
            else slstatic_drawNoise(right, slsocial_flatten);
        } else if (sw_lattice) {
            lf_draw(right);
        } else if (sw_fireworks) {
            fw_background(right);
            fw_drawPass(right, 0);
        } else if (sw_observatory) {
            ob_draw(right);
        } else if (sw_enabled && !swv_draw(right) && !sw_drawMesh(right)) {
            sw_draw(right);
        }
        if (sw_fireworks) {
            slpng_drawFrame(right);
            fw_drawPass(right, 1);
            slpng_drawLogo(right);
            fw_drawPass(right, 2);
        } else {
            slpng_drawEye(right);
        }
        if (sw_observatory) ob_drawForeground(right);
    } else {
        C2D_TargetClear(target, C2D_Color32(0,0,0,255));
        C2D_Prepare();
        C2D_SceneBegin(target);
    }
    if (sls_active) sls_top(right);
}
