#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <lvgl.h>
#if defined(THERMOSTAT_ELECROW_21) || defined(THERMOSTAT_TDISPLAY_S3)
#include <esp_heap_caps.h>
#endif

namespace thermostat::style {

constexpr int kDialMin = -5;
constexpr int kDialMax = 40;

constexpr uint32_t kScreenBg = 0x071410;
constexpr uint32_t kInk = 0x10231f;
constexpr uint32_t kWhite = 0xf2f9ed;
constexpr uint32_t kCyan = 0x79e6e3;
constexpr uint32_t kGold = 0xffd18c;
constexpr uint32_t kCaption = 0x8ab5a2;
constexpr uint32_t kMuted = 0x9bbbaa;
constexpr uint32_t kWeatherText = 0xe2eee7;
constexpr uint32_t kWarning = 0xffb454;
constexpr uint32_t kTickMinor = 0x557c70;
constexpr uint32_t kTickMajor = 0xb7d2c2;
constexpr uint32_t kCardBorder = 0x264f3e;
constexpr uint32_t kMenuBorder = 0x436a58;
constexpr uint32_t kRowBgTop = 0x264f3e;
constexpr uint32_t kRowBgBottom = 0x193b30;
constexpr uint32_t kRowBorder = 0x548566;
constexpr uint32_t kWifiConnected = 0x5ee09e;

inline lv_color_t temperatureColor(double temperature) {
    struct Stop { double at; uint32_t color; };
    constexpr Stop stops[] = {
        {kDialMin, 0x409bff},
        {10.0, 0x3bd7d1},
        {17.5, 0xb7e575},
        {25.0, 0xffc566},
        {kDialMax, 0xff595e}
    };
    temperature = std::clamp(temperature, double(kDialMin), double(kDialMax));
    for (size_t i = 1; i < sizeof(stops) / sizeof(stops[0]); i++) {
        if (temperature <= stops[i].at) {
            const double f = (temperature - stops[i - 1].at) / (stops[i].at - stops[i - 1].at);
            uint32_t color = 0;
            for (int shift : {16, 8, 0}) {
                const int a = (stops[i - 1].color >> shift) & 255;
                const int b = (stops[i].color >> shift) & 255;
                color |= static_cast<uint32_t>(std::lround(a + (b - a) * f)) << shift;
            }
            return lv_color_hex(color);
        }
    }
    return lv_color_hex(stops[4].color);
}

struct BadgeColors {
    uint32_t bg;
    uint32_t border;
    uint32_t fg;
};

inline BadgeColors heatingBadgeColors(int visual) {
    if (visual == 2) return {0x3b2814, 0xd4883a, 0xffc878};
    if (visual == 1) return {0x3f2218, 0xe8744a, 0xffad85};
    return {0x163128, 0x366654, kMuted};
}

inline lv_obj_t* createMarkerDot(lv_obj_t* parent, int size, uint32_t color, int borderWidth = 2) {
    auto* item = lv_obj_create(parent);
    lv_obj_set_size(item, size, size);
    lv_obj_set_style_radius(item, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_color(item, lv_color_hex(color), 0);
    lv_obj_set_style_border_width(item, borderWidth, 0);
    lv_obj_set_style_border_color(item, lv_color_hex(kWhite), 0);
    lv_obj_remove_flag(item, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_remove_flag(item, LV_OBJ_FLAG_SCROLLABLE);
    return item;
}

inline void positionDialMarker(lv_obj_t* obj, int diameter, double temperature, int radius) {
    constexpr double pi = 3.141592653589793;
    const double clamped = std::clamp(temperature, double(kDialMin), double(kDialMax));
    const double angle = (135.0 + 270.0 * (clamped - kDialMin) / (kDialMax - kDialMin)) * pi / 180.0;
    const int x = diameter / 2 + static_cast<int>(std::round(radius * std::cos(angle))) - lv_obj_get_width(obj) / 2;
    const int y = diameter / 2 + static_cast<int>(std::round(radius * std::sin(angle))) - lv_obj_get_height(obj) / 2;
    lv_obj_set_pos(obj, x, y);
}

inline void createDialImage(lv_obj_t* face, int diameter, lv_image_dsc_t& descriptor, int ringThickness = 0) {
    const int d = diameter;
    const size_t bytes = static_cast<size_t>(d) * static_cast<size_t>(d) * sizeof(uint16_t);
#if defined(THERMOSTAT_ELECROW_21) || defined(THERMOSTAT_TDISPLAY_S3)
    auto* pixels = static_cast<uint16_t*>(heap_caps_malloc(bytes, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
#else
    auto* pixels = static_cast<uint16_t*>(std::malloc(bytes));
#endif
    if (!pixels) return;
    constexpr double pi = 3.141592653589793;
    const double center = (d - 1) * 0.5;
    const double outer = (d * 96 / 100) * 0.5;
    const double width = ringThickness > 0 ? double(ringThickness) : double(std::max(10, d * 4 / 100));
    const double middle = outer - width * 0.5;
    const double half = width * 0.5;
    const double start = 135.0 * pi / 180.0;
    const double end = 405.0 * pi / 180.0;
    for (int y = 0; y < d; y++) {
        for (int x = 0; x < d; x++) {
            const double dx = x - center;
            const double dy = y - center;
            const double r = std::sqrt(dx * dx + dy * dy);
            const lv_color_t base = lv_color_hex(r < d * 0.5 ? kInk : kScreenBg);
            lv_color_t color = base;
            if (r >= outer - width - 1 && r <= outer + 1) {
                double angle = std::atan2(dy, dx) * 180.0 / pi;
                if (angle < 135.0) angle += 360.0;
                double distance = std::abs(r - middle);
                double temperature = kDialMin + (angle - 135.0) * (kDialMax - kDialMin) / 270.0;
                if (angle > 405.0) {
                    const double ds = std::hypot(dx - middle * std::cos(start), dy - middle * std::sin(start));
                    const double de = std::hypot(dx - middle * std::cos(end), dy - middle * std::sin(end));
                    distance = std::min(ds, de);
                    temperature = ds < de ? kDialMin : kDialMax;
                }
                const double coverage = std::clamp(half + 0.5 - distance, 0.0, 1.0);
                if (coverage > 0.0) {
                    const auto hue = temperatureColor(temperature);
                    color.red = static_cast<uint8_t>(base.red + (hue.red - base.red) * coverage);
                    color.green = static_cast<uint8_t>(base.green + (hue.green - base.green) * coverage);
                    color.blue = static_cast<uint8_t>(base.blue + (hue.blue - base.blue) * coverage);
                }
            }
            pixels[y * d + x] = lv_color_to_u16(color);
        }
    }
    descriptor.header.magic = LV_IMAGE_HEADER_MAGIC;
    descriptor.header.cf = LV_COLOR_FORMAT_RGB565;
    descriptor.header.w = d;
    descriptor.header.h = d;
    descriptor.header.stride = d * 2;
    descriptor.data_size = bytes;
    descriptor.data = reinterpret_cast<const uint8_t*>(pixels);
    auto* dial = lv_image_create(face);
    lv_image_set_src(dial, &descriptor);
    lv_obj_center(dial);
    lv_obj_remove_flag(dial, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(dial, [](lv_event_t* e) { std::free(lv_event_get_user_data(e)); }, LV_EVENT_DELETE, pixels);
}

inline void drawWeatherIcon(lv_layer_t* layer, const lv_area_t& bounds, int code) {
    const double scale = lv_area_get_width(&bounds) / 58.0;
    auto circle = [&](int x, int y, int radius, uint32_t color) {
        lv_draw_rect_dsc_t d;
        lv_draw_rect_dsc_init(&d);
        d.bg_color = lv_color_hex(color);
        d.bg_opa = LV_OPA_COVER;
        d.radius = LV_RADIUS_CIRCLE;
        lv_area_t a = {
            bounds.x1 + int((x - radius) * scale),
            bounds.y1 + int((y - radius) * scale),
            bounds.x1 + int((x + radius) * scale),
            bounds.y1 + int((y + radius) * scale)
        };
        lv_draw_rect(layer, &d, &a);
    };
    auto line = [&](int x1, int y1, int x2, int y2, uint32_t color) {
        lv_draw_line_dsc_t d;
        lv_draw_line_dsc_init(&d);
        d.p1 = {float(bounds.x1 + x1 * scale), float(bounds.y1 + y1 * scale)};
        d.p2 = {float(bounds.x1 + x2 * scale), float(bounds.y1 + y2 * scale)};
        d.color = lv_color_hex(color);
        d.width = std::max(1, int(3 * scale));
        d.round_start = true;
        d.round_end = true;
        lv_draw_line(layer, &d);
    };
    const bool snow = (code >= 71 && code <= 77) || code == 85 || code == 86;
    const bool rain = (code >= 51 && code <= 67) || (code >= 80 && code <= 82);
    const bool storm = code >= 95;
    if (code >= 0 && code <= 2) {
        const int x = code == 0 ? 29 : 19;
        const int y = code == 0 ? 28 : 19;
        const int r = code == 0 ? 12 : 9;
        circle(x, y, r, kGold);
        for (int i = 0; i < 8; i++) {
            const double angle = i * 3.141592653589793 / 4.0;
            line(x + int((r + 5) * std::cos(angle)), y + int((r + 5) * std::sin(angle)),
                 x + int((r + 10) * std::cos(angle)), y + int((r + 10) * std::sin(angle)), kGold);
        }
    }
    if (code != 0) {
        const int lift = (rain || snow || storm || code == 45 || code == 48) ? 5 : 0;
        const uint32_t cloud = code < 0 ? 0x739787 : 0xc9dedb;
        circle(18, 30 - lift, 10, cloud);
        circle(32, 25 - lift, 14, cloud);
        circle(44, 32 - lift, 10, cloud);
        line(18, 36 - lift, 44, 36 - lift, cloud);
        if (rain) {
            for (int x : {17, 30, 43}) line(x, 44, x - 3, 51, kCyan);
        }
        if (snow) {
            for (int x : {17, 31, 45}) {
                line(x, 44, x, 52, kCyan);
                line(x - 3, 46, x + 3, 50, kCyan);
                line(x - 3, 50, x + 3, 46, kCyan);
            }
        }
        if (storm) {
            line(33, 38, 25, 46, kGold);
            line(25, 46, 35, 46, kGold);
            line(35, 46, 28, 54, kGold);
        }
        if (code == 45 || code == 48) {
            line(12, 44, 47, 44, kMuted);
            line(18, 51, 42, 51, kMuted);
        }
    }
}

} // namespace thermostat::style
