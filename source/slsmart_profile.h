#pragma once
/* Learned runtime quality, separate from artistic settings and presets.
 * The optional tagged tail in wallpaper-ui.cfg is backward compatible. */
#define SL_SMART_WALLPAPERS 8
#define SL_SMART_CONTEXTS 2
#define SL_SMART_TAG 85

typedef struct { int rate, tier; } SLSmartProfile;
static SLSmartProfile slsmart_profiles[SL_SMART_WALLPAPERS][SL_SMART_CONTEXTS];
static bool slsmart_valid(int rate, int tier) {
    return rate >= 5 && rate <= 40 && rate % 5 == 0 && tier >= 0 && tier <= 4;
}
static SLSmartProfile slsmart_get(int wallpaper, int stereo) {
    SLSmartProfile p = slsmart_profiles[wallpaper][stereo];
    return slsmart_valid(p.rate, p.tier) ? p : (SLSmartProfile){40, 0};
}
static bool slsmart_remember(int wallpaper, int stereo, int rate, int tier) {
    if (!slsmart_valid(rate, tier)) return false;
    SLSmartProfile *p = &slsmart_profiles[wallpaper][stereo];
    if (p->rate == rate && p->tier == tier) return false;
    *p = (SLSmartProfile){rate, tier};
    return true;
}
static void slsmart_read(FILE *f) {
    int tag;
    SLSmartProfile next[SL_SMART_WALLPAPERS][SL_SMART_CONTEXTS] = {0};
    if (fscanf(f, "%d", &tag) != 1 || tag != SL_SMART_TAG) return;
    for (int i = 0; i < SL_SMART_WALLPAPERS; ++i)
        for (int j = 0; j < SL_SMART_CONTEXTS; ++j) {
            int rate, tier;
            if (fscanf(f, "%d %d", &rate, &tier) != 2) return;
            if (slsmart_valid(rate, tier)) next[i][j] = (SLSmartProfile){rate, tier};
        }
    memcpy(slsmart_profiles, next, sizeof next);
}
static bool slsmart_write(FILE *f) {
    if (fprintf(f, "%d\n", SL_SMART_TAG) < 0) return false;
    for (int i = 0; i < SL_SMART_WALLPAPERS; ++i)
        for (int j = 0; j < SL_SMART_CONTEXTS; ++j) {
            SLSmartProfile p = slsmart_profiles[i][j];
            if (fprintf(f, "%d %d\n", p.rate, p.tier) < 0) return false;
        }
    return true;
}
