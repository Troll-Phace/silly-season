// Draws the F7 market hub and the breaking-news banner on the host, into SVG files, with a market the
// engine plays for a few rounds. The core's overlay is replaced by a small SVG writer, so the layout can be
// checked without the game. Text widths are an estimate of the game's font (Titillium Web SemiBold).
//
//   overlay_preview.exe <data/baseline.json> <out dir> [en|es] [rounds]
#define SILLY_SEASON_PREVIEW 1
#include "../src/plugin.cpp"

#include <cstdarg>
#include <filesystem>

namespace preview {

std::string out;
int next_id = 0;

std::string col(uint32_t rgba, const char *what)
{
    char b[96];
    std::snprintf(b, sizeof b, "%s=\"#%06X\" %s-opacity=\"%.3f\"", what, rgba >> 8, what, (rgba & 0xFF) / 255.0);
    return b;
}

float char_w(uint32_t c)
{
    if (c == ' ')
        return 0.24f;
    if (c == 'i' || c == 'l' || c == 'j' || c == '.' || c == ',' || c == ':' || c == ';' || c == '\'' || c == '!' || c == '|')
        return 0.24f;
    if (c == 'I')
        return 0.27f;
    if (c == 'm' || c == 'w')
        return 0.78f;
    if (c == 'M' || c == 'W')
        return 0.85f;
    if (c >= 'A' && c <= 'Z')
        return 0.62f;
    if (c >= '0' && c <= '9')
        return 0.53f;
    if (c == 'f' || c == 't' || c == 'r')
        return 0.36f;
    return 0.5f;
}

std::vector<uint32_t> codepoints(std::string_view s)
{
    std::vector<uint32_t> cps;
    for (size_t i = 0; i < s.size();) {
        unsigned char c = static_cast<unsigned char>(s[i]);
        uint32_t cp = c;
        int n = c < 0x80 ? 1 : c < 0xE0 ? 2 : c < 0xF0 ? 3 : 4;
        if (n > 1) {
            cp = c & (0x3F >> (n - 1));
            for (int k = 1; k < n && i + k < s.size(); ++k)
                cp = (cp << 6) | (static_cast<unsigned char>(s[i + k]) & 0x3F);
        }
        cps.push_back(cp);
        i += n;
    }
    return cps;
}

float line_w(std::string_view s, float px, float tracking)
{
    float w = 0;
    auto cps = codepoints(s);
    for (uint32_t c : cps)
        w += char_w(c >= 0xC0 && c < 0x180 ? 'a' : c) * px + tracking;
    return w;
}

std::vector<std::string> wrap(std::string_view s, float px, float tracking, float max_w)
{
    std::vector<std::string> lines;
    size_t at = 0;
    while (at <= s.size()) {
        size_t nl = s.find('\n', at);
        std::string_view para = s.substr(at, nl == std::string_view::npos ? std::string_view::npos : nl - at);
        if (max_w <= 0) {
            lines.emplace_back(para);
        } else {
            std::string line;
            size_t p = 0;
            while (p <= para.size()) {
                size_t sp = para.find(' ', p);
                std::string_view word = para.substr(p, sp == std::string_view::npos ? std::string_view::npos : sp - p);
                std::string trial = line.empty() ? std::string(word) : line + " " + std::string(word);
                if (!line.empty() && line_w(trial, px, tracking) > max_w) {
                    lines.push_back(line);
                    line = std::string(word);
                } else {
                    line = trial;
                }
                if (sp == std::string_view::npos)
                    break;
                p = sp + 1;
            }
            lines.push_back(line);
        }
        if (nl == std::string_view::npos)
            break;
        at = nl + 1;
    }
    return lines;
}

std::string esc(std::string_view s)
{
    std::string o;
    for (char c : s)
        o += c == '<' ? "&lt;" : c == '>' ? "&gt;" : c == '&' ? "&amp;" : c == '"' ? "&quot;" : std::string(1, c);
    return o;
}

float W = 1920, H = 1080;

int available() { return 1; }
int on_paint(SwoftyPaintFn, void *, uint32_t *) { return SWOFTY_ASSET_OK; }
int remove_(uint32_t) { return SWOFTY_ASSET_OK; }
void size(const SwoftyPaint *, float *w, float *h)
{
    *w = W;
    *h = H;
}
void rect(SwoftyPaint *, float x, float y, float w, float h, uint32_t c)
{
    char b[160];
    std::snprintf(b, sizeof b, "<rect x=\"%.1f\" y=\"%.1f\" width=\"%.1f\" height=\"%.1f\" ", x, y, w, h);
    out += b + col(c, "fill") + "/>\n";
}
void rect_outline(SwoftyPaint *, float x, float y, float w, float h, float t, uint32_t c)
{
    char b[200];
    std::snprintf(b, sizeof b, "<rect x=\"%.1f\" y=\"%.1f\" width=\"%.1f\" height=\"%.1f\" fill=\"none\" stroke-width=\"%.1f\" ", x + t / 2,
                  y + t / 2, w - t, h - t, t);
    out += b + col(c, "stroke") + "/>\n";
}
void line(SwoftyPaint *, float x0, float y0, float x1, float y1, float t, uint32_t c)
{
    char b[200];
    std::snprintf(b, sizeof b, "<line x1=\"%.1f\" y1=\"%.1f\" x2=\"%.1f\" y2=\"%.1f\" stroke-width=\"%.1f\" stroke-linecap=\"round\" ", x0, y0,
                  x1, y1, t);
    out += b + col(c, "stroke") + "/>\n";
}
void measure_styled(const SwoftyPaint *, const SwoftyTextStyle *s, const char *t, float *w, float *h)
{
    auto lines = wrap(t, s->px, s->tracking, s->max_width);
    float mw = 0;
    for (auto &l : lines)
        mw = std::max(mw, line_w(l, s->px, s->tracking));
    *w = mw;
    *h = s->px + (lines.size() - 1) * s->px * s->line_height;
}
void text_styled(SwoftyPaint *, float x, float y, const SwoftyTextStyle *s, const char *t)
{
    auto lines = wrap(t, s->px, s->tracking, s->max_width);
    float h = s->px + (lines.size() - 1) * s->px * s->line_height;
    uint32_t ha = s->align & 0x0f, va = s->align & 0xf0;
    float top = va == ov::align::middle ? y - h / 2 : va == ov::align::bottom ? y - h : va == ov::align::baseline ? y - s->px * 0.78f : y;
    const char *anchor = ha == ov::align::center ? "middle" : ha == ov::align::right ? "end" : "start";
    for (size_t i = 0; i < lines.size(); ++i) {
        char b[260];
        std::snprintf(b, sizeof b,
                      "<text x=\"%.1f\" y=\"%.1f\" font-size=\"%.1f\" letter-spacing=\"%.2f\" text-anchor=\"%s\" ", x,
                      top + i * s->px * s->line_height + s->px * 0.80f, s->px, s->tracking, anchor);
        std::string shadow;
        if (s->shadow_rgba & 0xFF) {
            char f[200];
            std::snprintf(f, sizeof f, " style=\"filter: drop-shadow(%.1fpx %.1fpx %.1fpx rgba(%u,%u,%u,%.2f))\"", s->shadow_dx, s->shadow_dy,
                          s->shadow_blur / 2, s->shadow_rgba >> 24, (s->shadow_rgba >> 16) & 0xFF, (s->shadow_rgba >> 8) & 0xFF,
                          (s->shadow_rgba & 0xFF) / 255.0);
            shadow = f;
        }
        out += b + col(s->rgba, "fill") + shadow + ">" + esc(lines[i]) + "</text>\n";
    }
}
void text(SwoftyPaint *p, float x, float y, float px, uint32_t c, const char *t)
{
    SwoftyTextStyle s{};
    s.px = px;
    s.rgba = c;
    s.line_height = 1.2f;
    text_styled(p, x, y, &s, t);
}
void measure(const SwoftyPaint *p, float px, const char *t, float *w, float *h)
{
    SwoftyTextStyle s{};
    s.px = px;
    s.line_height = 1.2f;
    measure_styled(p, &s, t, w, h);
}
// the addon's two textures, drawn as their SVG look-alikes: the glow as a radial gradient, the shadow as a blur
int load_image(const char *id, const char *)
{
    std::string_view i = id;
    return i == "ss_glow" || i == "ss_shadow" || i == "ss_hatch" ? SWOFTY_ASSET_OK : SWOFTY_ASSET_INVALID;
}
int image(SwoftyPaint *, const char *id, float x, float y, float w, float h, uint32_t c)
{
    if (std::string_view(id) == "ss_hatch") { // 1.1.4: the weave tile, as an SVG pattern of the same lines
        int n = next_id++;
        float step = w / 16;
        char b[700];
        std::snprintf(b, sizeof b,
                      "<defs><pattern id=\"h%d\" patternUnits=\"userSpaceOnUse\" x=\"%.1f\" y=\"%.1f\" width=\"%.2f\" height=\"%.2f\">"
                      "<line x1=\"0\" y1=\"%.2f\" x2=\"%.2f\" y2=\"0\" stroke=\"#%06X\" stroke-opacity=\"%.3f\" stroke-width=\"1\"/></pattern></defs>"
                      "<rect x=\"%.1f\" y=\"%.1f\" width=\"%.1f\" height=\"%.1f\" fill=\"url(#h%d)\"/>\n",
                      n, x, y, step, step, step, step, c >> 8, (c & 0xFF) / 255.0, x, y, w, h, n);
        out += b;
        return SWOFTY_ASSET_OK;
    }
    if (std::string_view(id) != "ss_glow")
        return SWOFTY_ASSET_INVALID;
    int n = next_id++;
    char b[600];
    std::snprintf(b, sizeof b,
                  "<defs><radialGradient id=\"r%d\"><stop offset=\"0\" stop-color=\"#%06X\" stop-opacity=\"%.3f\"/>"
                  "<stop offset=\"0.35\" stop-color=\"#%06X\" stop-opacity=\"%.3f\"/>"
                  "<stop offset=\"1\" stop-color=\"#%06X\" stop-opacity=\"0\"/></radialGradient></defs>"
                  "<ellipse cx=\"%.1f\" cy=\"%.1f\" rx=\"%.1f\" ry=\"%.1f\" fill=\"url(#r%d)\"/>\n",
                  n, c >> 8, (c & 0xFF) / 255.0, c >> 8, (c & 0xFF) / 255.0 * 0.4, c >> 8, x + w / 2, y + h / 2, w / 2, h / 2, n);
    out += b;
    return SWOFTY_ASSET_OK;
}
void rect_rounded(SwoftyPaint *, float x, float y, float w, float h, float r, uint32_t c)
{
    char b[200];
    std::snprintf(b, sizeof b, "<rect x=\"%.1f\" y=\"%.1f\" width=\"%.1f\" height=\"%.1f\" rx=\"%.1f\" ", x, y, w, h,
                  std::min(r, std::min(w, h) / 2));
    out += b + col(c, "fill") + "/>\n";
}
void rect_rounded_outline(SwoftyPaint *, float x, float y, float w, float h, float r, float t, uint32_t c)
{
    char b[220];
    std::snprintf(b, sizeof b, "<rect x=\"%.1f\" y=\"%.1f\" width=\"%.1f\" height=\"%.1f\" rx=\"%.1f\" fill=\"none\" stroke-width=\"%.1f\" ",
                  x + t / 2, y + t / 2, w - t, h - t, std::max(0.0f, r - t / 2), t);
    out += b + col(c, "stroke") + "/>\n";
}
void rect_gradient(SwoftyPaint *, float x, float y, float w, float h, float r, uint32_t from, uint32_t to, uint32_t flags)
{
    int id = next_id++;
    bool hz = flags == SWOFTY_GRADIENT_HORIZONTAL;
    char b[400];
    std::snprintf(b, sizeof b,
                  "<defs><linearGradient id=\"g%d\" x1=\"0\" y1=\"0\" x2=\"%d\" y2=\"%d\"><stop offset=\"0\" stop-color=\"#%06X\" stop-opacity=\"%.3f\"/>"
                  "<stop offset=\"1\" stop-color=\"#%06X\" stop-opacity=\"%.3f\"/></linearGradient></defs>\n",
                  id, hz ? 1 : 0, hz ? 0 : 1, from >> 8, (from & 0xFF) / 255.0, to >> 8, (to & 0xFF) / 255.0);
    out += b;
    std::snprintf(b, sizeof b, "<rect x=\"%.1f\" y=\"%.1f\" width=\"%.1f\" height=\"%.1f\" rx=\"%.1f\" fill=\"url(#g%d)\"/>\n", x, y, w, h,
                  std::min(r, std::min(w, h) / 2), id);
    out += b;
}
void circle(SwoftyPaint *, float cx, float cy, float r, uint32_t c)
{
    char b[160];
    std::snprintf(b, sizeof b, "<circle cx=\"%.1f\" cy=\"%.1f\" r=\"%.1f\" ", cx, cy, r);
    out += b + col(c, "fill") + "/>\n";
}
void circle_outline(SwoftyPaint *, float cx, float cy, float r, float t, uint32_t c)
{
    char b[200];
    std::snprintf(b, sizeof b, "<circle cx=\"%.1f\" cy=\"%.1f\" r=\"%.1f\" fill=\"none\" stroke-width=\"%.1f\" ", cx, cy, r - t / 2, t);
    out += b + col(c, "stroke") + "/>\n";
}
void arc(SwoftyPaint *, float cx, float cy, float r, float a0, float a1, float t, uint32_t c)
{
    char b[300];
    if (a1 - a0 >= 6.2831f) {
        std::snprintf(b, sizeof b, "<circle cx=\"%.1f\" cy=\"%.1f\" r=\"%.1f\" fill=\"none\" stroke-width=\"%.1f\" ", cx, cy, r, t);
    } else {
        float x0 = cx + std::cos(a0) * r, y0 = cy + std::sin(a0) * r, x1 = cx + std::cos(a1) * r, y1 = cy + std::sin(a1) * r;
        std::snprintf(b, sizeof b, "<path d=\"M%.1f %.1f A%.1f %.1f 0 %d 1 %.1f %.1f\" fill=\"none\" stroke-width=\"%.1f\" ", x0, y0, r, r,
                      a1 - a0 > 3.14159f ? 1 : 0, x1, y1, t);
    }
    out += b + col(c, "stroke") + "/>\n";
}
void polyline(SwoftyPaint *, const float *xy, uint32_t n, float t, uint32_t c, uint32_t flags)
{
    std::string pts;
    for (uint32_t i = 0; i < n; ++i) {
        char b[48];
        std::snprintf(b, sizeof b, "%.1f,%.1f ", xy[2 * i], xy[2 * i + 1]);
        pts += b;
    }
    char b[64];
    std::snprintf(b, sizeof b, "\" fill=\"none\" stroke-width=\"%.1f\" stroke-linejoin=\"round\" ", t);
    out += std::string(flags ? "<polygon points=\"" : "<polyline points=\"") + pts + b + col(c, "stroke") + "/>\n";
}
void polygon(SwoftyPaint *, const float *xy, uint32_t n, uint32_t c)
{
    std::string pts;
    for (uint32_t i = 0; i < n; ++i) {
        char b[48];
        std::snprintf(b, sizeof b, "%.1f,%.1f ", xy[2 * i], xy[2 * i + 1]);
        pts += b;
    }
    out += "<polygon points=\"" + pts + "\" " + col(c, "fill") + "/>\n";
}
int image_uv(SwoftyPaint *, const char *, float, float, float, float, float, float, float, float, uint32_t) { return SWOFTY_ASSET_UNAVAILABLE; }
int image_nine(SwoftyPaint *, const char *id, float x, float y, float w, float h, float, float, float, float, float scale, uint32_t c)
{
    if (std::string_view(id) != "ss_shadow")
        return SWOFTY_ASSET_INVALID;
    // the texture's shape sits 40 px in from each side and is blurred by about 14 px
    int n = next_id++;
    float m = 40 * scale, blur = 7 * scale;
    char b[460];
    std::snprintf(b, sizeof b,
                  "<defs><filter id=\"f%d\" x=\"-50%%\" y=\"-50%%\" width=\"200%%\" height=\"200%%\"><feGaussianBlur stdDeviation=\"%.1f\"/></filter></defs>"
                  "<rect x=\"%.1f\" y=\"%.1f\" width=\"%.1f\" height=\"%.1f\" rx=\"%.1f\" filter=\"url(#f%d)\" ",
                  n, blur, x + m, y + m, std::max(1.0f, w - 2 * m), std::max(1.0f, h - 2 * m), 14 * scale, n);
    out += b + col(c, "fill") + "/>\n";
    return SWOFTY_ASSET_OK;
}
int image_size(const char *, float *, float *) { return SWOFTY_ASSET_UNAVAILABLE; }
void push_clip(SwoftyPaint *, float x, float y, float w, float h)
{
    int id = next_id++;
    char b[240];
    std::snprintf(b, sizeof b, "<defs><clipPath id=\"c%d\"><rect x=\"%.1f\" y=\"%.1f\" width=\"%.1f\" height=\"%.1f\"/></clipPath></defs><g clip-path=\"url(#c%d)\">\n",
                  id, x, y, w, h, id);
    out += b;
}
void pop_clip(SwoftyPaint *) { out += "</g>\n"; }
void push_transform(SwoftyPaint *, const float *m)
{
    char b[160];
    std::snprintf(b, sizeof b, "<g transform=\"matrix(%f %f %f %f %f %f)\">\n", m[0], m[1], m[2], m[3], m[4], m[5]);
    out += b;
}
void pop_transform(SwoftyPaint *) { out += "</g>\n"; }
void push_opacity(SwoftyPaint *, float o)
{
    char b[64];
    std::snprintf(b, sizeof b, "<g opacity=\"%.3f\">\n", o);
    out += b;
}
void pop_opacity(SwoftyPaint *) { out += "</g>\n"; }
void safe_area(const SwoftyPaint *, float *x, float *y, float *w, float *h)
{
    *x = std::round(W * 0.035f);
    *y = std::round(H * 0.035f);
    *w = W - 2 * *x;
    *h = H - 2 * *y;
}
float ui_scale(const SwoftyPaint *) { return std::min(W / 1920, H / 1080); }
float mouse_x = -1, mouse_y = -1;
int input(const SwoftyPaint *, SwoftyInput *o)
{
    o->x = mouse_x;
    o->y = mouse_y;
    return SWOFTY_ASSET_OK;
}
int focus(int) { return SWOFTY_ASSET_OK; }

const SwoftyOverlay table = {available, on_paint, remove_, size, rect, rect_outline, line, text, measure, load_image, image,
                             rect_rounded, rect_rounded_outline, rect_gradient, circle, circle_outline, arc, polyline, polygon,
                             text_styled, measure_styled, image_uv, image_nine, image_size, push_clip, pop_clip, push_transform,
                             pop_transform, push_opacity, pop_opacity, safe_area, ui_scale, input, focus};

// 1.1.4: the paint bench ("overlay_preview <baseline> bench"): the same layout code with draw calls that only count,
// so what is timed is the addon's own work (layout, measuring, colours), not writing SVG
namespace bench {
long calls = 0, texts = 0;
void c() { ++calls; }
} // namespace bench
const SwoftyOverlay bench_table = {
    available, on_paint, remove_, size,
    [](SwoftyPaint *, float, float, float, float, uint32_t) { bench::c(); },
    [](SwoftyPaint *, float, float, float, float, float, uint32_t) { bench::c(); },
    [](SwoftyPaint *, float, float, float, float, float, uint32_t) { bench::c(); },
    [](SwoftyPaint *, float, float, float, uint32_t, const char *) { bench::c(); ++bench::texts; },
    measure, load_image,
    [](SwoftyPaint *, const char *, float, float, float, float, uint32_t) { bench::c(); return int(SWOFTY_ASSET_OK); },
    [](SwoftyPaint *, float, float, float, float, float, uint32_t) { bench::c(); },
    [](SwoftyPaint *, float, float, float, float, float, float, uint32_t) { bench::c(); },
    [](SwoftyPaint *, float, float, float, float, float, uint32_t, uint32_t, uint32_t) { bench::c(); },
    [](SwoftyPaint *, float, float, float, uint32_t) { bench::c(); },
    [](SwoftyPaint *, float, float, float, float, uint32_t) { bench::c(); },
    [](SwoftyPaint *, float, float, float, float, float, float, uint32_t) { bench::c(); },
    [](SwoftyPaint *, const float *, uint32_t, float, uint32_t, uint32_t) { bench::c(); },
    [](SwoftyPaint *, const float *, uint32_t, uint32_t) { bench::c(); },
    [](SwoftyPaint *, float, float, const SwoftyTextStyle *, const char *) { bench::c(); ++bench::texts; },
    measure_styled,
    [](SwoftyPaint *, const char *, float, float, float, float, float, float, float, float, uint32_t) { bench::c(); return int(SWOFTY_ASSET_OK); },
    [](SwoftyPaint *, const char *, float, float, float, float, float, float, float, float, float, uint32_t) { bench::c(); return int(SWOFTY_ASSET_OK); },
    image_size,
    [](SwoftyPaint *, float, float, float, float) { bench::c(); },
    [](SwoftyPaint *) {},
    [](SwoftyPaint *, const float *) {},
    [](SwoftyPaint *) {},
    [](SwoftyPaint *, float) {},
    [](SwoftyPaint *) {},
    safe_area, ui_scale, input, focus};

void log_(const char *fmt, ...)
{
    va_list a;
    va_start(a, fmt);
    std::vprintf(fmt, a);
    std::printf("\n");
    va_end(a);
}
int no_setting(const char *, uint32_t, SwoftySettingValue *) { return SWOFTY_ASSET_UNAVAILABLE; }

void begin()
{
    out.clear();
    char b[400];
    std::snprintf(b, sizeof b,
                  "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"%.0f\" height=\"%.0f\" viewBox=\"0 0 %.0f %.0f\" "
                  "font-family=\"'Titillium Web', sans-serif\" font-weight=\"600\">\n"
                  "<style>@import url('https://fonts.googleapis.com/css2?family=Titillium+Web:wght@600&amp;display=block');</style>\n",
                  W, H, W, H);
    out += b;
    // a stand-in for the game behind the overlay: Team HQ's dark red menus
    out += "<defs><linearGradient id=\"bg\" x1=\"0\" y1=\"0\" x2=\"1\" y2=\"1\"><stop offset=\"0\" stop-color=\"#3a0d18\"/>"
           "<stop offset=\"0.5\" stop-color=\"#140a12\"/><stop offset=\"1\" stop-color=\"#5a1020\"/></linearGradient></defs>"
           "<rect width=\"100%\" height=\"100%\" fill=\"url(#bg)\"/>\n"
           "<text x=\"120\" y=\"240\" font-size=\"120\" fill=\"#ffffff\" fill-opacity=\"0.10\">98 VAL</text>\n";
}

void save(const std::filesystem::path &file)
{
    out += "</svg>\n";
    std::ofstream(file, std::ios::binary) << out;
}

namespace pc4 {

constexpr char career_id[] = "preview-pc4";
constexpr char force_india[] = "forceindia_26", renault[] = "renault_26", sauber[] = "sauber_26";
std::map<std::string, std::string> identities;
int entity;
int32_t season_index = 0;

int copy(std::string_view value, char *out, size_t cap, size_t *len)
{
    *len = value.size();
    if (!out || cap <= *len)
        return SWOFTY_TOO_SMALL;
    std::memcpy(out, value.data(), *len);
    out[*len] = '\0';
    return SWOFTY_ASSET_OK;
}

void attach_sdk(SwoftyApi &api)
{
    const auto available = [] { return 1; };
    static SwoftyCareer career_table{};
    career_table.entity = []() -> void * { return &entity; };
    api.career = &career_table;
    static SwoftyCareerSaves saves{};
    saves.version = SWOFTY_CAREER_SAVES_VERSION;
    saves.available = available;
    saves.current = [](char *out, size_t cap, size_t *len) { return copy(career_id, out, cap, len); };
    career::detail::set_saves_table(&saves);
    static SwoftyCareerOps ops{};
    ops.version = SWOFTY_CAREER_OPS_VERSION;
    ops.available = available;
    ops.current_round = [](int32_t *season, int32_t *round, int32_t *rounds) {
        *season = season_index;
        *round = 3;
        *rounds = 24;
        return int(SWOFTY_ASSET_OK);
    };
    career::detail::set_ops_table(&ops);
    static SwoftyRegistry registry{};
    registry.available = available;
    registry.get = [](const char *type, const char *id, char *out, size_t cap, size_t *len) {
        const auto record = identities.find(id);
        return std::string_view(type) == "team.identity@1" && record != identities.end()
                   ? copy(record->second, out, cap, len) : int(SWOFTY_ASSET_UNAVAILABLE);
    };
    api.registry = &registry;
    static SwoftyLang locale{};
    locale.text = [](const char *key, char *out, size_t cap, size_t *len) {
        return std::string_view(key) == "lng_preview_pc4_renault" ? copy("Renault", out, cap, len)
                                                                  : int(SWOFTY_ASSET_UNAVAILABLE);
    };
    api.lang = &locale;
    lang::detail::set_version(2);
}

void set_team(int year, int slot, const char *id, const char *label, const Text &title, const char *code, const char *colour)
{
    g_real_slots[slot] = id;
    const std::string era = std::to_string(year);
    const std::string ref = "fixture.pc4-" + era + "/" + id;
    auto &rows = g_real["seasons"][era]["teams"];
    if (!rows.is_array())
        rows = json::Array{};
    rows.if_array()->push_back(json::Object{{"slot", slot}, {"kind", "real"}, {"name", label}, {"code", code},
                                          {"team_ref", ref}});
    teams::Identity record;
    record.names.title = title;
    record.names.code = code;
    record.colours.menu = Colour(colour);
    identities[ref] = swofty::to_json(record);
}

void bind_year(int year)
{
    progressive = {};
    progressive.owner = career_id;
    progressive.entity = reinterpret_cast<uintptr_t>(&entity);
    progressive.year = year;
    progressive.season = season_index;
    progressive.verified_round = 3;
    progressive.rounds = 24;
    progressive_display = {};
    progressive_display.owner = progressive.owner;
    progressive_display.year = year;
    progressive_display.season = season_index;
    progressive_display.entity = progressive.entity;
    g_state.career = career_id;
    g_state.season_index = season_index;
    g_state.round = 3;
    g_state.rounds = 24;
}

void historical_market(SwoftyApi &api, const ss::Settings &settings)
{
    attach_sdk(api);
    g_real = json::Object{};
    g_real["slots"] = json::Array{json::Object{{"slot", 5}, {"team", force_india}},
                                  json::Object{{"slot", 6}, {"team", renault}},
                                  json::Object{{"slot", 9}, {"team", sauber}}};
    g_real_slots.clear();
    g_real_first = 2017;
    g_real_last = 2026;
    set_team(2017, 5, force_india, "Force Idea", Text::literal("Force India"), "FOR", "#F596C8");
    set_team(2017, 6, renault, "Renaught", Text::key("lng_preview_pc4_renault"), "REN", "#F6C900");
    set_team(2017, 9, sauber, "Saubergine", Text::literal("Sauber"), "SAU", "#0066B3");
    set_team(2018, 5, force_india, "Racing Point Force Idea", Text::literal("Racing Point Force India"), "RPF", "#F5AACC");
    set_team(2018, 6, renault, "Renaught", Text::literal("Renault"), "REN", "#F6C900");
    set_team(2018, 9, sauber, "Saubergine", Text::literal("Sauber"), "SAU", "#9B182E");
    set_team(2026, 9, sauber, "Audi", Text::literal("Final Year Audi"), "FIN", "#9B182E");
    g_state = {};
    g_state.year = 2017;
    g_state.real = true;
    g_state.historical_lineup_round = 3;
    bind_year(2017);

    auto pair = [](const char *id, const char *name, const char *a, const char *b) {
        ss::Team team;
        team.id = id;
        team.name = name;
        team.seats = {a, b};
        for (int i = 0; i < 2; ++i) {
            ss::Driver driver;
            driver.id = driver.name = team.seats[static_cast<size_t>(i)];
            driver.team = id;
            driver.seat = i;
            driver.kind = "f1";
            driver.born = 1989;
            g_state.drivers.emplace(driver.id, std::move(driver));
        }
        g_state.real_next[id] = team.seats;
        g_state.teams.push_back(std::move(team));
    };
    pair(force_india, "Force Idea", "Sergio Pérez", "Esteban Ocon");
    pair(renault, "Renaught", "Nico Hülkenberg", "Jolyon Palmer");
    pair(sauber, "Saubergine", "Marcus Ericsson", "Pascal Wehrlein");
    ss::Driver leclerc;
    leclerc.id = leclerc.name = "Charles Leclerc";
    leclerc.kind = "f1";
    leclerc.born = 1997;
    g_state.drivers.emplace(leclerc.id, std::move(leclerc));
    g_state.real_next[sauber][1] = "Charles Leclerc";

    ss::report_meeting(g_state, renault);
    auto &meeting = g_state.news.back();
    // Use the real meeting copy and route it through the banner for this host preview.
    meeting.kind = "staff";
    meeting.official = true;
    meeting.to = renault;
    ss::localize(g_state, settings.lang != "en");
    update_overlay(settings);
}

} // namespace pc4

} // namespace preview

static void race(ss::State &st, uint64_t &seed)
{
    auto rnd = [&] {
        seed = seed * 6364136223846793005ull + 1442695040888963407ull;
        return static_cast<double>(seed >> 11) / 9007199254740992.0;
    };
    std::vector<std::pair<double, std::string>> order;
    for (const ss::Team &t : st.teams)
        for (const std::string &who : t.seats)
            if (const ss::Driver *d = st.driver(who))
                order.push_back({t.performance * 0.7 + d->overall() * 0.5 + rnd() * 18.0, who});
    std::sort(order.begin(), order.end(), [](auto &a, auto &b) { return a.first > b.first; });
    for (size_t i = 0; i < order.size(); ++i)
        ss::record_result(st, order[i].second, static_cast<int>(i + 1));
}

// 1.1.4: every F7 page and the driver's card, drawn again and again at 1080p, 720p and 4K: the addon's time per frame
// and the draw calls it makes (the game's own cost per call isn't in it)
static int run_bench(SwoftyApi &api)
{
    using namespace paint_state;
    api.overlay = &preview::bench_table;
    auto past = Clock::now() - std::chrono::seconds(2);
    ov::Input in;
    auto frame_ms = [&] {
        auto t0 = std::chrono::steady_clock::now();
        draw_board(reinterpret_cast<ov::Paint *>(1), in, 0.016f);
        return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
    };
    struct Size {
        float w, h;
        const char *name;
    };
    double all_sum = 0, all_worst = 0;
    int all_n = 0;
    for (Size sz : {Size{1920, 1080, "1080p"}, Size{1280, 720, "720p"}, Size{3840, 2160, "4K"}}) {
        preview::W = sz.w;
        preview::H = sz.h;
        std::printf("\n%s: page                 mean ms   worst ms   calls  texts\n", sz.name);
        auto measure_page = [&](const char *label) {
            for (int w = 0; w < 30; ++w) // warm: the measure cache and the layout settle
                frame_ms();
            double sum = 0, worst = 0;
            const int n = 300;
            preview::bench::calls = preview::bench::texts = 0;
            for (int f = 0; f < n; ++f) {
                double t = frame_ms();
                sum += t;
                worst = std::max(worst, t);
            }
            std::printf("  %-26s %7.3f  %9.3f  %6ld %6ld\n", label, sum / n, worst, preview::bench::calls / n, preview::bench::texts / n);
            all_sum += sum;
            all_n += n;
            all_worst = std::max(all_worst, worst);
        };
        for (int i = 0; i < kPageCount; ++i) {
            tab = i;
            menu_y = -1;
            scroll = scroll_target = 0;
            opened_at = tab_at = past;
            ui4::modal = 0;
            measure_page(kPages[i].en);
        }
        if (!g_ov.drivers.empty()) {
            tab = P_DRIVERS;
            ui4::open_from_list(ui4::K_DRIVER, g_ov.drivers.front().id);
            ui4::modal_at = past;
            measure_page("driver card");
            ui4::modal = 0;
            ui4::modal_back.clear();
        }
    }
    std::printf("\nall pages: mean %.3f ms, worst %.3f ms over %d frames\n", all_n ? all_sum / all_n : 0, all_worst, all_n);
    return 0;
}

int main(int argc, char **argv)
{
    if (argc < 3) {
        std::printf("overlay_preview <baseline.json> <out dir> [en|es] [rounds]\n");
        return 2;
    }
    // the overlay's v2/v3 calls ask the core module for its overlay version
    if (!LoadLibraryW(L"swofty_core.dll")) {
        std::printf("swofty_core.dll (the preview's stand-in) is missing next to the exe\n");
        return 1;
    }
    static SwoftyApi api{};
    api.version = SWOFTY_API_VERSION;
    api.log = preview::log_;
    api.setting = preview::no_setting;
    api.overlay = &preview::table;
    swofty::api = &api;
    ui::load_textures();

    std::string lang = argc > 3 ? argv[3] : "en";
    int rounds = argc > 4 ? std::atoi(argv[4]) : 6;
    std::ifstream f(argv[1], std::ios::binary);
    std::stringstream ss_;
    ss_ << f.rdbuf();
    json::Error err;
    json::Value baseline = json::parse(ss_.str(), &err);
    ss::Settings s;
    s.lang = lang;
    s.rumours = ss::Rumours::many;
    s.intensity = ss::Intensity::lively;
    if (!ss::init(g_state, baseline, "f1_career_2025", 20251106, nullptr)) {
        std::printf("init failed\n");
        return 1;
    }
    g_state.career = "preview";
    g_state.player_name = lang == "en" ? "You" : "Tú";
    g_loaded = true;
    // the player in a Williams, like a Driver Career start
    {
        std::vector<ss::GridCar> cars;
        for (const ss::Team &t : g_state.teams)
            for (int k = 0; k < 2; ++k)
                cars.push_back({t.id == "williams" && k == 1 ? std::string("player") : t.seats[static_cast<size_t>(k)], t.id,
                                t.id == "williams" && k == 1});
        ss::sync_grid(g_state, cars);
    }
    // the game's ratings screen, as the plugin reads it at Team HQ: the player's from a 2026-11-10 screenshot, the
    // rest a little above the market's model (the game counts perks and the car in)
    ss::observe_game_ratings(g_state, "player", 91, 81, 89, 73, 81, 94);
    for (auto &[id, d] : g_state.drivers)
        if (!d.team.empty() && id != "player" && !d.regen)
            ss::observe_game_ratings(g_state, id, std::min(99.0f, d.overall() + 2.0f), d.experience, d.racecraft,
                                     60.0f + static_cast<float>(id.size() % 30), d.awareness, d.pace);
    // what the game's telemetry would have counted on track (1.1.3)
    for (auto &[id, d] : g_state.drivers)
        if (!d.team.empty()) {
            d.s_overtakes = static_cast<float>(id.size() % 17);
            d.s_incidents = static_cast<float>(id.size() % 4);
            d.s_failures = static_cast<float>(id.size() % 3 == 0 ? 1 : 0);
        }
    ss::season_preview(g_state, s);
    uint64_t seed = 7;
    for (int r = 1; r <= rounds; ++r) {
        race(g_state, seed);
        ss::complete_round(g_state, s, r, 24);
    }
    g_state.seen_news = g_state.next_news_id - 4; // a few unread
    // 1.1.5: a free agent who left F1 for another series (only a season's turn makes one: the preview has none)
    std::string away_id;
    for (auto &[id, d] : g_state.drivers)
        if (d.team.empty() && !d.retired && !d.regen && d.kind == "f1" && d.home.empty() && d.seasons > 0 && id != "player") {
            d.away = "wec";
            away_id = id;
            break;
        }
    // a save round trip, then the chosen language: what the plugin does after loading a career
    ss::from_json(g_state, ss::to_json(g_state));
    g_state.player_name = lang == "en" ? "You" : "Tú";
    ss::localize(g_state, lang != "en");
    update_overlay(s);
    std::printf("news %zu, rumours %zu, deals %zu, press %s\n", g_ov.news.size(), g_ov.rumours.size(), g_ov.deals.size(),
                g_ov.press_pending ? "yes" : "no");

    if (std::string(argv[2]) == "bench")
        return run_bench(api);
    std::filesystem::path dir = argv[2];
    std::filesystem::create_directories(dir);
    // every text the player can read, for a language check
    {
        ss::refresh_mails(g_state, s);
        std::ofstream t(dir / "texts.txt", std::ios::binary);
        for (const ss::NewsItem &n : g_state.news)
            t << n.title << "\n" << n.body << "\n\n";
        if (const ss::State::Press *q = ss::press_pending(g_state)) {
            t << q->question << "\n";
            for (const std::string &a : q->answers)
                t << a << "\n";
        }
        for (const ss::State::Mail *m : {&g_state.mail_preview, &g_state.mail_radar, &g_state.mail_grid})
            t << m->subject << "\n" << m->body << "\n\n";
        t << ss::report_rumours(g_state, s) << ss::report_deals(g_state, s) << ss::report_contracts(g_state, s)
          << ss::report_grid(g_state, s) << ss::report_history(g_state, s) << ss::report_driver_market(g_state, s)
          << ss::report_news(g_state, s) << ss::report_stock(g_state, s) << ss::report_f2(g_state, s)
          << ss::report_staff(g_state, s);
    }
    using namespace paint_state;
    auto past = Clock::now() - std::chrono::seconds(2);
    ov::Input in;
    for (int i = 0; i < kPageCount; ++i) {
        preview::begin();
        tab = i;
        menu_y = -1;
        scroll = scroll_target = 0;
        opened_at = tab_at = past;
        preview::mouse_x = i == P_RUMOURS ? 900.0f : -1;
        preview::mouse_y = i == P_RUMOURS ? 380.0f : -1;
        draw_board(reinterpret_cast<ov::Paint *>(1), in, 0.016f);
        char name[32];
        std::snprintf(name, sizeof name, "hub_%02d.svg", i);
        preview::save(dir / name);
    }
    // 1.1.0 phase 4: a driver's card and a team's card over the hub
    {
        auto card = [&](int kind, const std::string &id, int on_tab, const char *file) {
            preview::begin();
            tab = on_tab;
            menu_y = -1;
            scroll = scroll_target = 0;
            opened_at = tab_at = past;
            ui4::modal = 0;
            ui4::modal_back.clear();
            // the page first, so the card opens from its list (it shows "N / M" and steps through it)
            draw_board(reinterpret_cast<ov::Paint *>(1), in, 0.016f);
            preview::out.clear();
            preview::begin();
            ui4::open_from_list(kind, id);
            ui4::modal_at = past;
            draw_board(reinterpret_cast<ov::Paint *>(1), in, 0.016f);
            preview::save(dir / file);
            ui4::modal = 0;
        };
        // the champion's card when the season has one (it shows the honours), else the most valuable driver's
        std::string champion;
        for (const ss::State::Award &a : g_state.awards)
            if (a.key == "champion" && g_ov.card(a.who))
                champion = a.who;
        if (!champion.empty())
            card(ui4::K_DRIVER, champion, P_DRIVERS, "card_driver.svg");
        else if (!g_ov.drivers.empty())
            card(ui4::K_DRIVER, g_ov.drivers.front().id, P_DRIVERS, "card_driver.svg");
        if (!g_ov.grid.empty())
            card(ui4::K_TEAM, g_ov.grid.front().id, P_GRID, "card_team.svg");
        if (!away_id.empty() && g_ov.card(away_id))
            card(ui4::K_DRIVER, away_id, P_FREE, "card_away.svg"); // 1.1.5: OUT OF F1 · WEC
        // the global search, a few letters typed
        preview::begin();
        tab = P_PADDOCK;
        menu_y = -1;
        scroll = scroll_target = 0;
        opened_at = tab_at = past;
        ui4::open_search();
        ui4::gquery = "le";
        ui4::modal_at = past;
        draw_board(reinterpret_cast<ov::Paint *>(1), in, 0.016f);
        preview::save(dir / "search.svg");
        ui4::modal = 0;
        // the press, just answered
        preview::begin();
        tab = P_PRESS;
        opened_at = tab_at = past;
        answered_at = Clock::now() - std::chrono::seconds(1);
        answered_q = g_ov.press_question.empty() ? std::string("\"Do you see yourself at Williams next season?\"") : g_ov.press_question;
        answered_a = "\"I'm one hundred percent committed to Williams.\"";
        bool was_pending = g_ov.press_pending;
        g_ov.press_pending = false;
        draw_board(reinterpret_cast<ov::Paint *>(1), in, 0.016f);
        preview::save(dir / "press_sent.svg");
        g_ov.press_pending = was_pending;
        answered_a.clear();
        // the grid reveal, all teams in
        preview::begin();
        ui4::reveal_at = Clock::now() - std::chrono::seconds(9);
        draw_reveal(reinterpret_cast<ov::Paint *>(1), in);
        preview::save(dir / "reveal.svg");
        // a bombshell signing's card
        preview::begin();
        ui4::signing = {"Max Verstappen", "Red Bull Racing", "RBR", "Mercedes", "MER", "60 M€", 0x3671C6, 0x27F4D2, 2029, 28, 95};
        ui4::signing_at = Clock::now() - std::chrono::milliseconds(2500);
        draw_signing(reinterpret_cast<ov::Paint *>(1));
        preview::save(dir / "signing.svg");
        // the Team HQ widget
        preview::begin();
        ui4::widget_at = Clock::now() - std::chrono::seconds(2);
        draw_widget(reinterpret_cast<ov::Paint *>(1));
        preview::save(dir / "widget.svg");
        // 1.1.0 overlays, each a few seconds in
        auto shot = [&](const char *file, auto &&draw) {
            preview::begin();
            draw();
            preview::save(dir / file);
        };
        ovl::farewell = {"Fernando Alonso", "Aston Martin", "AST", 0x229971, 22, 410, 32, 106, 2, 44};
        ovl::at = Clock::now() - std::chrono::milliseconds(3200);
        shot("farewell.svg", [&] { draw_farewell(reinterpret_cast<ov::Paint *>(1)); });
        ovl::strip = {"DEADLINE DAY: TWO RACES LEFT", "Two races left before the 2026 grid is set, with 2 seats still to fill: Aston Martin, Alpine.", 2};
        ovl::at = Clock::now() - std::chrono::milliseconds(1800);
        shot("strip.svg", [&] { draw_strip(reinterpret_cast<ov::Paint *>(1)); });
        g_ov.report = {1, g_ov.round, g_ov.rounds, 14, 3, 2, 1, 71.4f, 0.8f, {}};
        // 1.1.3: the round's main story on top (the newest signing, else the newest story), two more below
        {
            const UiNews *lead = nullptr;
            for (const UiNews &x : g_ov.news)
                if (x.kind == "official") {
                    lead = &x;
                    break;
                }
            if (!lead && !g_ov.news.empty())
                lead = &g_ov.news.front();
            if (lead) {
                g_ov.report.lead_id = lead->id;
                g_ov.report.lead_kind = lead->kind;
                g_ov.report.lead_title = lead->title;
                std::string line = lead->body.substr(0, lead->body.find('\n'));
                size_t end = line.find(". ");
                g_ov.report.lead_text = end == std::string::npos ? line : line.substr(0, end + 1);
            }
            for (const UiNews &x : g_ov.news)
                if ((!lead || x.id != lead->id) && g_ov.report.headlines.size() < 2)
                    g_ov.report.headlines.push_back(x.title);
        }
        ovl::at = Clock::now() - std::chrono::milliseconds(2500);
        shot("report.svg", [&] { draw_report(reinterpret_cast<ov::Paint *>(1)); });
        {
            bool pending = g_ov.press_pending;
            if (!pending) {
                g_ov.press_pending = true;
                g_ov.press_question = "\"Do you see yourself at Williams next season?\"";
                g_ov.press_answers = {"\"I'm one hundred percent committed to Williams.\"", "\"I'll listen to every offer. I want to win.\"",
                                      "\"Right now I'm only thinking about the next race.\""};
            }
            ovl::press_answered = -1;
            ovl::at = Clock::now() - std::chrono::milliseconds(2000);
            shot("press_popup.svg", [&] { draw_press_popup(reinterpret_cast<ov::Paint *>(1), in); });
            g_ov.press_pending = pending;
        }
        ovl::alert = {"Ferrari", "FER", 0xE8002D, 72};
        ovl::alert_at = Clock::now() - std::chrono::milliseconds(1500);
        shot("alert.svg", [&] { draw_alert(reinterpret_cast<ov::Paint *>(1)); });
        {
            // the ceremony with three awards, the second being handed out
            std::vector<UiAward> saved = g_ov.awards;
            g_ov.awards = {{g_ov.year, "improved", "Isack Hadjar", "value +6.2"}, {g_ov.year, "rookie", "Andrea Kimi Antonelli", "116 pts, 1 podiums"},
                           {g_ov.year, "champion", "Lando Norris", "372 pts, 7 wins"}};
            g_ov.awards_pending = g_ov.year;
            ovl::at = Clock::now() - std::chrono::milliseconds(3900);
            shot("awards.svg", [&] { draw_awards(reinterpret_cast<ov::Paint *>(1), in); });
            g_ov.awards = saved;
        }
        {
            g_ov.cover_pending = g_ov.year + 1;
            g_ov.cover_moves.clear();
            for (const UiMove &m : g_ov.history)
                if (g_ov.cover_moves.size() < 6)
                    g_ov.cover_moves.push_back(m);
            ovl::at = Clock::now() - std::chrono::seconds(5);
            shot("cover.svg", [&] { draw_cover(reinterpret_cast<ov::Paint *>(1), in); });
        }
    }
    // the banner, two seconds in
    preview::begin();
    ss::NewsItem n;
    n.kind = "official";
    n.driver = "carlos_sainz-jr";
    for (const UiTeam &t : g_ov.teams) // the team the story names (Ferrari), so the chip and the livery match the text
        if (t.code == "FER")
            n.to = t.id;
    n.title = lang == "en" ? "OFFICIAL: NEW SIGNING" : "OFICIAL: NUEVO FICHAJE";
    n.body = lang == "en" ? "Carlos Sainz joins Ferrari from Williams on a deal until 2027. The team calls it \"the missing piece\"."
                          : "Carlos Sainz ficha por Ferrari desde Williams con contrato hasta 2027. El equipo lo llama \"la pieza que faltaba\".";
    g_ov.banners.clear(); // this story first: a driver and a team, the banner's full look
    g_ov.banners.push_back({n, DisplayBrand{"Ferrari", "FER", 0xE8002D}});
    banner_on = false;
    draw_banner(reinterpret_cast<ov::Paint *>(1));
    banner_at = Clock::now() - std::chrono::milliseconds(2500);
    preview::out.clear();
    preview::begin();
    draw_banner(reinterpret_cast<ov::Paint *>(1));
    preview::save(dir / "banner.svg");
    // 1.1.3: the compact panel (720p, and the "Large" size at 1080p) on the pages with long lists, and the header while
    // Progressive's real year is being read
    auto hub_shot = [&](int page, float w, float h, float scale, const char *file) {
        preview::W = w;
        preview::H = h;
        float was_scale = g_ov.scale;
        g_ov.scale = scale;
        preview::begin();
        tab = page;
        menu_y = -1;
        scroll = scroll_target = 0;
        opened_at = tab_at = past;
        preview::mouse_x = preview::mouse_y = -1;
        draw_board(reinterpret_cast<ov::Paint *>(1), in, 0.016f);
        preview::save(dir / file);
        g_ov.scale = was_scale;
        preview::W = 1920;
        preview::H = 1080;
    };
    hub_shot(P_DRIVERS, 1280, 720, 1.0f, "hub_720_drivers.svg");
    hub_shot(P_RUMOURS, 1280, 720, 1.0f, "hub_720_rumours.svg");
    hub_shot(P_STANDINGS, 1280, 720, 1.0f, "hub_720_standings.svg");
    hub_shot(P_DRIVERS, 1920, 1080, 1.12f, "hub_large_drivers.svg");
    hub_shot(P_STANDINGS, 1920, 1080, 1.12f, "hub_large_standings.svg");

    // Project the real overlay snapshots over the populated preview market.
    g_real_career = true;
    g_state.year = 2026;
    for (ss::NewsItem &story : g_state.news)
        story.year = 2026;
    progressive_display = {};
    update_overlay(s);
    hub_shot(P_PADDOCK, 1920, 1080, 1.0f, "hub_waiting_year.svg");
    hub_shot(P_PADDOCK, 1280, 720, 1.0f, "hub_720_waiting_year.svg");
    progressive_display.year = 2017;
    progressive_display.season = 0;
    g_state.season_index = -1;
    update_overlay(s);
    hub_shot(P_GRID, 1280, 720, 1.0f, "hub_720_waiting_lineup.svg");

    g_state.season_index = 0;
    update_overlay(s);
    for (int page = 0; page < kPageCount; ++page) {
        char compact_file[40], full_file[40];
        std::snprintf(compact_file, sizeof compact_file, "hub_720_pending_%02d.svg", page);
        std::snprintf(full_file, sizeof full_file, "hub_1080_pending_%02d.svg", page);
        hub_shot(page, 1280, 720, 1.0f, compact_file);
        hub_shot(page, 1920, 1080, 1.0f, full_file);
    }

    // Exercise the two read-only lineups independently of the core that supplies the production data.
    UiTeam mclaren;
    mclaren.name = "McLaren";
    mclaren.code = "MCL";
    mclaren.col = 0xFF8700;
    mclaren.seat[0].name = "Fernando Alonso";
    mclaren.seat[1].name = g_ov.es ? "Tú" : "You";
    mclaren.seat[1].player = true;
    UiTeam sauber;
    sauber.name = "Sauber";
    sauber.code = "SAU";
    sauber.col = 0x0066B3;
    sauber.seat[0].name = "Marcus Ericsson";
    sauber.seat[1].name = "Antonio Giovinazzi";
    g_ov.grid = {mclaren, sauber};
    hub_shot(P_PADDOCK, 1280, 720, 1.0f, "hub_720_held_live_paddock.svg");
    hub_shot(P_GRID, 1920, 1080, 1.0f, "hub_1080_held_live_grid.svg");
    hub_shot(P_NEWS, 1280, 720, 1.0f, "hub_720_held_live_news.svg");

    g_ov.catalogue_grid = true;
    g_ov.grid[0].seat[1].name = "Stoffel Vandoorne";
    g_ov.grid[0].seat[1].player = false;
    g_ov.grid[1].seat[1].name = "Pascal Wehrlein";
    hub_shot(P_PADDOCK, 1280, 720, 1.0f, "hub_720_held_catalogue_paddock.svg");
    hub_shot(P_GRID, 1920, 1080, 1.0f, "hub_1080_held_catalogue_grid.svg");
    hub_shot(P_NEWS, 1280, 720, 1.0f, "hub_720_held_catalogue_news.svg");

    // Show the verified current seat and the next-season forecast together.
    g_ov.catalogue_grid = false;
    g_ov.market_year_conflict = false;
    g_ov.waiting_lineup = false;
    g_ov.waiting_year = false;
    g_ov.real = true;
    g_ov.finalised = false;
    g_ov.round = 3;
    g_ov.rounds = 24;
    g_ov.year = g_ov.display_year = 2017;
    sauber.id = "sauber_26";
    sauber.seat[1].id = "sw17_wehrlein";
    sauber.seat[1].name = "Pascal Wehrlein";
    g_ov.teams = {mclaren, sauber};
    g_ov.grid = g_ov.teams;
    g_ov.grid[1].seat[1] = {};
    bool historical_views_match = true;
    auto verify_grid = [&] {
        const std::string current = g_ov.es ? "PARRILLA ACTUAL 2017" : "CURRENT LINEUP 2017";
        const std::string projection = g_ov.es ? "PARRILLA PREVISTA 2018" : "PROJECTED GRID 2018";
        const size_t live_heading = preview::out.find(current);
        const size_t seated_driver = preview::out.find(">Pascal Wehrlein</text>");
        const size_t projection_heading = preview::out.find(projection);
        historical_views_match &= live_heading < seated_driver && seated_driver < projection_heading &&
                                  projection_heading != std::string::npos;
    };
    hub_shot(P_GRID, 1280, 720, 1.0f, "hub_720_historical_grid.svg");
    verify_grid();
    hub_shot(P_GRID, 1920, 1080, 1.0f, "hub_1080_historical_grid.svg");
    verify_grid();

    UiStanding giovinazzi;
    giovinazzi.id = "sw21_giovinazzi";
    giovinazzi.name = "Antonio Giovinazzi";
    giovinazzi.starts = 2;
    giovinazzi.last = {20, 20, 0};
    UiStanding wehrlein;
    wehrlein.id = "sw17_wehrlein";
    wehrlein.name = "Pascal Wehrlein";
    wehrlein.code = sauber.code;
    wehrlein.col = sauber.col;
    wehrlein.starts = 1;
    wehrlein.last = {0, 0, 19};
    g_ov.standings = {giovinazzi, wehrlein};
    auto verify_standings = [&] {
        const size_t driver = preview::out.find(">Pascal Wehrlein</text>");
        const size_t result = preview::out.find(">19</text>", driver);
        const size_t label = preview::out.find(">R3</text>", result);
        historical_views_match &= driver < result && result < label && label != std::string::npos &&
                                  preview::out.find(">R1</text>", driver) < result &&
                                  preview::out.find(">R2</text>", driver) < result &&
                                  preview::out.find(">—</text>", driver) < result;
    };
    hub_shot(P_STANDINGS, 1280, 720, 1.0f, "hub_720_historical_standings.svg");
    verify_standings();
    hub_shot(P_STANDINGS, 1920, 1080, 1.0f, "hub_1080_historical_standings.svg");
    verify_standings();
    if (!historical_views_match) {
        std::fprintf(stderr, "historical Grid or Standings preview did not render the expected headings and driver results\n");
        return 1;
    }

    // Build the branding snapshots through the real overlay data path before painting each view.
    preview::pc4::historical_market(api, s);
    if (g_ov.waiting_year || g_ov.news.size() != 1 || g_ov.banners.size() != 1) {
        std::fprintf(stderr, "PC4 preview did not publish the verified historical market and its story\n");
        return 1;
    }
    const auto breaking = g_ov.banners.front();
    const std::string heading = g_ov.es ? "REUNIÓN SECRETA CON RENAULT" : "SECRET MEETING WITH RENAULT?";
    auto visible = [](std::string_view expected) { return preview::out.find(expected) != std::string::npos; };
    bool branding_matches = true;
    auto expect_svg = [&](std::string_view view, bool ok) {
        if (!ok)
            std::fprintf(stderr, "PC4 %.*s preview did not render the expected names, codes or colours\n",
                         static_cast<int>(view.size()), view.data());
        branding_matches &= ok;
    };
    auto shot = [&](const std::string &file, float w, float h, auto paint) {
        preview::W = w;
        preview::H = h;
        preview::begin();
        auto *p = reinterpret_cast<ov::Paint *>(1);
        paint(p, ov::ui_scale(p));
        preview::save(dir / file);
        preview::W = 1920;
        preview::H = 1080;
    };
    for (int height : {720, 1080}) {
        const float w = height == 720 ? 1280.0f : 1920.0f, h = static_cast<float>(height);
        const std::string prefix = "pc4_" + std::to_string(height) + "_";
        hub_shot(P_PADDOCK, w, h, 1.0f, (prefix + "paddock.svg").c_str());
        expect_svg("Paddock", visible(heading) && !visible("RENAUGHT") && !visible("Renaught"));
        shot(prefix + "ticker.svg", w, h, [&](ov::Paint *p, float k) {
            draw_ticker(p, g_ov, 24 * k, 24 * k, w - 48 * k, 32 * k, k);
        });
        expect_svg("ticker", visible(heading) && visible("Renault") && !visible("RENAUGHT") && !visible("Renaught"));
        hub_shot(P_GRID, w, h, 1.0f, (prefix + "grid.svg").c_str());
        expect_svg("grid", visible("Force India") && visible("Sauber") && visible(">FOR</text>") &&
                               visible(">SAU</text>") && visible("#F596C8") && visible("#0066B3") &&
                               visible("Racing Point Force India") && visible(">RPF</text>"));
        const auto *renault = g_ov.team_card(preview::pc4::renault);
        if (!renault)
            return 1;
        shot(prefix + "team.svg", w, h, [&](ov::Paint *p, float k) {
            draw_team_card(p, in, k, w, h, *renault, g_ov.es, 2.0f);
        });
        expect_svg("team card", visible(">Renault</text>") && visible(">REN</text>") && visible("#F6C900"));
        shot(prefix + "banner.svg", w, h, [&](ov::Paint *p, float) {
            g_ov.banners = {breaking};
            banner_on = false;
            draw_banner(p);
            banner_at = Clock::now() - std::chrono::milliseconds(2500);
            preview::begin();
            draw_banner(p);
        });
        const std::string_view badge = ">REN</text>";
        const size_t watermark = preview::out.find(badge);
        const bool has_chip = watermark != std::string::npos &&
                              preview::out.find(badge, watermark + badge.size()) != std::string::npos;
        expect_svg("banner", visible(heading) && visible("Renault") && has_chip &&
                                 !visible("RENAUGHT") && !visible("Renaught"));
    }

    // The owner can still report the catalogue's final year once the verified ordinary market advances.
    g_state = {};
    if (!ss::init(g_state, baseline, "f1_career_2026", 20261106, nullptr))
        return 1;
    preview::pc4::season_index = 1;
    preview::pc4::bind_year(2026);
    g_state.year = 2027;
    g_state.verified_handoff_year = 2026;
    update_overlay(s, false);
    const auto *modern = g_ov.team_card(preview::pc4::sauber);
    const auto *saved = g_state.team(preview::pc4::sauber);
    if (g_ov.waiting_year || g_ov.display_year != 2027 || !modern || !saved ||
        modern->name != saved->name || modern->code != saved->code || modern->col != saved->colour) {
        std::fprintf(stderr, "PC4 preview did not restore ordinary team identity after the historical handoff\n");
        return 1;
    }
    for (int height : {720, 1080}) {
        const float w = height == 720 ? 1280.0f : 1920.0f, h = static_cast<float>(height);
        const std::string prefix = "pc4_" + std::to_string(height) + "_";
        hub_shot(P_GRID, w, h, 1.0f, (prefix + "ordinary_grid.svg").c_str());
        expect_svg("ordinary grid", visible("2027") && !visible("Final Year Audi"));
        shot(prefix + "ordinary_team.svg", w, h, [&](ov::Paint *p, float k) {
            draw_team_card(p, in, k, w, h, *modern, g_ov.es, 2.0f);
        });
        expect_svg("ordinary team card", visible(">" + saved->name + "</text>") && visible(">" + saved->code + "</text>") &&
                                            !visible("Final Year Audi"));
    }
    if (!branding_matches)
        return 1;

    std::printf("wrote %d hub pages and the banner to %s\n", kPageCount, dir.string().c_str());
    return 0;
}
