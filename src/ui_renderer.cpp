#include "ui_renderer.h"
#include <algorithm>
#include <cmath>

namespace nv {

template <typename T>
static void SafeRelease(T*& p) {
    if (p) {
        p->Release();
        p = nullptr;
    }
}

static D2D1_COLOR_F ToD2D(Color c) {
    return D2D1::ColorF(c.r, c.g, c.b, c.a);
}

static D2D1_ROUNDED_RECT RRect(float l, float t, float r, float b, float rx) {
    return D2D1::RoundedRect(D2D1::RectF(l, t, r, b), rx, rx);
}

UiRenderer::UiRenderer() = default;

UiRenderer::~UiRenderer() {
    Shutdown();
}

bool UiRenderer::InitFactory() {
    if (FAILED(D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, &m_d2dFactory))) {
        return false;
    }
    if (FAILED(DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory),
                                   reinterpret_cast<IUnknown**>(&m_dwriteFactory)))) {
        return false;
    }

    // Verify Peyda font is available on the system; fallback gracefully if missing on another PC
    IDWriteFontCollection* sysFonts = nullptr;
    if (SUCCEEDED(m_dwriteFactory->GetSystemFontCollection(&sysFonts, TRUE)) && sysFonts) {
        UINT32 idx = 0;
        BOOL exists = FALSE;
        if (SUCCEEDED(sysFonts->FindFamilyName(L"Peyda", &idx, &exists)) && exists) {
            m_fontFamily = L"Peyda";
        } else {
            m_fontFamily = L"Segoe UI";
        }
        sysFonts->Release();
    }

    return CreateTextFormats();
}

bool UiRenderer::CreateTextFormats() {
    auto makeFmt = [&](float size, DWRITE_FONT_WEIGHT weight, IDWriteTextFormat** out) -> bool {
        HRESULT hr = m_dwriteFactory->CreateTextFormat(
            m_fontFamily.c_str(), nullptr, weight, DWRITE_FONT_STYLE_NORMAL,
            DWRITE_FONT_STRETCH_NORMAL, size, L"", out);
        if (SUCCEEDED(hr) && *out) {
            (*out)->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
            DWRITE_TRIMMING trim{DWRITE_TRIMMING_GRANULARITY_CHARACTER, 0, 0};
            IDWriteInlineObject* ellipsis = nullptr;
            if (SUCCEEDED(m_dwriteFactory->CreateEllipsisTrimmingSign(*out, &ellipsis)) && ellipsis) {
                (*out)->SetTrimming(&trim, ellipsis);
                ellipsis->Release();
            }
            return true;
        }
        return false;
    };

    bool ok = true;
    ok &= makeFmt(16.0f, DWRITE_FONT_WEIGHT_BOLD, &m_fmtTitle);
    ok &= makeFmt(24.0f, DWRITE_FONT_WEIGHT_BOLD, &m_fmtHeroSpeed);
    ok &= makeFmt(14.5f, DWRITE_FONT_WEIGHT_SEMI_BOLD, &m_fmtSubSpeed);
    ok &= makeFmt(13.5f, DWRITE_FONT_WEIGHT_SEMI_BOLD, &m_fmtHeading);
    ok &= makeFmt(12.5f, DWRITE_FONT_WEIGHT_REGULAR, &m_fmtBody);
    ok &= makeFmt(12.5f, DWRITE_FONT_WEIGHT_SEMI_BOLD, &m_fmtBodyBold);
    ok &= makeFmt(11.0f, DWRITE_FONT_WEIGHT_REGULAR, &m_fmtSmall);
    ok &= makeFmt(9.5f,  DWRITE_FONT_WEIGHT_MEDIUM, &m_fmtTiny);
    ok &= makeFmt(13.5f, DWRITE_FONT_WEIGHT_BOLD, &m_fmtWidgetBig);
    return ok;
}

void UiRenderer::Shutdown() {
    DiscardMainTarget();
    DiscardWidgetTarget();
    SafeRelease(m_fmtTitle);
    SafeRelease(m_fmtHeroSpeed);
    SafeRelease(m_fmtSubSpeed);
    SafeRelease(m_fmtHeading);
    SafeRelease(m_fmtBody);
    SafeRelease(m_fmtBodyBold);
    SafeRelease(m_fmtSmall);
    SafeRelease(m_fmtTiny);
    SafeRelease(m_fmtWidgetBig);
    SafeRelease(m_dwriteFactory);
    SafeRelease(m_d2dFactory);
}

bool UiRenderer::EnsureMainTarget(HWND hwnd) {
    if (m_mainRt) return true;
    RECT rc{};
    GetClientRect(hwnd, &rc);
    D2D1_SIZE_U sz = D2D1::SizeU(std::max(1L, rc.right - rc.left), std::max(1L, rc.bottom - rc.top));
    D2D1_RENDER_TARGET_PROPERTIES props = D2D1::RenderTargetProperties();
    D2D1_HWND_RENDER_TARGET_PROPERTIES hwndProps = D2D1::HwndRenderTargetProperties(hwnd, sz);
    if (FAILED(m_d2dFactory->CreateHwndRenderTarget(props, hwndProps, &m_mainRt))) {
        return false;
    }
    m_mainRt->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_CLEARTYPE);
    m_mainRt->CreateSolidColorBrush(ToD2D(Palette::TextPrimary), &m_scratchBrush);
    return true;
}

void UiRenderer::ResizeMain(UINT width, UINT height) {
    if (m_mainRt) {
        m_mainRt->Resize(D2D1::SizeU(std::max(1U, width), std::max(1U, height)));
    }
}

void UiRenderer::DiscardMainTarget() {
    SafeRelease(m_scratchBrush);
    SafeRelease(m_mainRt);
}

bool UiRenderer::EnsureWidgetTarget(HWND hwnd) {
    if (m_widgetRt) return true;
    RECT rc{};
    GetClientRect(hwnd, &rc);
    D2D1_SIZE_U sz = D2D1::SizeU(std::max(1L, rc.right - rc.left), std::max(1L, rc.bottom - rc.top));
    D2D1_RENDER_TARGET_PROPERTIES props = D2D1::RenderTargetProperties();
    D2D1_HWND_RENDER_TARGET_PROPERTIES hwndProps = D2D1::HwndRenderTargetProperties(hwnd, sz);
    if (FAILED(m_d2dFactory->CreateHwndRenderTarget(props, hwndProps, &m_widgetRt))) {
        return false;
    }
    m_widgetRt->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_CLEARTYPE);
    m_widgetRt->CreateSolidColorBrush(ToD2D(Palette::TextPrimary), &m_widgetBrush);
    return true;
}

void UiRenderer::ResizeWidget(UINT width, UINT height) {
    if (m_widgetRt) {
        m_widgetRt->Resize(D2D1::SizeU(std::max(1U, width), std::max(1U, height)));
    }
}

void UiRenderer::DiscardWidgetTarget() {
    SafeRelease(m_widgetBrush);
    SafeRelease(m_widgetRt);
}

ID2D1SolidColorBrush* UiRenderer::Brush(ID2D1HwndRenderTarget* rt, Color c) {
    ID2D1SolidColorBrush* b = (rt == m_widgetRt) ? m_widgetBrush : m_scratchBrush;
    if (b) b->SetColor(ToD2D(c));
    return b;
}

void UiRenderer::DrawTextStr(ID2D1HwndRenderTarget* rt,
                             const std::wstring& text,
                             IDWriteTextFormat* fmt,
                             D2D1_RECT_F rect,
                             Color color,
                             bool rtl,
                             DWRITE_TEXT_ALIGNMENT align,
                             DWRITE_PARAGRAPH_ALIGNMENT valign,
                             bool wrap) {
    if (!m_dwriteFactory || !fmt || text.empty()) return;
    float w = std::max(1.0f, rect.right - rect.left);
    float h = std::max(1.0f, rect.bottom - rect.top);
    IDWriteTextLayout* layout = nullptr;
    if (FAILED(m_dwriteFactory->CreateTextLayout(text.c_str(), static_cast<UINT32>(text.size()),
                                                 fmt, w, h, &layout)) || !layout) {
        return;
    }
    layout->SetWordWrapping(wrap ? DWRITE_WORD_WRAPPING_WRAP : DWRITE_WORD_WRAPPING_NO_WRAP);
    layout->SetReadingDirection(rtl ? DWRITE_READING_DIRECTION_RIGHT_TO_LEFT : DWRITE_READING_DIRECTION_LEFT_TO_RIGHT);
    layout->SetTextAlignment(align);
    layout->SetParagraphAlignment(valign);
    rt->DrawTextLayout(D2D1::Point2F(rect.left, rect.top), layout, Brush(rt, color),
                       D2D1_DRAW_TEXT_OPTIONS_CLIP);
    layout->Release();
}

void UiRenderer::DrawSparkline(ID2D1HwndRenderTarget* rt,
                               D2D1_RECT_F rect,
                               const std::vector<uint64_t>& rx,
                               const std::vector<uint64_t>& tx,
                               int count) {
    if (rx.empty() || count < 2) return;
    int n = std::min<int>(count, static_cast<int>(rx.size()));
    int startIdx = static_cast<int>(rx.size()) - n;

    uint64_t maxVal = 1024; // minimum 1 KB/s scale
    for (int i = startIdx; i < (int)rx.size(); ++i) {
        if (rx[i] > maxVal) maxVal = rx[i];
        if (i < (int)tx.size() && tx[i] > maxVal) maxVal = tx[i];
    }

    float w = rect.right - rect.left;
    float h = rect.bottom - rect.top;
    float stepX = w / static_cast<float>(n - 1);

    // Rx filled area + stroke
    ID2D1PathGeometry* areaGeo = nullptr;
    ID2D1PathGeometry* lineGeo = nullptr;
    if (SUCCEEDED(m_d2dFactory->CreatePathGeometry(&areaGeo)) &&
        SUCCEEDED(m_d2dFactory->CreatePathGeometry(&lineGeo))) {
        ID2D1GeometrySink* aSink = nullptr;
        ID2D1GeometrySink* lSink = nullptr;
        if (SUCCEEDED(areaGeo->Open(&aSink)) && SUCCEEDED(lineGeo->Open(&lSink))) {
            float y0 = rect.bottom - (static_cast<float>(rx[startIdx]) / maxVal) * (h - 3.0f);
            aSink->BeginFigure(D2D1::Point2F(rect.left, rect.bottom), D2D1_FIGURE_BEGIN_FILLED);
            aSink->AddLine(D2D1::Point2F(rect.left, y0));
            lSink->BeginFigure(D2D1::Point2F(rect.left, y0), D2D1_FIGURE_BEGIN_HOLLOW);
            for (int i = 1; i < n; ++i) {
                float x = rect.left + i * stepX;
                float y = rect.bottom - (static_cast<float>(rx[startIdx + i]) / maxVal) * (h - 3.0f);
                aSink->AddLine(D2D1::Point2F(x, y));
                lSink->AddLine(D2D1::Point2F(x, y));
            }
            aSink->AddLine(D2D1::Point2F(rect.right, rect.bottom));
            aSink->EndFigure(D2D1_FIGURE_END_CLOSED);
            lSink->EndFigure(D2D1_FIGURE_END_OPEN);
            aSink->Close();
            lSink->Close();
        }
        SafeRelease(aSink);
        SafeRelease(lSink);

        rt->FillGeometry(areaGeo, Brush(rt, Color(0x2EE58C, 0.14f)));
        rt->DrawGeometry(lineGeo, Brush(rt, Palette::Green), 1.6f);
        SafeRelease(areaGeo);
        SafeRelease(lineGeo);
    }

    // Tx subtle stroke
    if (tx.size() == rx.size()) {
        ID2D1PathGeometry* txGeo = nullptr;
        if (SUCCEEDED(m_d2dFactory->CreatePathGeometry(&txGeo))) {
            ID2D1GeometrySink* sink = nullptr;
            if (SUCCEEDED(txGeo->Open(&sink))) {
                float y0 = rect.bottom - (static_cast<float>(tx[startIdx]) / maxVal) * (h - 3.0f);
                sink->BeginFigure(D2D1::Point2F(rect.left, y0), D2D1_FIGURE_BEGIN_HOLLOW);
                for (int i = 1; i < n; ++i) {
                    float x = rect.left + i * stepX;
                    float y = rect.bottom - (static_cast<float>(tx[startIdx + i]) / maxVal) * (h - 3.0f);
                    sink->AddLine(D2D1::Point2F(x, y));
                }
                sink->EndFigure(D2D1_FIGURE_END_OPEN);
                sink->Close();
            }
            SafeRelease(sink);
            rt->DrawGeometry(txGeo, Brush(rt, Color(0x38BDF8, 0.85f)), 1.25f);
            SafeRelease(txGeo);
        }
    }
}

void UiRenderer::DrawToggleSwitch(ID2D1HwndRenderTarget* rt, D2D1_RECT_F rect, bool on, bool hovered) {
    float h = rect.bottom - rect.top;
    float r = h * 0.5f;
    Color trackCol = on ? Palette::Green : (hovered ? Palette::BgElevated : Palette::Border);
    rt->FillRoundedRectangle(RRect(rect.left, rect.top, rect.right, rect.bottom, r), Brush(rt, trackCol));
    float knobR = r - 3.0f;
    float cx = on ? (rect.right - r) : (rect.left + r);
    float cy = (rect.top + rect.bottom) * 0.5f;
    rt->FillEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy), knobR, knobR),
                    Brush(rt, on ? Palette::BgHeader : Palette::TextPrimary));
}

void UiRenderer::RenderMain(HWND hwnd,
                            const TrafficSnapshot& snap,
                            const AppConfig& cfg,
                            Tab activeTab,
                            AppFilter filter,
                            float scrollOffset,
                            float& outMaxScroll,
                            HitAction hoveredAction,
                            int hoveredPayload,
                            bool adminTaskActive) {
    if (!EnsureMainTarget(hwnd)) return;

    m_mainHits.clear();
    const bool rtl = (cfg.lang == Lang::FA);
    const Strings& S = GetStrings(cfg.lang);
    D2D1_SIZE_F sz = m_mainRt->GetSize();
    const float W = sz.width;
    const float H = sz.height;
    const float pad = 16.0f;

    auto isHov = [&](HitAction a, int p = 0) {
        return hoveredAction == a && hoveredPayload == p;
    };
    auto addHit = [&](D2D1_RECT_F r, HitAction a, int p = 0, const std::wstring& path = L"") {
        m_mainHits.push_back({r, a, p, path});
    };

    m_mainRt->BeginDraw();
    m_mainRt->Clear(ToD2D(Palette::BgMain));

    // Subtle Windscribe emerald atmospheric top glow when monitoring
    if (cfg.monitoring) {
        D2D1_GRADIENT_STOP stops[2] = {
            {0.0f, ToD2D(Color(0x2EE58C, 0.14f))},
            {1.0f, ToD2D(Color(0x0D1524, 0.0f))}
        };
        ID2D1GradientStopCollection* gsc = nullptr;
        if (SUCCEEDED(m_mainRt->CreateGradientStopCollection(stops, 2, &gsc)) && gsc) {
            ID2D1LinearGradientBrush* lgb = nullptr;
            if (SUCCEEDED(m_mainRt->CreateLinearGradientBrush(
                    D2D1::LinearGradientBrushProperties(D2D1::Point2F(0, 48), D2D1::Point2F(0, 230)),
                    gsc, &lgb)) && lgb) {
                m_mainRt->FillRectangle(D2D1::RectF(0, 48, W, 230), lgb);
                lgb->Release();
            }
            gsc->Release();
        }
    }

    // ========================================================
    // 1. Header Bar (Windscribe Top Bar, 48px)
    // ========================================================
    const float hdrH = 48.0f;
    m_mainRt->FillRectangle(D2D1::RectF(0, 0, W, hdrH), Brush(m_mainRt, Palette::BgHeader));
    m_mainRt->DrawLine(D2D1::Point2F(0, hdrH), D2D1::Point2F(W, hdrH), Brush(m_mainRt, Palette::Divider), 1.0f);

    // Brand icon + NetViwe title
    float brandX = rtl ? (W - pad - 24.0f) : pad;
    D2D1_RECT_F badgeR = D2D1::RectF(brandX, 12.0f, brandX + 24.0f, 36.0f);
    m_mainRt->FillRoundedRectangle(RRect(badgeR.left, badgeR.top, badgeR.right, badgeR.bottom, 6.0f),
                                   Brush(m_mainRt, Palette::BgCard));
    m_mainRt->DrawRoundedRectangle(RRect(badgeR.left, badgeR.top, badgeR.right, badgeR.bottom, 6.0f),
                                   Brush(m_mainRt, cfg.monitoring ? Palette::Green : Palette::TextMuted), 1.5f);
    // Mini pulse icon inside badge
    m_mainRt->DrawLine(D2D1::Point2F(badgeR.left + 5, 25), D2D1::Point2F(badgeR.left + 9, 25), Brush(m_mainRt, Palette::Green), 1.8f);
    m_mainRt->DrawLine(D2D1::Point2F(badgeR.left + 9, 25), D2D1::Point2F(badgeR.left + 12, 18), Brush(m_mainRt, Palette::Green), 1.8f);
    m_mainRt->DrawLine(D2D1::Point2F(badgeR.left + 12, 18), D2D1::Point2F(badgeR.left + 15, 29), Brush(m_mainRt, Palette::Blue), 1.8f);
    m_mainRt->DrawLine(D2D1::Point2F(badgeR.left + 15, 29), D2D1::Point2F(badgeR.left + 19, 23), Brush(m_mainRt, Palette::Blue), 1.8f);

    D2D1_RECT_F titleR = rtl
        ? D2D1::RectF(W - pad - 140.0f, 8.0f, brandX - 8.0f, 40.0f)
        : D2D1::RectF(brandX + 32.0f, 8.0f, brandX + 160.0f, 40.0f);
    DrawTextStr(m_mainRt, S.appName, m_fmtTitle, titleR, Palette::TextPrimary, false,
                rtl ? DWRITE_TEXT_ALIGNMENT_TRAILING : DWRITE_TEXT_ALIGNMENT_LEADING);

    // Header buttons (mirrored in RTL)
    auto drawHdrBtn = [&](D2D1_RECT_F r, const std::wstring& txt, HitAction act, Color fg, bool activeBg = false) {
        bool hov = isHov(act);
        if (hov || activeBg) {
            Color bg = (act == HitAction::CloseToTray && hov) ? Color(0xF87171, 0.25f)
                       : (activeBg ? Color(0x2EE58C, 0.18f) : Palette::BgCardHover);
            m_mainRt->FillRoundedRectangle(RRect(r.left, r.top, r.right, r.bottom, 6.0f), Brush(m_mainRt, bg));
        }
        DrawTextStr(m_mainRt, txt, m_fmtSmall, r, fg, false, DWRITE_TEXT_ALIGNMENT_CENTER);
        addHit(r, act);
    };

    if (rtl) {
        D2D1_RECT_F rClose = {pad, 11, pad + 26, 37};
        D2D1_RECT_F rMin   = {pad + 30, 11, pad + 56, 37};
        D2D1_RECT_F rWid   = {pad + 62, 11, pad + 106, 37};
        D2D1_RECT_F rLang  = {pad + 112, 11, pad + 164, 37};
        drawHdrBtn(rClose, L"✕", HitAction::CloseToTray, isHov(HitAction::CloseToTray) ? Palette::Red : Palette::TextSecondary);
        drawHdrBtn(rMin,   L"—", HitAction::MinimizeWindow, Palette::TextSecondary);
        drawHdrBtn(rWid,   L"ویجت", HitAction::ToggleWidget, cfg.showWidget ? Palette::Green : Palette::TextSecondary, cfg.showWidget);
        drawHdrBtn(rLang,  L"فا | EN", HitAction::ToggleLang, Palette::TextPrimary);
    } else {
        D2D1_RECT_F rClose = {W - pad - 26, 11, W - pad, 37};
        D2D1_RECT_F rMin   = {W - pad - 56, 11, W - pad - 30, 37};
        D2D1_RECT_F rWid   = {W - pad - 114, 11, W - pad - 62, 37};
        D2D1_RECT_F rLang  = {W - pad - 172, 11, W - pad - 120, 37};
        drawHdrBtn(rClose, L"✕", HitAction::CloseToTray, isHov(HitAction::CloseToTray) ? Palette::Red : Palette::TextSecondary);
        drawHdrBtn(rMin,   L"—", HitAction::MinimizeWindow, Palette::TextSecondary);
        drawHdrBtn(rWid,   L"Widget", HitAction::ToggleWidget, cfg.showWidget ? Palette::Green : Palette::TextSecondary, cfg.showWidget);
        drawHdrBtn(rLang,  L"FA | EN", HitAction::ToggleLang, Palette::TextPrimary);
    }

    // ========================================================
    // 2. Hero Card (Windscribe Status + Power Ring + Live Speed + Sparkline)
    // ========================================================
    const float heroTop = hdrH + 12.0f;
    const float heroH = 158.0f;
    D2D1_RECT_F heroR = D2D1::RectF(pad, heroTop, W - pad, heroTop + heroH);
    m_mainRt->FillRoundedRectangle(RRect(heroR.left, heroR.top, heroR.right, heroR.bottom, 12.0f),
                                   Brush(m_mainRt, Palette::BgCard));
    m_mainRt->DrawRoundedRectangle(RRect(heroR.left, heroR.top, heroR.right, heroR.bottom, 12.0f),
                                   Brush(m_mainRt, cfg.monitoring ? Palette::BorderActive : Palette::Border), 1.0f);

    // Status pill & Adapter info
    std::wstring statusTxt = cfg.monitoring
        ? (std::wstring(L"● ") + S.statusMonitoring)
        : (std::wstring(L"● ") + S.statusPaused);
    Color statusCol = cfg.monitoring ? Palette::Green : Palette::Amber;

    std::wstring adapterStr = snap.hasInternet
        ? (snap.localIp.empty() ? snap.adapterName : (snap.localIp + L" • " + snap.adapterName))
        : S.disconnected;

    if (rtl) {
        DrawTextStr(m_mainRt, statusTxt, m_fmtSmall,
                    D2D1::RectF(heroR.right - 130, heroR.top + 10, heroR.right - 12, heroR.top + 28),
                    statusCol, true, DWRITE_TEXT_ALIGNMENT_LEADING);
        DrawTextStr(m_mainRt, adapterStr, m_fmtTiny,
                    D2D1::RectF(heroR.left + 12, heroR.top + 10, heroR.right - 134, heroR.top + 28),
                    Palette::TextSecondary, false, DWRITE_TEXT_ALIGNMENT_LEADING);
    } else {
        DrawTextStr(m_mainRt, statusTxt, m_fmtSmall,
                    D2D1::RectF(heroR.left + 12, heroR.top + 10, heroR.left + 130, heroR.top + 28),
                    statusCol, false, DWRITE_TEXT_ALIGNMENT_LEADING);
        DrawTextStr(m_mainRt, adapterStr, m_fmtTiny,
                    D2D1::RectF(heroR.left + 134, heroR.top + 10, heroR.right - 12, heroR.top + 28),
                    Palette::TextSecondary, false, DWRITE_TEXT_ALIGNMENT_TRAILING);
    }

    // Windscribe Power/Monitor Ring Button
    float ringR = 26.0f;
    float ringCx = rtl ? (heroR.left + 16 + ringR) : (heroR.right - 16 - ringR);
    float ringCy = heroR.top + 64.0f;
    D2D1_RECT_F ringHit = D2D1::RectF(ringCx - ringR - 4, ringCy - ringR - 4, ringCx + ringR + 4, ringCy + ringR + 4);
    addHit(ringHit, HitAction::ToggleMonitor);

    if (cfg.monitoring) {
        m_mainRt->FillEllipse(D2D1::Ellipse(D2D1::Point2F(ringCx, ringCy), ringR + 4, ringR + 4),
                              Brush(m_mainRt, Color(0x2EE58C, isHov(HitAction::ToggleMonitor) ? 0.24f : 0.14f)));
    } else if (isHov(HitAction::ToggleMonitor)) {
        m_mainRt->FillEllipse(D2D1::Ellipse(D2D1::Point2F(ringCx, ringCy), ringR + 4, ringR + 4),
                              Brush(m_mainRt, Color(0x8A9BB8, 0.15f)));
    }
    m_mainRt->FillEllipse(D2D1::Ellipse(D2D1::Point2F(ringCx, ringCy), ringR, ringR),
                          Brush(m_mainRt, Palette::BgHeader));
    m_mainRt->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(ringCx, ringCy), ringR, ringR),
                          Brush(m_mainRt, cfg.monitoring ? Palette::Green : Palette::TextMuted), 2.5f);
    // Power glyph inside ring
    m_mainRt->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(ringCx, ringCy + 1), 9.0f, 9.0f),
                          Brush(m_mainRt, cfg.monitoring ? Palette::Green : Palette::TextSecondary), 2.2f);
    m_mainRt->FillRectangle(D2D1::RectF(ringCx - 3.5f, ringCy - 11.0f, ringCx + 3.5f, ringCy - 2.0f),
                            Brush(m_mainRt, Palette::BgHeader));
    m_mainRt->DrawLine(D2D1::Point2F(ringCx, ringCy - 11.0f), D2D1::Point2F(ringCx, ringCy - 1.0f),
                       Brush(m_mainRt, cfg.monitoring ? Palette::Green : Palette::TextSecondary), 2.4f);

    // Big Download & Upload speed readouts
    std::wstring dlTxt = L"↓ " + FormatSpeed(snap.rxSpeed, cfg.speedInBits);
    std::wstring ulTxt = L"↑ " + FormatSpeed(snap.txSpeed, cfg.speedInBits);
    if (rtl) {
        DrawTextStr(m_mainRt, S.download, m_fmtTiny,
                    D2D1::RectF(ringCx + ringR + 14, heroR.top + 34, heroR.right - 14, heroR.top + 48),
                    Palette::TextSecondary, true, DWRITE_TEXT_ALIGNMENT_LEADING);
        DrawTextStr(m_mainRt, dlTxt, m_fmtHeroSpeed,
                    D2D1::RectF(ringCx + ringR + 14, heroR.top + 46, heroR.right - 14, heroR.top + 76),
                    Palette::Green, false, DWRITE_TEXT_ALIGNMENT_TRAILING);
        DrawTextStr(m_mainRt, ulTxt, m_fmtSubSpeed,
                    D2D1::RectF(ringCx + ringR + 14, heroR.top + 76, heroR.right - 14, heroR.top + 96),
                    Palette::Blue, false, DWRITE_TEXT_ALIGNMENT_TRAILING);
    } else {
        DrawTextStr(m_mainRt, S.download, m_fmtTiny,
                    D2D1::RectF(heroR.left + 14, heroR.top + 34, ringCx - ringR - 14, heroR.top + 48),
                    Palette::TextSecondary, false, DWRITE_TEXT_ALIGNMENT_LEADING);
        DrawTextStr(m_mainRt, dlTxt, m_fmtHeroSpeed,
                    D2D1::RectF(heroR.left + 14, heroR.top + 46, ringCx - ringR - 14, heroR.top + 76),
                    Palette::Green, false, DWRITE_TEXT_ALIGNMENT_LEADING);
        DrawTextStr(m_mainRt, ulTxt, m_fmtSubSpeed,
                    D2D1::RectF(heroR.left + 14, heroR.top + 76, ringCx - ringR - 14, heroR.top + 96),
                    Palette::Blue, false, DWRITE_TEXT_ALIGNMENT_LEADING);
    }

    // 60-second sparkline inside bottom of hero card
    D2D1_RECT_F sparkR = D2D1::RectF(heroR.left + 12, heroR.top + 104, heroR.right - 12, heroR.bottom - 10);
    m_mainRt->FillRoundedRectangle(RRect(sparkR.left, sparkR.top, sparkR.right, sparkR.bottom, 6.0f),
                                   Brush(m_mainRt, Palette::BgHeader));
    DrawSparkline(m_mainRt, D2D1::RectF(sparkR.left + 4, sparkR.top + 4, sparkR.right - 4, sparkR.bottom - 3),
                  snap.rxHistory, snap.txHistory, 60);

    // ========================================================
    // 3. Summary Pills Row (Session / Today / Month)
    // ========================================================
    const float sumTop = heroR.bottom + 10.0f;
    const float sumH = 58.0f;
    const float gap = 8.0f;
    const float pillW = (W - 2 * pad - 2 * gap) / 3.0f;

    struct SumCard { const wchar_t* label; uint64_t rx; uint64_t tx; };
    SumCard cards[3] = {
        {S.session, snap.sessionRx, snap.sessionTx},
        {S.today, snap.todayRx, snap.todayTx},
        {S.thisMonth, snap.monthRx, snap.monthTx}
    };
    for (int i = 0; i < 3; ++i) {
        int idx = rtl ? (2 - i) : i;
        float x = pad + i * (pillW + gap);
        D2D1_RECT_F cr = D2D1::RectF(x, sumTop, x + pillW, sumTop + sumH);
        m_mainRt->FillRoundedRectangle(RRect(cr.left, cr.top, cr.right, cr.bottom, 9.0f),
                                       Brush(m_mainRt, Palette::BgCard));
        m_mainRt->DrawRoundedRectangle(RRect(cr.left, cr.top, cr.right, cr.bottom, 9.0f),
                                       Brush(m_mainRt, Palette::Border), 1.0f);
        DrawTextStr(m_mainRt, cards[idx].label, m_fmtTiny,
                    D2D1::RectF(cr.left + 6, cr.top + 5, cr.right - 6, cr.top + 19),
                    Palette::TextSecondary, rtl, DWRITE_TEXT_ALIGNMENT_CENTER);
        DrawTextStr(m_mainRt, FormatBytes(cards[idx].rx + cards[idx].tx, cfg.lang), m_fmtBodyBold,
                    D2D1::RectF(cr.left + 4, cr.top + 19, cr.right - 4, cr.top + 39),
                    Palette::TextPrimary, false, DWRITE_TEXT_ALIGNMENT_CENTER);
        std::wstring split = L"↓" + FormatBytes(cards[idx].rx, cfg.lang) + L"  ↑" + FormatBytes(cards[idx].tx, cfg.lang);
        DrawTextStr(m_mainRt, split, m_fmtTiny,
                    D2D1::RectF(cr.left + 2, cr.top + 39, cr.right - 2, cr.bottom - 3),
                    Palette::TextMuted, false, DWRITE_TEXT_ALIGNMENT_CENTER);
    }

    // ========================================================
    // 4. Tab Bar (Apps | History | Settings)
    // ========================================================
    const float tabTop = sumTop + sumH + 10.0f;
    const float tabH = 34.0f;
    const float tabW = (W - 2 * pad) / 3.0f;
    m_mainRt->DrawLine(D2D1::Point2F(pad, tabTop + tabH), D2D1::Point2F(W - pad, tabTop + tabH),
                       Brush(m_mainRt, Palette::Divider), 1.0f);

    struct TabDef { Tab id; const wchar_t* label; };
    TabDef tabs[3] = {{Tab::Apps, S.tabApps}, {Tab::History, S.tabHistory}, {Tab::Settings, S.tabSettings}};
    for (int i = 0; i < 3; ++i) {
        int slot = rtl ? (2 - i) : i;
        float x = pad + slot * tabW;
        D2D1_RECT_F tr = D2D1::RectF(x, tabTop, x + tabW, tabTop + tabH);
        bool active = (activeTab == tabs[i].id);
        bool hov = isHov(HitAction::SelectTab, static_cast<int>(tabs[i].id));
        if (hov && !active) {
            m_mainRt->FillRoundedRectangle(RRect(tr.left + 2, tr.top + 2, tr.right - 2, tr.bottom - 3, 6.0f),
                                           Brush(m_mainRt, Palette::BgCard));
        }
        DrawTextStr(m_mainRt, tabs[i].label, active ? m_fmtBodyBold : m_fmtBody, tr,
                    active ? Palette::Green : Palette::TextSecondary, rtl, DWRITE_TEXT_ALIGNMENT_CENTER);
        if (active) {
            m_mainRt->FillRoundedRectangle(RRect(tr.left + 10, tr.bottom - 2.5f, tr.right - 10, tr.bottom, 1.5f),
                                           Brush(m_mainRt, Palette::Green));
        }
        addHit(tr, HitAction::SelectTab, static_cast<int>(tabs[i].id));
    }

    // ========================================================
    // 5. Tab Content Area (Scrollable)
    // ========================================================
    float contentTop = tabTop + tabH + 8.0f;
    const float contentBottom = H - 12.0f;
    outMaxScroll = 0.0f;

    if (activeTab == Tab::Apps) {
        // Admin banner if ETW not active
        if (!snap.etwActive) {
            D2D1_RECT_F banR = D2D1::RectF(pad, contentTop, W - pad, contentTop + 38.0f);
            m_mainRt->FillRoundedRectangle(RRect(banR.left, banR.top, banR.right, banR.bottom, 8.0f),
                                           Brush(m_mainRt, Color(0xFBBF24, 0.12f)));
            m_mainRt->DrawRoundedRectangle(RRect(banR.left, banR.top, banR.right, banR.bottom, 8.0f),
                                           Brush(m_mainRt, Color(0xFBBF24, 0.45f)), 1.0f);
            D2D1_RECT_F btnR = rtl
                ? D2D1::RectF(banR.left + 6, banR.top + 6, banR.left + 98, banR.bottom - 6)
                : D2D1::RectF(banR.right - 98, banR.top + 6, banR.right - 6, banR.bottom - 6);
            m_mainRt->FillRoundedRectangle(RRect(btnR.left, btnR.top, btnR.right, btnR.bottom, 6.0f),
                                           Brush(m_mainRt, isHov(HitAction::EnableAdmin) ? Palette::Green : Palette::Amber));
            DrawTextStr(m_mainRt, S.adminBannerBtn, m_fmtSmall, btnR, Palette::BgHeader, rtl, DWRITE_TEXT_ALIGNMENT_CENTER);
            addHit(btnR, HitAction::EnableAdmin);

            D2D1_RECT_F msgR = rtl
                ? D2D1::RectF(btnR.right + 8, banR.top + 2, banR.right - 8, banR.bottom - 2)
                : D2D1::RectF(banR.left + 8, banR.top + 2, btnR.left - 8, banR.bottom - 2);
            DrawTextStr(m_mainRt, S.adminBannerTitle, m_fmtTiny, msgR, Palette::Amber, rtl,
                        DWRITE_TEXT_ALIGNMENT_LEADING, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, true);
            contentTop += 44.0f;
        }

        // Filter chips row
        const float chipH = 26.0f;
        struct FilterDef { AppFilter id; const wchar_t* label; };
        FilterDef filters[3] = {
            {AppFilter::All, S.filterAll},
            {AppFilter::Active, S.filterActive},
            {AppFilter::Services, S.filterServices}
        };
        float cx = rtl ? (W - pad) : pad;
        for (int i = 0; i < 3; ++i) {
            float cw = 72.0f;
            D2D1_RECT_F fr = rtl
                ? D2D1::RectF(cx - cw, contentTop, cx, contentTop + chipH)
                : D2D1::RectF(cx, contentTop, cx + cw, contentTop + chipH);
            bool sel = (filter == filters[i].id);
            bool hov = isHov(HitAction::SelectFilter, static_cast<int>(filters[i].id));
            m_mainRt->FillRoundedRectangle(RRect(fr.left, fr.top, fr.right, fr.bottom, 13.0f),
                                           Brush(m_mainRt, sel ? Color(0x2EE58C, 0.20f)
                                                               : (hov ? Palette::BgCardHover : Palette::BgCard)));
            m_mainRt->DrawRoundedRectangle(RRect(fr.left, fr.top, fr.right, fr.bottom, 13.0f),
                                           Brush(m_mainRt, sel ? Palette::Green : Palette::Border), 1.0f);
            DrawTextStr(m_mainRt, filters[i].label, m_fmtSmall, fr,
                        sel ? Palette::Green : Palette::TextSecondary, rtl, DWRITE_TEXT_ALIGNMENT_CENTER);
            addHit(fr, HitAction::SelectFilter, static_cast<int>(filters[i].id));
            cx += rtl ? -(cw + 6.0f) : (cw + 6.0f);
        }

        // Filtered app list
        std::vector<const ProcessUsage*> filtered;
        uint64_t totalTodayApps = 1;
        for (const auto& a : snap.apps) {
            totalTodayApps += (a.todayRx + a.todayTx);
            if (filter == AppFilter::Active && !a.isActiveNow) continue;
            if (filter == AppFilter::Services && !a.isService) continue;
            filtered.push_back(&a);
        }

        if (snap.etwActive) {
            D2D1_RECT_F badge = rtl
                ? D2D1::RectF(pad, contentTop, cx - 8, contentTop + chipH)
                : D2D1::RectF(cx + 8, contentTop, W - pad, contentTop + chipH);
            DrawTextStr(m_mainRt, std::wstring(L"● ") + S.etwActiveBadge, m_fmtTiny, badge,
                        Palette::Green, rtl, rtl ? DWRITE_TEXT_ALIGNMENT_TRAILING : DWRITE_TEXT_ALIGNMENT_TRAILING);
        }

        float listTop = contentTop + chipH + 8.0f;
        float viewH = std::max(40.0f, contentBottom - listTop);
        const float rowH = 54.0f;
        const float rowGap = 6.0f;
        float totalListH = filtered.empty() ? 0.0f : (filtered.size() * (rowH + rowGap) - rowGap);
        outMaxScroll = std::max(0.0f, totalListH - viewH);
        float scroll = std::clamp(scrollOffset, 0.0f, outMaxScroll);

        m_mainRt->PushAxisAlignedClip(D2D1::RectF(pad, listTop, W - pad, contentBottom), D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
        if (filtered.empty()) {
            DrawTextStr(m_mainRt, S.noAppsYet, m_fmtBody,
                        D2D1::RectF(pad, listTop + 20, W - pad, listTop + 60),
                        Palette::TextSecondary, rtl, DWRITE_TEXT_ALIGNMENT_CENTER);
        } else {
            for (size_t i = 0; i < filtered.size(); ++i) {
                float y = listTop + i * (rowH + rowGap) - scroll;
                if (y + rowH < listTop || y > contentBottom) continue;
                const ProcessUsage& a = *filtered[i];
                D2D1_RECT_F rr = D2D1::RectF(pad, y, W - pad - (outMaxScroll > 0 ? 6.0f : 0.0f), y + rowH);
                bool hov = isHov(HitAction::OpenAppFolder, static_cast<int>(i));

                m_mainRt->FillRoundedRectangle(RRect(rr.left, rr.top, rr.right, rr.bottom, 8.0f),
                                               Brush(m_mainRt, hov ? Palette::BgCardHover : Palette::BgCard));
                m_mainRt->DrawRoundedRectangle(RRect(rr.left, rr.top, rr.right, rr.bottom, 8.0f),
                                               Brush(m_mainRt, a.isActiveNow ? Color(0x2EE58C, 0.30f) : Palette::Border), 1.0f);

                // Avatar badge
                float avSz = 32.0f;
                float avX = rtl ? (rr.right - 10 - avSz) : (rr.left + 10);
                float avY = rr.top + (rowH - avSz) * 0.5f;
                Color avCol = a.isService ? Palette::Amber : (a.isActiveNow ? Palette::Green : Palette::Blue);
                m_mainRt->FillRoundedRectangle(RRect(avX, avY, avX + avSz, avY + avSz, 8.0f),
                                               Brush(m_mainRt, Color(avCol.r, avCol.g, avCol.b, 0.16f)));
                std::wstring letter = L"A";
                if (!a.displayName.empty()) letter = a.displayName.substr(0, 1);
                DrawTextStr(m_mainRt, letter, m_fmtHeading,
                            D2D1::RectF(avX, avY, avX + avSz, avY + avSz),
                            avCol, false, DWRITE_TEXT_ALIGNMENT_CENTER);

                // Speed / Today columns
                std::wstring speedStr;
                if (a.rxSpeed > 0 || a.txSpeed > 0) {
                    speedStr = L"↓ " + FormatSpeed(a.rxSpeed, cfg.speedInBits);
                    if (a.txSpeed > 0) speedStr += L"  ↑ " + FormatSpeed(a.txSpeed, cfg.speedInBits);
                } else if (a.activeConns > 0) {
                    wchar_t cb[32];
                    swprintf_s(cb, L"%d %s", a.activeConns, S.activeConnLabel);
                    speedStr = cb;
                } else {
                    speedStr = L"Idle";
                }
                uint64_t appTot = a.todayRx + a.todayTx;
                std::wstring totStr = (appTot > 0) ? FormatBytes(appTot, cfg.lang) : L"—";

                if (rtl) {
                    D2D1_RECT_F nameR = D2D1::RectF(rr.left + 130, rr.top + 6, avX - 10, rr.top + 27);
                    D2D1_RECT_F subR  = D2D1::RectF(rr.left + 130, rr.top + 26, avX - 10, rr.bottom - 7);
                    D2D1_RECT_F spdR  = D2D1::RectF(rr.left + 10, rr.top + 6, rr.left + 126, rr.top + 27);
                    D2D1_RECT_F totR  = D2D1::RectF(rr.left + 10, rr.top + 26, rr.left + 126, rr.bottom - 7);
                    DrawTextStr(m_mainRt, a.displayName, m_fmtBodyBold, nameR, Palette::TextPrimary, true, DWRITE_TEXT_ALIGNMENT_LEADING);
                    DrawTextStr(m_mainRt, a.subtitle, m_fmtTiny, subR, Palette::TextSecondary, false, DWRITE_TEXT_ALIGNMENT_TRAILING);
                    DrawTextStr(m_mainRt, speedStr, m_fmtSmall, spdR,
                                (a.rxSpeed > 0) ? Palette::Green : (a.activeConns > 0 ? Palette::Blue : Palette::TextMuted),
                                false, DWRITE_TEXT_ALIGNMENT_LEADING);
                    DrawTextStr(m_mainRt, totStr, m_fmtTiny, totR, Palette::TextSecondary, false, DWRITE_TEXT_ALIGNMENT_LEADING);
                } else {
                    D2D1_RECT_F nameR = D2D1::RectF(avX + avSz + 10, rr.top + 6, rr.right - 130, rr.top + 27);
                    D2D1_RECT_F subR  = D2D1::RectF(avX + avSz + 10, rr.top + 26, rr.right - 130, rr.bottom - 7);
                    D2D1_RECT_F spdR  = D2D1::RectF(rr.right - 126, rr.top + 6, rr.right - 10, rr.top + 27);
                    D2D1_RECT_F totR  = D2D1::RectF(rr.right - 126, rr.top + 26, rr.right - 10, rr.bottom - 7);
                    DrawTextStr(m_mainRt, a.displayName, m_fmtBodyBold, nameR, Palette::TextPrimary, false, DWRITE_TEXT_ALIGNMENT_LEADING);
                    DrawTextStr(m_mainRt, a.subtitle, m_fmtTiny, subR, Palette::TextSecondary, false, DWRITE_TEXT_ALIGNMENT_LEADING);
                    DrawTextStr(m_mainRt, speedStr, m_fmtSmall, spdR,
                                (a.rxSpeed > 0) ? Palette::Green : (a.activeConns > 0 ? Palette::Blue : Palette::TextMuted),
                                false, DWRITE_TEXT_ALIGNMENT_TRAILING);
                    DrawTextStr(m_mainRt, totStr, m_fmtTiny, totR, Palette::TextSecondary, false, DWRITE_TEXT_ALIGNMENT_TRAILING);
                }

                // Bottom proportional traffic bar
                float frac = (appTot > 0) ? std::clamp(static_cast<float>(appTot) / static_cast<float>(totalTodayApps), 0.02f, 1.0f) : 0.0f;
                if (frac > 0.0f) {
                    float barW = (rr.right - rr.left - 16.0f) * frac;
                    float bx1 = rtl ? (rr.right - 8.0f - barW) : (rr.left + 8.0f);
                    float bx2 = rtl ? (rr.right - 8.0f) : (rr.left + 8.0f + barW);
                    m_mainRt->FillRoundedRectangle(RRect(bx1, rr.bottom - 3.5f, bx2, rr.bottom - 1.2f, 1.0f),
                                                   Brush(m_mainRt, a.isService ? Palette::Amber : Palette::Green));
                }

                if (!a.exePath.empty()) {
                    D2D1_RECT_F clipped = rr;
                    clipped.top = std::max(rr.top, listTop);
                    clipped.bottom = std::min(rr.bottom, contentBottom);
                    if (clipped.bottom > clipped.top) {
                        addHit(clipped, HitAction::OpenAppFolder, static_cast<int>(i), a.exePath);
                    }
                }
            }
        }
        m_mainRt->PopAxisAlignedClip();

        // Thin scrollbar if needed
        if (outMaxScroll > 0.0f) {
            float barH = std::max(24.0f, viewH * (viewH / (viewH + outMaxScroll)));
            float barY = listTop + (scroll / outMaxScroll) * (viewH - barH);
            m_mainRt->FillRoundedRectangle(RRect(W - pad - 3.5f, barY, W - pad, barY + barH, 1.5f),
                                           Brush(m_mainRt, Palette::Border));
        }
    } else if (activeTab == Tab::History) {
        // Summary + Reset header
        D2D1_RECT_F hCard = D2D1::RectF(pad, contentTop, W - pad, contentTop + 44.0f);
        m_mainRt->FillRoundedRectangle(RRect(hCard.left, hCard.top, hCard.right, hCard.bottom, 8.0f),
                                       Brush(m_mainRt, Palette::BgCard));
        uint64_t grandTot = 0;
        for (const auto& d : snap.daily) grandTot += (d.rxBytes + d.txBytes);

        D2D1_RECT_F rstR = rtl
            ? D2D1::RectF(hCard.left + 8, hCard.top + 8, hCard.left + 104, hCard.bottom - 8)
            : D2D1::RectF(hCard.right - 104, hCard.top + 8, hCard.right - 8, hCard.bottom - 8);
        m_mainRt->FillRoundedRectangle(RRect(rstR.left, rstR.top, rstR.right, rstR.bottom, 6.0f),
                                       Brush(m_mainRt, isHov(HitAction::ResetHistory) ? Color(0xF87171, 0.28f) : Color(0xF87171, 0.14f)));
        DrawTextStr(m_mainRt, S.resetHistory, m_fmtTiny, rstR, Palette::Red, rtl, DWRITE_TEXT_ALIGNMENT_CENTER);
        addHit(rstR, HitAction::ResetHistory);

        D2D1_RECT_F infoR = rtl
            ? D2D1::RectF(rstR.right + 10, hCard.top + 4, hCard.right - 10, hCard.bottom - 4)
            : D2D1::RectF(hCard.left + 10, hCard.top + 4, rstR.left - 10, hCard.bottom - 4);
        DrawTextStr(m_mainRt, std::wstring(S.totalTracked) + L": " + FormatBytes(grandTot, cfg.lang),
                    m_fmtBodyBold, infoR, Palette::TextPrimary, rtl, DWRITE_TEXT_ALIGNMENT_LEADING);

        // 14-day bar chart
        float chartTop = hCard.bottom + 8.0f;
        float chartH = 92.0f;
        D2D1_RECT_F chartR = D2D1::RectF(pad, chartTop, W - pad, chartTop + chartH);
        m_mainRt->FillRoundedRectangle(RRect(chartR.left, chartR.top, chartR.right, chartR.bottom, 8.0f),
                                       Brush(m_mainRt, Palette::BgCard));

        int bars = std::min<int>(14, static_cast<int>(snap.daily.size()));
        uint64_t maxDay = 1024 * 1024;
        for (int i = 0; i < bars; ++i) {
            uint64_t t = snap.daily[i].rxBytes + snap.daily[i].txBytes;
            if (t > maxDay) maxDay = t;
        }
        if (bars > 0) {
            float innerW = (chartR.right - chartR.left) - 24.0f;
            float slotW = innerW / 14.0f;
            float bw = std::max(6.0f, slotW * 0.55f);
            for (int i = 0; i < bars; ++i) {
                const auto& d = snap.daily[bars - 1 - i];
                float bx = chartR.left + 12.0f + i * slotW + (slotW - bw) * 0.5f;
                float totH = (static_cast<float>(d.rxBytes + d.txBytes) / maxDay) * (chartH - 28.0f);
                totH = std::max(totH, 3.0f);
                float by = chartR.bottom - 18.0f;
                m_mainRt->FillRoundedRectangle(RRect(bx, by - totH, bx + bw, by, 3.0f),
                                               Brush(m_mainRt, (bars - 1 - i == 0) ? Palette::Green : Palette::Blue));
                std::wstring dayNum = (d.date.size() >= 10) ? d.date.substr(8, 2) : d.date;
                DrawTextStr(m_mainRt, dayNum, m_fmtTiny,
                            D2D1::RectF(bx - 4, by + 1, bx + bw + 4, chartR.bottom - 2),
                            Palette::TextMuted, false, DWRITE_TEXT_ALIGNMENT_CENTER);
            }
        }

        // Daily breakdown list
        float listTop = chartR.bottom + 8.0f;
        float viewH = std::max(40.0f, contentBottom - listTop);
        const float rowH = 38.0f;
        const float rowGap = 5.0f;
        float totalH = snap.daily.empty() ? 0.0f : (snap.daily.size() * (rowH + rowGap) - rowGap);
        outMaxScroll = std::max(0.0f, totalH - viewH);
        float scroll = std::clamp(scrollOffset, 0.0f, outMaxScroll);

        m_mainRt->PushAxisAlignedClip(D2D1::RectF(pad, listTop, W - pad, contentBottom), D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
        for (size_t i = 0; i < snap.daily.size(); ++i) {
            float y = listTop + i * (rowH + rowGap) - scroll;
            if (y + rowH < listTop || y > contentBottom) continue;
            const auto& d = snap.daily[i];
            D2D1_RECT_F rr = D2D1::RectF(pad, y, W - pad, y + rowH);
            m_mainRt->FillRoundedRectangle(RRect(rr.left, rr.top, rr.right, rr.bottom, 7.0f),
                                           Brush(m_mainRt, Palette::BgCard));
            std::wstring dlul = L"↓ " + FormatBytes(d.rxBytes, cfg.lang) + L"   ↑ " + FormatBytes(d.txBytes, cfg.lang);
            std::wstring tot = FormatBytes(d.rxBytes + d.txBytes, cfg.lang);
            if (rtl) {
                DrawTextStr(m_mainRt, d.date, m_fmtBodyBold, D2D1::RectF(rr.right - 98, rr.top, rr.right - 10, rr.bottom),
                            Palette::TextPrimary, false, DWRITE_TEXT_ALIGNMENT_TRAILING);
                DrawTextStr(m_mainRt, dlul, m_fmtSmall, D2D1::RectF(rr.left + 84, rr.top, rr.right - 102, rr.bottom),
                            Palette::TextSecondary, false, DWRITE_TEXT_ALIGNMENT_CENTER);
                DrawTextStr(m_mainRt, tot, m_fmtBodyBold, D2D1::RectF(rr.left + 10, rr.top, rr.left + 82, rr.bottom),
                            Palette::Green, false, DWRITE_TEXT_ALIGNMENT_LEADING);
            } else {
                DrawTextStr(m_mainRt, d.date, m_fmtBodyBold, D2D1::RectF(rr.left + 10, rr.top, rr.left + 98, rr.bottom),
                            Palette::TextPrimary, false, DWRITE_TEXT_ALIGNMENT_LEADING);
                DrawTextStr(m_mainRt, dlul, m_fmtSmall, D2D1::RectF(rr.left + 102, rr.top, rr.right - 84, rr.bottom),
                            Palette::TextSecondary, false, DWRITE_TEXT_ALIGNMENT_CENTER);
                DrawTextStr(m_mainRt, tot, m_fmtBodyBold, D2D1::RectF(rr.right - 82, rr.top, rr.right - 10, rr.bottom),
                            Palette::Green, false, DWRITE_TEXT_ALIGNMENT_TRAILING);
            }
        }
        m_mainRt->PopAxisAlignedClip();
    } else {
        // Tab::Settings
        struct SettingRow {
            const wchar_t* title;
            const wchar_t* desc;
            HitAction action;
            bool isToggle;
            bool state;
            const wchar_t* btnText;
        };
        SettingRow rows[7] = {
            {S.setAutostart, S.setAutostartDesc, HitAction::ToggleAutoStart, true, cfg.autoStart, nullptr},
            {S.setWidget,    S.setWidgetDesc,    HitAction::ToggleWidget,    true, cfg.showWidget, nullptr},
            {S.setTopMost,   S.setTopMostDesc,   HitAction::ToggleTopMost,   true, cfg.widgetTopMost, nullptr},
            {S.setUnitBits,  S.setUnitBitsDesc,  HitAction::ToggleBitsUnit,  true, cfg.speedInBits, nullptr},
            {S.setLang,      S.setLangDesc,      HitAction::ToggleLang,      false, false, (cfg.lang == Lang::FA ? L"فارسی" : L"English")},
            {S.setAdminTask, S.setAdminTaskDesc, HitAction::InstallAdminTask,false, adminTaskActive, adminTaskActive ? L"✓" : S.adminBannerBtn},
            {S.openDataFolder, L"Desktop\\netviwe\\data", HitAction::OpenDataDir, false, false, S.openFolder}
        };
        const float rowH = 42.0f;
        const float rowGap = 5.0f;
        float viewH = contentBottom - contentTop;
        float totalH = 7 * (rowH + rowGap) - rowGap;
        outMaxScroll = std::max(0.0f, totalH - viewH);
        float scroll = std::clamp(scrollOffset, 0.0f, outMaxScroll);

        m_mainRt->PushAxisAlignedClip(D2D1::RectF(pad, contentTop, W - pad, contentBottom), D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
        for (int i = 0; i < 7; ++i) {
            float y = contentTop + i * (rowH + rowGap) - scroll;
            if (y + rowH < contentTop || y > contentBottom) continue;
            D2D1_RECT_F rr = D2D1::RectF(pad, y, W - pad, y + rowH);
            bool hov = isHov(rows[i].action);
            m_mainRt->FillRoundedRectangle(RRect(rr.left, rr.top, rr.right, rr.bottom, 8.0f),
                                           Brush(m_mainRt, hov ? Palette::BgCardHover : Palette::BgCard));

            D2D1_RECT_F ctrlR = rtl
                ? D2D1::RectF(rr.left + 10, rr.top + 10, rr.left + (rows[i].isToggle ? 50.0f : 96.0f), rr.bottom - 10)
                : D2D1::RectF(rr.right - (rows[i].isToggle ? 50.0f : 96.0f), rr.top + 10, rr.right - 10, rr.bottom - 10);

            if (rows[i].isToggle) {
                DrawToggleSwitch(m_mainRt, ctrlR, rows[i].state, hov);
            } else {
                Color bg = (rows[i].action == HitAction::InstallAdminTask && rows[i].state)
                           ? Color(0x2EE58C, 0.22f) : Palette::BgElevated;
                m_mainRt->FillRoundedRectangle(RRect(ctrlR.left, ctrlR.top, ctrlR.right, ctrlR.bottom, 6.0f),
                                               Brush(m_mainRt, bg));
                DrawTextStr(m_mainRt, rows[i].btnText ? rows[i].btnText : L"", m_fmtSmall, ctrlR,
                            (rows[i].state ? Palette::Green : Palette::TextPrimary), rtl, DWRITE_TEXT_ALIGNMENT_CENTER);
            }

            D2D1_RECT_F tR = rtl
                ? D2D1::RectF(ctrlR.right + 10, rr.top + 3, rr.right - 12, rr.top + 22)
                : D2D1::RectF(rr.left + 12, rr.top + 3, ctrlR.left - 10, rr.top + 22);
            D2D1_RECT_F dR = rtl
                ? D2D1::RectF(ctrlR.right + 10, rr.top + 21, rr.right - 12, rr.bottom - 3)
                : D2D1::RectF(rr.left + 12, rr.top + 21, ctrlR.left - 10, rr.bottom - 3);
            DrawTextStr(m_mainRt, rows[i].title, m_fmtBodyBold, tR, Palette::TextPrimary, rtl, DWRITE_TEXT_ALIGNMENT_LEADING);
            DrawTextStr(m_mainRt, rows[i].desc, m_fmtTiny, dR, Palette::TextSecondary,
                        (i == 6 ? false : rtl), (i == 6 && rtl) ? DWRITE_TEXT_ALIGNMENT_TRAILING : DWRITE_TEXT_ALIGNMENT_LEADING);

            D2D1_RECT_F clipped = rr;
            clipped.top = std::max(rr.top, contentTop);
            clipped.bottom = std::min(rr.bottom, contentBottom);
            if (clipped.bottom > clipped.top) addHit(clipped, rows[i].action);
        }
        m_mainRt->PopAxisAlignedClip();
    }

    HRESULT hr = m_mainRt->EndDraw();
    if (hr == D2DERR_RECREATE_TARGET) {
        DiscardMainTarget();
    }
}

void UiRenderer::RenderWidget(HWND hwnd,
                              const TrafficSnapshot& snap,
                              const AppConfig& cfg,
                              bool hovered) {
    if (!EnsureWidgetTarget(hwnd)) return;
    m_widgetHits.clear();
    const bool rtl = (cfg.lang == Lang::FA);
    const Strings& S = GetStrings(cfg.lang);
    D2D1_SIZE_F sz = m_widgetRt->GetSize();
    const float W = sz.width;
    const float H = sz.height;

    m_widgetRt->BeginDraw();
    m_widgetRt->Clear(ToD2D(Palette::BgMain));

    // Rounded Windscribe capsule border + left accent bar
    m_widgetRt->FillRoundedRectangle(RRect(1, 1, W - 1, H - 1, 12.0f), Brush(m_widgetRt, Palette::BgHeader));
    m_widgetRt->DrawRoundedRectangle(RRect(1, 1, W - 1, H - 1, 12.0f),
                                     Brush(m_widgetRt, hovered ? Palette::Green : Palette::BorderActive), 1.4f);

    // Accent strip
    float stripX = rtl ? (W - 6.0f) : 2.0f;
    m_widgetRt->FillRoundedRectangle(RRect(stripX, 10.0f, stripX + 4.0f, H - 10.0f, 2.0f),
                                     Brush(m_widgetRt, cfg.monitoring ? Palette::Green : Palette::Amber));

    // Top row: Download & Upload speeds
    std::wstring dl = L"↓ " + FormatSpeed(snap.rxSpeed, cfg.speedInBits);
    std::wstring ul = L"↑ " + FormatSpeed(snap.txSpeed, cfg.speedInBits);
    DrawTextStr(m_widgetRt, dl, m_fmtWidgetBig, D2D1::RectF(12, 8, 134, 30),
                Palette::Green, false, DWRITE_TEXT_ALIGNMENT_LEADING);
    DrawTextStr(m_widgetRt, ul, m_fmtSmall, D2D1::RectF(132, 9, W - 34, 29),
                Palette::Blue, false, DWRITE_TEXT_ALIGNMENT_TRAILING);

    // Open-main button in corner
    D2D1_RECT_F openBtn = D2D1::RectF(W - 30, 8, W - 10, 28);
    if (hovered) {
        m_widgetRt->FillRoundedRectangle(RRect(openBtn.left, openBtn.top, openBtn.right, openBtn.bottom, 5.0f),
                                         Brush(m_widgetRt, Palette::BgCardHover));
    }
    DrawTextStr(m_widgetRt, L"⤢", m_fmtSmall, openBtn, Palette::TextSecondary, false, DWRITE_TEXT_ALIGNMENT_CENTER);
    m_widgetHits.push_back({openBtn, HitAction::WidgetOpenMain, 0, L""});

    // Bottom row: Top consumer right now + Today total + mini sparkline
    std::wstring bottomInfo;
    if (!snap.apps.empty() && (snap.apps[0].rxSpeed > 0 || snap.apps[0].txSpeed > 0)) {
        bottomInfo = snap.apps[0].displayName + L" • " +
                     FormatSpeed(snap.apps[0].rxSpeed + snap.apps[0].txSpeed, cfg.speedInBits);
    } else if (!snap.apps.empty() && snap.apps[0].activeConns > 0) {
        bottomInfo = snap.apps[0].displayName + L" • " + FormatBytes(snap.todayRx + snap.todayTx, cfg.lang);
    } else {
        bottomInfo = std::wstring(S.today) + L": " + FormatBytes(snap.todayRx + snap.todayTx, cfg.lang);
    }

    DrawTextStr(m_widgetRt, bottomInfo, m_fmtTiny, D2D1::RectF(12, 36, W - 76, H - 8),
                Palette::TextSecondary, rtl, rtl ? DWRITE_TEXT_ALIGNMENT_TRAILING : DWRITE_TEXT_ALIGNMENT_LEADING);

    // Mini sparkline bottom-right
    DrawSparkline(m_widgetRt, D2D1::RectF(W - 72, 36, W - 12, H - 8), snap.rxHistory, snap.txHistory, 24);

    HRESULT hr = m_widgetRt->EndDraw();
    if (hr == D2DERR_RECREATE_TARGET) {
        DiscardWidgetTarget();
    }
}

} // namespace nv
