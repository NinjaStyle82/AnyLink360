#pragma once

// AnyLink 360 Manager: matematicas puras de video/layout/texto para Xbox 360.
// Probado en host con la matriz SD/HD 4:3/16:9 y modos extremos (0x0, t240).
// Sin dependencias de D3D9 ni de XTL para poder ejecutar pruebas unitarias.

struct ManagerVideoModeIn {
    unsigned int width;
    unsigned int height;
    bool wideScreen;
};

struct ManagerLayoutInfo {
    int width;
    int height;
    float aspect;
    bool is4x3;
    float scaleX;
    float scaleY;
    float uiScale;
    float textScaleFloor;
    float safeMarginX;
    float safeMarginY;
};

struct ManagerTextFitResult {
    bool canDraw;
    bool truncated;
    float scale;
    int maxChars;
};

static inline bool Manager_FiniteF(float v) {
    return (v == v) && ((v - v) == 0.0f);
}

static inline int Manager_AlignDim8(int v) {
    if (v <= 0) return 0;
    const int a = v & ~7;
    return (a > 0) ? a : 0;
}

static inline bool Manager_ValidCurrentMode(unsigned int w, unsigned int h) {
    return (w >= 640u && w <= 1920u && h >= 480u && h <= 1080u);
}

// Escalera segura: modo actual saneado/alineado -> 1280x720 -> 640x480.
// Devuelve 1..3 candidatos unicos; nunca devuelve 0 ni dimensiones negativas.
static inline int Manager_BuildBackbufferCandidates(const ManagerVideoModeIn& vm, int out[3][2]) {
    int n = 0;
    if (Manager_ValidCurrentMode(vm.width, vm.height)) {
        int w = Manager_AlignDim8(static_cast<int>(vm.width));
        int h = Manager_AlignDim8(static_cast<int>(vm.height));
        if (w < 640) w = 640;
        if (w > 1920) w = 1920;
        if (h < 480) h = 480;
        if (h > 1080) h = 1080;
        if (w > 0 && h > 0) {
            out[n][0] = w;
            out[n][1] = h;
            ++n;
        }
    }
    bool has720 = false;
    for (int i = 0; i < n; ++i) {
        if (out[i][0] == 1280 && out[i][1] == 720) has720 = true;
    }
    if (!has720 && n < 3) {
        out[n][0] = 1280;
        out[n][1] = 720;
        ++n;
    }
    bool has480 = false;
    for (int i = 0; i < n; ++i) {
        if (out[i][0] == 640 && out[i][1] == 480) has480 = true;
    }
    if (!has480 && n < 3) {
        out[n][0] = 640;
        out[n][1] = 480;
        ++n;
    }
    if (n == 0) {
        out[0][0] = 1280;
        out[0][1] = 720;
        n = 1;
    }
    return n;
}

static inline ManagerLayoutInfo Manager_ComputeLayout(int w, int h, bool wideScreen) {
    ManagerLayoutInfo info;
    bool valid = (w >= 320 && w <= 1920 && h >= 240 && h <= 1080);
    if (!valid) {
        w = 1280;
        h = 720;
        wideScreen = true; // fallback 16:9 seguro si XGetVideoMode devolvio basura
    }
    info.width = w;
    info.height = h;
    info.aspect = static_cast<float>(w) / static_cast<float>(h);
    if (!Manager_FiniteF(info.aspect) || info.aspect <= 0.01f) info.aspect = 16.0f / 9.0f;
    // 4:3 si la consola no esta en modo wide o si la relacion fisica es 4:3
    // (640x480, 1024x768, etc.). 848x480/1280x720/1920x1080 quedan 16:9.
    info.is4x3 = (!wideScreen) || (info.aspect < 1.5f);
    info.scaleX = static_cast<float>(w) / 1280.0f;
    info.scaleY = static_cast<float>(h) / 720.0f;
    if (!Manager_FiniteF(info.scaleX) || info.scaleX <= 0.0f) info.scaleX = 1.0f;
    if (!Manager_FiniteF(info.scaleY) || info.scaleY <= 0.0f) info.scaleY = 1.0f;
    info.uiScale = (info.scaleX < info.scaleY) ? info.scaleX : info.scaleY;
    if (!Manager_FiniteF(info.uiScale) || info.uiScale <= 0.01f) info.uiScale = 1.0f;
    info.textScaleFloor = (w <= 900 || h <= 650) ? 1.0f : 0.9f;
    info.safeMarginX = static_cast<float>(w) * 0.05f;
    info.safeMarginY = static_cast<float>(h) * 0.05f;
    if (!Manager_FiniteF(info.safeMarginX) || info.safeMarginX < 1.0f) info.safeMarginX = 1.0f;
    if (!Manager_FiniteF(info.safeMarginY) || info.safeMarginY < 1.0f) info.safeMarginY = 1.0f;
    return info;
}

static inline float Manager_ClampScale(float scale, float floorVal) {
    if (!Manager_FiniteF(floorVal) || floorVal <= 0.05f) floorVal = 1.0f;
    if (floorVal > 8.0f) floorVal = 8.0f;
    if (!Manager_FiniteF(scale) || !(scale >= floorVal)) scale = floorVal;
    if (scale > 8.0f) scale = 8.0f;
    return scale;
}

static inline float Manager_EffectiveTextScale(float scale, float textScaleFloor, bool is4x3) {
    scale = Manager_ClampScale(scale, textScaleFloor);
    if (is4x3) scale *= 0.93f;
    return scale;
}

static inline float Manager_MeasureTextWidth(int charCount, float scale,
                                             float textScaleFloor, bool is4x3) {
    if (charCount <= 0) return 0.0f;
    const float eff = Manager_EffectiveTextScale(scale, textScaleFloor, is4x3);
    return static_cast<float>(charCount) * (8.0f * eff);
}

static inline ManagerTextFitResult Manager_ComputeTextFit(
    int charCount,
    float maxWidthPx,
    float maxScale,
    float minScale,
    bool is4x3,
    float textScaleFloor
) {
    ManagerTextFitResult r;
    r.canDraw = false;
    r.truncated = false;
    r.scale = 1.0f;
    r.maxChars = 0;
    if (charCount <= 0) return r;
    if (!Manager_FiniteF(maxWidthPx) || !(maxWidthPx > 8.0f)) return r;
    float floorVal = textScaleFloor;
    if (!Manager_FiniteF(floorVal) || floorVal <= 0.05f) floorVal = 1.0f;
    if (floorVal > 8.0f) floorVal = 8.0f;
    float mn = Manager_ClampScale(minScale, floorVal);
    float mx = Manager_FiniteF(maxScale) ? maxScale : mn;
    if (mx > 8.0f) mx = 8.0f;
    if (mx < mn) mx = mn;
    const float compact = is4x3 ? 0.93f : 1.0f;
    const float denom = static_cast<float>(charCount) * 8.0f * compact;
    if (!(denom > 0.0f) || !Manager_FiniteF(denom)) return r;
    float rawFit = maxWidthPx / denom;
    if (!Manager_FiniteF(rawFit)) return r;
    float chosen = (rawFit < mx) ? rawFit : mx;
    if (!(chosen >= mn)) {
        // No cabe ni al minimo legible: se dibuja truncado con "..." al minimo.
        r.canDraw = true;
        r.truncated = true;
        r.scale = mn;
        const float eff = Manager_EffectiveTextScale(mn, floorVal, is4x3);
        const float charW = 8.0f * ((eff > 0.0f) ? eff : floorVal);
        int maxChars = (charW > 0.0f) ? static_cast<int>(maxWidthPx / charW) : 1;
        if (maxChars < 1) maxChars = 1;
        if (maxChars > 250) maxChars = 250;
        r.maxChars = maxChars;
        return r;
    }
    r.canDraw = true;
    r.truncated = false;
    r.scale = chosen;
    r.maxChars = charCount;
    return r;
}
