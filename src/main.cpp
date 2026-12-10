// MK64 Player - a small SDL3 libretro frontend for Mupen64Plus-Next.
// Boots the real Mario Kart 64 ROM with Angrylion (software RDP), so it works
// on plain SDL3 renderers on Windows, Linux and Android.
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>
#include <SDL3/SDL_system.h>

#include <algorithm>
#include <cmath>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <map>
#include <string>
#include <vector>

#include "libretro.h"
#include "stb_easy_font.h"

#ifdef _WIN32
#include <windows.h>
#endif
#ifdef __ANDROID__
#include <android/log.h>
#endif

namespace fs = std::filesystem;

// ------------------------------------------------------------------ constants

enum Screen { SCR_LAUNCHER, SCR_SETTINGS, SCR_CONTROLS, SCR_PLAY, SCR_PAUSE };

enum Action {
    ACT_A, ACT_B, ACT_Z, ACT_R, ACT_START, ACT_L,
    ACT_CUP, ACT_CDOWN, ACT_CLEFT, ACT_CRIGHT, ACT_COUNT
};

static const char* kActionNames[ACT_COUNT] = {
    "Accelerate (A)", "Brake / Reverse (B)", "Use Item (Z)", "Hop / Drift (R)",
    "Pause (Start)", "Look Behind (L)", "Camera Up (C^)", "Camera Down (Cv)",
    "Camera Left (C<)", "Camera Right (C>)"
};

static const SDL_Color C_BG      = {16, 18, 28, 255};
static const SDL_Color C_PANEL   = {28, 33, 48, 255};
static const SDL_Color C_PANEL2  = {38, 45, 64, 255};
static const SDL_Color C_RED     = {214, 48, 44, 255};
static const SDL_Color C_RED_D   = {150, 32, 30, 255};
static const SDL_Color C_BLUE    = {46, 120, 220, 255};
static const SDL_Color C_TEXT    = {240, 242, 248, 255};
static const SDL_Color C_DIM     = {148, 156, 176, 255};
static const SDL_Color C_GOLD    = {255, 208, 74, 255};
static const SDL_Color C_GREEN   = {86, 200, 120, 255};

// ------------------------------------------------------------------ libretro

struct CoreApi {
    void (*retro_init)(void) = nullptr;
    void (*retro_deinit)(void) = nullptr;
    unsigned (*retro_api_version)(void) = nullptr;
    void (*retro_get_system_info)(struct retro_system_info*) = nullptr;
    void (*retro_get_system_av_info)(struct retro_system_av_info*) = nullptr;
    void (*retro_set_controller_port_device)(unsigned, unsigned) = nullptr;
    void (*retro_reset)(void) = nullptr;
    void (*retro_run)(void) = nullptr;
    size_t (*retro_serialize_size)(void) = nullptr;
    bool (*retro_serialize)(void*, size_t) = nullptr;
    bool (*retro_unserialize)(const void*, size_t) = nullptr;
    void (*retro_cheat_reset)(void) = nullptr;
    void (*retro_cheat_set)(unsigned, bool, const char*) = nullptr;
    bool (*retro_load_game)(const struct retro_game_info*) = nullptr;
    bool (*retro_load_game_special)(unsigned, const struct retro_game_info*, size_t) = nullptr;
    void (*retro_unload_game)(void) = nullptr;
    unsigned (*retro_get_region)(void) = nullptr;
    void* (*retro_get_memory_data)(unsigned) = nullptr;
    size_t (*retro_get_memory_size)(unsigned) = nullptr;
    void (*retro_set_environment)(retro_environment_t) = nullptr;
    void (*retro_set_video_refresh)(retro_video_refresh_t) = nullptr;
    void (*retro_set_audio_sample)(retro_audio_sample_t) = nullptr;
    void (*retro_set_audio_sample_batch)(retro_audio_sample_batch_t) = nullptr;
    void (*retro_set_input_poll)(retro_input_poll_t) = nullptr;
    void (*retro_set_input_state)(retro_input_state_t) = nullptr;
};

// ------------------------------------------------------------------ app state

struct Settings {
    bool fullscreen = false;
    int frameLimit = 60;      // 60 or 30
    int volume = 80;          // 0..100
    bool showFps = false;
    int touchMode = 0;        // 0 auto, 1 on, 2 off
    int uiScale = 0;          // 0 auto, otherwise 100..175 percent
    bool linearFilter = false;
    SDL_Scancode keys[ACT_COUNT] = {
        SDL_SCANCODE_SPACE, SDL_SCANCODE_LSHIFT, SDL_SCANCODE_E, SDL_SCANCODE_Q,
        SDL_SCANCODE_RETURN, SDL_SCANCODE_U,
        SDL_SCANCODE_I, SDL_SCANCODE_K, SDL_SCANCODE_J, SDL_SCANCODE_L
    };
};

struct TouchSlot {
    SDL_FingerID id = 0;
    bool active = false;
    float x = 0, y = 0;
    int btn = -1;             // index into TouchLayout::btn, not the slot index
};

struct App {
    SDL_Window* win = nullptr;
    SDL_Renderer* ren = nullptr;
    SDL_Texture* white = nullptr;
    SDL_Texture* frame = nullptr;
    SDL_Texture* logoTex = nullptr;
    int vw = 1280;            // logical width; height is always 720
    int frameW = 0, frameH = 0;
    bool haveFrame = false;    SDL_AudioStream* audio = nullptr;
    bool vsync = false;        // renderer is compositor-paced
    SDL_Gamepad* pad = nullptr;
    SDL_Gamepad* pad2 = nullptr;

    Screen screen = SCR_LAUNCHER;
    Screen settingsBack = SCR_LAUNCHER;
    int nav = 0, navCount = 1;
    float mx = -1, my = -1;
    bool mouseMoved = false, clicked = false;
    bool enter = false, up = false, down = false, left = false, right = false, esc = false;
    bool quit = false;
    bool paused = false;
    bool fastForward = false;
    int remapAction = -1;

    Settings set;
    std::map<std::string, std::string> coreOptions;
    std::string baseDir, saveDir, systemDir, corePath, romPath;
    std::string coreError;
    SDL_SharedObject* lib = nullptr;
    CoreApi api;
    bool coreLoaded = false, gameLoaded = false;
    std::vector<uint8_t> romData;

    double coreFps = 60.0, sampleRate = 44100.0, aspect = 4.0 / 3.0;
    uint64_t nextTick = 0, uiTick = 0;
    int videoFrames = 0;
    int videoLast = 0;
    size_t audioFrames = 0;
    int audioPeak = 0;
    double audioRatio = 1.0;
    uint64_t audioTick = 0;
    uint16_t padMask = 0, padMask2 = 0;
    int16_t analogX = 0, analogY = 0, cstickX = 0, cstickY = 0;
    int16_t analogX2 = 0, analogY2 = 0, cstickX2 = 0, cstickY2 = 0;

    TouchSlot tStick, tCStick;
    TouchSlot tBtn[6];       // A B Z R L START
    bool tPause = false;

    std::string toast;
    uint64_t toastUntil = 0;
    int fpsShown = 0, fpsCounter = 0;
    uint64_t fpsLast = 0;
    bool running = true;
    std::string recordDir;
    int recordEvery = 30, recordLimit = 0, recordShot = 0, recordFrame = 0;
};

static App* g_app = nullptr;

// ------------------------------------------------------------------ helpers

static void toast(App& a, const char* fmt, ...) {
    char buf[512];
    va_list ap; va_start(ap, fmt);
    vsnprintf(buf, sizeof(buf), fmt, ap);
    va_end(ap);
    a.toast = buf;
    a.toastUntil = SDL_GetTicks() + 2600;
}

static bool point_in(float x, float y, const SDL_FRect& r) {
    return x >= r.x && y >= r.y && x <= r.x + r.w && y <= r.y + r.h;
}

static void set_color(SDL_Renderer* r, SDL_Color c) {
    SDL_SetRenderDrawColor(r, c.r, c.g, c.b, c.a);
}

static void fill_rect(SDL_Renderer* r, float x, float y, float w, float h, SDL_Color c) {
    SDL_FRect q{x, y, w, h};
    set_color(r, c);
    SDL_RenderFillRect(r, &q);
}

static void border_rect(SDL_Renderer* r, float x, float y, float w, float h, SDL_Color c) {
    SDL_FRect q{x, y, w, h};
    set_color(r, c);
    SDL_RenderRect(r, &q);
}

static void fill_circle(SDL_Renderer* r, SDL_Texture* tex, float cx, float cy,
                        float rad, SDL_Color c, int seg = 36) {
    std::vector<SDL_Vertex> v;
    v.reserve(seg + 2);
    SDL_Vertex mid{};
    mid.position = {cx, cy};
    mid.color = {c.r / 255.f, c.g / 255.f, c.b / 255.f, c.a / 255.f};
    mid.tex_coord = {0.5f, 0.5f};
    v.push_back(mid);
    for (int i = 0; i <= seg; i++) {
        float t = (float)i * 6.2831853f / (float)seg;
        SDL_Vertex p{};
        p.position = {cx + std::cos(t) * rad, cy + std::sin(t) * rad};
        p.color = mid.color;
        p.tex_coord = {0.5f, 0.5f};
        v.push_back(p);
    }
    std::vector<int> idx;
    idx.reserve(seg * 3);
    for (int i = 1; i <= seg; i++) {
        idx.push_back(0);
        idx.push_back(i);
        idx.push_back(i + 1);
    }
    SDL_RenderGeometry(r, tex, v.data(), (int)v.size(), idx.data(), (int)idx.size());
}

// Annulus for touch-control rings: a filled circle can't be hollowed out with blending.
static void ring_circle(SDL_Renderer* r, SDL_Texture* tex, float cx, float cy,
                        float rad, float thickness, SDL_Color c, int seg = 48) {
    float inner = std::max(0.f, rad - thickness);
    std::vector<SDL_Vertex> v;
    v.reserve((size_t)(seg + 1) * 2);
    for (int i = 0; i <= seg; i++) {
        float t = (float)i * 6.2831853f / (float)seg;
        float co = std::cos(t), si = std::sin(t);
        SDL_Vertex a{}, b{};
        a.position = {cx + co * rad, cy + si * rad};
        b.position = {cx + co * inner, cy + si * inner};
        a.color = b.color = {c.r / 255.f, c.g / 255.f, c.b / 255.f, c.a / 255.f};
        a.tex_coord = b.tex_coord = {0.5f, 0.5f};
        v.push_back(a); v.push_back(b);
    }
    std::vector<int> idx;
    idx.reserve((size_t)seg * 6);
    for (int i = 0; i < seg; i++) {
        int k = i * 2;
        idx.push_back(k); idx.push_back(k + 1); idx.push_back(k + 2);
        idx.push_back(k + 1); idx.push_back(k + 3); idx.push_back(k + 2);
    }
    SDL_RenderGeometry(r, tex, v.data(), (int)v.size(), idx.data(), (int)idx.size());
}

static void draw_text(SDL_Renderer* r, SDL_Texture* tex, float x, float y,
                      float scale, SDL_Color col, const char* s) {
    static char buf[65536];
    int quads = stb_easy_font_print(0, 0, (char*)s, nullptr, buf, sizeof(buf));
    if (quads <= 0) return;
    std::vector<SDL_Vertex> v;
    v.reserve((size_t)quads * 6);
    for (int q = 0; q < quads; q++) {
        const unsigned char* p = (const unsigned char*)buf + (size_t)q * 64;
        SDL_Vertex vv[4];
        for (int i = 0; i < 4; i++) {
            float px = *(const float*)(p + i * 16 + 0);
            float py = *(const float*)(p + i * 16 + 4);
            vv[i].position = {x + px * scale, y + py * scale};
            vv[i].color = {col.r / 255.f, col.g / 255.f, col.b / 255.f, col.a / 255.f};
            vv[i].tex_coord = {0.5f, 0.5f};
        }
        v.push_back(vv[0]); v.push_back(vv[1]); v.push_back(vv[2]);
        v.push_back(vv[1]); v.push_back(vv[3]); v.push_back(vv[2]);
    }
    SDL_RenderGeometry(r, tex, v.data(), (int)v.size(), nullptr, 0);
}

static float text_width(const char* s, float scale) {
    return (float)stb_easy_font_width((char*)s) * scale;
}

static void draw_text_center(SDL_Renderer* r, SDL_Texture* tex, float cx, float y,
                             float scale, SDL_Color col, const char* s) {
    draw_text(r, tex, cx - text_width(s, scale) * 0.5f, y, scale, col, s);
}

// ------------------------------------------------------------------ settings

static fs::path settings_path(App& a) { return fs::path(a.saveDir) / "settings.ini"; }

static void save_settings(App& a) {
    std::ofstream f(settings_path(a));
    if (!f) return;
    f << "fullscreen=" << (a.set.fullscreen ? 1 : 0) << "\n";
    f << "framelimit=" << a.set.frameLimit << "\n";
    f << "volume=" << a.set.volume << "\n";
    f << "showfps=" << (a.set.showFps ? 1 : 0) << "\n";
    f << "touch=" << a.set.touchMode << "\n";
    f << "uiscale=" << a.set.uiScale << "\n";
    f << "filter=" << (a.set.linearFilter ? 1 : 0) << "\n";
    for (int i = 0; i < ACT_COUNT; i++)
        f << "key" << i << "=" << (int)a.set.keys[i] << "\n";
}

static void load_settings(App& a) {
    std::ifstream f(settings_path(a));
    if (!f) return;
    std::string line;
    while (std::getline(f, line)) {
        auto eq = line.find('=');
        if (eq == std::string::npos) continue;
        std::string k = line.substr(0, eq), v = line.substr(eq + 1);
        try {
            if (k == "fullscreen") a.set.fullscreen = std::stoi(v) != 0;
            else if (k == "framelimit") a.set.frameLimit = std::stoi(v) == 30 ? 30 : 60;
            else if (k == "volume") a.set.volume = std::clamp(std::stoi(v), 0, 100);
            else if (k == "showfps") a.set.showFps = std::stoi(v) != 0;
            else if (k == "touch") a.set.touchMode = std::clamp(std::stoi(v), 0, 2);
            else if (k == "uiscale") {
                int s = std::stoi(v);
                a.set.uiScale = (s >= 100 && s <= 175) ? s : 0;
            }
            else if (k == "filter") a.set.linearFilter = std::stoi(v) != 0;
            else if (k.rfind("key", 0) == 0) {
                int i = std::stoi(k.substr(3));
                int sc = std::stoi(v);
                if (i >= 0 && i < ACT_COUNT && sc > 0 && sc < SDL_SCANCODE_COUNT)
                    a.set.keys[i] = (SDL_Scancode)sc;
            }
        } catch (...) {}
    }
}

static void apply_settings(App& a) {
    if (a.win) SDL_SetWindowFullscreen(a.win, a.set.fullscreen);
    if (a.audio) SDL_SetAudioStreamGain(a.audio, a.set.volume / 100.0f);
    if (a.frame) SDL_SetTextureScaleMode(a.frame,
        a.set.linearFilter ? SDL_SCALEMODE_LINEAR : SDL_SCALEMODE_NEAREST);
}

// ------------------------------------------------------------------ layout

static constexpr bool kAndroid =
#ifdef __ANDROID__
    true;
#else
    false;
#endif

// Menus and touch controls grow with this; AUTO picks a readable phone size.
static float ui_scale(const App& a) {
    if (a.set.uiScale >= 100) return a.set.uiScale / 100.0f;
    return kAndroid ? 1.5f : 1.0f;
}

// Keep 720 logical pixels tall and widen to the window aspect, so phones get
// the whole screen instead of 16:9 letterbox bars.
static void update_logical(App& a) {
    if (!a.win || !a.ren) return;
    int ww = 0, wh = 0;
    SDL_GetWindowSize(a.win, &ww, &wh);
    if (ww <= 0 || wh <= 0) return;
    int vw = (int)std::lround(720.0 * (double)ww / (double)wh);
    a.vw = std::clamp(vw, 1120, 2200);
    SDL_SetRenderLogicalPresentation(a.ren, a.vw, 720, SDL_LOGICAL_PRESENTATION_LETTERBOX);
}

// ------------------------------------------------------------------ paths

// Windows loads a DLL, Linux a shared object, Android a JNI library name.
static const char* core_file_name() {
#if defined(_WIN32)
    return "mupen64plus_next_libretro.dll";
#elif defined(__APPLE__)
    return "libmupen64plus_next_libretro.dylib";
#else
    return "mupen64plus_next_libretro.so";
#endif
}

static void init_paths(App& a) {
    // SDL_GetBasePath hands back a pointer SDL keeps and frees at SDL_Quit, so
    // copy it and leave it alone. SDL_GetPrefPath allocates a fresh string, that
    // one is ours to free.
    const char* bp = SDL_GetBasePath();
    a.baseDir = bp ? bp : "";

    char* pp = SDL_GetPrefPath("mk64port", "player");
    a.saveDir = pp ? pp : (fs::path(a.baseDir) / "save").string();
    if (pp) SDL_free(pp);
    std::error_code ec;
    fs::create_directories(a.saveDir, ec);
    a.systemDir = a.saveDir;

#ifdef __ANDROID__
    a.corePath = "libmupen64plus_next_libretro.so";
    a.romPath = "rom/mk64.z64";   // relative to the APK assets/ folder
#else
    a.corePath = (fs::path(a.baseDir) / "core" / core_file_name()).string();
    a.romPath = (fs::path(a.baseDir) / "rom" / "mk64.z64").string();
#endif
}

static bool read_file(const std::string& path, std::vector<uint8_t>& out) {
    size_t sz = 0;
    void* p = SDL_LoadFile(path.c_str(), &sz);
    if (!p) return false;
    out.assign((uint8_t*)p, (uint8_t*)p + sz);
    SDL_free(p);
    return !out.empty();
}

#ifdef __ANDROID__
// The bundled ROM lives inside the APK, which the core cannot open by path, so
// write it out once and hand the core a real file.
static bool stage_rom(App& a) {
    fs::path dst = fs::path(a.saveDir) / "mk64.z64";
    std::error_code ec;
    if (!fs::exists(dst, ec) || fs::file_size(dst, ec) != a.romData.size()) {
        std::ofstream f(dst, std::ios::binary);
        if (!f) return false;
        f.write((const char*)a.romData.data(), (std::streamsize)a.romData.size());
        if (!f) return false;
    }
    a.romPath = dst.string();
    return true;
}
#endif

// ------------------------------------------------------------------ libretro callbacks

static void log_cb(enum retro_log_level level, const char* fmt, ...) {
    static const char* tag[] = {"debug", "info", "warn", "error"};
    int i = (int)level;
    if (i < 0 || i > 3) i = 1;
    char buf[1024];
    va_list ap; va_start(ap, fmt);
    vsnprintf(buf, sizeof(buf), fmt, ap);
    va_end(ap);
#ifdef __ANDROID__
    __android_log_print(ANDROID_LOG_INFO, "mk64core", "%s: %s", tag[i], buf);
#else
    fprintf(stderr, "[core:%s] %s", tag[i], buf);
#endif
}

static void cb_video(const void* data, unsigned w, unsigned h, size_t pitch) {
    App& a = *g_app;
    if (!data || data == RETRO_HW_FRAME_BUFFER_VALID || w == 0 || h == 0) return;
    if (!a.frame || (int)w != a.frameW || (int)h != a.frameH) {
        if (a.frame) SDL_DestroyTexture(a.frame);
        a.frame = SDL_CreateTexture(a.ren, SDL_PIXELFORMAT_XRGB8888,
                                    SDL_TEXTUREACCESS_STREAMING, (int)w, (int)h);
        a.frameW = (int)w; a.frameH = (int)h;
        if (a.frame) SDL_SetTextureScaleMode(a.frame,
            a.set.linearFilter ? SDL_SCALEMODE_LINEAR : SDL_SCALEMODE_NEAREST);
    }
    if (!a.frame) return;
    SDL_UpdateTexture(a.frame, nullptr, data, pitch ? (int)pitch : (int)w * 4);
    a.haveFrame = true;
    a.videoFrames++;
}

static size_t cb_audio_batch(const int16_t* data, size_t frames) {
    App& a = *g_app;
    if (a.audio && data && frames) SDL_PutAudioStreamData(a.audio, data, (int)(frames * 4));
    if (data && frames) {
        for (size_t i = 0; i < frames * 2; i++) {
            int v = data[i] < 0 ? -data[i] : data[i];
            if (v > a.audioPeak) a.audioPeak = v;
        }
    }
    a.audioFrames += frames;
    return frames;
}

static void cb_audio_sample(int16_t l, int16_t r) {
    int16_t buf[2] = {l, r};
    cb_audio_batch(buf, 1);
}

static void cb_input_poll(void) {}

static int16_t cb_input_state(unsigned port, unsigned device, unsigned index, unsigned id) {
    App& a = *g_app;
    if (port > 1) return 0;
    uint16_t mask = port == 0 ? a.padMask : a.padMask2;
    int16_t ax = port == 0 ? a.analogX : a.analogX2;
    int16_t ay = port == 0 ? a.analogY : a.analogY2;
    int16_t cx = port == 0 ? a.cstickX : a.cstickX2;
    int16_t cy = port == 0 ? a.cstickY : a.cstickY2;
    if (device == RETRO_DEVICE_JOYPAD) {
        if (id == RETRO_DEVICE_ID_JOYPAD_MASK) return (int16_t)mask;
        if (id < 16) return (int16_t)((mask >> id) & 1);
        return 0;
    }
    if (device == RETRO_DEVICE_ANALOG) {
        if (index == RETRO_DEVICE_INDEX_ANALOG_LEFT)
            return id == RETRO_DEVICE_ID_ANALOG_X ? ax :
                   id == RETRO_DEVICE_ID_ANALOG_Y ? ay : 0;
        if (index == RETRO_DEVICE_INDEX_ANALOG_RIGHT)
            return id == RETRO_DEVICE_ID_ANALOG_X ? cx :
                   id == RETRO_DEVICE_ID_ANALOG_Y ? cy : 0;
    }
    return 0;
}

static std::string first_option(const char* value) {
    if (!value) return "";
    const char* semi = strchr(value, ';');
    if (!semi) return value;
    const char* p = semi + 1;
    while (*p == ' ') p++;
    const char* bar = strchr(p, '|');
    std::string s = bar ? std::string(p, bar - p) : std::string(p);
    while (!s.empty() && (s.back() == ' ' || s.back() == '\r' || s.back() == '\n')) s.pop_back();
    return s;
}

static void set_default(App& a, const char* key, const char* value) {
    if (!key || !value) return;
    if (a.coreOptions.find(key) == a.coreOptions.end()) a.coreOptions[key] = value;
}

static bool cb_environment(unsigned cmd, void* data) {
    App& a = *g_app;
    switch (cmd) {
        case RETRO_ENVIRONMENT_SET_PIXEL_FORMAT: {
            auto fmt = *(enum retro_pixel_format*)data;
            return fmt == RETRO_PIXEL_FORMAT_XRGB8888;
        }
        case RETRO_ENVIRONMENT_GET_SYSTEM_DIRECTORY:
            *(const char**)data = a.systemDir.c_str(); return true;
        case RETRO_ENVIRONMENT_GET_SAVE_DIRECTORY:
            *(const char**)data = a.saveDir.c_str(); return true;
        case RETRO_ENVIRONMENT_GET_CORE_ASSETS_DIRECTORY:
            *(const char**)data = a.systemDir.c_str(); return true;
        case RETRO_ENVIRONMENT_SET_VARIABLES: {
            auto* vars = (retro_variable*)data;
            for (int i = 0; vars[i].key; i++)
                set_default(a, vars[i].key, first_option(vars[i].value).c_str());
            return true;
        }
        case RETRO_ENVIRONMENT_GET_VARIABLE: {
            auto* var = (retro_variable*)data;
            auto it = a.coreOptions.find(var->key);
            if (it == a.coreOptions.end()) return false;
            var->value = it->second.c_str();
            return true;
        }
        case RETRO_ENVIRONMENT_GET_VARIABLE_UPDATE:
            *(bool*)data = false; return true;
        case RETRO_ENVIRONMENT_SET_CORE_OPTIONS_V2: {
            auto* opts = (retro_core_options_v2*)data;
            if (opts && opts->definitions)
                for (int i = 0; opts->definitions[i].key; i++)
                    set_default(a, opts->definitions[i].key, opts->definitions[i].default_value);
            return true;
        }
        case RETRO_ENVIRONMENT_SET_CORE_OPTIONS_V2_INTL: {
            auto* intl = (retro_core_options_v2_intl*)data;
            if (intl && intl->us && intl->us->definitions)
                for (int i = 0; intl->us->definitions[i].key; i++)
                    set_default(a, intl->us->definitions[i].key, intl->us->definitions[i].default_value);
            return true;
        }
        case RETRO_ENVIRONMENT_SET_CORE_OPTIONS: {
            auto* defs = (retro_core_option_definition*)data;
            for (int i = 0; defs[i].key; i++)
                set_default(a, defs[i].key, defs[i].default_value);
            return true;
        }
        case RETRO_ENVIRONMENT_SET_CORE_OPTIONS_INTL: {
            auto* intl = (retro_core_options_intl*)data;
            if (intl && intl->us)
                for (int i = 0; intl->us[i].key; i++)
                    set_default(a, intl->us[i].key, intl->us[i].default_value);
            return true;
        }
        case RETRO_ENVIRONMENT_SET_CORE_OPTIONS_DISPLAY:
            return true;
        case RETRO_ENVIRONMENT_SET_CORE_OPTIONS_UPDATE_DISPLAY_CALLBACK:
            return false;
        case RETRO_ENVIRONMENT_GET_LOG_INTERFACE: {
            auto* cb = (retro_log_callback*)data;
            cb->log = log_cb; return true;
        }
        case RETRO_ENVIRONMENT_GET_CAN_DUPE:
            *(bool*)data = true; return true;
        case RETRO_ENVIRONMENT_SET_INPUT_DESCRIPTORS:
            return true;
        case RETRO_ENVIRONMENT_GET_LANGUAGE:
            *(unsigned*)data = RETRO_LANGUAGE_ENGLISH; return true;
        case RETRO_ENVIRONMENT_GET_INPUT_BITMASKS:
            return true;
        case RETRO_ENVIRONMENT_GET_TARGET_REFRESH_RATE:
            *(float*)data = 60.0f; return true;
        case RETRO_ENVIRONMENT_GET_FASTFORWARDING:
            *(bool*)data = a.fastForward; return true;
        case RETRO_ENVIRONMENT_GET_AUDIO_VIDEO_ENABLE:
            *(int*)data = 3; return true;
        case RETRO_ENVIRONMENT_SET_GEOMETRY: {
            auto* g = (retro_game_geometry*)data;
            if (g && g->aspect_ratio > 0) a.aspect = g->aspect_ratio;
            return true;
        }
        case RETRO_ENVIRONMENT_SET_CONTROLLER_INFO:
        case RETRO_ENVIRONMENT_SET_SUBSYSTEM_INFO:
        case RETRO_ENVIRONMENT_SET_MEMORY_MAPS:
        case RETRO_ENVIRONMENT_SET_SERIALIZATION_QUIRKS:
        case RETRO_ENVIRONMENT_SET_PERFORMANCE_LEVEL:
            return true;
        case RETRO_ENVIRONMENT_GET_SAVESTATE_CONTEXT:
            *(enum retro_savestate_context*)data = RETRO_SAVESTATE_CONTEXT_NORMAL;
            return true;
        case RETRO_ENVIRONMENT_SET_HW_RENDER:
            return false;
        case RETRO_ENVIRONMENT_GET_PREFERRED_HW_RENDER:
            return false;
        case RETRO_ENVIRONMENT_GET_RUMBLE_INTERFACE:
            return false;
        case RETRO_ENVIRONMENT_GET_VFS_INTERFACE:
            return false;
        case RETRO_ENVIRONMENT_SHUTDOWN:
            a.quit = true; return true;
        default:
            return false;
    }
}

// ------------------------------------------------------------------ core lifecycle

static bool load_core(App& a) {
    if (a.coreLoaded) return true;
    a.lib = SDL_LoadObject(a.corePath.c_str());
    if (!a.lib) {
        a.coreError = std::string("Cannot load core:\n") + a.corePath + "\n" + SDL_GetError();
        return false;
    }
    auto sym = [&](const char* name) -> SDL_FunctionPointer {
        SDL_FunctionPointer p = SDL_LoadFunction(a.lib, name);
        if (!p) a.coreError = std::string("Missing core symbol: ") + name;
        return p;
    };
#define LOAD(field, name) a.api.field = (decltype(a.api.field))sym(name); if (!a.api.field) return false
    LOAD(retro_init, "retro_init");
    LOAD(retro_deinit, "retro_deinit");
    LOAD(retro_api_version, "retro_api_version");
    LOAD(retro_get_system_info, "retro_get_system_info");
    LOAD(retro_get_system_av_info, "retro_get_system_av_info");
    LOAD(retro_set_controller_port_device, "retro_set_controller_port_device");
    LOAD(retro_reset, "retro_reset");
    LOAD(retro_run, "retro_run");
    LOAD(retro_serialize_size, "retro_serialize_size");
    LOAD(retro_serialize, "retro_serialize");
    LOAD(retro_unserialize, "retro_unserialize");
    LOAD(retro_cheat_reset, "retro_cheat_reset");
    LOAD(retro_cheat_set, "retro_cheat_set");
    LOAD(retro_load_game, "retro_load_game");
    LOAD(retro_load_game_special, "retro_load_game_special");
    LOAD(retro_unload_game, "retro_unload_game");
    LOAD(retro_get_region, "retro_get_region");
    LOAD(retro_get_memory_data, "retro_get_memory_data");
    LOAD(retro_get_memory_size, "retro_get_memory_size");
    LOAD(retro_set_environment, "retro_set_environment");
    LOAD(retro_set_video_refresh, "retro_set_video_refresh");
    LOAD(retro_set_audio_sample, "retro_set_audio_sample");
    LOAD(retro_set_audio_sample_batch, "retro_set_audio_sample_batch");
    LOAD(retro_set_input_poll, "retro_set_input_poll");
    LOAD(retro_set_input_state, "retro_set_input_state");
#undef LOAD

    // Defaults; a CLI --core-option set before load_core wins over these.
    set_default(a, "mupen64plus-rdp-plugin", "angrylion");
    set_default(a, "mupen64plus-angrylion-multithread", "all threads");

    a.api.retro_set_environment(cb_environment);
    a.api.retro_set_video_refresh(cb_video);
    a.api.retro_set_audio_sample(cb_audio_sample);
    a.api.retro_set_audio_sample_batch(cb_audio_batch);
    a.api.retro_set_input_poll(cb_input_poll);
    a.api.retro_set_input_state(cb_input_state);
    a.api.retro_init();

    // Options are read during libretro init, so re-apply after retro_init.
    for (const auto& kv : a.coreOptions)
        SDL_Log("[core-option] %s=%s", kv.first.c_str(), kv.second.c_str());
    a.coreLoaded = true;
#ifdef __ANDROID__
    // One-shot dump so `adb logcat -s mk64core` shows the core's defaults.
    for (const auto& kv : a.coreOptions)
        __android_log_print(ANDROID_LOG_INFO, "mk64core", "opt %s=%s",
                            kv.first.c_str(), kv.second.c_str());
#endif
    return true;
}

static void close_audio(App& a) {
    if (a.audio) { SDL_DestroyAudioStream(a.audio); a.audio = nullptr; }
}

static void open_audio(App& a) {
    close_audio(a);
    SDL_AudioSpec spec{};
    spec.format = SDL_AUDIO_S16;
    spec.channels = 2;
    spec.freq = (int)a.sampleRate;
    a.audio = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, nullptr, nullptr);
    a.audioRatio = 1.0;
    a.audioTick = SDL_GetTicks();
    if (a.audio) {
        SDL_SetAudioStreamGain(a.audio, a.set.volume / 100.0f);
        SDL_ResumeAudioStreamDevice(a.audio);
    } else {
        toast(a, "Audio device unavailable - running silent");
    }
    SDL_Log("[audio] stream %s rate=%d %s", a.audio ? "open" : "FAILED",
            (int)a.sampleRate, a.audio ? "" : SDL_GetError());
}

static void save_sram(App& a) {
    if (!a.gameLoaded) return;
    size_t sz = a.api.retro_get_memory_size(RETRO_MEMORY_SAVE_RAM);
    void* mem = a.api.retro_get_memory_data(RETRO_MEMORY_SAVE_RAM);
    if (!sz || !mem) return;
    std::ofstream f(fs::path(a.saveDir) / "mk64.srm", std::ios::binary);
    f.write((const char*)mem, (std::streamsize)sz);
}

static void load_sram(App& a) {
    size_t sz = a.api.retro_get_memory_size(RETRO_MEMORY_SAVE_RAM);
    void* mem = a.api.retro_get_memory_data(RETRO_MEMORY_SAVE_RAM);
    if (!sz || !mem) return;
    std::ifstream f(fs::path(a.saveDir) / "mk64.srm", std::ios::binary);
    if (!f) return;
    f.read((char*)mem, (std::streamsize)sz);
}

static void unload_game(App& a) {
    if (!a.gameLoaded) return;
    save_sram(a);
    a.api.retro_unload_game();
    a.gameLoaded = false;
    a.haveFrame = false;
}

static void shutdown_core(App& a) {
    unload_game(a);
    close_audio(a);
    if (a.coreLoaded) {
        a.api.retro_deinit();
        a.coreLoaded = false;
    }
    if (a.lib) {
        SDL_UnloadObject(a.lib);
        a.lib = nullptr;
    }
}

static bool start_game(App& a) {
    if (!a.coreLoaded && !load_core(a)) {
        toast(a, "Core load failed");
        return false;
    }
    if (a.gameLoaded) {
        a.screen = SCR_PLAY;
        a.haveFrame = true;
        if (a.audio) SDL_ResumeAudioStreamDevice(a.audio);
        a.nextTick = SDL_GetPerformanceCounter();
        return true;
    }
    if (a.romData.empty() && !read_file(a.romPath, a.romData)) {
        toast(a, "ROM not found: %s", a.romPath.c_str());
        return false;
    }
#ifdef __ANDROID__
    if (!stage_rom(a)) {
        toast(a, "Could not unpack the ROM");
        return false;
    }
#endif
    retro_game_info gi{};
    gi.path = a.romPath.c_str();
    gi.data = a.romData.data();
    gi.size = a.romData.size();
    if (!a.api.retro_load_game(&gi)) {
        toast(a, "Core rejected the ROM");
        a.romData.clear();
        return false;
    }
    a.gameLoaded = true;

    retro_system_av_info av{};
    a.api.retro_get_system_av_info(&av);
    a.coreFps = av.timing.fps > 1.0 ? av.timing.fps : 60.0;
    a.sampleRate = av.timing.sample_rate > 0.0 ? av.timing.sample_rate : 44100.0;
    a.aspect = av.geometry.aspect_ratio > 0.0 ? av.geometry.aspect_ratio : 4.0 / 3.0;
    open_audio(a);
    a.api.retro_set_controller_port_device(0, RETRO_DEVICE_JOYPAD);
    a.api.retro_set_controller_port_device(1, RETRO_DEVICE_JOYPAD);
    load_sram(a);

    a.screen = SCR_PLAY;
    a.nextTick = SDL_GetPerformanceCounter();
    return true;
}

static bool save_state(App& a) {
    if (!a.gameLoaded) return false;
    size_t sz = a.api.retro_serialize_size();
    if (!sz) { toast(a, "Save states not supported"); return false; }
    std::vector<char> buf(sz);
    if (!a.api.retro_serialize(buf.data(), sz)) { toast(a, "Save state failed"); return false; }
    std::ofstream f(fs::path(a.saveDir) / "mk64.state", std::ios::binary);
    f.write(buf.data(), (std::streamsize)sz);
    toast(a, "State saved");
    return (bool)f;
}

static bool load_state(App& a) {
    if (!a.gameLoaded) return false;
    std::ifstream f(fs::path(a.saveDir) / "mk64.state", std::ios::binary);
    if (!f) { toast(a, "No save state found"); return false; }
    std::vector<char> buf((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
    if (buf.empty() || !a.api.retro_unserialize(buf.data(), buf.size())) {
        toast(a, "Load state failed");
        return false;
    }
    toast(a, "State loaded");
    return true;
}

// ------------------------------------------------------------------ input

static bool touch_enabled(App& a) {
    if (a.set.touchMode == 1) return true;
    if (a.set.touchMode == 2) return false;
#ifdef __ANDROID__
    return true;
#else
    return false;
#endif
}

// One source of truth for where the overlay is drawn and where it is hit-tested.
struct TouchButton { float x, y, r; const char* label; int bit; };
struct TouchLayout {
    float stickX, stickY, stickR, knobR, travel;
    float cX, cY, cR, cKnob, cTravel;
    TouchButton btn[6];
    float pauseX, pauseY, pauseR;
};

static TouchLayout touch_layout(const App& a) {
    const float u = ui_scale(a);
    const float vw = (float)a.vw;
    TouchLayout L{};
    L.stickX = 130 * u;
    L.stickY = 720 - 130 * u;
    L.stickR = 115 * u;
    L.knobR = 48 * u;
    L.travel = 95 * u;

    L.cX = vw - 300 * u;
    L.cY = 120 * u;
    L.cR = 55 * u;
    L.cKnob = 25 * u;
    L.cTravel = 38 * u;

    L.btn[0] = {vw - 100 * u, 720 - 100 * u, 70 * u, "A", RETRO_DEVICE_ID_JOYPAD_B};
    L.btn[1] = {vw - 240 * u, 720 - 80 * u, 56 * u, "B", RETRO_DEVICE_ID_JOYPAD_Y};
    L.btn[2] = {vw - 180 * u, 720 - 220 * u, 58 * u, "R", RETRO_DEVICE_ID_JOYPAD_R2};
    L.btn[3] = {vw - 300 * u, 720 - 200 * u, 50 * u, "Z", RETRO_DEVICE_ID_JOYPAD_L2};
    L.btn[4] = {vw - 420 * u, 720 - 110 * u, 44 * u, "L", RETRO_DEVICE_ID_JOYPAD_SELECT};
    L.btn[5] = {vw - 60 * u, 720 - 300 * u, 40 * u, "START", RETRO_DEVICE_ID_JOYPAD_START};

    L.pauseX = vw - 50 * u;
    L.pauseY = 40 * u;
    L.pauseR = 32 * u;
    return L;
}

// A finger takes a free slot, but keeps the identity of the button it landed
// on: the slot index is not the button index.
static uint16_t touch_pad_mask(const App& a, const TouchLayout& L) {
    uint16_t m = 0;
    for (int i = 0; i < 6; i++)
        if (a.tBtn[i].active && a.tBtn[i].btn >= 0)
            m |= 1 << L.btn[a.tBtn[i].btn].bit;
    return m;
}

static bool key_down(const bool* k, SDL_Scancode sc) { return k[sc]; }

static void update_input(App& a) {
    const bool* k = SDL_GetKeyboardState(nullptr);
    a.padMask = 0;
    a.padMask2 = 0;

    // keyboard actions
    auto press = [&](int act) {
        switch (act) {
            case ACT_A: a.padMask |= 1 << RETRO_DEVICE_ID_JOYPAD_B; break;
            case ACT_B: a.padMask |= 1 << RETRO_DEVICE_ID_JOYPAD_Y; break;
            case ACT_Z: a.padMask |= 1 << RETRO_DEVICE_ID_JOYPAD_L2; break;
            case ACT_R: a.padMask |= 1 << RETRO_DEVICE_ID_JOYPAD_R2; break;
            case ACT_START: a.padMask |= 1 << RETRO_DEVICE_ID_JOYPAD_START; break;
            case ACT_L: a.padMask |= 1 << RETRO_DEVICE_ID_JOYPAD_SELECT; break;
            case ACT_CUP: a.padMask |= 1 << RETRO_DEVICE_ID_JOYPAD_X; break;
            case ACT_CDOWN: a.padMask |= 1 << RETRO_DEVICE_ID_JOYPAD_A; break;
            case ACT_CLEFT: a.padMask |= 1 << RETRO_DEVICE_ID_JOYPAD_L; break;
            case ACT_CRIGHT: a.padMask |= 1 << RETRO_DEVICE_ID_JOYPAD_R; break;
            default: break;
        }
    };
    for (int i = 0; i < ACT_COUNT; i++)
        if (key_down(k, a.set.keys[i])) press(i);

    // keyboard dpad (also menu navigation in the N64 game)
    if (key_down(k, SDL_SCANCODE_LEFT))  a.padMask |= 1 << RETRO_DEVICE_ID_JOYPAD_LEFT;
    if (key_down(k, SDL_SCANCODE_RIGHT)) a.padMask |= 1 << RETRO_DEVICE_ID_JOYPAD_RIGHT;
    if (key_down(k, SDL_SCANCODE_UP))    a.padMask |= 1 << RETRO_DEVICE_ID_JOYPAD_UP;
    if (key_down(k, SDL_SCANCODE_DOWN))  a.padMask |= 1 << RETRO_DEVICE_ID_JOYPAD_DOWN;

    // analog from keyboard
    float tx = 0, ty = 0;
    if (key_down(k, SDL_SCANCODE_A) || key_down(k, SDL_SCANCODE_LEFT))  tx -= 1;
    if (key_down(k, SDL_SCANCODE_D) || key_down(k, SDL_SCANCODE_RIGHT)) tx += 1;
    if (key_down(k, SDL_SCANCODE_W) || key_down(k, SDL_SCANCODE_UP))    ty -= 1;
    if (key_down(k, SDL_SCANCODE_S) || key_down(k, SDL_SCANCODE_DOWN))  ty += 1;
    float len = std::sqrt(tx * tx + ty * ty);
    if (len > 1) { tx /= len; ty /= len; }
    int16_t targetX = (int16_t)(tx * 32767), targetY = (int16_t)(ty * 32767);
    a.analogX = (int16_t)(a.analogX + (targetX - a.analogX) * 0.45f);
    a.analogY = (int16_t)(a.analogY + (targetY - a.analogY) * 0.45f);
    a.cstickX = 0; a.cstickY = 0;

    // gamepad
    if (a.pad) {
        auto btn = [&](SDL_GamepadButton b) { return SDL_GetGamepadButton(a.pad, b); };
        if (btn(SDL_GAMEPAD_BUTTON_SOUTH))  a.padMask |= 1 << RETRO_DEVICE_ID_JOYPAD_B;
        if (btn(SDL_GAMEPAD_BUTTON_EAST))   a.padMask |= 1 << RETRO_DEVICE_ID_JOYPAD_Y;
        if (btn(SDL_GAMEPAD_BUTTON_WEST))   a.padMask |= 1 << RETRO_DEVICE_ID_JOYPAD_L2;
        if (btn(SDL_GAMEPAD_BUTTON_NORTH))  a.padMask |= 1 << RETRO_DEVICE_ID_JOYPAD_R2;
        if (btn(SDL_GAMEPAD_BUTTON_START))  a.padMask |= 1 << RETRO_DEVICE_ID_JOYPAD_START;
        if (btn(SDL_GAMEPAD_BUTTON_LEFT_SHOULDER))  a.padMask |= 1 << RETRO_DEVICE_ID_JOYPAD_SELECT;
        if (btn(SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER)) a.padMask |= 1 << RETRO_DEVICE_ID_JOYPAD_R;
        if (btn(SDL_GAMEPAD_BUTTON_DPAD_UP))    a.padMask |= 1 << RETRO_DEVICE_ID_JOYPAD_UP;
        if (btn(SDL_GAMEPAD_BUTTON_DPAD_DOWN))  a.padMask |= 1 << RETRO_DEVICE_ID_JOYPAD_DOWN;
        if (btn(SDL_GAMEPAD_BUTTON_DPAD_LEFT))  a.padMask |= 1 << RETRO_DEVICE_ID_JOYPAD_LEFT;
        if (btn(SDL_GAMEPAD_BUTTON_DPAD_RIGHT)) a.padMask |= 1 << RETRO_DEVICE_ID_JOYPAD_RIGHT;

        int lx = SDL_GetGamepadAxis(a.pad, SDL_GAMEPAD_AXIS_LEFTX);
        int ly = SDL_GetGamepadAxis(a.pad, SDL_GAMEPAD_AXIS_LEFTY);
        if (std::abs(lx) > 6000 || std::abs(ly) > 6000) {
            a.analogX = (int16_t)std::clamp(lx * 2, -32768, 32767);
            a.analogY = (int16_t)std::clamp(ly * 2, -32768, 32767);
        }
        int rx = SDL_GetGamepadAxis(a.pad, SDL_GAMEPAD_AXIS_RIGHTX);
        int ry = SDL_GetGamepadAxis(a.pad, SDL_GAMEPAD_AXIS_RIGHTY);
        if (std::abs(rx) > 6000 || std::abs(ry) > 6000) {
            a.cstickX = (int16_t)std::clamp(rx * 2, -32768, 32767);
            a.cstickY = (int16_t)std::clamp(ry * 2, -32768, 32767);
        }
        if (SDL_GetGamepadAxis(a.pad, SDL_GAMEPAD_AXIS_LEFT_TRIGGER) > 16000)
            a.padMask |= 1 << RETRO_DEVICE_ID_JOYPAD_L2;
        if (SDL_GetGamepadAxis(a.pad, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER) > 16000)
            a.padMask |= 1 << RETRO_DEVICE_ID_JOYPAD_R2;
    }

    // second player gamepad (local multiplayer)
    if (a.pad2) {
        auto btn = [&](SDL_GamepadButton b) { return SDL_GetGamepadButton(a.pad2, b); };
        if (btn(SDL_GAMEPAD_BUTTON_SOUTH))  a.padMask2 |= 1 << RETRO_DEVICE_ID_JOYPAD_B;
        if (btn(SDL_GAMEPAD_BUTTON_EAST))   a.padMask2 |= 1 << RETRO_DEVICE_ID_JOYPAD_Y;
        if (btn(SDL_GAMEPAD_BUTTON_WEST))   a.padMask2 |= 1 << RETRO_DEVICE_ID_JOYPAD_L2;
        if (btn(SDL_GAMEPAD_BUTTON_NORTH))  a.padMask2 |= 1 << RETRO_DEVICE_ID_JOYPAD_R2;
        if (btn(SDL_GAMEPAD_BUTTON_START))  a.padMask2 |= 1 << RETRO_DEVICE_ID_JOYPAD_START;
        if (btn(SDL_GAMEPAD_BUTTON_LEFT_SHOULDER))  a.padMask2 |= 1 << RETRO_DEVICE_ID_JOYPAD_SELECT;
        if (btn(SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER)) a.padMask2 |= 1 << RETRO_DEVICE_ID_JOYPAD_R;
        if (btn(SDL_GAMEPAD_BUTTON_DPAD_UP))    a.padMask2 |= 1 << RETRO_DEVICE_ID_JOYPAD_UP;
        if (btn(SDL_GAMEPAD_BUTTON_DPAD_DOWN))  a.padMask2 |= 1 << RETRO_DEVICE_ID_JOYPAD_DOWN;
        if (btn(SDL_GAMEPAD_BUTTON_DPAD_LEFT))  a.padMask2 |= 1 << RETRO_DEVICE_ID_JOYPAD_LEFT;
        if (btn(SDL_GAMEPAD_BUTTON_DPAD_RIGHT)) a.padMask2 |= 1 << RETRO_DEVICE_ID_JOYPAD_RIGHT;
        int lx = SDL_GetGamepadAxis(a.pad2, SDL_GAMEPAD_AXIS_LEFTX);
        int ly = SDL_GetGamepadAxis(a.pad2, SDL_GAMEPAD_AXIS_LEFTY);
        if (std::abs(lx) > 6000 || std::abs(ly) > 6000) {
            a.analogX2 = (int16_t)std::clamp(lx * 2, -32768, 32767);
            a.analogY2 = (int16_t)std::clamp(ly * 2, -32768, 32767);
        }
        int rx = SDL_GetGamepadAxis(a.pad2, SDL_GAMEPAD_AXIS_RIGHTX);
        int ry = SDL_GetGamepadAxis(a.pad2, SDL_GAMEPAD_AXIS_RIGHTY);
        if (std::abs(rx) > 6000 || std::abs(ry) > 6000) {
            a.cstickX2 = (int16_t)std::clamp(rx * 2, -32768, 32767);
            a.cstickY2 = (int16_t)std::clamp(ry * 2, -32768, 32767);
        }
        if (SDL_GetGamepadAxis(a.pad2, SDL_GAMEPAD_AXIS_LEFT_TRIGGER) > 16000)
            a.padMask2 |= 1 << RETRO_DEVICE_ID_JOYPAD_L2;
        if (SDL_GetGamepadAxis(a.pad2, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER) > 16000)
            a.padMask2 |= 1 << RETRO_DEVICE_ID_JOYPAD_R2;
    }

    // touch overlay
    if (a.screen == SCR_PLAY && touch_enabled(a)) {
        TouchLayout L = touch_layout(a);
        if (a.tStick.active) {
            float dx = std::clamp(a.tStick.x - L.stickX, -L.travel, L.travel);
            float dy = std::clamp(a.tStick.y - L.stickY, -L.travel, L.travel);
            a.analogX = (int16_t)(dx / L.travel * 32767.f);
            a.analogY = (int16_t)(dy / L.travel * 32767.f);
        }
        if (a.tCStick.active) {
            float dx = std::clamp(a.tCStick.x - L.cX, -L.cTravel, L.cTravel);
            float dy = std::clamp(a.tCStick.y - L.cY, -L.cTravel, L.cTravel);
            a.cstickX = (int16_t)(dx / L.cTravel * 32767.f);
            a.cstickY = (int16_t)(dy / L.cTravel * 32767.f);
        }
        a.padMask |= touch_pad_mask(a, L);
    }
}

// ------------------------------------------------------------------ touch handling

static void to_logical(App& a, float nx, float ny, float& lx, float& ly) {
    int ww = 0, wh = 0;
    SDL_GetWindowSize(a.win, &ww, &wh);
    SDL_RenderCoordinatesFromWindow(a.ren, nx * ww, ny * wh, &lx, &ly);
}

static int touch_button_hit(const App& a, float x, float y) {
    TouchLayout L = touch_layout(a);
    const float slop = 12 * ui_scale(a);
    for (int i = 0; i < 6; i++) {
        float dx = x - L.btn[i].x, dy = y - L.btn[i].y;
        float r = L.btn[i].r + slop;
        if (dx * dx + dy * dy <= r * r) return i;
    }
    return -1;
}

static bool touch_btn_down(const App& a, int i) {
    for (int s = 0; s < 6; s++)
        if (a.tBtn[s].active && a.tBtn[s].btn == i) return true;
    return false;
}

static void finger_down(App& a, const SDL_TouchFingerEvent& e) {
    if (a.screen != SCR_PLAY || a.paused || !touch_enabled(a)) return;
    float x, y;
    to_logical(a, e.x, e.y, x, y);
    TouchLayout L = touch_layout(a);
    if (std::hypot(x - L.pauseX, y - L.pauseY) < L.pauseR + 12) {
        a.paused = true;
        a.screen = SCR_PAUSE;
        a.nav = 0;
        if (a.audio) SDL_PauseAudioStreamDevice(a.audio);
        return;
    }
    if (!a.tStick.active && std::hypot(x - L.stickX, y - L.stickY) < L.stickR + 24) {
        a.tStick = {e.fingerID, true, x, y};
        return;
    }
    if (!a.tCStick.active && std::hypot(x - L.cX, y - L.cY) < L.cR + 20) {
        a.tCStick = {e.fingerID, true, x, y};
        return;
    }
    int b = touch_button_hit(a, x, y);
    if (b >= 0) {
        for (int i = 0; i < 6; i++)
            if (!a.tBtn[i].active) { a.tBtn[i] = {e.fingerID, true, x, y, b}; return; }
    }
}

static void finger_motion(App& a, const SDL_TouchFingerEvent& e) {
    float x, y;
    to_logical(a, e.x, e.y, x, y);
    if (a.tStick.active && a.tStick.id == e.fingerID) { a.tStick.x = x; a.tStick.y = y; }
    if (a.tCStick.active && a.tCStick.id == e.fingerID) { a.tCStick.x = x; a.tCStick.y = y; }
    for (int i = 0; i < 6; i++)
        if (a.tBtn[i].active && a.tBtn[i].id == e.fingerID) { a.tBtn[i].x = x; a.tBtn[i].y = y; }
}

static void finger_up(App& a, const SDL_TouchFingerEvent& e) {
    if (a.tStick.active && a.tStick.id == e.fingerID) a.tStick = {};
    if (a.tCStick.active && a.tCStick.id == e.fingerID) a.tCStick = {};
    for (int i = 0; i < 6; i++)
        if (a.tBtn[i].active && a.tBtn[i].id == e.fingerID) a.tBtn[i] = {};
}

// ------------------------------------------------------------------ UI

static bool ui_button(App& a, int idx, SDL_FRect r, const char* label, const char* value = nullptr) {
    bool hover = point_in(a.mx, a.my, r);
    if (hover && a.mouseMoved) a.nav = idx;
    bool sel = (a.nav == idx);
    fill_rect(a.ren, r.x, r.y, r.w, r.h, sel ? C_RED : C_PANEL);
    border_rect(a.ren, r.x, r.y, r.w, r.h, sel ? SDL_Color{255, 120, 110, 255} : SDL_Color{60, 70, 96, 255});
    float s = std::min(2.0f * ui_scale(a), (r.h - 10) / 7.0f);
    float ty = r.y + (r.h - 7 * s) * 0.5f;
    draw_text(a.ren, a.white, r.x + 22, ty, s, C_TEXT, label);
    if (value) {
        float vw = text_width(value, s);
        draw_text(a.ren, a.white, r.x + r.w - vw - 22, ty, s, C_GOLD, value);
    }
    return (hover && a.clicked) || (sel && a.enter);
}

static void ui_title(App& a, const char* title, const char* sub = nullptr) {
    float u = ui_scale(a);
    draw_text(a.ren, a.white, 70, 42, 3.0f + 2.0f * u, C_TEXT, title);
    fill_rect(a.ren, 70, 100 + 8 * u, 140, 5, C_RED);
    if (sub) draw_text(a.ren, a.white, 72, 116 + 14 * u, 2.0f * u, C_DIM, sub);
}

static void draw_toast(App& a) {
    if (a.toast.empty() || SDL_GetTicks() > a.toastUntil) return;
    float u = ui_scale(a);
    float w = text_width(a.toast.c_str(), 2 * u) + 48;
    float cx = (float)a.vw * 0.5f;
    fill_rect(a.ren, cx - w / 2, 650, w, 44, SDL_Color{0, 0, 0, 210});
    border_rect(a.ren, cx - w / 2, 650, w, 44, C_GOLD);
    draw_text_center(a.ren, a.white, cx, 664, 2 * u, C_GOLD, a.toast.c_str());
}

static void draw_launcher(App& a) {
    const float u = ui_scale(a);
    const float ts = 2.0f * u;
    fill_rect(a.ren, 0, 0, (float)a.vw, 720, C_BG);
    fill_rect(a.ren, 0, 0, (float)a.vw, 8, C_RED);
    fill_rect(a.ren, 0, 700, (float)a.vw, 20, SDL_Color{10, 12, 18, 255});

    const float contentW = std::min(1240.0f, (float)a.vw - 140.0f);
    const float x0 = ((float)a.vw - contentW) * 0.5f;
    const float bw = contentW * 0.46f;
    const float px = x0 + bw + 40;
    const float pw = contentW - bw - 40;

    if (a.logoTex) {
        SDL_FRect lr{x0, 40, 120 * u, 120 * u};
        SDL_RenderTexture(a.ren, a.logoTex, nullptr, &lr);
    }
    const float tx = x0 + (a.logoTex ? 140 * u : 0);
    draw_text(a.ren, a.white, tx, 50, 4.0f + 2.0f * u, C_TEXT, "MARIO KART 64");
    draw_text(a.ren, a.white, tx + 4, 118 + 10 * u, ts, C_RED, "N64 PLAYER  -  PC / MOBILE");
    draw_text(a.ren, a.white, tx + 4, 144 + 14 * u, ts * 0.85f, C_DIM,
              kAndroid ? "Touch controls, saved settings, real N64 gameplay."
                       : "Real game. Real tracks. Software-rendered N64 core.");

    a.navCount = 5;
    const float bh = 52 + 12 * u, gap = 10, by = 230;
    if (ui_button(a, 0, {x0, by, bw, bh}, "PLAY")) {
        if (start_game(a)) toast(a, "Loading Mario Kart 64...");
    }
    if (ui_button(a, 1, {x0, by + (bh + gap), bw, bh}, "SETTINGS")) {
        a.settingsBack = SCR_LAUNCHER;
        a.screen = SCR_SETTINGS;
        a.nav = 0;
    }
    if (ui_button(a, 2, {x0, by + 2 * (bh + gap), bw, bh}, "CONTROLS")) {
        a.screen = SCR_CONTROLS;
        a.nav = 0;
    }
    if (ui_button(a, 3, {x0, by + 3 * (bh + gap), bw, bh}, "CHANGE ROM...")) {
#ifdef __ANDROID__
        toast(a, "ROM is bundled in the APK");
#else
        static const SDL_DialogFileFilter filters[] = {
            {"N64 ROM", "z64;n64;v64;bin;u1"}, {"All files", "*"}
        };
        SDL_ShowOpenFileDialog([](void* ud, const char* const* files, int) {
            App& app = *(App*)ud;
            if (files && files[0]) {
                app.romPath = files[0];
                app.romData.clear();
                unload_game(app);
                toast(app, "ROM selected");
            }
        }, &a, a.win, filters, 2, a.baseDir.c_str(), false);
#endif
    }
    if (ui_button(a, 4, {x0, by + 4 * (bh + gap), bw, bh}, "EXIT")) a.quit = true;

    fill_rect(a.ren, px, 230, pw, 390, C_PANEL);
    border_rect(a.ren, px, 230, pw, 390, SDL_Color{54, 62, 84, 255});
    draw_text(a.ren, a.white, px + 26, 254, 2.0f + u, C_GOLD, "QUICK START");
    fill_rect(a.ren, px + 26, 284, 80, 4, C_GOLD);

    static const char* padLines[] = {
        "Left stick       steer",
        "A                accelerate",
        "B                brake / reverse",
        "Z                use item",
        "R                hop / drift",
        "START            start / pause",
        "II (top right)   player menu",
        "Settings         UI scale + sound",
    };
    static const char* keyLines[] = {
        "Arrows / WASD / left stick   steer",
        "Space / pad A                accelerate",
        "Shift / pad B                brake / reverse",
        "E / pad X                    use item (Z)",
        "Q / pad Y                    hop + drift (R)",
        "Enter / Start                pause",
        "Esc                          player menu",
        "F5 / F7                      save / load state",
    };
    const char* const* lines = kAndroid ? padLines : keyLines;
    const float lineH = 24 + 5 * u;
    for (int i = 0; i < 8; i++)
        draw_text(a.ren, a.white, px + 26, 300 + i * lineH, ts * 0.9f,
                  i < 5 ? C_TEXT : C_DIM, lines[i]);

    draw_text(a.ren, a.white, px + 26, 566, ts * 0.9f, C_DIM, "ROM");
    std::string rp = a.romPath;
    if (rp.size() > 44) rp = "..." + rp.substr(rp.size() - 41);
    draw_text(a.ren, a.white, px + 26 + 4 * ts, 566, ts * 0.9f,
              a.romData.empty() ? C_DIM : C_GREEN, rp.c_str());

    draw_text(a.ren, a.white, x0, 668, ts * 0.9f, C_DIM, "Developed by fanom");
    if (!a.coreError.empty())
        draw_text(a.ren, a.white, x0, 692, ts * 0.8f, C_RED, a.coreError.c_str());

    draw_toast(a);
}

static void draw_settings(App& a) {
    const float u = ui_scale(a);
    const float ts = 2.0f * u;
    fill_rect(a.ren, 0, 0, (float)a.vw, 720, C_BG);
    fill_rect(a.ren, 0, 0, (float)a.vw, 8, C_RED);
    ui_title(a, "SETTINGS", "Changes apply immediately and are saved.");

    a.navCount = 8;
    const float contentW = std::min(1120.0f, (float)a.vw - 140.0f);
    const float x0 = ((float)a.vw - contentW) * 0.5f;
    const float w = kAndroid ? contentW : contentW * 0.64f;
    const float h = 52, gap = 8, y0 = 172;
    auto row = [&](int i) { return y0 + i * (h + gap); };

    if (ui_button(a, 0, {x0, row(0), w, h}, "Fullscreen", a.set.fullscreen ? "ON" : "OFF")) {
        a.set.fullscreen = !a.set.fullscreen;
        apply_settings(a); save_settings(a);
    }
    if (ui_button(a, 1, {x0, row(1), w, h}, "Frame limit",
                  a.set.frameLimit == 30 ? "30 FPS" : "60 FPS")) {
        a.set.frameLimit = a.set.frameLimit == 60 ? 30 : 60;
        save_settings(a);
    }
    char vol[32]; snprintf(vol, sizeof(vol), "%d%%", a.set.volume);
    if (ui_button(a, 2, {x0, row(2), w, h}, "Volume", vol)) {
        a.set.volume = (a.set.volume + 10) % 110;
        apply_settings(a); save_settings(a);
    }
    if (a.nav == 2) {
        if (a.left)  { a.set.volume = std::max(0, a.set.volume - 10); apply_settings(a); save_settings(a); }
        if (a.right) { a.set.volume = std::min(100, a.set.volume + 10); apply_settings(a); save_settings(a); }
    }
    if (ui_button(a, 3, {x0, row(3), w, h}, "Show FPS", a.set.showFps ? "ON" : "OFF")) {
        a.set.showFps = !a.set.showFps; save_settings(a);
    }
    const char* touchNames[] = {"AUTO", "ON", "OFF"};
    if (ui_button(a, 4, {x0, row(4), w, h}, "Touch controls", touchNames[a.set.touchMode])) {
        a.set.touchMode = (a.set.touchMode + 1) % 3; save_settings(a);
    }
    static const int scales[] = {0, 100, 125, 150, 175};
    static const char* scaleNames[] = {"AUTO", "100%", "125%", "150%", "175%"};
    int si = 0;
    for (int i = 0; i < 5; i++) if (scales[i] == a.set.uiScale) si = i;
    if (ui_button(a, 5, {x0, row(5), w, h}, "UI scale", scaleNames[si])) {
        a.set.uiScale = scales[(si + 1) % 5];
        save_settings(a);
    }
    if (ui_button(a, 6, {x0, row(6), w, h}, "Texture filter",
                  a.set.linearFilter ? "LINEAR" : "NEAREST")) {
        a.set.linearFilter = !a.set.linearFilter; apply_settings(a); save_settings(a);
    }
    if (ui_button(a, 7, {x0, row(7), w, h}, "Back")) {
        a.screen = a.settingsBack;
        a.nav = 0;
    }

    if (!kAndroid) {
        const float ix = x0 + w + 40, iw = contentW - w - 40;
        fill_rect(a.ren, ix, y0, iw, 320, C_PANEL);
        draw_text(a.ren, a.white, ix + 26, y0 + 22, 2.0f + u, C_GOLD, "DISPLAY");
        draw_text(a.ren, a.white, ix + 26, y0 + 58, ts, C_DIM, "4:3 picture, letterboxed.");
        draw_text(a.ren, a.white, ix + 26, y0 + 84, ts, C_DIM, "UI scale resizes menus and");
        draw_text(a.ren, a.white, ix + 26, y0 + 110, ts, C_DIM, "the touch overlay.");
        draw_text(a.ren, a.white, ix + 26, y0 + 146, 2.0f + u, C_GOLD, "SAVE DATA");
        draw_text(a.ren, a.white, ix + 26, y0 + 180, ts, C_DIM, "SRAM + state live in the");
        draw_text(a.ren, a.white, ix + 26, y0 + 206, ts, C_DIM, "player save folder.");
    }

    draw_text(a.ren, a.white, x0, 668, ts * 0.9f, C_DIM, "Esc / Back returns.");
    draw_toast(a);
}

static void draw_controls(App& a) {
    const float u = ui_scale(a);
    const float ts = 2.0f * u;
    fill_rect(a.ren, 0, 0, (float)a.vw, 720, C_BG);
    fill_rect(a.ren, 0, 0, (float)a.vw, 8, C_RED);

    if (kAndroid) {
        ui_title(a, "TOUCH CONTROLS", "The overlay appears while you race. Size it in Settings.");
        a.navCount = 1;
        static const char* rows[] = {
            "Left stick        steer",
            "A                 accelerate",
            "B                 brake / reverse",
            "Z                 use item",
            "R                 hop / drift",
            "L                 look behind",
            "C pad             camera",
            "START             start / pause race",
            "II (top right)    player menu",
            "Settings          UI scale + sound",
        };
        const float x = 70, w = std::min(1000.0f, (float)a.vw - 140.0f);
        for (int i = 0; i < 10; i++)
            draw_text(a.ren, a.white, x, 190 + i * (28 + 8 * u), ts,
                      i < 8 ? C_TEXT : C_DIM, rows[i]);
        if (ui_button(a, 0, {x, 618, std::min(420.0f, w), 52}, "Back")) {
            a.screen = SCR_LAUNCHER;
            a.nav = 0;
        }
        draw_toast(a);
        return;
    }

    ui_title(a, "CONTROLS", "Click a binding, then press the key you want.");
    a.navCount = ACT_COUNT + 2;
    const float x = 70, w = 650, h = 36, y0 = 168, gap = 4;
    for (int i = 0; i < ACT_COUNT; i++) {
        const char* keyName = a.remapAction == i ? "PRESS A KEY..." :
                              SDL_GetScancodeName(a.set.keys[i]);
        if (ui_button(a, i, {x, y0 + i * (h + gap), w, h}, kActionNames[i], keyName)) {
            a.remapAction = i;
        }
    }
    if (ui_button(a, ACT_COUNT, {x, y0 + (float)ACT_COUNT * (h + gap) + 12, w, h},
                  "Reset default bindings")) {
        Settings d;
        for (int i = 0; i < ACT_COUNT; i++) a.set.keys[i] = d.keys[i];
        save_settings(a);
        toast(a, "Bindings reset");
    }
    if (ui_button(a, ACT_COUNT + 1, {x, y0 + (float)(ACT_COUNT + 1) * (h + gap) + 12, w, h}, "Back")) {
        a.screen = SCR_LAUNCHER;
        a.nav = 0;
    }

    const float px = std::min(760.0f, (float)a.vw - 520.0f);
    fill_rect(a.ren, px, 168, 450, 400, C_PANEL);
    draw_text(a.ren, a.white, px + 26, 192, 2.0f + u, C_GOLD, "GAMEPAD (standard layout)");
    static const char* pad[] = {
        "A (south)        accelerate",
        "B (east)         brake / reverse",
        "X (west)         use item (Z)",
        "Y (north)        hop / drift (R)",
        "LB               look behind (L)",
        "RB               camera right",
        "Start            pause",
        "Left stick       steer",
        "Right stick      camera (C buttons)",
        "D-pad            menu navigation",
    };
    for (int i = 0; i < 10; i++)
        draw_text(a.ren, a.white, px + 26, 226 + i * 30, std::min(ts, 2.4f), C_TEXT, pad[i]);

    draw_text(a.ren, a.white, px, 600, ts * 0.9f, C_DIM, "Steering is always WASD / arrows.");
    draw_text(a.ren, a.white, px, 626, ts * 0.9f, C_DIM, "Tab = fast forward, F8 = reset game.");
    draw_toast(a);
}

static void draw_game(App& a) {
    set_color(a.ren, SDL_Color{0, 0, 0, 255});
    SDL_RenderClear(a.ren);

    float gw = 960, gh = 720;
    float gx = ((float)a.vw - gw) * 0.5f;
    if (a.haveFrame && a.frame) {
        SDL_FRect dst{gx, 0, gw, gh};
        SDL_RenderTexture(a.ren, a.frame, nullptr, &dst);
    } else {
        draw_text_center(a.ren, a.white, (float)a.vw * 0.5f, 340, 3 * ui_scale(a), C_TEXT, "LOADING...");
    }

    if (a.set.showFps) {
        char fps[32]; snprintf(fps, sizeof(fps), "%d FPS", a.fpsShown);
        draw_text(a.ren, a.white, 14, 10, 2 * ui_scale(a), C_GOLD, fps);
    }

    if (touch_enabled(a)) {
        TouchLayout L = touch_layout(a);
        const float u = ui_scale(a);

        // left analog stick
        fill_circle(a.ren, a.white, L.stickX + 4 * u, L.stickY + 5 * u, L.stickR + 2, {0, 0, 0, 70});
        fill_circle(a.ren, a.white, L.stickX, L.stickY, L.stickR, {12, 16, 26, 100});
        ring_circle(a.ren, a.white, L.stickX, L.stickY, L.stickR, 5 * u, {255, 255, 255, 80});
        ring_circle(a.ren, a.white, L.stickX, L.stickY, L.stickR * 0.62f, 2 * u, {255, 255, 255, 40});

        float kx = L.stickX, ky = L.stickY;
        if (a.tStick.active) {
            float dx = a.tStick.x - L.stickX, dy = a.tStick.y - L.stickY;
            float len = std::hypot(dx, dy);
            if (len > L.travel) { dx *= L.travel / len; dy *= L.travel / len; }
            kx += dx; ky += dy;
        }
        fill_circle(a.ren, a.white, kx + 3 * u, ky + 4 * u, L.knobR, {0, 0, 0, 80});
        fill_circle(a.ren, a.white, kx, ky, L.knobR,
                    a.tStick.active ? SDL_Color{255, 208, 74, 220} : SDL_Color{226, 232, 246, 200});
        ring_circle(a.ren, a.white, kx, ky, L.knobR, 3 * u, {255, 255, 255, 150});

        // camera pad
        fill_circle(a.ren, a.white, L.cX + 3 * u, L.cY + 4 * u, L.cR + 2, {0, 0, 0, 70});
        fill_circle(a.ren, a.white, L.cX, L.cY, L.cR, {12, 16, 26, 120});
        ring_circle(a.ren, a.white, L.cX, L.cY, L.cR, 3 * u, {255, 255, 255, 90});
        float cx = L.cX, cy = L.cY;
        if (a.tCStick.active) {
            float dx = a.tCStick.x - L.cX, dy = a.tCStick.y - L.cY;
            float len = std::hypot(dx, dy);
            if (len > L.cTravel) { dx *= L.cTravel / len; dy *= L.cTravel / len; }
            cx += dx; cy += dy;
        }
        fill_circle(a.ren, a.white, cx, cy, L.cKnob,
                    a.tCStick.active ? SDL_Color{255, 208, 74, 220} : SDL_Color{220, 226, 240, 190});
        draw_text_center(a.ren, a.white, L.cX, L.cY - L.cR - 10 * u, 1.8f * u,
                         SDL_Color{240, 244, 255, 180}, "C");

        static const SDL_Color accents[6] = {
            {232, 72, 60, 255}, {70, 140, 235, 255}, {255, 190, 60, 255},
            {90, 200, 130, 255}, {170, 180, 200, 255}, {255, 208, 74, 255},
        };
        for (int i = 0; i < 6; i++) {
            const TouchButton& b = L.btn[i];
            bool on = touch_btn_down(a, i);
            SDL_Color ac = accents[i];
            fill_circle(a.ren, a.white, b.x + 3 * u, b.y + 5 * u, b.r + 2, {0, 0, 0, 80});
            fill_circle(a.ren, a.white, b.x, b.y, b.r,
                        on ? SDL_Color{ac.r, ac.g, ac.b, 235} : SDL_Color{12, 16, 26, 155});
            ring_circle(a.ren, a.white, b.x, b.y, b.r, 4 * u,
                        {ac.r, ac.g, ac.b, (Uint8)(on ? 255 : 190)});
            float ls = (i == 5 ? 1.7f : 2.6f) * u;
            draw_text_center(a.ren, a.white, b.x, b.y - 3.5f * ls, ls,
                             on ? SDL_Color{20, 20, 24, 255} : SDL_Color{240, 244, 255, 235},
                             b.label);
        }

        // app pause button
        fill_circle(a.ren, a.white, L.pauseX + 3 * u, L.pauseY + 4 * u, L.pauseR + 2, {0, 0, 0, 70});
        fill_circle(a.ren, a.white, L.pauseX, L.pauseY, L.pauseR, {12, 16, 26, 155});
        ring_circle(a.ren, a.white, L.pauseX, L.pauseY, L.pauseR, 3 * u, {255, 255, 255, 110});
        draw_text_center(a.ren, a.white, L.pauseX, L.pauseY - 7 * 1.1f * u, 2.2f * u,
                         SDL_Color{240, 244, 255, 230}, "II");
    }

    draw_toast(a);
}

static void draw_pause(App& a) {
    draw_game(a);
    const float u = ui_scale(a);
    const float ts = 2.0f * u;
    const float cx = (float)a.vw * 0.5f;
    fill_rect(a.ren, 0, 0, (float)a.vw, 720, SDL_Color{0, 0, 0, 190});
    const float pw = std::min(620.0f, (float)a.vw - 160.0f);
    const float px = cx - pw * 0.5f;
    fill_rect(a.ren, px, 96, pw, 548, SDL_Color{24, 28, 42, 245});
    border_rect(a.ren, px, 96, pw, 548, C_RED);
    draw_text_center(a.ren, a.white, cx, 122, 4.0f + u, C_TEXT, "PAUSED");
    fill_rect(a.ren, cx - 50, 176, 100, 4, C_RED);

    a.navCount = 6;
    const float x = px + 40, w = pw - 80, h = 54, gap = 8, y0 = 210;
    if (ui_button(a, 0, {x, y0, w, h}, "Resume")) {
        a.paused = false;
        if (a.audio) SDL_ResumeAudioStreamDevice(a.audio);
        a.nextTick = SDL_GetPerformanceCounter();
        a.screen = SCR_PLAY;
    }
    if (ui_button(a, 1, {x, y0 + (h + gap), w, h}, "Save state")) save_state(a);
    if (ui_button(a, 2, {x, y0 + 2 * (h + gap), w, h}, "Load state")) load_state(a);
    if (ui_button(a, 3, {x, y0 + 3 * (h + gap), w, h}, "Reset game")) {
        if (a.gameLoaded) a.api.retro_reset();
        toast(a, "Game reset");
    }
    if (ui_button(a, 4, {x, y0 + 4 * (h + gap), w, h}, "Settings")) {
        a.settingsBack = SCR_PAUSE;
        a.screen = SCR_SETTINGS;
        a.nav = 0;
    }
    if (ui_button(a, 5, {x, y0 + 5 * (h + gap), w, h}, "Quit to menu")) {
        save_sram(a);
        a.screen = SCR_LAUNCHER;
        a.paused = false;
        a.nav = 0;
        if (a.audio) SDL_PauseAudioStreamDevice(a.audio);
    }

    draw_text_center(a.ren, a.white, cx, 600, ts * 0.85f, C_DIM,
                     kAndroid ? "Tap II while racing to reopen this menu." :
                                "F5 save  |  F7 load  |  F8 reset");
    draw_toast(a);
}

// ------------------------------------------------------------------ events

static void on_key(App& a, SDL_Scancode sc) {
    if (a.remapAction >= 0) {
        if (sc == SDL_SCANCODE_ESCAPE) {
            a.remapAction = -1;
        } else {
            a.set.keys[a.remapAction] = sc;
            a.remapAction = -1;
            save_settings(a);
            toast(a, "Binding updated");
        }
        return;
    }
    if (sc == SDL_SCANCODE_ESCAPE) a.esc = true;
    if (sc == SDL_SCANCODE_RETURN || sc == SDL_SCANCODE_KP_ENTER) a.enter = true;
    if (sc == SDL_SCANCODE_UP) a.up = true;
    if (sc == SDL_SCANCODE_DOWN) a.down = true;
    if (sc == SDL_SCANCODE_LEFT) a.left = true;
    if (sc == SDL_SCANCODE_RIGHT) a.right = true;
    if (sc == SDL_SCANCODE_TAB && a.screen == SCR_PLAY) a.fastForward = true;
    if (a.screen == SCR_PLAY) {
        if (sc == SDL_SCANCODE_F5) save_state(a);
        if (sc == SDL_SCANCODE_F7) load_state(a);
        if (sc == SDL_SCANCODE_F8) {
            if (a.gameLoaded) a.api.retro_reset();
            toast(a, "Game reset");
        }
    }
}

static void poll_events(App& a) {
    a.clicked = false;
    a.enter = false; a.up = false; a.down = false;
    a.left = false; a.right = false; a.esc = false;
    a.mouseMoved = false;

    SDL_Event e;
    while (SDL_PollEvent(&e)) {
        switch (e.type) {
            case SDL_EVENT_QUIT:
                a.quit = true;
                break;
            case SDL_EVENT_KEY_DOWN:
                if (!e.key.repeat) on_key(a, e.key.scancode);
                break;
            case SDL_EVENT_KEY_UP:
                if (e.key.scancode == SDL_SCANCODE_TAB) a.fastForward = false;
                break;
            case SDL_EVENT_MOUSE_MOTION: {
                float lx, ly;
                SDL_RenderCoordinatesFromWindow(a.ren, e.motion.x, e.motion.y, &lx, &ly);
                a.mx = lx; a.my = ly; a.mouseMoved = true;
                break;
            }
            case SDL_EVENT_MOUSE_BUTTON_DOWN:
                if (e.button.button == SDL_BUTTON_LEFT) {
                    float lx, ly;
                    SDL_RenderCoordinatesFromWindow(a.ren, e.button.x, e.button.y, &lx, &ly);
                    a.mx = lx; a.my = ly; a.clicked = true;
                }
                break;
            case SDL_EVENT_WINDOW_RESIZED:
            case SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED:
                update_logical(a);
                break;
            case SDL_EVENT_GAMEPAD_ADDED:
                if (!a.pad) a.pad = SDL_OpenGamepad(e.gdevice.which);
                else if (!a.pad2) a.pad2 = SDL_OpenGamepad(e.gdevice.which);
                break;
            case SDL_EVENT_GAMEPAD_REMOVED:
                if (a.pad && SDL_GetGamepadID(a.pad) == e.gdevice.which) {
                    SDL_CloseGamepad(a.pad);
                    a.pad = nullptr;
                } else if (a.pad2 && SDL_GetGamepadID(a.pad2) == e.gdevice.which) {
                    SDL_CloseGamepad(a.pad2);
                    a.pad2 = nullptr;
                }
                break;
            case SDL_EVENT_GAMEPAD_BUTTON_DOWN:
                if (a.screen != SCR_PLAY) {
                    switch (e.gbutton.button) {
                        case SDL_GAMEPAD_BUTTON_DPAD_UP: a.up = true; break;
                        case SDL_GAMEPAD_BUTTON_DPAD_DOWN: a.down = true; break;
                        case SDL_GAMEPAD_BUTTON_DPAD_LEFT: a.left = true; break;
                        case SDL_GAMEPAD_BUTTON_DPAD_RIGHT: a.right = true; break;
                        case SDL_GAMEPAD_BUTTON_SOUTH: a.enter = true; break;
                        case SDL_GAMEPAD_BUTTON_EAST: a.esc = true; break;
                        case SDL_GAMEPAD_BUTTON_START: a.esc = true; break;
                        default: break;
                    }
                } else if (e.gbutton.button == SDL_GAMEPAD_BUTTON_START) {
                    a.esc = true;
                }
                break;
            case SDL_EVENT_FINGER_DOWN:
                finger_down(a, e.tfinger);
                break;
            case SDL_EVENT_FINGER_MOTION:
                finger_motion(a, e.tfinger);
                break;
            case SDL_EVENT_FINGER_UP:
            case SDL_EVENT_FINGER_CANCELED:
                finger_up(a, e.tfinger);
                break;
            default:
                break;
        }
    }

    // menu navigation
    if (a.screen != SCR_PLAY) {
        if (a.up)   a.nav = (a.nav - 1 + a.navCount) % a.navCount;
        if (a.down) a.nav = (a.nav + 1) % a.navCount;
        if (a.mx < 0) { a.mx = 0; a.my = 0; }
    }

    // escape behavior
    if (a.esc) {
        if (a.screen == SCR_PLAY) {
            a.paused = true;
            a.screen = SCR_PAUSE;
            a.nav = 0;
            if (a.audio) SDL_PauseAudioStreamDevice(a.audio);
        } else if (a.screen == SCR_PAUSE) {
            a.paused = false;
            if (a.audio) SDL_ResumeAudioStreamDevice(a.audio);
            a.screen = SCR_PLAY;
            a.nextTick = SDL_GetPerformanceCounter();
        } else if (a.screen == SCR_SETTINGS) {
            a.screen = a.settingsBack;
            a.nav = 0;
        } else if (a.screen == SCR_CONTROLS) {
            a.screen = SCR_LAUNCHER;
            a.nav = 0;
        }
    }
}

// ------------------------------------------------------------------ frame pacing

static void pace_to(uint64_t& tick, double fps) {
    double freq = (double)SDL_GetPerformanceFrequency();
    if (fps < 1) fps = 60.0;
    tick += (uint64_t)(freq / fps);
    uint64_t now = SDL_GetPerformanceCounter();
    if (tick > now) {
        double ns = (double)(tick - now) * 1e9 / freq;
        if (ns > 0) SDL_DelayNS((uint64_t)ns);
    } else if (now - tick > (uint64_t)(freq / fps) * 4) {
        tick = now;
    }
}

static void pace(App& a) {
    pace_to(a.nextTick, a.set.frameLimit == 30 ? 30.0 : a.coreFps);
}

// ------------------------------------------------------------------ self test

static bool save_screenshot(App& a, const char* path) {
    draw_game(a);
    SDL_Surface* raw = SDL_RenderReadPixels(a.ren, nullptr);
    SDL_RenderPresent(a.ren);
    if (!raw) return false;
    SDL_Surface* s = SDL_ConvertSurface(raw, SDL_PIXELFORMAT_ARGB8888);
    SDL_DestroySurface(raw);
    if (!s) return false;
    bool ok = SDL_SaveBMP(s, path);
    SDL_DestroySurface(s);
    return ok;
}

static bool capture(App& a, const char* path) {
    SDL_Surface* raw = SDL_RenderReadPixels(a.ren, nullptr);
    if (!raw) return false;
    SDL_Surface* s = SDL_ConvertSurface(raw, SDL_PIXELFORMAT_ARGB8888);
    SDL_DestroySurface(raw);
    if (!s) return false;
    bool ok = SDL_SaveBMP(s, path);
    SDL_DestroySurface(s);
    return ok;
}

static int ui_test(App& a, const std::string& dir) {
    std::error_code ec;
    fs::create_directories(dir, ec);
    int ok = 0, total = 0;
    auto shot = [&](const char* name) {
        total++;
        char p[512];
        snprintf(p, sizeof(p), "%s/%s.bmp", dir.c_str(), name);
        if (capture(a, p)) ok++;
        else SDL_Log("[ui] capture failed: %s (%s)", name, SDL_GetError());
    };
    a.screen = SCR_LAUNCHER; a.nav = 0; draw_launcher(a); shot("01_launcher");
    a.screen = SCR_SETTINGS; a.nav = 2; draw_settings(a); shot("02_settings");
    a.screen = SCR_CONTROLS; a.nav = 1; draw_controls(a); shot("03_controls");
    a.screen = SCR_PAUSE;    a.nav = 0; draw_pause(a);    shot("04_pause");
    SDL_Log("[ui] %d/%d screens captured", ok, total);
    return ok == total ? 0 : 1;
}

static int settings_test(App& a) {
    Settings orig = a.set;
    a.set.volume = 37;
    a.set.frameLimit = 30;
    a.set.showFps = true;
    a.set.keys[ACT_A] = SDL_SCANCODE_K;
    save_settings(a);

    Settings blank;
    a.set = blank;
    load_settings(a);
    bool ok = a.set.volume == 37 && a.set.frameLimit == 30 && a.set.showFps &&
              a.set.keys[ACT_A] == SDL_SCANCODE_K;
    SDL_Log("[settings] vol=%d limit=%d fps=%d key=%d %s",
            a.set.volume, a.set.frameLimit, (int)a.set.showFps,
            (int)a.set.keys[ACT_A], ok ? "PASS" : "FAIL");

    // A finger parked in slot 0 must press the button it landed on, not "A".
    TouchLayout TL = touch_layout(a);
    a.tBtn[0] = {1, true, TL.btn[5].x, TL.btn[5].y, 5};
    bool touchOk = touch_pad_mask(a, TL) == (1 << RETRO_DEVICE_ID_JOYPAD_START);
    a.tBtn[0] = {};
    SDL_Log("[touch] slot0->START %s", touchOk ? "PASS" : "FAIL");
    ok = ok && touchOk;

    a.set = orig;
    save_settings(a);
    return ok ? 0 : 1;
}

static int auto_test(App& a, const std::string& dir, int frames) {
    if (!start_game(a)) {
        SDL_Log("[auto] start failed: %s", a.toast.c_str());
        return 1;
    }
    std::error_code ec;
    fs::create_directories(dir, ec);
    for (int f = 0; f < frames; f++) {
        a.padMask = 0;
        if (f >= 900 && f < 904) a.padMask |= 1 << RETRO_DEVICE_ID_JOYPAD_START;
        for (int k = 0; k < 16; k++) {
            int t = 1000 + k * 80;
            if (f >= t && f < t + 4) a.padMask |= 1 << RETRO_DEVICE_ID_JOYPAD_B;
        }
        if (f >= 2600) a.padMask |= 1 << RETRO_DEVICE_ID_JOYPAD_B;
        if (f >= 2800 && f < 3060) a.analogX = -32000;
        else if (f >= 3060 && f < 3260) a.analogX = 32000;
        else a.analogX = 0;
        a.api.retro_run();
        if (f >= 850 && f % 100 == 0) {
            char name[512];
            snprintf(name, sizeof(name), "%s/auto_%04d.bmp", dir.c_str(), f);
            save_screenshot(a, name);
            SDL_Log("[auto] frame %d video=%d", f, a.videoFrames);
        }
    }
    SDL_Log("[auto] done frames=%d video=%d audio=%llu", frames, a.videoFrames,
            (unsigned long long)a.audioFrames);
    return 0;
}

static int self_test(App& a, int frames, const char* shot) {
    SDL_Log("[selftest] core: %s", a.corePath.c_str());
    if (!start_game(a)) {
        SDL_Log("[selftest] FAIL start_game: %s", a.toast.c_str());
        return 1;
    }
    int v0 = a.videoFrames;
    size_t au0 = a.audioFrames;
    a.audioPeak = 0;
    for (int i = 0; i < frames; i++) a.api.retro_run();

    draw_game(a);
    SDL_Surface* raw = SDL_RenderReadPixels(a.ren, nullptr);
    SDL_RenderPresent(a.ren);
    SDL_Surface* s = raw ? SDL_ConvertSurface(raw, SDL_PIXELFORMAT_ARGB8888) : nullptr;
    bool read = s != nullptr;
    int vw = s ? s->w : 0, vh = s ? s->h : 0;
    int nonblack = 0;
    if (s) {
        for (int y = 0; y < vh; y++) {
            const uint32_t* row = (const uint32_t*)((const uint8_t*)s->pixels + y * s->pitch);
            for (int x = 0; x < vw; x++)
                if ((row[x] & 0xFFFFFF) > 0x181818) nonblack++;
        }
    }
    if (s && shot) {
        if (SDL_SaveBMP(s, shot)) SDL_Log("[selftest] screenshot: %s", shot);
        else SDL_Log("[selftest] screenshot failed: %s", SDL_GetError());
    }
    if (raw) SDL_DestroySurface(raw);
    if (s) SDL_DestroySurface(s);

    bool okVideo = a.videoFrames - v0 >= frames / 2;
    bool okAudio = a.audioFrames > au0 && a.audioPeak > 200;
    bool okPixels = read && nonblack > (vw * vh) / 100;
    SDL_Log("[selftest] frames=%d video=%d audio=%llu peak=%d size=%dx%d nonblack=%d read=%d",
            frames, a.videoFrames - v0, (unsigned long long)(a.audioFrames - au0),
            a.audioPeak, a.frameW, a.frameH, nonblack, (int)read);
    SDL_Log("[selftest] %s", (okVideo && okAudio && okPixels) ? "PASS" : "FAIL");
    return (okVideo && okAudio && okPixels) ? 0 : 1;
}

static int state_test(App& a) {
    if (!start_game(a)) {
        SDL_Log("[state] start failed: %s", a.toast.c_str());
        return 1;
    }
    for (int i = 0; i < 900; i++) a.api.retro_run();
    bool saved = save_state(a);
    fs::path sp = fs::path(a.saveDir) / "mk64.state";
    std::error_code ec;
    uint64_t sz = fs::exists(sp, ec) ? (uint64_t)fs::file_size(sp, ec) : 0;
    for (int i = 0; i < 120; i++) a.api.retro_run();
    bool loaded = load_state(a);
    for (int i = 0; i < 60; i++) a.api.retro_run();
    bool ok = saved && loaded && sz > 1024 && a.videoFrames > 0;
    SDL_Log("[state] saved=%d loaded=%d size=%llu video=%d %s",
            (int)saved, (int)loaded, (unsigned long long)sz, a.videoFrames,
            ok ? "PASS" : "FAIL");
    return ok ? 0 : 1;
}

// ------------------------------------------------------------------ main

int main(int argc, char** argv) {
#ifdef _WIN32
    // Built as a windowed app, so no console pops up on double-click. Borrow the
    // parent console when run from a shell (self-tests), and stay silent otherwise.
    {
        HANDLE so = GetStdHandle(STD_OUTPUT_HANDLE);
        bool havePipe = so && so != INVALID_HANDLE_VALUE &&
                        (GetFileType(so) == FILE_TYPE_PIPE || GetFileType(so) == FILE_TYPE_DISK);
        if (!havePipe) {
            if (AttachConsole(ATTACH_PARENT_PROCESS)) {
                freopen("CONOUT$", "w", stdout);
                freopen("CONOUT$", "w", stderr);
            } else {
                freopen("NUL", "w", stdout);
                freopen("NUL", "w", stderr);
            }
        }
    }
#endif
    setvbuf(stdout, nullptr, _IONBF, 0);
    setvbuf(stderr, nullptr, _IONBF, 0);
#ifdef _WIN32
    // SDL's default Windows logger needs a real console; route logs to stderr so
    // redirected test runs still capture [selftest]/[settings] lines.
    SDL_SetLogOutputFunction([](void*, int, SDL_LogPriority,
                                const char* message) {
        fprintf(stderr, "%s\n", message);
    }, nullptr);
#endif
    int testFrames = 0;
    int autoFrames = 0;
    bool stateTest = false;
    bool settingsTest = false;
    bool autostart = false;
    std::string autoDir, uiDir, recordDir;
    int recordFrames = 0, recordEvery = 30;
    const char* shot = nullptr;
    std::string cliRom, cliCore;
    std::vector<std::pair<std::string, std::string>> cliOptions;

    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "--self-test")) {
            testFrames = 600;
            if (i + 1 < argc && argv[i + 1][0] != '-') testFrames = atoi(argv[++i]);
        } else if (!strcmp(argv[i], "--core-option") && i + 1 < argc) {
            std::string kv = argv[++i];
            auto eq = kv.find('=');
            if (eq != std::string::npos)
                cliOptions.emplace_back(kv.substr(0, eq), kv.substr(eq + 1));
        } else if (!strcmp(argv[i], "--screenshot") && i + 1 < argc) {
            shot = argv[++i];
        } else if (!strcmp(argv[i], "--state-test")) {
            stateTest = true;
        } else if (!strcmp(argv[i], "--ui-test") && i + 1 < argc) {
            uiDir = argv[++i];
        } else if (!strcmp(argv[i], "--record") && i + 1 < argc) {
            recordDir = argv[++i];
        } else if (!strcmp(argv[i], "--autostart")) {
            autostart = true;
        } else if (!strcmp(argv[i], "--record-frames") && i + 1 < argc) {
            recordFrames = atoi(argv[++i]);
        } else if (!strcmp(argv[i], "--record-every") && i + 1 < argc) {
            recordEvery = atoi(argv[++i]);
        } else if (!strcmp(argv[i], "--settings-test")) {
            settingsTest = true;
        } else if (!strcmp(argv[i], "--auto") && i + 1 < argc) {
            autoDir = argv[++i];
            autoFrames = 2400;
        } else if (!strcmp(argv[i], "--frames") && i + 1 < argc) {
            autoFrames = atoi(argv[++i]);
        } else if (!strcmp(argv[i], "--rom") && i + 1 < argc) {
            cliRom = argv[++i];
        } else if (!strcmp(argv[i], "--core") && i + 1 < argc) {
            cliCore = argv[++i];
        } else if (!strcmp(argv[i], "--help")) {
            printf("MK64 Player\n"
                   "  --self-test [frames]   run core headless-ish and verify frames/audio\n"
                   "  --screenshot <file>    save a BMP after self-test\n"
                   "  --state-test           save, advance, load a savestate\n"
                   "  --ui-test <dir>        render every UI screen to BMP\n"
                   "  --settings-test        save/reload settings round-trip\n"
                   "  --autostart            skip the launcher and boot straight into the game\n"
                   "  --record <dir>         run normally, save screenshots for real-input tests\n"
                   "  --record-frames <n>    stop after n frames in --record mode\n"
                   "  --record-every <n>     screenshot interval in --record mode\n"
                   "  --auto <dir>           scripted menu/race run with screenshots\n"
                   "  --frames <n>           frame count for --auto\n"
                   "  --rom <file>           override ROM path\n"
                   "  --core <file>          override core path\n"
                   "  --core-option k=v      override a core option (repeatable)\n");
            return 0;
        }
    }

    App app;
    g_app = &app;
    // CLI overrides win over the defaults applied inside load_core.
    for (auto& kv : cliOptions) app.coreOptions[kv.first] = kv.second;

    if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO | SDL_INIT_GAMEPAD)) {
        SDL_Log("SDL_Init failed: %s", SDL_GetError());
        return 1;
    }
#ifdef __ANDROID__
    SDL_SetHint(SDL_HINT_ORIENTATIONS, "LandscapeLeft LandscapeRight");
#endif

    init_paths(app);
    load_settings(app);
#ifdef __ANDROID__
    app.set.fullscreen = true;
#endif
    if (!cliRom.empty()) app.romPath = cliRom;
    if (!cliCore.empty()) app.corePath = cliCore;

    Uint32 flags = SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY;
    if (app.set.fullscreen) flags |= SDL_WINDOW_FULLSCREEN;
    app.win = SDL_CreateWindow("MK64 Player", 1280, 720, flags);
    if (!app.win) {
        SDL_Log("SDL_CreateWindow failed: %s", SDL_GetError());
        return 1;
    }
#ifdef __ANDROID__
    // Phones must use a hardware driver: SDL's default pick can land on the
    // software renderer, which blits the whole screen on the CPU every frame.
    app.ren = SDL_CreateRenderer(app.win, "opengles2");
    if (!app.ren) app.ren = SDL_CreateRenderer(app.win, nullptr);
#else
    app.ren = SDL_CreateRenderer(app.win, nullptr);
#endif
    if (!app.ren) {
        SDL_Log("SDL_CreateRenderer failed: %s", SDL_GetError());
        return 1;
    }
    SDL_Log("renderer=%s", SDL_GetRendererName(app.ren));
#ifdef __ANDROID__
    // Vsync only aligns the present; the software pacer still decides how
    // often the emulator runs. Otherwise a 120 Hz panel would make the core
    // run 120 times a second, thrash the CPU and judder.
    app.vsync = SDL_SetRenderVSync(app.ren, 1);
    SDL_Log("vsync=%d", (int)app.vsync);
#else
    SDL_SetRenderVSync(app.ren, 0);
#endif
    update_logical(app);
    SDL_SetRenderDrawBlendMode(app.ren, SDL_BLENDMODE_BLEND);

    SDL_Surface* ws = SDL_CreateSurface(2, 2, SDL_PIXELFORMAT_RGBA8888);
    if (ws) {
        SDL_FillSurfaceRect(ws, nullptr, 0xFFFFFFFF);
        app.white = SDL_CreateTextureFromSurface(app.ren, ws);
        SDL_DestroySurface(ws);
    }
    if (app.white) SDL_SetTextureBlendMode(app.white, SDL_BLENDMODE_BLEND);

    std::string logoPath =
#ifdef __ANDROID__
        "icon.bmp";
#else
        (fs::path(app.baseDir) / "icon.bmp").string();
#endif
    if (SDL_Surface* ls = SDL_LoadBMP(logoPath.c_str())) {
        app.logoTex = SDL_CreateTextureFromSurface(app.ren, ls);
        SDL_DestroySurface(ls);
    }

    if (!app.set.fullscreen) SDL_SetWindowFullscreen(app.win, false);
    apply_settings(app);
    app.fpsLast = SDL_GetTicks();

    if (!recordDir.empty()) {
        std::error_code ec;
        fs::create_directories(recordDir, ec);
        app.recordDir = recordDir;
        app.recordLimit = recordFrames;
        app.recordEvery = recordEvery;
    }

    if (autostart) {
        if (!start_game(app)) SDL_Log("[start] %s", app.toast.c_str());
    }

    if (settingsTest) {
        int rc = settings_test(app);
        shutdown_core(app);
        if (app.logoTex) SDL_DestroyTexture(app.logoTex);
        SDL_DestroyTexture(app.white);
        if (app.frame) SDL_DestroyTexture(app.frame);
        SDL_DestroyRenderer(app.ren);
        SDL_DestroyWindow(app.win);
        SDL_Quit();
        return rc;
    }

    if (!uiDir.empty()) {
        int rc = ui_test(app, uiDir);
        shutdown_core(app);
        if (app.logoTex) SDL_DestroyTexture(app.logoTex);
        SDL_DestroyTexture(app.white);
        if (app.frame) SDL_DestroyTexture(app.frame);
        SDL_DestroyRenderer(app.ren);
        SDL_DestroyWindow(app.win);
        SDL_Quit();
        return rc;
    }

    if (stateTest) {
        int rc = state_test(app);
        shutdown_core(app);
        if (app.logoTex) SDL_DestroyTexture(app.logoTex);
        SDL_DestroyTexture(app.white);
        if (app.frame) SDL_DestroyTexture(app.frame);
        SDL_DestroyRenderer(app.ren);
        SDL_DestroyWindow(app.win);
        SDL_Quit();
        return rc;
    }

    if (!autoDir.empty()) {
        int rc = auto_test(app, autoDir, autoFrames);
        shutdown_core(app);
        if (app.logoTex) SDL_DestroyTexture(app.logoTex);
        SDL_DestroyTexture(app.white);
        if (app.frame) SDL_DestroyTexture(app.frame);
        SDL_DestroyRenderer(app.ren);
        SDL_DestroyWindow(app.win);
        SDL_Quit();
        return rc;
    }

    if (testFrames > 0) {
        int rc = self_test(app, testFrames, shot);
        shutdown_core(app);
        if (app.logoTex) SDL_DestroyTexture(app.logoTex);
        SDL_DestroyTexture(app.white);
        if (app.frame) SDL_DestroyTexture(app.frame);
        SDL_DestroyRenderer(app.ren);
        SDL_DestroyWindow(app.win);
        SDL_Quit();
        return rc;
    }

    while (!app.quit) {
        poll_events(app);
        if (app.quit) break;
        update_input(app);

        if (app.screen == SCR_PLAY && !app.paused) {
            int steps = app.set.frameLimit == 30 ? 2 : 1;
            if (app.fastForward) steps = 6;
            for (int i = 0; i < steps; i++) app.api.retro_run();
            if (app.fastForward && app.audio) SDL_ClearAudioStream(app.audio);

            // Keep the audio queue near 25 ms so long sessions do not drift
            // into lip-sync lag; +/-2% pitch is inaudible.
            if (app.audio && !app.fastForward) {
                uint64_t now = SDL_GetTicks();
                if (now - app.audioTick >= 1000) {
                    app.audioTick = now;
                    int queued = SDL_GetAudioStreamQueued(app.audio);
                    double ms = (double)queued / 4.0 / (app.sampleRate / 1000.0);
                    double adj = std::clamp((ms - 25.0) * 0.002, -0.02, 0.02);
                    app.audioRatio = std::clamp(app.audioRatio + adj, 0.95, 1.05);
                    SDL_SetAudioStreamFrequencyRatio(app.audio, (float)app.audioRatio);
                    if (!app.recordDir.empty())
                        SDL_Log("[audio] queued=%.1fms ratio=%.3f", ms, app.audioRatio);
                }
            }

            draw_game(app);
            SDL_RenderPresent(app.ren);
            pace(app);
        } else {
            switch (app.screen) {
                case SCR_LAUNCHER: draw_launcher(app); break;
                case SCR_SETTINGS: draw_settings(app); break;
                case SCR_CONTROLS: draw_controls(app); break;
                case SCR_PAUSE:    draw_pause(app); break;
                default:           draw_launcher(app); break;
            }
            SDL_RenderPresent(app.ren);
            pace_to(app.uiTick, 60.0);
        }

        app.fpsCounter++;
        uint64_t now = SDL_GetTicks();
        if (now - app.fpsLast >= 1000) {
            app.fpsShown = app.fpsCounter;
            app.fpsCounter = 0;
            app.fpsLast = now;
#ifdef __ANDROID__
            __android_log_print(ANDROID_LOG_INFO, "mk64fps", "%d", app.fpsShown);
#endif
            if (!app.recordDir.empty()) {
                // render-loop fps is pacer-capped, so also report how many frames
                // the core actually produced - that is the real one.
                int vps = app.videoFrames - app.videoLast;
                app.videoLast = app.videoFrames;
                SDL_Log("[fps] loop=%d video=%d", app.fpsShown, vps);
            }
        }

        if (!app.recordDir.empty()) {
            app.recordFrame++;
            if (app.recordEvery > 0 && app.recordFrame % app.recordEvery == 0) {
                char rp[512];
                snprintf(rp, sizeof(rp), "%s/f%05d.bmp", app.recordDir.c_str(), app.recordFrame);
                capture(app, rp);
                app.recordShot++;
            }
            if (app.recordLimit > 0 && app.recordFrame >= app.recordLimit) {
                SDL_Log("[record] %d frames, %d shots", app.recordFrame, app.recordShot);
                app.quit = true;
            }
        }
    }

    shutdown_core(app);
    if (app.pad) SDL_CloseGamepad(app.pad);
    if (app.pad2) SDL_CloseGamepad(app.pad2);
    if (app.white) SDL_DestroyTexture(app.white);
    if (app.logoTex) SDL_DestroyTexture(app.logoTex);
    if (app.frame) SDL_DestroyTexture(app.frame);
    SDL_DestroyRenderer(app.ren);
    SDL_DestroyWindow(app.win);
    SDL_Quit();
    return 0;
}
