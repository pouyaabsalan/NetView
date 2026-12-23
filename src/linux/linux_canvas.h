#pragma once
#include "../shared/netview_canvas.h"
#include <cairo/cairo.h>
#include <pango/pangocairo.h>
#include <cmath>

namespace nv::linux_os {

class CairoCanvas : public nv::cross::Canvas2D {
public:
    explicit CairoCanvas(cairo_t* cr) : m_cr(cr) {}

    void Clear(nv::cross::Color c) override {
        cairo_set_source_rgba(m_cr, c.r, c.g, c.b, c.a);
        cairo_paint(m_cr);
    }

    void FillRect(nv::cross::RectF r, nv::cross::Color c) override {
        cairo_set_source_rgba(m_cr, c.r, c.g, c.b, c.a);
        cairo_rectangle(m_cr, r.l, r.t, r.width(), r.height());
        cairo_fill(m_cr);
    }

    void FillRoundRect(nv::cross::RectF r, float rad, nv::cross::Color c) override {
        PathRoundRect(r, rad);
        cairo_set_source_rgba(m_cr, c.r, c.g, c.b, c.a);
        cairo_fill(m_cr);
    }

    void StrokeRoundRect(nv::cross::RectF r, float rad, nv::cross::Color c, float sw = 1.0f) override {
        PathRoundRect(r, rad);
        cairo_set_source_rgba(m_cr, c.r, c.g, c.b, c.a);
        cairo_set_line_width(m_cr, sw);
        cairo_stroke(m_cr);
    }

    void FillGradientV(nv::cross::RectF r, nv::cross::Color topCol, nv::cross::Color bottomCol) override {
        cairo_pattern_t* pat = cairo_pattern_create_linear(0, r.t, 0, r.b);
        cairo_pattern_add_color_stop_rgba(pat, 0.0, topCol.r, topCol.g, topCol.b, topCol.a);
        cairo_pattern_add_color_stop_rgba(pat, 1.0, bottomCol.r, bottomCol.g, bottomCol.b, bottomCol.a);
        cairo_set_source(m_cr, pat);
        cairo_rectangle(m_cr, r.l, r.t, r.width(), r.height());
        cairo_fill(m_cr);
        cairo_pattern_destroy(pat);
    }

    void DrawLine(float x1, float y1, float x2, float y2, nv::cross::Color c, float w = 1.0f) override {
        cairo_set_source_rgba(m_cr, c.r, c.g, c.b, c.a);
        cairo_set_line_width(m_cr, w);
        cairo_move_to(m_cr, x1, y1);
        cairo_line_to(m_cr, x2, y2);
        cairo_stroke(m_cr);
    }

    void FillCircle(float cx, float cy, float rad, nv::cross::Color c) override {
        cairo_arc(m_cr, cx, cy, rad, 0, 2 * M_PI);
        cairo_set_source_rgba(m_cr, c.r, c.g, c.b, c.a);
        cairo_fill(m_cr);
    }

    void StrokeCircle(float cx, float cy, float rad, nv::cross::Color c, float w = 1.0f) override {
        cairo_arc(m_cr, cx, cy, rad, 0, 2 * M_PI);
        cairo_set_source_rgba(m_cr, c.r, c.g, c.b, c.a);
        cairo_set_line_width(m_cr, w);
        cairo_stroke(m_cr);
    }

    void DrawPolyline(const std::vector<std::pair<float, float>>& pts, nv::cross::Color c, float w = 1.5f) override {
        if (pts.size() < 2) return;
        cairo_set_source_rgba(m_cr, c.r, c.g, c.b, c.a);
        cairo_set_line_width(m_cr, w);
        cairo_move_to(m_cr, pts[0].first, pts[0].second);
        for (size_t i = 1; i < pts.size(); ++i) cairo_line_to(m_cr, pts[i].first, pts[i].second);
        cairo_stroke(m_cr);
    }

    void PushClip(nv::cross::RectF r) override {
        cairo_save(m_cr);
        cairo_rectangle(m_cr, r.l, r.t, r.width(), r.height());
        cairo_clip(m_cr);
    }

    void PopClip() override { cairo_restore(m_cr); }

    void DrawTextStr(const std::string& utf8, nv::cross::FontRole role, nv::cross::RectF rect,
                     nv::cross::Color col, bool rtl, nv::cross::TextAlign align, bool wrap) override {
        PangoLayout* lay = pango_cairo_create_layout(m_cr);
        PangoFontDescription* fd = pango_font_description_new();
        pango_font_description_set_family(fd, "Sans");
        double pt = 10.5; bool bold = false;
        switch (role) {
            case nv::cross::FontRole::Title:     pt = 13.5; bold = true; break;
            case nv::cross::FontRole::HeroSpeed: pt = 18.0; bold = true; break;
            case nv::cross::FontRole::SubSpeed:  pt = 11.0; bold = true; break;
            case nv::cross::FontRole::Heading:   pt = 11.0; bold = true; break;
            case nv::cross::FontRole::Body:      pt = 9.8;  bold = false; break;
            case nv::cross::FontRole::BodyBold:  pt = 9.8;  bold = true; break;
            case nv::cross::FontRole::Small:     pt = 8.8;  bold = false; break;
            case nv::cross::FontRole::Tiny:      pt = 8.0;  bold = false; break;
            case nv::cross::FontRole::WidgetBig: pt = 10.5; bold = true; break;
        }
        pango_font_description_set_size(fd, static_cast<int>(pt * PANGO_SCALE));
        pango_font_description_set_weight(fd, bold ? PANGO_WEIGHT_BOLD : PANGO_WEIGHT_NORMAL);
        pango_layout_set_font_description(lay, fd);
        pango_font_description_free(fd);

        pango_layout_set_width(lay, static_cast<int>(std::max(1.0f, rect.width()) * PANGO_SCALE));
        if (wrap) {
            pango_layout_set_wrap(lay, PANGO_WRAP_WORD_CHAR);
        } else {
            pango_layout_set_ellipsize(lay, PANGO_ELLIPSIZE_END);
        }

        PangoAlignment pa = PANGO_ALIGN_LEFT;
        if (align == nv::cross::TextAlign::Center) pa = PANGO_ALIGN_CENTER;
        else if (align == nv::cross::TextAlign::Trailing) pa = rtl ? PANGO_ALIGN_LEFT : PANGO_ALIGN_RIGHT;
        else pa = rtl ? PANGO_ALIGN_RIGHT : PANGO_ALIGN_LEFT;
        pango_layout_set_alignment(lay, pa);
        pango_layout_set_auto_dir(lay, TRUE);
        pango_layout_set_text(lay, utf8.c_str(), static_cast<int>(utf8.size()));

        int pw = 0, ph = 0;
        pango_layout_get_pixel_size(lay, &pw, &ph);
        double ty = rect.t + std::max(0.0, (rect.height() - ph) * 0.5);

        cairo_set_source_rgba(m_cr, col.r, col.g, col.b, col.a);
        cairo_move_to(m_cr, rect.l, ty);
        pango_cairo_show_layout(m_cr, lay);
        g_object_unref(lay);
    }

private:
    void PathRoundRect(nv::cross::RectF r, float rad) {
        double x = r.l, y = r.t, w = std::max(1.0f, r.width()), h = std::max(1.0f, r.height());
        double rd = std::min<double>(rad, std::min(w, h) * 0.5);
        cairo_new_sub_path(m_cr);
        cairo_arc(m_cr, x + w - rd, y + rd, rd, -M_PI / 2, 0);
        cairo_arc(m_cr, x + w - rd, y + h - rd, rd, 0, M_PI / 2);
        cairo_arc(m_cr, x + rd, y + h - rd, rd, M_PI / 2, M_PI);
        cairo_arc(m_cr, x + rd, y + rd, rd, M_PI, 3 * M_PI / 2);
        cairo_close_path(m_cr);
    }

    cairo_t* m_cr = nullptr;
};

} // namespace nv::linux_os
