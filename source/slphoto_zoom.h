#pragma once
/* Photo stop -1 fits a wide image; stop 0 fills height. Positive stops
 * cover the screen and then add 8% overscan. Keep export math unchanged. */
static inline float slphoto_default_zoom(float aspect, bool video)
{
    return !video && aspect > 400.f / 240.f ? -1.f : 0.f;
}

static inline float slphoto_scale(float a, float z, bool video)
{
    if (!(a > 0.01f)) a = 4.f / 3.f;
    const float fit = fminf(1.f, 400.f / (240.f * a));
    const float cover = fmaxf(1.f, 400.f / (240.f * a));
    const float start = video ? fit : 1.f;
    if (z < 0.f) return start + (start - fit) * z;
    if (z <= 1.f) return start + (cover - start) * z;
    return cover * (1.f + .08f * (z - 1.f));
}

static inline float slphoto_percent(float a, float z, bool video)
{
    if (!(a > 0.01f)) a = 4.f / 3.f;
    return 100.f * slphoto_scale(a, z, video) / fminf(1.f, 400.f / (240.f * a));
}
