// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Last frame of an uncompressed Flash 3 movie. Shapes with a solid colour or
// a JPEG picture are drawn in depth order. A button's up state is drawn with
// them, and its hit area becomes a link. Curves are flattened. A bitmap fill
// maps picture pixels onto the shape, so the inverse of that fill is already
// a pixel and is not scaled again.

#include "oa/formats/flash3.hpp"

#include "oa/formats/jpeg.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <map>
#include <utility>
#include <vector>

namespace oa::formats::flash3 {
namespace {

struct Mat {
    int64_t a = 65536;
    int64_t b = 0;
    int64_t c = 0;
    int64_t d = 65536;
    int64_t tx = 0;
    int64_t ty = 0;
};

struct Cx {
    int mul[3] = {256, 256, 256};
    int add[3] = {0, 0, 0};
};

struct Reader {
    const uint8_t* p = nullptr;
    const uint8_t* end = nullptr;
    int bit = 0;
    uint8_t acc = 0;
    bool bad = false;

    bool need(size_t n) {
        if (p + n > end) {
            bad = true;
            return false;
        }
        return true;
    }

    void align() { bit = 0; }

    uint8_t u8() {
        align();
        if (!need(1))
            return 0;
        return *p++;
    }

    uint16_t u16() {
        align();
        if (!need(2))
            return 0;
        const uint16_t v = static_cast<uint16_t>(p[0] | (p[1] << 8));
        p += 2;
        return v;
    }

    uint32_t u32() {
        align();
        if (!need(4))
            return 0;
        const uint32_t v = static_cast<uint32_t>(p[0] | (p[1] << 8) | (p[2] << 16) | (p[3] << 24));
        p += 4;
        return v;
    }

    uint32_t ub(int n) {
        uint32_t v = 0;
        for (int i = 0; i < n; ++i) {
            if (bit == 0) {
                if (!need(1))
                    return 0;
                acc = *p++;
                bit = 8;
            }
            --bit;
            v = (v << 1) | static_cast<uint32_t>((acc >> bit) & 1);
        }
        return v;
    }

    int32_t sb(int n) {
        uint32_t v = ub(n);
        if (n > 0 && (v & (1u << (n - 1))) != 0)
            v -= 1u << n;
        return static_cast<int32_t>(v);
    }

    void rect(int32_t& x0, int32_t& x1, int32_t& y0, int32_t& y1) {
        const int n = static_cast<int>(ub(5));
        x0 = sb(n);
        x1 = sb(n);
        y0 = sb(n);
        y1 = sb(n);
        align();
    }

    Mat matrix() {
        Mat m;
        if (ub(1) != 0) {
            const int n = static_cast<int>(ub(5));
            m.a = sb(n);
            m.d = sb(n);
        }
        if (ub(1) != 0) {
            const int n = static_cast<int>(ub(5));
            m.b = sb(n);
            m.c = sb(n);
        }
        const int n = static_cast<int>(ub(5));
        m.tx = sb(n);
        m.ty = sb(n);
        align();
        return m;
    }

    void rgb(uint8_t& r, uint8_t& g, uint8_t& b) {
        r = u8();
        g = u8();
        b = u8();
    }

    Cx cxform() {
        Cx cx;
        const bool has_add = ub(1) != 0;
        const bool has_mul = ub(1) != 0;
        const int n = static_cast<int>(ub(4));
        if (has_mul) {
            for (int& channel : cx.mul)
                channel = sb(n);
        }
        if (has_add) {
            for (int& channel : cx.add)
                channel = sb(n);
        }
        align();
        return cx;
    }

    std::string latin1() {
        align();
        const uint8_t* start = p;
        while (p < end && *p != 0)
            ++p;
        std::string text(reinterpret_cast<const char*>(start), static_cast<size_t>(p - start));
        if (p < end)
            ++p;
        else
            bad = true;
        return text;
    }
};

enum class FillKind { solid, bitmap };

struct Fill {
    FillKind kind = FillKind::solid;
    int bitmap = 0;
    int bitmap_id = 0;
    uint8_t r = 0;
    uint8_t g = 0;
    uint8_t b = 0;
    Mat matrix{};
};

struct Edge {
    double x0 = 0;
    double y0 = 0;
    double x1 = 0;
    double y1 = 0;
    int fill0 = 0;
    int fill1 = 0;
};

struct Shape {
    std::vector<Fill> fills;
    std::vector<Edge> edges;
};

struct Rec {
    int flags = 0;
    int character = 0;
    Mat matrix{};
    Cx color{};
};

struct Button {
    std::vector<Rec> records;
    std::string url;
};

struct Item {
    int id = 0;
    Mat matrix{};
    Cx color{};
};

struct Picture {
    int width = 0;
    int height = 0;
    std::vector<uint8_t> rgb;
};

int channel(int value, int mul, int add) {
    int out = (value * mul) / 256 + add;
    if (out < 0)
        return 0;
    if (out > 255)
        return 255;
    return out;
}

void read_fills(Reader& in, bool extended, std::vector<Fill>& fills) {
    int count = in.u8();
    if (extended && count == 0xff)
        count = in.u16();
    fills.clear();
    fills.reserve(static_cast<size_t>(count));
    for (int i = 0; i < count && !in.bad; ++i) {
        const int kind = in.u8();
        Fill fill;
        if (kind == 0x00) {
            in.rgb(fill.r, fill.g, fill.b);
        } else if (kind == 0x10 || kind == 0x12) {
            (void)in.matrix();
            (void)in.ub(2);
            (void)in.ub(2);
            const int stops = static_cast<int>(in.ub(4));
            in.align();
            uint8_t r = 0;
            uint8_t g = 0;
            uint8_t b = 0;
            for (int stop = 0; stop < stops && !in.bad; ++stop) {
                (void)in.u8();
                in.rgb(r, g, b);
            }
            fill.r = r;
            fill.g = g;
            fill.b = b;
        } else if (kind >= 0x40 && kind <= 0x43) {
            fill.kind = FillKind::bitmap;
            fill.bitmap = kind;
            fill.bitmap_id = in.u16();
            fill.matrix = in.matrix();
        } else {
            in.bad = true;
            return;
        }
        fills.push_back(fill);
    }
}

void read_lines(Reader& in, bool extended) {
    int count = in.u8();
    if (extended && count == 0xff)
        count = in.u16();
    for (int i = 0; i < count && !in.bad; ++i) {
        (void)in.u16();
        uint8_t r = 0;
        uint8_t g = 0;
        uint8_t b = 0;
        in.rgb(r, g, b);
    }
}

void read_shape(Reader& in, bool extended, Shape& shape) {
    read_fills(in, extended, shape.fills);
    read_lines(in, extended);
    int nfill = static_cast<int>(in.ub(4));
    int nline = static_cast<int>(in.ub(4));
    double x = 0;
    double y = 0;
    int fill0 = 0;
    int fill1 = 0;
    while (!in.bad) {
        if (in.ub(1) == 0) {
            const int flags = static_cast<int>(in.ub(5));
            if (flags == 0) {
                in.align();
                break;
            }
            if ((flags & 1) != 0) {
                const int n = static_cast<int>(in.ub(5));
                x += in.sb(n);
                y += in.sb(n);
            }
            if ((flags & 2) != 0)
                fill0 = static_cast<int>(in.ub(nfill));
            if ((flags & 4) != 0)
                fill1 = static_cast<int>(in.ub(nfill));
            if ((flags & 8) != 0)
                (void)in.ub(nline);
            if ((flags & 16) != 0) {
                read_fills(in, extended, shape.fills);
                read_lines(in, extended);
                nfill = static_cast<int>(in.ub(4));
                nline = static_cast<int>(in.ub(4));
            }
        } else if (in.ub(1) != 0) {
            const int n = static_cast<int>(in.ub(4)) + 2;
            double dx = 0;
            double dy = 0;
            if (in.ub(1) != 0) {
                dx = in.sb(n);
                dy = in.sb(n);
            } else if (in.ub(1) != 0) {
                dy = in.sb(n);
            } else {
                dx = in.sb(n);
            }
            Edge edge;
            edge.x0 = x;
            edge.y0 = y;
            edge.x1 = x + dx;
            edge.y1 = y + dy;
            edge.fill0 = fill0;
            edge.fill1 = fill1;
            shape.edges.push_back(edge);
            x = edge.x1;
            y = edge.y1;
        } else {
            const int n = static_cast<int>(in.ub(4)) + 2;
            const double cdx = in.sb(n);
            const double cdy = in.sb(n);
            const double adx = in.sb(n);
            const double ady = in.sb(n);
            const double x0 = x;
            const double y0 = y;
            const double cx = x + cdx;
            const double cy = y + cdy;
            const double ax = cx + adx;
            const double ay = cy + ady;
            constexpr int kSteps = 8;
            double px = x0;
            double py = y0;
            for (int step = 1; step <= kSteps; ++step) {
                const double t = static_cast<double>(step) / kSteps;
                const double u = 1.0 - t;
                const double nx = u * u * x0 + 2 * u * t * cx + t * t * ax;
                const double ny = u * u * y0 + 2 * u * t * cy + t * t * ay;
                Edge edge;
                edge.x0 = px;
                edge.y0 = py;
                edge.x1 = nx;
                edge.y1 = ny;
                edge.fill0 = fill0;
                edge.fill1 = fill1;
                shape.edges.push_back(edge);
                px = nx;
                py = ny;
            }
            x = ax;
            y = ay;
        }
    }
}

std::string url_from_actions(Reader& in, const uint8_t* end) {
    std::string url;
    while (in.p < end && !in.bad) {
        const int code = in.u8();
        if (code == 0)
            break;
        const int length = code >= 0x80 ? in.u16() : 0;
        if (!in.need(static_cast<size_t>(length)))
            return url;
        if (code == 0x83 && length > 0 && url.empty()) {
            const uint8_t* text = in.p;
            size_t n = 0;
            while (n < static_cast<size_t>(length) && text[n] != 0)
                ++n;
            url.assign(reinterpret_cast<const char*>(text), n);
            for (char& ch : url) {
                if (ch == '\\')
                    ch = '/';
            }
        }
        in.p += length;
        in.bit = 0;
    }
    return url;
}

void apply(const Mat& m, double x, double y, double& ox, double& oy) {
    ox = (static_cast<double>(m.a) * x + static_cast<double>(m.b) * y) / 65536.0 +
         static_cast<double>(m.tx);
    oy = (static_cast<double>(m.c) * x + static_cast<double>(m.d) * y) / 65536.0 +
         static_cast<double>(m.ty);
}

bool inverse(const Mat& m, double x, double y, double& ox, double& oy) {
    const double a = static_cast<double>(m.a) / 65536.0;
    const double b = static_cast<double>(m.b) / 65536.0;
    const double c = static_cast<double>(m.c) / 65536.0;
    const double d = static_cast<double>(m.d) / 65536.0;
    const double det = a * d - b * c;
    if (std::fabs(det) < 1e-12)
        return false;
    const double dx = x - static_cast<double>(m.tx);
    const double dy = y - static_cast<double>(m.ty);
    ox = (d * dx - b * dy) / det;
    oy = (-c * dx + a * dy) / det;
    return true;
}

Mat mul(const Mat& left, const Mat& right) {
    const auto part = [](int64_t x, int64_t y) { return (x * y) >> 16; };
    Mat out;
    out.a = part(left.a, right.a) + part(left.b, right.c);
    out.b = part(left.a, right.b) + part(left.b, right.d);
    out.c = part(left.c, right.a) + part(left.d, right.c);
    out.d = part(left.c, right.b) + part(left.d, right.d);
    out.tx = part(left.a, right.tx) + part(left.b, right.ty) + left.tx;
    out.ty = part(left.c, right.tx) + part(left.d, right.ty) + left.ty;
    return out;
}

Cx combine(const Cx& outer, const Cx& inner) {
    Cx out;
    for (int i = 0; i < 3; ++i) {
        out.mul[i] = (outer.mul[i] * inner.mul[i]) / 256;
        out.add[i] = (outer.mul[i] * inner.add[i]) / 256 + outer.add[i];
    }
    return out;
}

int wrap_pixel(int value, int size) {
    if (size <= 0)
        return 0;
    int mod = value % size;
    if (mod < 0)
        mod += size;
    return mod;
}

void paint(
    Still& still,
    const Shape& shape,
    const Mat& placed,
    const Cx& color,
    const std::map<int, Picture>& pictures,
    int xmin,
    int ymin
) {
    const int width = still.width;
    const int height = still.height;
    for (size_t fill_index = 0; fill_index < shape.fills.size(); ++fill_index) {
        const int style = static_cast<int>(fill_index) + 1;
        std::vector<Edge> edges;
        for (const Edge& edge : shape.edges) {
            if (edge.fill0 != style && edge.fill1 != style)
                continue;
            Edge stage;
            apply(placed, edge.x0, edge.y0, stage.x0, stage.y0);
            apply(placed, edge.x1, edge.y1, stage.x1, stage.y1);
            edges.push_back(stage);
        }
        if (edges.empty())
            continue;
        const Fill& fill = shape.fills[fill_index];
        const Picture* picture = nullptr;
        if (fill.kind == FillKind::bitmap) {
            const auto found = pictures.find(fill.bitmap_id);
            if (found != pictures.end())
                picture = &found->second;
        }
        for (int y = 0; y < height; ++y) {
            const double ytw = static_cast<double>(ymin) + (static_cast<double>(y) + 0.5) * 20.0;
            std::vector<double> crossings;
            for (const Edge& edge : edges) {
                if ((edge.y0 <= ytw && ytw < edge.y1) || (edge.y1 <= ytw && ytw < edge.y0)) {
                    const double t = (ytw - edge.y0) / (edge.y1 - edge.y0);
                    crossings.push_back(edge.x0 + t * (edge.x1 - edge.x0));
                }
            }
            std::sort(crossings.begin(), crossings.end());
            for (size_t pair = 0; pair + 1 < crossings.size(); pair += 2) {
                const double left = crossings[pair];
                const double right = crossings[pair + 1];
                const int start =
                    static_cast<int>(std::ceil((left - static_cast<double>(xmin)) / 20.0 - 0.5));
                const int stop =
                    static_cast<int>(std::ceil((right - static_cast<double>(xmin)) / 20.0 - 0.5));
                for (int x = std::max(0, start); x < std::min(width, stop); ++x) {
                    uint8_t r = fill.r;
                    uint8_t g = fill.g;
                    uint8_t b = fill.b;
                    if (picture != nullptr) {
                        const double xtw =
                            static_cast<double>(xmin) + (static_cast<double>(x) + 0.5) * 20.0;
                        double local_x = 0;
                        double local_y = 0;
                        double pixel_x = 0;
                        double pixel_y = 0;
                        if (!inverse(placed, xtw, ytw, local_x, local_y) ||
                            !inverse(fill.matrix, local_x, local_y, pixel_x, pixel_y))
                            continue;
                        const bool clipped = fill.bitmap == 0x41 || fill.bitmap == 0x43;
                        int sx = static_cast<int>(std::floor(pixel_x));
                        int sy = static_cast<int>(std::floor(pixel_y));
                        if (clipped) {
                            if (sx < 0 || sy < 0 || sx >= picture->width || sy >= picture->height)
                                continue;
                        } else {
                            sx = wrap_pixel(sx, picture->width);
                            sy = wrap_pixel(sy, picture->height);
                        }
                        const size_t at =
                            (static_cast<size_t>(sy) * static_cast<size_t>(picture->width) +
                             static_cast<size_t>(sx)) *
                            3;
                        r = picture->rgb[at];
                        g = picture->rgb[at + 1];
                        b = picture->rgb[at + 2];
                    }
                    const size_t pixel = (static_cast<size_t>(y) * static_cast<size_t>(width) +
                                          static_cast<size_t>(x)) *
                                         3;
                    still.rgb[pixel] = static_cast<uint8_t>(channel(r, color.mul[0], color.add[0]));
                    still.rgb[pixel + 1] =
                        static_cast<uint8_t>(channel(g, color.mul[1], color.add[1]));
                    still.rgb[pixel + 2] =
                        static_cast<uint8_t>(channel(b, color.mul[2], color.add[2]));
                }
            }
        }
    }
}

bool hit_rect(
    const Shape& shape,
    const Mat& placed,
    int xmin,
    int ymin,
    int width,
    int height,
    Link& link,
    bool& have
) {
    bool any = false;
    double min_x = 0;
    double min_y = 0;
    double max_x = 0;
    double max_y = 0;
    for (const Edge& edge : shape.edges) {
        for (int end = 0; end < 2; ++end) {
            double x = 0;
            double y = 0;
            apply(placed, end == 0 ? edge.x0 : edge.x1, end == 0 ? edge.y0 : edge.y1, x, y);
            if (!any || x < min_x)
                min_x = x;
            if (!any || y < min_y)
                min_y = y;
            if (!any || x > max_x)
                max_x = x;
            if (!any || y > max_y)
                max_y = y;
            any = true;
        }
    }
    if (!any)
        return false;
    const auto axis = [](double twips, int origin) {
        return static_cast<int>(std::floor((twips - static_cast<double>(origin)) / 20.0));
    };
    int x0 = std::clamp(axis(min_x, xmin), 0, width - 1);
    int y0 = std::clamp(axis(min_y, ymin), 0, height - 1);
    int x1 = std::clamp(axis(max_x, xmin), 0, width - 1);
    int y1 = std::clamp(axis(max_y, ymin), 0, height - 1);
    if (!have) {
        link.x0 = x0;
        link.y0 = y0;
        link.x1 = x1;
        link.y1 = y1;
        have = true;
    } else {
        link.x0 = std::min(link.x0, x0);
        link.y0 = std::min(link.y0, y0);
        link.x1 = std::max(link.x1, x1);
        link.y1 = std::max(link.y1, y1);
    }
    return true;
}

std::vector<uint8_t> jpeg_bytes(std::span<const uint8_t> tables, std::span<const uint8_t> data) {
    if (tables.size() >= 2 && tables[tables.size() - 2] == 0xff &&
        tables[tables.size() - 1] == 0xd9)
        tables = tables.first(tables.size() - 2);
    if (data.size() >= 4 && data[0] == 0xff && data[1] == 0xd8 && data[2] == 0xff &&
        data[3] == 0xd9)
        data = data.subspan(4);
    else if (data.size() >= 2 && data[0] == 0xff && data[1] == 0xd8)
        data = data.subspan(2);
    std::vector<uint8_t> out;
    out.reserve(tables.size() + data.size());
    out.insert(out.end(), tables.begin(), tables.end());
    out.insert(out.end(), data.begin(), data.end());
    return out;
}

} // namespace

int about_seconds(int frames, int rate) noexcept {
    if (frames <= 0 || rate <= 0)
        return 0;
    return (frames * 256 + rate / 2) / rate;
}

Still draw_last_frame(std::span<const uint8_t> bytes) {
    Still still;
    if (bytes.size() < 8 || bytes[0] != 'F' || bytes[1] != 'W' || bytes[2] != 'S')
        return still;
    Reader in;
    in.p = bytes.data();
    in.end = bytes.data() + bytes.size();
    (void)in.u8();
    (void)in.u8();
    (void)in.u8();
    (void)in.u8();
    (void)in.u32();
    int32_t xmin = 0;
    int32_t xmax = 0;
    int32_t ymin = 0;
    int32_t ymax = 0;
    in.rect(xmin, xmax, ymin, ymax);
    still.rate = in.u16();
    still.frames = in.u16();
    still.width = (xmax - xmin) / 20;
    still.height = (ymax - ymin) / 20;
    if (in.bad || still.width <= 0 || still.height <= 0 || still.width > 4096 ||
        still.height > 4096)
        return Still{};
    uint8_t background[3] = {0, 0, 0};
    std::vector<uint8_t> tables;
    std::map<int, std::vector<uint8_t>> jpeg_parts;
    std::map<int, Shape> shapes;
    std::map<int, Button> buttons;
    std::map<int, Item> display;
    while (in.p + 2 <= in.end && !in.bad) {
        const uint16_t code = in.u16();
        const int type = code >> 6;
        uint32_t length = code & 0x3f;
        if (length == 0x3f)
            length = in.u32();
        if (in.bad || in.p + length > in.end)
            return Still{};
        const uint8_t* tag = in.p;
        const uint8_t* tag_end = in.p + length;
        Reader body;
        body.p = tag;
        body.end = tag_end;
        if (type == 0) {
            break;
        } else if (type == 9 && length >= 3) {
            body.rgb(background[0], background[1], background[2]);
        } else if (type == 8) {
            tables.assign(tag, tag_end);
        } else if (type == 6 && length >= 2) {
            const int id = body.u16();
            jpeg_parts[id].assign(body.p, tag_end);
        } else if (type == 2 || type == 22) {
            const int id = body.u16();
            int32_t sx0 = 0;
            int32_t sx1 = 0;
            int32_t sy0 = 0;
            int32_t sy1 = 0;
            body.rect(sx0, sx1, sy0, sy1);
            Shape shape;
            read_shape(body, type == 22, shape);
            if (!body.bad)
                shapes[id] = std::move(shape);
        } else if (type == 26 && length >= 3) {
            const int flags = body.u8();
            const int depth = body.u16();
            Item item = display.count(depth) != 0 ? display[depth] : Item{};
            if ((flags & 2) != 0)
                item.id = body.u16();
            if ((flags & 4) != 0)
                item.matrix = body.matrix();
            if ((flags & 8) != 0)
                item.color = body.cxform();
            if ((flags & 16) != 0)
                (void)body.u16();
            if ((flags & 32) != 0)
                (void)body.latin1();
            if ((flags & 64) != 0)
                (void)body.u16();
            if (!body.bad)
                display[depth] = item;
        } else if (type == 28 && length >= 2) {
            display.erase(body.u16());
        } else if (type == 17 && length >= 2) {
            const int id = body.u16();
            Button button;
            while (body.p < tag_end && !body.bad) {
                const int flags = body.u8();
                if (flags == 0)
                    break;
                Rec record;
                record.flags = flags;
                record.character = body.u16();
                (void)body.u16();
                record.matrix = body.matrix();
                button.records.push_back(record);
            }
            button.url = url_from_actions(body, tag_end);
            if (!button.records.empty() || buttons.count(id) == 0)
                buttons[id] = std::move(button);
        } else if (type == 34 && length >= 5) {
            const int id = body.u16();
            (void)body.u8();
            const int action_offset = body.u16();
            Button button;
            while (body.p < tag_end && !body.bad) {
                const int flags = body.u8();
                if (flags == 0)
                    break;
                Rec record;
                record.flags = flags;
                record.character = body.u16();
                (void)body.u16();
                record.matrix = body.matrix();
                record.color = body.cxform();
                button.records.push_back(record);
            }
            if (action_offset != 0) {
                while (body.p + 4 <= tag_end && !body.bad) {
                    const int next = body.u16();
                    (void)body.u16();
                    const uint8_t* action_end = next == 0 ? tag_end : body.p + next - 4;
                    if (action_end > tag_end)
                        action_end = tag_end;
                    const std::string url = url_from_actions(body, action_end);
                    if (button.url.empty())
                        button.url = url;
                    body.p = action_end;
                    body.bit = 0;
                    if (next == 0)
                        break;
                }
            }
            if (!button.records.empty() || buttons.count(id) == 0)
                buttons[id] = std::move(button);
        }
        in.p = tag_end;
        in.bit = 0;
        if (type == 0)
            break;
    }
    if (in.bad)
        return Still{};

    std::map<int, Picture> pictures;
    for (const auto& [id, part] : jpeg_parts) {
        const std::vector<uint8_t> stitched = jpeg_bytes(tables, part);
        const jpeg::Decoded decoded = jpeg::decode(stitched);
        if (decoded.error != jpeg::Error::none || decoded.picture.color_components == 0)
            continue;
        Picture picture;
        picture.width = static_cast<int>(decoded.picture.width);
        picture.height = static_cast<int>(decoded.picture.height);
        const int components = static_cast<int>(decoded.picture.color_components);
        picture.rgb.resize(
            static_cast<size_t>(picture.width) * static_cast<size_t>(picture.height) * 3
        );
        for (int y = 0; y < picture.height; ++y) {
            const uint8_t* row = decoded.picture.pixels.data() +
                                 static_cast<size_t>(y) * decoded.picture.bytes_per_row;
            for (int x = 0; x < picture.width; ++x) {
                uint8_t* dest = picture.rgb.data() +
                                (static_cast<size_t>(y) * static_cast<size_t>(picture.width) +
                                 static_cast<size_t>(x)) *
                                    3;
                if (components == 1) {
                    dest[0] = dest[1] = dest[2] = row[x];
                } else {
                    dest[0] = row[static_cast<size_t>(x) * static_cast<size_t>(components)];
                    dest[1] = row[static_cast<size_t>(x) * static_cast<size_t>(components) + 1];
                    dest[2] = row[static_cast<size_t>(x) * static_cast<size_t>(components) + 2];
                }
            }
        }
        pictures[id] = std::move(picture);
    }

    still.rgb.assign(static_cast<size_t>(still.width) * static_cast<size_t>(still.height) * 3, 0);
    for (size_t i = 0; i < still.rgb.size(); i += 3) {
        still.rgb[i] = background[0];
        still.rgb[i + 1] = background[1];
        still.rgb[i + 2] = background[2];
    }

    for (const auto& [depth, item] : display) {
        (void)depth;
        const auto shape = shapes.find(item.id);
        if (shape != shapes.end()) {
            paint(still, shape->second, item.matrix, item.color, pictures, xmin, ymin);
            continue;
        }
        const auto button = buttons.find(item.id);
        if (button == buttons.end())
            continue;
        for (const Rec& record : button->second.records) {
            if ((record.flags & 1) == 0)
                continue;
            const auto child = shapes.find(record.character);
            if (child == shapes.end())
                continue;
            paint(
                still,
                child->second,
                mul(item.matrix, record.matrix),
                combine(item.color, record.color),
                pictures,
                xmin,
                ymin
            );
        }
        if (button->second.url.empty())
            continue;
        Link link;
        link.url = button->second.url;
        bool have = false;
        for (const Rec& record : button->second.records) {
            if ((record.flags & 8) == 0)
                continue;
            const auto child = shapes.find(record.character);
            if (child == shapes.end())
                continue;
            (void)hit_rect(
                child->second,
                mul(item.matrix, record.matrix),
                xmin,
                ymin,
                still.width,
                still.height,
                link,
                have
            );
        }
        if (have)
            still.links.push_back(std::move(link));
    }
    std::sort(still.links.begin(), still.links.end(), [](const Link& left, const Link& right) {
        if (left.y0 != right.y0)
            return left.y0 < right.y0;
        if (left.x0 != right.x0)
            return left.x0 < right.x0;
        return left.url < right.url;
    });
    still.ok = true;
    return still;
}

} // namespace oa::formats::flash3
