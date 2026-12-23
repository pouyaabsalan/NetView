#pragma once
#include "netview_i18n.h"
#include <string>

namespace nv::cross {

struct RectF {
    float l = 0, t = 0, r = 0, b = 0;
    float width() const { return r - l; }
    float height() const { return b - t; }
    bool contains(float x, float y) const { return x >= l && x <= r && y >= t && y <= b; }
};

enum class TextAlign { Leading, Center, Trailing };
enum class FontRole { Title, HeroSpeed, SubSpeed, Heading, Body, BodyBold, Small, Tiny, WidgetBig };

class Canvas2D {
public:
    virtual ~Canvas2D() = default;
    virtual void Clear(Color c) = 0;
    virtual void FillRect(RectF r, Color c) = 0;
    virtual void FillRoundRect(RectF r, float radius, Color c) = 0;
    virtual void StrokeRoundRect(RectF r, float radius, Color c, float strokeWidth = 1.0f) = 0;
    virtual void FillGradientV(RectF r, Color topCol, Color bottomCol) = 0;
    virtual void DrawLine(float x1, float y1, float x2, float y2, Color c, float width = 1.0f) = 0;
    virtual void FillCircle(float cx, float cy, float radius, Color c) = 0;
    virtual void StrokeCircle(float cx, float cy, float radius, Color c, float width = 1.0f) = 0;
    virtual void DrawPolyline(const std::vector<std::pair<float, float>>& pts, Color c, float width = 1.5f) = 0;
    virtual void PushClip(RectF r) = 0;
    virtual void PopClip() = 0;
    virtual void DrawTextStr(const std::string& utf8,
                             FontRole role,
                             RectF rect,
                             Color color,
                             bool rtl,
                             TextAlign align = TextAlign::Leading,
                             bool wrap = false) = 0;
};

} // namespace nv::cross
