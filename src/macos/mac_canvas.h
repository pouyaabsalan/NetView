#pragma once
#include "../shared/netview_canvas.h"
#import <Cocoa/Cocoa.h>
#import <CoreText/CoreText.h>
#include <algorithm>

namespace nv::mac_os {

class QuartzCanvas : public nv::cross::Canvas2D {
public:
    QuartzCanvas(CGContextRef ctx, float totalH) : m_ctx(ctx), m_totalH(totalH) {}

    void Clear(nv::cross::Color c) override {
        FillRect({0, 0, 2000, m_totalH}, c);
    }

    void FillRect(nv::cross::RectF r, nv::cross::Color c) override {
        CGContextSetRGBFillColor(m_ctx, c.r, c.g, c.b, c.a);
        CGContextFillRect(m_ctx, ToCG(r));
    }

    void FillRoundRect(nv::cross::RectF r, float rad, nv::cross::Color c) override {
        CGPathRef p = CGPathCreateWithRoundedRect(ToCG(r), std::min(rad, r.width() * 0.5f), std::min(rad, r.height() * 0.5f), nullptr);
        CGContextAddPath(m_ctx, p);
        CGContextSetRGBFillColor(m_ctx, c.r, c.g, c.b, c.a);
        CGContextFillPath(m_ctx);
        CGPathRelease(p);
    }

    void StrokeRoundRect(nv::cross::RectF r, float rad, nv::cross::Color c, float sw = 1.0f) override {
        CGPathRef p = CGPathCreateWithRoundedRect(ToCG(r), std::min(rad, r.width() * 0.5f), std::min(rad, r.height() * 0.5f), nullptr);
        CGContextAddPath(m_ctx, p);
        CGContextSetRGBStrokeColor(m_ctx, c.r, c.g, c.b, c.a);
        CGContextSetLineWidth(m_ctx, sw);
        CGContextStrokePath(m_ctx);
        CGPathRelease(p);
    }

    void FillGradientV(nv::cross::RectF r, nv::cross::Color topCol, nv::cross::Color bottomCol) override {
        CGColorSpaceRef cs = CGColorSpaceCreateDeviceRGB();
        CGFloat comps[8] = {topCol.r, topCol.g, topCol.b, topCol.a, bottomCol.r, bottomCol.g, bottomCol.b, bottomCol.a};
        CGGradientRef g = CGGradientCreateWithColorComponents(cs, comps, nullptr, 2);
        CGContextSaveGState(m_ctx);
        CGContextClipToRect(m_ctx, ToCG(r));
        CGContextDrawLinearGradient(m_ctx, g, CGPointMake(0, FlipY(r.t)), CGPointMake(0, FlipY(r.b)), 0);
        CGContextRestoreGState(m_ctx);
        CGGradientRelease(g);
        CGColorSpaceRelease(cs);
    }

    void DrawLine(float x1, float y1, float x2, float y2, nv::cross::Color c, float w = 1.0f) override {
        CGContextSetRGBStrokeColor(m_ctx, c.r, c.g, c.b, c.a);
        CGContextSetLineWidth(m_ctx, w);
        CGContextMoveToPoint(m_ctx, x1, FlipY(y1));
        CGContextAddLineToPoint(m_ctx, x2, FlipY(y2));
        CGContextStrokePath(m_ctx);
    }

    void FillCircle(float cx, float cy, float rad, nv::cross::Color c) override {
        CGContextSetRGBFillColor(m_ctx, c.r, c.g, c.b, c.a);
        CGContextFillEllipseInRect(m_ctx, CGRectMake(cx - rad, FlipY(cy) - rad, rad * 2, rad * 2));
    }

    void StrokeCircle(float cx, float cy, float rad, nv::cross::Color c, float w = 1.0f) override {
        CGContextSetRGBStrokeColor(m_ctx, c.r, c.g, c.b, c.a);
        CGContextSetLineWidth(m_ctx, w);
        CGContextStrokeEllipseInRect(m_ctx, CGRectMake(cx - rad, FlipY(cy) - rad, rad * 2, rad * 2));
    }

    void DrawPolyline(const std::vector<std::pair<float, float>>& pts, nv::cross::Color c, float w = 1.5f) override {
        if (pts.size() < 2) return;
        CGContextSetRGBStrokeColor(m_ctx, c.r, c.g, c.b, c.a);
        CGContextSetLineWidth(m_ctx, w);
        CGContextMoveToPoint(m_ctx, pts[0].first, FlipY(pts[0].second));
        for (size_t i = 1; i < pts.size(); ++i) CGContextAddLineToPoint(m_ctx, pts[i].first, FlipY(pts[i].second));
        CGContextStrokePath(m_ctx);
    }

    void PushClip(nv::cross::RectF r) override {
        CGContextSaveGState(m_ctx);
        CGContextClipToRect(m_ctx, ToCG(r));
    }

    void PopClip() override { CGContextRestoreGState(m_ctx); }

    void DrawTextStr(const std::string& utf8, nv::cross::FontRole role, nv::cross::RectF rect,
                     nv::cross::Color col, bool rtl, nv::cross::TextAlign align, bool wrap) override {
        @autoreleasepool {
            CGFloat sz = 11.5; bool bold = false;
            switch (role) {
                case nv::cross::FontRole::Title:     sz = 15.0; bold = true; break;
                case nv::cross::FontRole::HeroSpeed: sz = 21.0; bold = true; break;
                case nv::cross::FontRole::SubSpeed:  sz = 13.0; bold = true; break;
                case nv::cross::FontRole::Heading:   sz = 13.0; bold = true; break;
                case nv::cross::FontRole::Body:      sz = 11.5; bold = false; break;
                case nv::cross::FontRole::BodyBold:  sz = 11.5; bold = true; break;
                case nv::cross::FontRole::Small:     sz = 10.5; bold = false; break;
                case nv::cross::FontRole::Tiny:      sz = 9.3;  bold = false; break;
                case nv::cross::FontRole::WidgetBig: sz = 12.0; bold = true; break;
            }
            NSFont* font = bold ? [NSFont systemFontOfSize:sz weight:NSFontWeightSemibold] : [NSFont systemFontOfSize:sz weight:NSFontWeightRegular];
            NSColor* nsc = [NSColor colorWithCalibratedRed:col.r green:col.g blue:col.b alpha:col.a];
            NSMutableParagraphStyle* ps = [[NSMutableParagraphStyle alloc] init];
            ps.baseWritingDirection = rtl ? NSWritingDirectionRightToLeft : NSWritingDirectionLeftToRight;
            if (align == nv::cross::TextAlign::Center) ps.alignment = NSTextAlignmentCenter;
            else if (align == nv::cross::TextAlign::Trailing) ps.alignment = rtl ? NSTextAlignmentLeft : NSTextAlignmentRight;
            else ps.alignment = rtl ? NSTextAlignmentRight : NSTextAlignmentLeft;
            ps.lineBreakMode = wrap ? NSLineBreakByWordWrapping : NSLineBreakByTruncatingTail;

            NSString* str = [NSString stringWithUTF8String:utf8.c_str()];
            if (!str) return;
            NSDictionary* attrs = @{NSFontAttributeName: font, NSForegroundColorAttributeName: nsc, NSParagraphStyleAttributeName: ps};
            NSAttributedString* attrStr = [[NSAttributedString alloc] initWithString:str attributes:attrs];

            CGContextSaveGState(m_ctx);
            NSGraphicsContext* prev = [NSGraphicsContext currentContext];
            [NSGraphicsContext setCurrentContext:[NSGraphicsContext graphicsContextWithCGContext:m_ctx flipped:NO]];
            NSSize txtSz = [attrStr size];
            CGFloat cgY = FlipY(rect.b) + std::max<CGFloat>(0.0, (rect.height() - txtSz.height) * 0.5);
            [attrStr drawInRect:NSMakeRect(rect.l, cgY, std::max(1.0f, rect.width()), std::max<CGFloat>(txtSz.height, rect.height()))];
            [NSGraphicsContext setCurrentContext:prev];
            CGContextRestoreGState(m_ctx);
        }
    }

private:
    CGFloat FlipY(float topY) const { return m_totalH - topY; }
    CGRect ToCG(nv::cross::RectF r) const { return CGRectMake(r.l, m_totalH - r.b, std::max(0.0f, r.width()), std::max(0.0f, r.height())); }

    CGContextRef m_ctx = nullptr;
    float m_totalH = 0;
};

} // namespace nv::mac_os
