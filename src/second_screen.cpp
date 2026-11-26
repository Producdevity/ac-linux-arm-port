#include "acgc/second_screen.hpp"

#ifdef ACGC_SECOND_SCREEN
#include "pc_town_map.h"

#include <GLES2/gl2.h>
#include <aurora/aurora.h>
#include <SDL3/SDL_events.h>
#include <SDL3/SDL_timer.h>
#include <SDL3/SDL_video.h>
#include <spo.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <dirent.h>
#include <fcntl.h>
#include <linux/input.h>
#include <mutex>
#include <poll.h>
#include <sys/ioctl.h>
#include <thread>
#include <unistd.h>
#include <vector>

namespace acgc::second_screen {
namespace {

// Laid out at 640x480, the RG DS panel, in whole multiples of the game's texels; other screen
// sizes scale the result.
constexpr int kWidth = 640;
constexpr int kHeight = 480;
// The map menu draws the top-left 22x22 texels of each 32x32 acre texture.
constexpr int kAcreTexels = 22;
constexpr int kAcreScale = 3;
constexpr int kAcre = kAcreTexels * kAcreScale;
constexpr int kGridX = 60;
constexpr int kGridY = 62;
constexpr int kPanelX = 412;
constexpr int kPanelRight = 620;
// Logic frames between two reads of the game's state.
constexpr unsigned kReadInterval = 20;
// A tapped acre stays selected this long without another touch.
constexpr Uint64 kSelectionMs = 5000;

struct Rgb {
    int r, g, b;
};
// Colours of the map menu's display lists (kan_win.c, kan_hyouji.c, m_map_ovl.c).
constexpr Rgb kWoodLight{ 255, 255, 85 }, kWoodDark{ 185, 0, 0 };
constexpr Rgb kNumberDark{ 60, 100, 60 }, kNumberLight{ 100, 255, 80 };
constexpr Rgb kLetterDark{ 60, 80, 130 }, kLetterLight{ 70, 240, 255 };
constexpr Rgb kBar{ 85, 55, 55 };
constexpr Rgb kPanel{ 255, 255, 175 };
constexpr Rgb kCursor{ 255, 255, 50 };
constexpr Rgb kTownName{ 60, 60, 255 };
constexpr Rgb kText{ 85, 55, 55 };
constexpr Rgb kResident{ 255, 75, 40 }, kFreeHouse{ 165, 145, 140 }, kBuilding{ 120, 95, 205 };

std::atomic<bool> s_open{ false };
// Development captures: the screen also shows the title demo's town and writes each new frame here.
const char* const s_dump = std::getenv("NOOKERY_TOWN_MAP_DUMP");

// Main thread only.
pc_town_map_state s_last{};
unsigned s_tick = 0;
bool s_read_once = false;

std::mutex s_lock;
pc_town_map_state s_shared{};
unsigned s_serial = 0;
// Under s_lock: the acre a tap selected (z * PC_TOWN_MAP_ACRES_X + x), or -1 for the player's.
int s_selected = -1;
Uint64 s_selected_at = 0;
bool s_tappable = false;
std::atomic<int> s_screen_w{ kWidth }, s_screen_h{ kHeight };


struct Canvas {
    std::uint8_t px[kWidth * kHeight * 4];

    void blend(int x, int y, Rgb c, int a)
    {
        if (x < 0 || y < 0 || x >= kWidth || y >= kHeight || a <= 0) {
            return;
        }
        std::uint8_t* p = &px[(y * kWidth + x) * 4];
        p[0] = static_cast<std::uint8_t>((c.r * a + p[0] * (255 - a)) / 255);
        p[1] = static_cast<std::uint8_t>((c.g * a + p[1] * (255 - a)) / 255);
        p[2] = static_cast<std::uint8_t>((c.b * a + p[2] * (255 - a)) / 255);
        p[3] = 255;
    }
    void fill(int x0, int y0, int x1, int y1, Rgb c)
    {
        for (int y = y0; y < y1; ++y) {
            for (int x = x0; x < x1; ++x) {
                blend(x, y, c, 255);
            }
        }
    }
};

// GX texture layouts: 4-bit formats in 8x8 tiles of 32 bytes, 8-bit formats in 8x4 tiles.
int texel4(const std::uint8_t* t, int width, int x, int y)
{
    const int tile = (y >> 3) * (width >> 3) + (x >> 3);
    const int i = ((y & 7) << 3) | (x & 7);
    const std::uint8_t b = t[tile * 32 + (i >> 1)];
    return (i & 1) ? (b & 15) : (b >> 4);
}

std::uint8_t texel8(const std::uint8_t* t, int width, int x, int y)
{
    const int tile = (y >> 2) * (width >> 3) + (x >> 3);
    return t[tile * 32 + (((y & 3) << 3) | (x & 7))];
}

Rgb lerp(Rgb dark, Rgb light, int i15)
{
    return { dark.r + (light.r - dark.r) * i15 / 15, dark.g + (light.g - dark.g) * i15 / 15,
        dark.b + (light.b - dark.b) * i15 / 15 };
}

// IA4 (N64 IA8) drawn with the menu's combiner: (PRIM - ENV) * I + ENV, alpha from the texture.
void draw_ia4(Canvas& c, const std::uint8_t* t, int size, int x0, int y0, Rgb prim, Rgb env, int scale)
{
    for (int y = 0; y < size * scale; ++y) {
        for (int x = 0; x < size * scale; ++x) {
            const std::uint8_t v = texel8(t, size, x / scale, y / scale);
            c.blend(x0 + x, y0 + y, lerp(env, prim, v & 15), (v >> 4) * 17);
        }
    }
}

void draw_acre(Canvas& c, const std::uint8_t* t, const unsigned short* pal, int x0, int y0)
{
    for (int y = 0; y < kAcre; ++y) {
        for (int x = 0; x < kAcre; ++x) {
            const unsigned v = pal[texel4(t, 32, x / kAcreScale, y / kAcreScale)];
            if (v & 0x8000) {
                c.blend(x0 + x, y0 + y,
                    { static_cast<int>((v >> 10) & 31) * 255 / 31, static_cast<int>((v >> 5) & 31) * 255 / 31,
                        static_cast<int>(v & 31) * 255 / 31 },
                    255);
            } else {
                c.blend(x0 + x, y0 + y,
                    { static_cast<int>((v >> 8) & 15) * 17, static_cast<int>((v >> 4) & 15) * 17,
                        static_cast<int>(v & 15) * 17 },
                    static_cast<int>((v >> 12) & 7) * 255 / 7);
            }
        }
    }
}

// The map cursor's texture is one quarter, mirrored on both axes, stretched over the acre.
void draw_cursor(Canvas& c, const std::uint8_t* t, int x0, int y0)
{
    for (int y = 0; y < kAcre; ++y) {
        for (int x = 0; x < kAcre; ++x) {
            const int u = x * 32 / kAcre, v = y * 32 / kAcre;
            const int sx = u < 16 ? u : 31 - u;
            const int sy = v < 16 ? v : 31 - v;
            c.blend(x0 + x, y0 + y, kCursor, texel4(t, 16, sx, sy) * 17);
        }
    }
}

// The game's message font: 12x16 cells, drawn from the left and cut to the glyph's advance.
int draw_text(Canvas& c, const std::uint8_t* font, const unsigned char* text, int len, int x0, int y0, Rgb col,
    int scale = 1)
{
    int x = x0;
    for (int n = 0; n < len; ++n) {
        const unsigned char ch = text[n];
        const int advance = pc_town_map_char_width(ch);
        const int cx = (ch & 15) * 12, cy = (ch >> 4) * 16;
        for (int y = 0; y < 16 * scale; ++y) {
            for (int dx = 0; dx < advance * scale; ++dx) {
                c.blend(x + dx, y0 + y, col, texel4(font, 192, cx + dx / scale, cy + y / scale) * 17);
            }
        }
        x += advance * scale;
    }
    return x - x0;
}

int text_width(const unsigned char* text, int len, int scale = 1)
{
    int w = 0;
    for (int n = 0; n < len; ++n) {
        w += pc_town_map_char_width(text[n]) * scale;
    }
    return w;
}

int draw_ascii(Canvas& c, const std::uint8_t* font, const char* text, int x, int y, Rgb col, int scale = 1)
{
    return draw_text(c, font, reinterpret_cast<const unsigned char*>(text), static_cast<int>(std::strlen(text)), x, y,
        col, scale);
}

// Names are padded with spaces to their fixed length.
int name_length(const unsigned char* name, int size)
{
    while (size > 0 && name[size - 1] == ' ') {
        --size;
    }
    return size;
}

void compose(Canvas& c, const pc_town_map_state& s, int selected)
{
    pc_town_map_art art{};
    pc_town_map_get_art(&art);

    for (int y = 0; y < kHeight; ++y) {
        for (int x = 0; x < kWidth; ++x) {
            c.blend(x, y, lerp(kWoodDark, kWoodLight, texel8(art.frame, 32, (x / 2) & 31, (y / 2) & 31) & 15), 255);
        }
    }
    if (!s.valid) {
        return;
    }

    const int gridW = PC_TOWN_MAP_ACRES_X * kAcre, gridH = PC_TOWN_MAP_ACRES_Z * kAcre;
    c.fill(kGridX - 4, kGridY - 4, kGridX + gridW + 4, kGridY + gridH + 4, kBar);
    for (int z = 0; z < PC_TOWN_MAP_ACRES_Z; ++z) {
        for (int x = 0; x < PC_TOWN_MAP_ACRES_X; ++x) {
            if (s.acre_tex[z][x] != nullptr && s.acre_pal[z][x] != nullptr) {
                draw_acre(c, s.acre_tex[z][x], s.acre_pal[z][x], kGridX + x * kAcre, kGridY + z * kAcre);
            }
        }
    }
    for (int x = 0; x < PC_TOWN_MAP_ACRES_X; ++x) {
        draw_ia4(c, art.numbers[x], 16, kGridX + x * kAcre + kAcre / 2 - 16, kGridY - 38, kNumberDark, kNumberLight, 2);
    }
    for (int z = 0; z < PC_TOWN_MAP_ACRES_Z; ++z) {
        draw_ia4(c, art.letters[z], 16, kGridX - 38, kGridY + z * kAcre + kAcre / 2 - 16, kLetterDark, kLetterLight, 2);
    }
    const int sel_x = selected >= 0 ? selected % PC_TOWN_MAP_ACRES_X : s.player_acre_x;
    const int sel_z = selected >= 0 ? selected / PC_TOWN_MAP_ACRES_X : s.player_acre_z;
    if (sel_x >= 0) {
        draw_cursor(c, art.cursor, kGridX + sel_x * kAcre, kGridY + sel_z * kAcre);
    }

    c.fill(kPanelX - 4, kGridY - 4, kPanelRight + 4, kGridY + gridH + 4, kBar);
    c.fill(kPanelX, kGridY, kPanelRight, kGridY + gridH, kPanel);
    const int cx = (kPanelX + kPanelRight) / 2;
    auto centred = [&](const unsigned char* t, int len, int y, Rgb col, int scale) {
        draw_text(c, art.font, t, len, cx - text_width(t, len, scale) / 2, y, col, scale);
    };
    auto centred_ascii = [&](const char* t, int y, Rgb col, int scale) {
        centred(reinterpret_cast<const unsigned char*>(t), static_cast<int>(std::strlen(t)), y, col, scale);
    };

    centred(s.town, name_length(s.town, 8), kGridY + 14, kTownName, 2);
    char line[32];
    if (selected >= 0) {
        // As the map menu's label for the acre under its cursor.
        std::snprintf(line, sizeof line, "%c-%d", 'A' + sel_z, sel_x + 1);
        centred_ascii(line, kGridY + 60, kText, 2);
        for (int i = 0; i < PC_TOWN_MAP_LABELS; ++i) {
            const unsigned char kind = s.label_kind[sel_z][sel_x][i];
            if (kind == 0) {
                break;
            }
            const Rgb col = kind == PC_TOWN_MAP_RESIDENT ? kResident
                : kind == PC_TOWN_MAP_FREE_HOUSE         ? kFreeHouse
                                                         : kBuilding;
            const unsigned char* label = s.label[sel_z][sel_x][i];
            centred(label, name_length(label, 8), kGridY + 120 + i * 40, col, 2);
        }
        return;
    }
    centred(s.player, name_length(s.player, 8), kGridY + 50, kText, 2);

    static const char* const weekdays[] = { "Sunday", "Monday", "Tuesday", "Wednesday", "Thursday", "Friday",
        "Saturday" };
    static const char* const months[] = { "Jan.", "Feb.", "Mar.", "Apr.", "May", "June", "July", "Aug.", "Sept.",
        "Oct.", "Nov.", "Dec." };
    centred_ascii(weekdays[s.weekday % 7], kGridY + 108, kText, 2);
    std::snprintf(line, sizeof line, "%s %d", months[(s.month + 11) % 12], s.day);
    centred_ascii(line, kGridY + 140, kText, 2);
    std::snprintf(line, sizeof line, "%d:%02d", s.hour % 12 == 0 ? 12 : s.hour % 12, s.minute);
    centred_ascii(line, kGridY + 186, kText, 3);
    centred_ascii(s.hour < 12 ? "AM" : "PM", kGridY + 236, kText, 2);

    const unsigned bells = s.bells > 99999u ? 99999u : s.bells;
    if (bells >= 1000) {
        std::snprintf(line, sizeof line, "%u,%03u", bells / 1000, bells % 1000);
    } else {
        std::snprintf(line, sizeof line, "%u", bells);
    }
    centred_ascii(line, kGridY + 300, kText, 2);
    centred_ascii("Bells", kGridY + 334, kText, 2);
}

void write_ppm(const char* path, const std::uint8_t* rgba, int w, int h, bool flip)
{
    std::FILE* f = std::fopen(path, "wb");
    if (f == nullptr) {
        return;
    }
    std::fprintf(f, "P6\n%d %d\n255\n", w, h);
    for (int y = 0; y < h; ++y) {
        const std::uint8_t* row = rgba + (flip ? h - 1 - y : y) * w * 4;
        for (int x = 0; x < w; ++x) {
            std::fwrite(row + x * 4, 1, 3, f);
        }
    }
    std::fclose(f);
}


struct Gl {
    void* context = nullptr;
    GLuint program = 0, texture = 0;
    GLint position = -1;
    unsigned serial = ~0u;
#define GL_FN(type, name) type name = nullptr;
#define GL_FUNCTIONS(X)                                                                                           \
    X(PFNGLCREATESHADERPROC, CreateShader)                                                                       \
    X(PFNGLSHADERSOURCEPROC, ShaderSource)                                                                       \
    X(PFNGLCOMPILESHADERPROC, CompileShader)                                                                     \
    X(PFNGLCREATEPROGRAMPROC, CreateProgram)                                                                     \
    X(PFNGLATTACHSHADERPROC, AttachShader)                                                                       \
    X(PFNGLBINDATTRIBLOCATIONPROC, BindAttribLocation)                                                           \
    X(PFNGLLINKPROGRAMPROC, LinkProgram)                                                                         \
    X(PFNGLGETPROGRAMIVPROC, GetProgramiv)                                                                       \
    X(PFNGLUSEPROGRAMPROC, UseProgram)                                                                           \
    X(PFNGLGETUNIFORMLOCATIONPROC, GetUniformLocation)                                                           \
    X(PFNGLUNIFORM1IPROC, Uniform1i)                                                                             \
    X(PFNGLGENTEXTURESPROC, GenTextures)                                                                         \
    X(PFNGLBINDTEXTUREPROC, BindTexture)                                                                         \
    X(PFNGLACTIVETEXTUREPROC, ActiveTexture)                                                                     \
    X(PFNGLTEXPARAMETERIPROC, TexParameteri)                                                                     \
    X(PFNGLTEXIMAGE2DPROC, TexImage2D)                                                                           \
    X(PFNGLPIXELSTOREIPROC, PixelStorei)                                                                         \
    X(PFNGLVIEWPORTPROC, Viewport)                                                                               \
    X(PFNGLDISABLEPROC, Disable)                                                                                 \
    X(PFNGLBINDBUFFERPROC, BindBuffer)                                                                           \
    X(PFNGLENABLEVERTEXATTRIBARRAYPROC, EnableVertexAttribArray)                                                 \
    X(PFNGLDISABLEVERTEXATTRIBARRAYPROC, DisableVertexAttribArray)                                               \
    X(PFNGLVERTEXATTRIBPOINTERPROC, VertexAttribPointer)                                                         \
    X(PFNGLDRAWARRAYSPROC, DrawArrays)                                                                           \
    X(PFNGLREADPIXELSPROC, ReadPixels)
    GL_FUNCTIONS(GL_FN)
};
Gl s_gl;
Canvas s_canvas;

bool load_gl(Gl& gl)
{
    bool ok = true;
#define GL_LOAD(type, name)                                                                                      \
    gl.name = reinterpret_cast<type>(SDL_GL_GetProcAddress("gl" #name));                                         \
    ok = ok && gl.name != nullptr;
    GL_FUNCTIONS(GL_LOAD)
    if (!ok) {
        return false;
    }
    static const char* const vs = "attribute vec2 p; varying vec2 uv;\n"
                                  "void main() { uv = vec2(p.x * 0.5 + 0.5, 0.5 - p.y * 0.5);"
                                  " gl_Position = vec4(p, 0.0, 1.0); }\n";
    static const char* const fs = "precision mediump float; varying vec2 uv; uniform sampler2D t;\n"
                                  "void main() { gl_FragColor = texture2D(t, uv); }\n";
    const GLuint v = gl.CreateShader(GL_VERTEX_SHADER), f = gl.CreateShader(GL_FRAGMENT_SHADER);
    gl.ShaderSource(v, 1, &vs, nullptr);
    gl.ShaderSource(f, 1, &fs, nullptr);
    gl.CompileShader(v);
    gl.CompileShader(f);
    gl.program = gl.CreateProgram();
    gl.AttachShader(gl.program, v);
    gl.AttachShader(gl.program, f);
    gl.BindAttribLocation(gl.program, 0, "p");
    gl.LinkProgram(gl.program);
    GLint linked = 0;
    gl.GetProgramiv(gl.program, GL_LINK_STATUS, &linked);
    if (!linked) {
        return false;
    }
    gl.UseProgram(gl.program);
    gl.Uniform1i(gl.GetUniformLocation(gl.program, "t"), 0);
    gl.GenTextures(1, &gl.texture);
    gl.BindTexture(GL_TEXTURE_2D, gl.texture);
    gl.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    gl.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    gl.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    gl.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    gl.serial = ~0u;
    return true;
}

void draw(const spo_screen_info* info, void*)
{
    void* context = SDL_GL_GetCurrentContext();
    if (context != s_gl.context) {
        // A reopened screen has a new context; the old objects went with the old one.
        s_gl = Gl{};
        s_gl.context = context;
        if (!load_gl(s_gl)) {
            std::fprintf(stderr, "[second screen] GL setup failed\n");
            s_gl.program = 0;
        }
    }
    if (s_gl.program == 0) {
        return;
    }
    s_screen_w = static_cast<int>(info->width);
    s_screen_h = static_cast<int>(info->height);
    pc_town_map_state state;
    unsigned serial;
    int selected;
    {
        std::lock_guard lock(s_lock);
        state = s_shared;
        serial = s_serial;
        selected = s_selected;
    }
    s_gl.ActiveTexture(GL_TEXTURE0);
    s_gl.BindTexture(GL_TEXTURE_2D, s_gl.texture);
    if (serial != s_gl.serial) {
        compose(s_canvas, state, selected);
        s_gl.PixelStorei(GL_UNPACK_ALIGNMENT, 4);
        s_gl.TexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, kWidth, kHeight, 0, GL_RGBA, GL_UNSIGNED_BYTE, s_canvas.px);
        s_gl.serial = serial;
    }

    const int w = static_cast<int>(info->width), h = static_cast<int>(info->height);
    const int vw = std::min(w, h * kWidth / kHeight), vh = vw * kHeight / kWidth;
    s_gl.Viewport((w - vw) / 2, (h - vh) / 2, vw, vh);
    s_gl.Disable(GL_BLEND);
    s_gl.Disable(GL_SCISSOR_TEST);
    s_gl.UseProgram(s_gl.program);
    s_gl.BindBuffer(GL_ARRAY_BUFFER, 0);
    static const float quad[] = { -1.f, -1.f, 1.f, -1.f, -1.f, 1.f, 1.f, 1.f };
    s_gl.EnableVertexAttribArray(0);
    s_gl.VertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 0, quad);
    s_gl.DrawArrays(GL_TRIANGLE_STRIP, 0, 4);
    s_gl.DisableVertexAttribArray(0);

    if (s_dump != nullptr) {
        static std::uint8_t pixels[1280 * 960 * 4];
        static unsigned dumped = ~0u;
        if (dumped != serial && w * h <= 1280 * 960) {
            s_gl.ReadPixels(0, 0, w, h, GL_RGBA, GL_UNSIGNED_BYTE, pixels);
            write_ppm(s_dump, pixels, w, h, true);
            dumped = serial;
        }
    }
    s_gl.Viewport(0, 0, w, h);
    s_gl.UseProgram(0);
    s_gl.BindTexture(GL_TEXTURE_2D, 0);
}

void touch(float x, float y)
{
    const int w = s_screen_w.load(), h = s_screen_h.load();
    const int vw = std::min(w, h * kWidth / kHeight), vh = vw * kHeight / kWidth;
    if (vw <= 0 || vh <= 0) {
        return;
    }
    const int cx = static_cast<int>((x * w - (w - vw) / 2.f) * kWidth / vw);
    const int cy = static_cast<int>((y * h - (h - vh) / 2.f) * kHeight / vh);
    const int ax = cx >= kGridX ? (cx - kGridX) / kAcre : -1;
    const int az = cy >= kGridY ? (cy - kGridY) / kAcre : -1;
    const bool inside = ax >= 0 && ax < PC_TOWN_MAP_ACRES_X && az >= 0 && az < PC_TOWN_MAP_ACRES_Z;
    {
        std::lock_guard lock(s_lock);
        const int selected = inside && s_tappable ? az * PC_TOWN_MAP_ACRES_X + ax : -1;
        if (selected == s_selected && selected < 0) {
            return;
        }
        s_selected = selected;
        s_selected_at = SDL_GetTicks();
        ++s_serial;
    }
    spo_screen_invalidate();
}

// Touches on any window but the game's are this screen's; Aurora routes only the game window's
// input, so they never reach the game. On the RG DS this SDL build reports such a touch only as a
// mouse button at the stale pointer position, so the position comes from the touch panel's own
// device: each down on a direct-touch panel is paired with the second window's button press.
using Clock = std::chrono::steady_clock;
constexpr auto kPairWindow = std::chrono::milliseconds(400);

std::mutex s_pair_lock;
// Under s_pair_lock.
Clock::time_point s_panel_down{}, s_window_down{};
float s_panel_x = 0, s_panel_y = 0;
bool s_panel_pending = false, s_window_pending = false;
std::atomic<bool> s_have_panels{ false };

void pair_panel_down(float x, float y)
{
    bool tap = false;
    {
        std::lock_guard lock(s_pair_lock);
        const auto now = Clock::now();
        if (s_window_pending && now - s_window_down < kPairWindow) {
            s_window_pending = false;
            tap = true;
        } else {
            s_panel_pending = true;
            s_panel_down = now;
            s_panel_x = x;
            s_panel_y = y;
        }
    }
    if (tap) {
        touch(x, y);
    }
}

void pair_window_down()
{
    float x = 0, y = 0;
    bool tap = false;
    {
        std::lock_guard lock(s_pair_lock);
        const auto now = Clock::now();
        if (s_panel_pending && now - s_panel_down < kPairWindow) {
            s_panel_pending = false;
            x = s_panel_x;
            y = s_panel_y;
            tap = true;
        } else {
            s_window_pending = true;
            s_window_down = now;
        }
    }
    if (tap) {
        touch(x, y);
    }
}

struct Panel {
    int fd;
    input_absinfo ax, ay;
    int slot = 0;
    int x = 0, y = 0;
    bool down = false;
};

bool has_bit(const unsigned long* bits, int bit)
{
    constexpr int kBits = 8 * sizeof(unsigned long);
    return (bits[bit / kBits] >> (bit % kBits)) & 1;
}

std::vector<Panel> open_panels()
{
    std::vector<Panel> panels;
    for (int i = 0; i < 32; ++i) {
        char path[32];
        std::snprintf(path, sizeof path, "/dev/input/event%d", i);
        const int fd = open(path, O_RDONLY | O_NONBLOCK | O_CLOEXEC);
        if (fd < 0) {
            continue;
        }
        unsigned long props[INPUT_PROP_CNT / (8 * sizeof(unsigned long)) + 1] = {};
        unsigned long abs[ABS_CNT / (8 * sizeof(unsigned long)) + 1] = {};
        Panel panel{ fd, {}, {} };
        if (ioctl(fd, EVIOCGPROP(sizeof props), props) >= 0 && has_bit(props, INPUT_PROP_DIRECT) &&
            ioctl(fd, EVIOCGBIT(EV_ABS, sizeof abs), abs) >= 0 && has_bit(abs, ABS_MT_POSITION_X) &&
            has_bit(abs, ABS_MT_POSITION_Y) && ioctl(fd, EVIOCGABS(ABS_MT_POSITION_X), &panel.ax) >= 0 &&
            ioctl(fd, EVIOCGABS(ABS_MT_POSITION_Y), &panel.ay) >= 0 && panel.ax.maximum > panel.ax.minimum &&
            panel.ay.maximum > panel.ay.minimum) {
            panels.push_back(panel);
        } else {
            close(fd);
        }
    }
    return panels;
}

void read_panels(std::vector<Panel> panels)
{
    std::vector<pollfd> fds;
    for (const Panel& panel : panels) {
        fds.push_back({ panel.fd, POLLIN, 0 });
    }
    while (!fds.empty() && poll(fds.data(), fds.size(), -1) >= 0) {
        for (std::size_t i = 0; i < fds.size(); ++i) {
            if ((fds[i].revents & POLLIN) == 0) {
                continue;
            }
            Panel& p = panels[i];
            input_event events[32];
            ssize_t bytes;
            while ((bytes = read(p.fd, events, sizeof events)) > 0) {
                for (std::size_t e = 0; e < static_cast<std::size_t>(bytes) / sizeof(input_event); ++e) {
                    const input_event& ev = events[e];
                    if (ev.type == EV_ABS && ev.code == ABS_MT_SLOT) {
                        p.slot = ev.value;
                    } else if (ev.type == EV_ABS && ev.code == ABS_MT_POSITION_X && p.slot == 0) {
                        p.x = ev.value;
                    } else if (ev.type == EV_ABS && ev.code == ABS_MT_POSITION_Y && p.slot == 0) {
                        p.y = ev.value;
                    } else if (ev.type == EV_KEY && ev.code == BTN_TOUCH && ev.value == 1) {
                        p.down = true;
                    } else if (ev.type == EV_SYN && ev.code == SYN_REPORT && p.down) {
                        p.down = false;
                        pair_panel_down(static_cast<float>(p.x - p.ax.minimum) / (p.ax.maximum - p.ax.minimum),
                            static_cast<float>(p.y - p.ay.minimum) / (p.ay.maximum - p.ay.minimum));
                    }
                }
            }
        }
    }
    for (const Panel& panel : panels) {
        close(panel.fd);
    }
}

bool SDLCALL watch_touch(void*, SDL_Event* event)
{
    if ((event->type != SDL_EVENT_FINGER_DOWN && event->type != SDL_EVENT_MOUSE_BUTTON_DOWN) ||
        !s_open.load(std::memory_order_relaxed)) {
        return true;
    }
    SDL_Window* window = SDL_GetWindowFromEvent(event);
    if (window == nullptr || window == aurora_get_window()) {
        return true;
    }
    if (event->type == SDL_EVENT_FINGER_DOWN) {
        touch(event->tfinger.x, event->tfinger.y);
    } else if (s_have_panels.load()) {
        pair_window_down();
    } else {
        int w = 0, h = 0;
        SDL_GetWindowSize(window, &w, &h);
        if (w > 0 && h > 0) {
            touch(event->button.x / w, event->button.y / h);
        }
    }
    return true;
}

const spo_screen_desc s_desc{ sizeof(spo_screen_desc), 0, draw, nullptr, nullptr, 10 };

// Development captures without a second screen: composes on the main thread instead.
void dump_canvas()
{
    static unsigned dumped = ~0u;
    pc_town_map_state state;
    int selected;
    unsigned serial;
    {
        std::lock_guard lock(s_lock);
        state = s_shared;
        selected = s_selected;
        serial = s_serial;
    }
    if (serial == dumped) {
        return;
    }
    compose(s_canvas, state, selected);
    write_ppm(s_dump, s_canvas.px, kWidth, kHeight, false);
    dumped = serial;
}

// NOOKERY_TOWN_MAP_TAP="x,y" (0..1 across the screen) keeps tapping there while the town is shown.
void scripted_tap()
{
    const char* tap = std::getenv("NOOKERY_TOWN_MAP_TAP");
    float x, y;
    if (tap != nullptr && std::sscanf(tap, "%f,%f", &x, &y) == 2) {
        touch(x, y);
    }
}

bool env_is(const char* name, const char* a, const char* b)
{
    const char* v = std::getenv(name);
    return v != nullptr && (std::strcmp(v, a) == 0 || std::strcmp(v, b) == 0);
}

int internal_panels()
{
    DIR* dir = opendir("/sys/class/drm");
    if (dir == nullptr) {
        return 0;
    }
    int panels = 0;
    while (const dirent* e = readdir(dir)) {
        const char* kind = std::strchr(e->d_name, '-');
        if (kind == nullptr || std::strncmp(e->d_name, "card", 4) != 0) {
            continue;
        }
        ++kind;
        if (std::strncmp(kind, "DSI-", 4) != 0 && std::strncmp(kind, "eDP-", 4) != 0 &&
            std::strncmp(kind, "LVDS-", 5) != 0 && std::strncmp(kind, "DPI-", 4) != 0) {
            continue;
        }
        char path[320];
        char state[32] = "";
        std::snprintf(path, sizeof path, "/sys/class/drm/%s/status", e->d_name);
        if (std::FILE* f = std::fopen(path, "r")) {
            if (std::fgets(state, sizeof state, f) != nullptr && std::strncmp(state, "disconnected", 12) != 0) {
                ++panels;
            }
            std::fclose(f);
        }
    }
    closedir(dir);
    return panels;
}

} // namespace

bool detected()
{
    if (env_is("SPO_SECOND_SCREEN", "off", "0")) {
        return false;
    }
    return env_is("SPO_SECOND_SCREEN", "force", "1") || env_is("DEVICE_HAS_DUAL_SCREEN", "Y", "y") ||
        env_is("DEVICE_HAS_DUAL_SCREEN", "true", "1") || internal_panels() >= 2;
}

int set_enabled(int value, void*)
{
    if (value != 0 && !s_open.load()) {
        const spo_result result = spo_screen_open(&s_desc);
        s_open = result == SPO_OK;
        static bool watching = false;
        if (s_open && !watching) {
            watching = SDL_AddEventWatch(watch_touch, nullptr);
            std::vector<Panel> panels = open_panels();
            s_have_panels = !panels.empty();
            if (watching && !panels.empty()) {
                std::thread(read_panels, std::move(panels)).detach();
            }
        }
        std::fprintf(stderr, "[second screen] town map %s (%d)\n", s_open ? "open" : "unavailable",
            static_cast<int>(result));
    } else if (value == 0 && s_open.load()) {
        spo_screen_close();
        s_open = false;
        std::fprintf(stderr, "[second screen] town map closed\n");
    }
    return 0;
}

void update()
{
    const bool open = s_open.load(std::memory_order_relaxed);
    if ((!open && s_dump == nullptr) || ++s_tick % kReadInterval != 0) {
        return;
    }
    pc_town_map_state state;
    pc_town_map_read(&state, s_dump != nullptr);
    bool changed = !s_read_once || std::memcmp(&state, &s_last, sizeof state) != 0;
    {
        std::lock_guard lock(s_lock);
        s_tappable = state.valid != 0;
        if (s_selected >= 0 && (!state.valid || SDL_GetTicks() - s_selected_at >= kSelectionMs)) {
            s_selected = -1;
            changed = true;
        }
        if (changed) {
            s_shared = state;
            ++s_serial;
        }
    }
    s_last = state;
    s_read_once = true;
    if (state.valid && s_dump != nullptr) {
        scripted_tap();
    }
    if (open) {
        if (changed) {
            spo_screen_invalidate();
        }
    } else {
        dump_canvas();
    }
}

} // namespace acgc::second_screen

#else

namespace acgc::second_screen {
bool detected() { return false; }
int set_enabled(int, void*) { return 0; }
void update() {}
} // namespace acgc::second_screen

#endif
