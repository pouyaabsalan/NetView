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
    auto makeFmt = [&](float size, DWRITE_FONT_WEIGHT weight, IDWriteTextFormat** out,
                       DWRITE_WORD_WRAPPING wrap = DWRITE_WORD_WRAPPING_NO_WRAP) -> bool {
        HRESULT hr = m_dwriteFactory->CreateTextFormat(
            m_fontFamily.c_str(), nullptr, weight, DWRITE_FONT_STYLE_NORMAL,
            DWRITE_FONT_STRETCH_NORMAL, size, L"", out);
        if (SUCCEEDED(hr) && *out) {
            (*out)->SetWordWrapping(wrap);
            if (wrap == DWRITE_WORD_WRAPPING_NO_WRAP) {
                DWRITE_TRIMMING trim{DWRITE_TRIMMING_GRANULARITY_CHARACTER, 0, 0};
                IDWriteInlineObject* ellipsis = nullptr;
                if (SUCCEEDED(m_dwriteFactory->CreateEllipsisTrimmingSign(*out, &ellipsis)) && ellipsis) {
                    (*out)->SetTrimming(&trim, ellipsis);
                    ellipsis->Release();
                }
            }
            return true;
        }
        return false;
    };

    bool ok = true;
    ok &= makeFmt(15.5f, DWRITE_FONT_WEIGHT_BOLD, &m_fmtTitle);
    ok &= makeFmt(23.0f, DWRITE_FONT_WEIGHT_BOLD, &m_fmtHeroSpeed);
    ok &= makeFmt(14.0f, DWRITE_FONT_WEIGHT_SEMI_BOLD, &m_fmtSubSpeed);
    ok &= makeFmt(13.5f, DWRITE_FONT_WEIGHT_SEMI_BOLD, &m_fmtHeading);
    ok &= makeFmt(12.0f, DWRITE_FONT_WEIGHT_REGULAR, &m_fmtBody);
    ok &= makeFmt(12.0f, DWRITE_FONT_WEIGHT_SEMI_BOLD, &m_fmtBodyBold);
    ok &= makeFmt(10.5f, DWRITE_FONT_WEIGHT_REGULAR, &m_fmtSmall);
    ok &= makeFmt(9.5f,  DWRITE_FONT_WEIGHT_MEDIUM, &m_fmtTiny);
    ok &= makeFmt(13.0f, DWRITE_FONT_WEIGHT_BOLD, &m_fmtWidgetBig);
    return ok;
}

void UiRenderer::Shutdown() {
    DiscardMainTarget();
    DiscardWidgetTarget();
    DiscardTaskbarTarget();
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
    if (FAILED(m_d2dFactory->CreateHwndRenderTarget(D2D1::RenderTargetProperties(),
                                                    D2D1::HwndRenderTargetProperties(hwnd, sz), &m_mainRt))) {
        return false;
    }
    m_mainRt->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_CLEARTYPE);
    m_mainRt->CreateSolidColorBrush(ToD2D(Palette::White), &m_scratchBrush);
    return true;
}

void UiRenderer::ResizeMain(UINT width, UINT height) {
    if (m_mainRt) m_mainRt->Resize(D2D1::SizeU(std::max(1U, width), std::max(1U, height)));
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
    if (FAILED(m_d2dFactory->CreateHwndRenderTarget(D2D1::RenderTargetProperties(),
                                                    D2D1::HwndRenderTargetProperties(hwnd, sz), &m_widgetRt))) {
        return false;
    }
    m_widgetRt->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_CLEARTYPE);
    m_widgetRt->CreateSolidColorBrush(ToD2D(Palette::White), &m_widgetBrush);
    return true;
}

void UiRenderer::ResizeWidget(UINT width, UINT height) {
    if (m_widgetRt) m_widgetRt->Resize(D2D1::SizeU(std::max(1U, width), std::max(1U, height)));
}

void UiRenderer::DiscardWidgetTarget() {
    SafeRelease(m_widgetBrush);
    SafeRelease(m_widgetRt);
}

bool UiRenderer::EnsureTaskbarTarget(HWND hwnd) {
    if (m_taskbarRt) return true;
    RECT rc{};
    GetClientRect(hwnd, &rc);
    D2D1_SIZE_U sz = D2D1::SizeU(std::max(1L, rc.right - rc.left), std::max(1L, rc.bottom - rc.top));
    if (FAILED(m_d2dFactory->CreateHwndRenderTarget(D2D1::RenderTargetProperties(),
                                                    D2D1::HwndRenderTargetProperties(hwnd, sz), &m_taskbarRt))) {
        return false;
    }
    m_taskbarRt->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_CLEARTYPE);
    m_taskbarRt->CreateSolidColorBrush(ToD2D(Palette::White), &m_taskbarBrush);
    return true;
}

void UiRenderer::ResizeTaskbar(UINT width, UINT height) {
    if (m_taskbarRt) m_taskbarRt->Resize(D2D1::SizeU(std::max(1U, width), std::max(1U, height)));
}

void UiRenderer::DiscardTaskbarTarget() {
    SafeRelease(m_taskbarBrush);
    SafeRelease(m_taskbarRt);
}

ID2D1SolidColorBrush* UiRenderer::Brush(ID2D1HwndRenderTarget* rt, Color c) {
    ID2D1SolidColorBrush* b = m_scratchBrush;
    if (rt == m_widgetRt) b = m_widgetBrush;
    else if (rt == m_taskbarRt) b = m_taskbarBrush;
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

void UiRenderer::DrawTextWithHalo(ID2D1HwndRenderTarget* rt,
                                  const std::wstring& text,
                                  IDWriteTextFormat* fmt,
                                  D2D1_RECT_F rect,
                                  LimitState limitState,
                                  bool rtl,
                                  DWRITE_TEXT_ALIGNMENT align,
                                  bool drawUnderlineHalo) {
    if (!m_dwriteFactory || !fmt || text.empty()) return;
    float w = std::max(1.0f, rect.right - rect.left);
    float h = std::max(1.0f, rect.bottom - rect.top);
    IDWriteTextLayout* layout = nullptr;
    if (FAILED(m_dwriteFactory->CreateTextLayout(text.c_str(), static_cast<UINT32>(text.size()),
                                                 fmt, w, h, &layout)) || !layout) {
        return;
    }
    layout->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
    layout->SetReadingDirection(rtl ? DWRITE_READING_DIRECTION_RIGHT_TO_LEFT : DWRITE_READING_DIRECTION_LEFT_TO_RIGHT);
    layout->SetTextAlignment(align);
    layout->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);

    if (limitState != LimitState::None) {
        uint32_t hex = (limitState == LimitState::Reached) ? 0xEF4444 : 0x2EE58C;
        DWRITE_TEXT_METRICS tm{};
        if (SUCCEEDED(layout->GetMetrics(&tm))) {
            // Soft halo pill underneath the text
            float gx1 = rect.left + tm.left;
            float gx2 = gx1 + std::min(w, tm.widthIncludingTrailingWhitespace);
            float gy2 = rect.top + tm.top + tm.height;
            float gy1 = gy2 - 6.0f;
            if (gx2 > gx1 + 4.0f) {
                rt->FillRoundedRectangle(RRect(gx1 - 4.0f, gy1 - 2.0f, gx2 + 4.0f, gy2 + 3.0f, 5.0f),
                                               Brush(rt, Color(hex, 0.16f)));
                if (drawUnderlineHalo) {
                    rt->FillRoundedRectangle(RRect(gx1, gy2 - 1.5f, gx2, gy2 + 1.5f, 1.5f),
                                                   Brush(rt, Color(hex, 0.55f)));
                }
            }
        }
        // Soft multi-pass glow underneath text glyphs
        const float offsets[4][2] = {{0.0f, 2.5f}, {-1.2f, 1.5f}, {1.2f, 1.5f}, {0.0f, 1.0f}};
        const float alphas[4] = {0.16f, 0.14f, 0.14f, 0.24f};
        for (int i = 0; i < 4; ++i) {
            rt->DrawTextLayout(D2D1::Point2F(rect.left + offsets[i][0], rect.top + offsets[i][1]),
                               layout, Brush(rt, Color(hex, alphas[i])), D2D1_DRAW_TEXT_OPTIONS_CLIP);
        }
    }

    // Crisp white primary text on top
    rt->DrawTextLayout(D2D1::Point2F(rect.left, rect.top), layout, Brush(rt, Palette::White),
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

    uint64_t maxVal = 1024;
    for (int i = startIdx; i < (int)rx.size(); ++i) {
        if (rx[i] > maxVal) maxVal = rx[i];
        if (i < (int)tx.size() && tx[i] > maxVal) maxVal = tx[i];
    }

    float w = rect.right - rect.left;
    float h = rect.bottom - rect.top;
    float stepX = w / static_cast<float>(n - 1);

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
                    Brush(rt, on ? Palette::BgHeader : Palette::White));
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
                            bool adminTaskActive,
                            const std::wstring& limitInputText,
                            bool limitInputFocused,
                            bool limitInputGb) {
    if (!EnsureMainTarget(hwnd)) return;

    m_mainHits.clear();
    const bool rtl = (cfg.lang == Lang::FA);
    const Strings& S = GetStrings(cfg.lang);
    D2D1_SIZE_F sz = m_mainRt->GetSize();
    const float W = sz.width;
    const float H = sz.height;
    const float pad = 16.0f;

    // Effective totals based on manual usage mode (Full System vs Apps + Win Update)
    uint64_t effRxSpd = cfg.appsAndWuOnlyMode ? snap.filteredRxSpeed : snap.rxSpeed;
    uint64_t effTxSpd = cfg.appsAndWuOnlyMode ? snap.filteredTxSpeed : snap.txSpeed;
    uint64_t effSinceInstall = cfg.appsAndWuOnlyMode ? snap.filteredSinceInstall : (snap.sinceInstallRx + snap.sinceInstallTx);
    uint64_t effToday = cfg.appsAndWuOnlyMode ? snap.filteredToday : (snap.todayRx + snap.todayTx);
    uint64_t effMonth = snap.monthRx + snap.monthTx;

    LimitState limState = ComputeLimitState(cfg, snap.sinceInstallRx + snap.sinceInstallTx);

    auto isHov = [&](HitAction a, int p = 0) {
        return hoveredAction == a && hoveredPayload == p;
    };
    auto addHit = [&](D2D1_RECT_F r, HitAction a, int p = 0, const std::wstring& path = L"") {
        m_mainHits.push_back({r, a, p, path});
    };

    m_mainRt->BeginDraw();
    m_mainRt->Clear(ToD2D(Palette::BgMain));

    // Atmospheric Windscribe top glow (Green when limit active/monitoring, Red when limit reached)
    if (cfg.monitoring || limState == LimitState::Reached) {
        Color glowTop = (limState == LimitState::Reached)
            ? Color(0xEF4444, 0.18f)
            : Color(0x2EE58C, 0.14f);
        D2D1_GRADIENT_STOP stops[2] = {
            {0.0f, ToD2D(glowTop)},
            {1.0f, ToD2D(Color(0x0D1524, 0.0f))}
        };
        ID2D1GradientStopCollection* gsc = nullptr;
        if (SUCCEEDED(m_mainRt->CreateGradientStopCollection(stops, 2, &gsc)) && gsc) {
            ID2D1LinearGradientBrush* lgb = nullptr;
            if (SUCCEEDED(m_mainRt->CreateLinearGradientBrush(
                    D2D1::LinearGradientBrushProperties(D2D1::Point2F(0, 48), D2D1::Point2F(0, 225)),
                    gsc, &lgb)) && lgb) {
                m_mainRt->FillRectangle(D2D1::RectF(0, 48, W, 225), lgb);
                lgb->Release();
            }
            gsc->Release();
        }
    }

    // ========================================================
    // 1. Header Bar (48px)
    // ========================================================
    const float hdrH = 48.0f;
    m_mainRt->FillRectangle(D2D1::RectF(0, 0, W, hdrH), Brush(m_mainRt, Palette::BgHeader));
    m_mainRt->DrawLine(D2D1::Point2F(0, hdrH), D2D1::Point2F(W, hdrH), Brush(m_mainRt, Palette::Divider), 1.0f);

    float brandX = rtl ? (W - pad - 24.0f) : pad;
    D2D1_RECT_F badgeR = D2D1::RectF(brandX, 12.0f, brandX + 24.0f, 36.0f);
    m_mainRt->FillRoundedRectangle(RRect(badgeR.left, badgeR.top, badgeR.right, badgeR.bottom, 6.0f),
                                   Brush(m_mainRt, Palette::BgCard));
    Color badgeBorder = (limState == LimitState::Reached) ? Palette::Red
                        : (cfg.monitoring ? Palette::Green : Palette::TextMuted);
    m_mainRt->DrawRoundedRectangle(RRect(badgeR.left, badgeR.top, badgeR.right, badgeR.bottom, 6.0f),
                                   Brush(m_mainRt, badgeBorder), 1.5f);
    m_mainRt->DrawLine(D2D1::Point2F(badgeR.left + 5, 25), D2D1::Point2F(badgeR.left + 9, 25), Brush(m_mainRt, Palette::Green), 1.8f);
    m_mainRt->DrawLine(D2D1::Point2F(badgeR.left + 9, 25), D2D1::Point2F(badgeR.left + 12, 18), Brush(m_mainRt, Palette::Green), 1.8f);
    m_mainRt->DrawLine(D2D1::Point2F(badgeR.left + 12, 18), D2D1::Point2F(badgeR.left + 15, 29), Brush(m_mainRt, Palette::Blue), 1.8f);
    m_mainRt->DrawLine(D2D1::Point2F(badgeR.left + 15, 29), D2D1::Point2F(badgeR.left + 19, 23), Brush(m_mainRt, Palette::Blue), 1.8f);

    D2D1_RECT_F titleR = rtl
        ? D2D1::RectF(W - pad - 150.0f, 8.0f, brandX - 8.0f, 40.0f)
        : D2D1::RectF(brandX + 32.0f, 8.0f, brandX + 165.0f, 40.0f);
    DrawTextStr(m_mainRt, L"NetViwe", m_fmtTitle, titleR, Palette::White, false,
                rtl ? DWRITE_TEXT_ALIGNMENT_TRAILING : DWRITE_TEXT_ALIGNMENT_LEADING);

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
        drawHdrBtn({pad, 11, pad + 26, 37}, L"✕", HitAction::CloseToTray, isHov(HitAction::CloseToTray) ? Palette::RedBright : Palette::TextSecondary);
        drawHdrBtn({pad + 30, 11, pad + 54, 37}, L"—", HitAction::MinimizeWindow, Palette::TextSecondary);
        drawHdrBtn({pad + 58, 11, pad + 114, 37}, L"نوار استارت", HitAction::ToggleTaskbarWidget, cfg.showTaskbarWidget ? Palette::Green : Palette::TextSecondary, cfg.showTaskbarWidget);
        drawHdrBtn({pad + 118, 11, pad + 160, 37}, L"ویجت", HitAction::ToggleWidget, cfg.showWidget ? Palette::Green : Palette::TextSecondary, cfg.showWidget);
        drawHdrBtn({pad + 164, 11, pad + 210, 37}, L"فا|EN", HitAction::ToggleLang, Palette::White);
    } else {
        drawHdrBtn({W - pad - 26, 11, W - pad, 37}, L"✕", HitAction::CloseToTray, isHov(HitAction::CloseToTray) ? Palette::RedBright : Palette::TextSecondary);
        drawHdrBtn({W - pad - 54, 11, W - pad - 30, 37}, L"—", HitAction::MinimizeWindow, Palette::TextSecondary);
        drawHdrBtn({W - pad - 114, 11, W - pad - 58, 37}, L"Taskbar", HitAction::ToggleTaskbarWidget, cfg.showTaskbarWidget ? Palette::Green : Palette::TextSecondary, cfg.showTaskbarWidget);
        drawHdrBtn({W - pad - 166, 11, W - pad - 118, 37}, L"Widget", HitAction::ToggleWidget, cfg.showWidget ? Palette::Green : Palette::TextSecondary, cfg.showWidget);
        drawHdrBtn({W - pad - 216, 11, W - pad - 170, 37}, L"FA|EN", HitAction::ToggleLang, Palette::White);
    }

    // ========================================================
    // 2. Hero Card (Status + Power Ring + White/Halo Speed + Sparkline)
    // ========================================================
    const float heroTop = hdrH + 10.0f;
    const float heroH = cfg.cutoffActive ? 182.0f : 148.0f;
    D2D1_RECT_F heroR = D2D1::RectF(pad, heroTop, W - pad, heroTop + heroH);
    m_mainRt->FillRoundedRectangle(RRect(heroR.left, heroR.top, heroR.right, heroR.bottom, 12.0f),
                                   Brush(m_mainRt, Palette::BgCard));
    Color heroBorder = (limState == LimitState::Reached) ? Color(0xEF4444, 0.70f)
                       : (limState == LimitState::Active ? Palette::BorderActive : Palette::Border);
    m_mainRt->DrawRoundedRectangle(RRect(heroR.left, heroR.top, heroR.right, heroR.bottom, 12.0f),
                                   Brush(m_mainRt, heroBorder), 1.0f);

    std::wstring statusTxt = cfg.cutoffActive
        ? (std::wstring(L"● ") + S.statusCutoff)
        : (cfg.monitoring ? (std::wstring(L"● ") + S.statusMonitoring) : (std::wstring(L"● ") + S.statusPaused));
    Color statusCol = cfg.cutoffActive ? Palette::RedBright : (cfg.monitoring ? Palette::Green : Palette::Amber);

    std::wstring adapterStr = snap.hasInternet
        ? (snap.localIp.empty() ? snap.adapterName : (snap.localIp + L" • " + snap.adapterName))
        : S.disconnected;

    if (rtl) {
        DrawTextStr(m_mainRt, statusTxt, m_fmtSmall,
                    D2D1::RectF(heroR.right - 165, heroR.top + 8, heroR.right - 12, heroR.top + 26),
                    statusCol, true, DWRITE_TEXT_ALIGNMENT_LEADING);
        DrawTextStr(m_mainRt, adapterStr, m_fmtTiny,
                    D2D1::RectF(heroR.left + 12, heroR.top + 8, heroR.right - 168, heroR.top + 26),
                    Palette::TextSecondary, false, DWRITE_TEXT_ALIGNMENT_LEADING);
    } else {
        DrawTextStr(m_mainRt, statusTxt, m_fmtSmall,
                    D2D1::RectF(heroR.left + 12, heroR.top + 8, heroR.left + 175, heroR.top + 26),
                    statusCol, false, DWRITE_TEXT_ALIGNMENT_LEADING);
        DrawTextStr(m_mainRt, adapterStr, m_fmtTiny,
                    D2D1::RectF(heroR.left + 178, heroR.top + 8, heroR.right - 12, heroR.top + 26),
                    Palette::TextSecondary, false, DWRITE_TEXT_ALIGNMENT_TRAILING);
    }

    float ringR = 24.0f;
    float ringCx = rtl ? (heroR.left + 16 + ringR) : (heroR.right - 16 - ringR);
    float ringCy = heroR.top + 58.0f;
    addHit(D2D1::RectF(ringCx - ringR - 4, ringCy - ringR - 4, ringCx + ringR + 4, ringCy + ringR + 4), HitAction::ToggleMonitor);

    if (cfg.monitoring) {
        Color ringGlow = (limState == LimitState::Reached) ? Color(0xEF4444, 0.20f) : Color(0x2EE58C, isHov(HitAction::ToggleMonitor) ? 0.24f : 0.14f);
        m_mainRt->FillEllipse(D2D1::Ellipse(D2D1::Point2F(ringCx, ringCy), ringR + 4, ringR + 4), Brush(m_mainRt, ringGlow));
    }
    m_mainRt->FillEllipse(D2D1::Ellipse(D2D1::Point2F(ringCx, ringCy), ringR, ringR), Brush(m_mainRt, Palette::BgHeader));
    Color ringCol = (limState == LimitState::Reached) ? Palette::Red : (cfg.monitoring ? Palette::Green : Palette::TextMuted);
    m_mainRt->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(ringCx, ringCy), ringR, ringR), Brush(m_mainRt, ringCol), 2.4f);
    m_mainRt->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(ringCx, ringCy + 1), 8.5f, 8.5f), Brush(m_mainRt, ringCol), 2.1f);
    m_mainRt->FillRectangle(D2D1::RectF(ringCx - 3.2f, ringCy - 10.5f, ringCx + 3.2f, ringCy - 2.0f), Brush(m_mainRt, Palette::BgHeader));
    m_mainRt->DrawLine(D2D1::Point2F(ringCx, ringCy - 10.5f), D2D1::Point2F(ringCx, ringCy - 1.0f), Brush(m_mainRt, ringCol), 2.2f);

    std::wstring dlTxt = L"↓ " + FormatSpeed(effRxSpd, cfg.speedInBits);
    std::wstring ulTxt = L"↑ " + FormatSpeed(effTxSpd, cfg.speedInBits);
    if (rtl) {
        DrawTextWithHalo(m_mainRt, dlTxt, m_fmtHeroSpeed,
                         D2D1::RectF(ringCx + ringR + 12, heroR.top + 32, heroR.right - 14, heroR.top + 64),
                         limState, false, DWRITE_TEXT_ALIGNMENT_TRAILING, true);
        DrawTextWithHalo(m_mainRt, ulTxt, m_fmtSubSpeed,
                         D2D1::RectF(ringCx + ringR + 12, heroR.top + 65, heroR.right - 14, heroR.top + 86),
                         limState, false, DWRITE_TEXT_ALIGNMENT_TRAILING, false);
    } else {
        DrawTextWithHalo(m_mainRt, dlTxt, m_fmtHeroSpeed,
                         D2D1::RectF(heroR.left + 14, heroR.top + 32, ringCx - ringR - 12, heroR.top + 64),
                         limState, false, DWRITE_TEXT_ALIGNMENT_LEADING, true);
        DrawTextWithHalo(m_mainRt, ulTxt, m_fmtSubSpeed,
                         D2D1::RectF(heroR.left + 14, heroR.top + 65, ringCx - ringR - 12, heroR.top + 86),
                         limState, false, DWRITE_TEXT_ALIGNMENT_LEADING, false);
    }

    float sparkBottom = cfg.cutoffActive ? (heroR.bottom - 44.0f) : (heroR.bottom - 10.0f);
    D2D1_RECT_F sparkR = D2D1::RectF(heroR.left + 12, heroR.top + 92, heroR.right - 12, sparkBottom);
    m_mainRt->FillRoundedRectangle(RRect(sparkR.left, sparkR.top, sparkR.right, sparkR.bottom, 6.0f),
                                   Brush(m_mainRt, Palette::BgHeader));
    DrawSparkline(m_mainRt, D2D1::RectF(sparkR.left + 4, sparkR.top + 4, sparkR.right - 4, sparkR.bottom - 3),
                  snap.rxHistory, snap.txHistory, 60);

    if (cfg.cutoffActive) {
        D2D1_RECT_F cutBar = D2D1::RectF(heroR.left + 12, heroR.bottom - 38.0f, heroR.right - 12, heroR.bottom - 8.0f);
        m_mainRt->FillRoundedRectangle(RRect(cutBar.left, cutBar.top, cutBar.right, cutBar.bottom, 7.0f),
                                       Brush(m_mainRt, Color(0xEF4444, 0.22f)));
        D2D1_RECT_F rstBtn = rtl
            ? D2D1::RectF(cutBar.left + 4, cutBar.top + 4, cutBar.left + 114, cutBar.bottom - 4)
            : D2D1::RectF(cutBar.right - 114, cutBar.top + 4, cutBar.right - 4, cutBar.bottom - 4);
        m_mainRt->FillRoundedRectangle(RRect(rstBtn.left, rstBtn.top, rstBtn.right, rstBtn.bottom, 5.0f),
                                       Brush(m_mainRt, isHov(HitAction::RestoreInternet) ? Palette::Green : Palette::Red));
        DrawTextStr(m_mainRt, S.restoreInternet, m_fmtTiny, rstBtn, Palette::White, rtl, DWRITE_TEXT_ALIGNMENT_CENTER);
        addHit(rstBtn, HitAction::RestoreInternet);

        D2D1_RECT_F cutMsg = rtl
            ? D2D1::RectF(rstBtn.right + 8, cutBar.top, cutBar.right - 8, cutBar.bottom)
            : D2D1::RectF(cutBar.left + 8, cutBar.top, rstBtn.left - 8, cutBar.bottom);
        DrawTextStr(m_mainRt, S.limitReachedMsg, m_fmtTiny, cutMsg, Palette::White, rtl, DWRITE_TEXT_ALIGNMENT_LEADING);
    }

    // ========================================================
    // 3. Summary Cards Row: [Since Install + Reset 0] | [Today] | [Month]
    // ========================================================
    const float sumTop = heroR.bottom + 8.0f;
    const float sumH = 66.0f;
    const float gap = 8.0f;
    const float pillW = (W - 2 * pad - 2 * gap) / 3.0f;

    struct SumCard { const wchar_t* label; uint64_t totalBytes; std::wstring sub; bool hasReset; };
    SumCard cards[3] = {
        {S.sinceInstall, effSinceInstall, snap.installDate, true},
        {S.today, effToday, L"↓" + FormatBytes(snap.todayRx, cfg.lang) + L" ↑" + FormatBytes(snap.todayTx, cfg.lang), false},
        {S.thisMonth, effMonth, L"↓" + FormatBytes(snap.monthRx, cfg.lang) + L" ↑" + FormatBytes(snap.monthTx, cfg.lang), false}
    };
    for (int i = 0; i < 3; ++i) {
        int idx = rtl ? (2 - i) : i;
        float x = pad + i * (pillW + gap);
        D2D1_RECT_F cr = D2D1::RectF(x, sumTop, x + pillW, sumTop + sumH);
        m_mainRt->FillRoundedRectangle(RRect(cr.left, cr.top, cr.right, cr.bottom, 9.0f),
                                       Brush(m_mainRt, Palette::BgCard));
        Color cb = (idx == 0 && limState == LimitState::Reached) ? Palette::Red
                   : ((idx == 0 && limState == LimitState::Active) ? Palette::BorderActive : Palette::Border);
        m_mainRt->DrawRoundedRectangle(RRect(cr.left, cr.top, cr.right, cr.bottom, 9.0f), Brush(m_mainRt, cb), 1.0f);

        DrawTextStr(m_mainRt, cards[idx].label, m_fmtTiny,
                    D2D1::RectF(cr.left + 4, cr.top + 4, cr.right - 4, cr.top + 18),
                    Palette::TextSecondary, rtl, DWRITE_TEXT_ALIGNMENT_CENTER);

        DrawTextWithHalo(m_mainRt, FormatBytes(cards[idx].totalBytes, cfg.lang), m_fmtBodyBold,
                         D2D1::RectF(cr.left + 4, cr.top + 18, cr.right - 4, cr.top + 40),
                         (idx == 0) ? limState : LimitState::None, false, DWRITE_TEXT_ALIGNMENT_CENTER, (idx == 0));

        if (cards[idx].hasReset) {
            D2D1_RECT_F rBtn = D2D1::RectF(cr.left + 18, cr.top + 42, cr.right - 18, cr.bottom - 5);
            m_mainRt->FillRoundedRectangle(RRect(rBtn.left, rBtn.top, rBtn.right, rBtn.bottom, 5.0f),
                                           Brush(m_mainRt, isHov(HitAction::ResetSinceInstall) ? Color(0xF87171, 0.30f) : Palette::BgElevated));
            DrawTextStr(m_mainRt, S.resetCounter, m_fmtTiny, rBtn,
                        isHov(HitAction::ResetSinceInstall) ? Palette::RedBright : Palette::TextSecondary,
                        rtl, DWRITE_TEXT_ALIGNMENT_CENTER);
            addHit(rBtn, HitAction::ResetSinceInstall);
        } else {
            DrawTextStr(m_mainRt, cards[idx].sub, m_fmtTiny,
                        D2D1::RectF(cr.left + 2, cr.top + 42, cr.right - 2, cr.bottom - 4),
                        Palette::TextMuted, false, DWRITE_TEXT_ALIGNMENT_CENTER);
        }
    }

    // ========================================================
    // 4. Data Limit Status Strip + Manual Usage Mode Pill
    // ========================================================
    const float limTop = sumTop + sumH + 8.0f;
    const float limH = 44.0f;
    D2D1_RECT_F limR = D2D1::RectF(pad, limTop, W - pad, limTop + limH);
    m_mainRt->FillRoundedRectangle(RRect(limR.left, limR.top, limR.right, limR.bottom, 8.0f),
                                   Brush(m_mainRt, Palette::BgCard));
    Color limBorder = (limState == LimitState::Reached) ? Palette::Red
                      : (limState == LimitState::Active ? Palette::BorderActive : Palette::Border);
    m_mainRt->DrawRoundedRectangle(RRect(limR.left, limR.top, limR.right, limR.bottom, 8.0f),
                                   Brush(m_mainRt, limBorder), 1.0f);

    uint64_t totalUsedForLimit = snap.sinceInstallRx + snap.sinceInstallTx;
    float frac = (cfg.limitEnabled && cfg.limitBytes > 0)
        ? std::clamp(static_cast<float>(totalUsedForLimit) / static_cast<float>(cfg.limitBytes), 0.0f, 1.0f)
        : 0.0f;

    D2D1_RECT_F setLimBtn = rtl
        ? D2D1::RectF(limR.left + 8, limR.top + 8, limR.left + 72, limR.bottom - 10)
        : D2D1::RectF(limR.right - 72, limR.top + 8, limR.right - 8, limR.bottom - 10);
    m_mainRt->FillRoundedRectangle(RRect(setLimBtn.left, setLimBtn.top, setLimBtn.right, setLimBtn.bottom, 5.0f),
                                   Brush(m_mainRt, isHov(HitAction::OpenLimitEditor) ? Palette::Green : Palette::BgElevated));
    DrawTextStr(m_mainRt, S.editLimit, m_fmtTiny, setLimBtn,
                isHov(HitAction::OpenLimitEditor) ? Palette::BgHeader : Palette::White,
                rtl, DWRITE_TEXT_ALIGNMENT_CENTER);
    addHit(setLimBtn, HitAction::OpenLimitEditor);

    D2D1_RECT_F modeChip = rtl
        ? D2D1::RectF(setLimBtn.right + 6, limR.top + 8, setLimBtn.right + 146, limR.bottom - 10)
        : D2D1::RectF(setLimBtn.left - 146, limR.top + 8, setLimBtn.left - 6, limR.bottom - 10);
    m_mainRt->FillRoundedRectangle(RRect(modeChip.left, modeChip.top, modeChip.right, modeChip.bottom, 5.0f),
                                   Brush(m_mainRt, cfg.appsAndWuOnlyMode ? Color(0x38BDF8, 0.18f) : Palette::BgHeader));
    DrawTextStr(m_mainRt, cfg.appsAndWuOnlyMode ? S.modeAppsWuLabel : S.modeFullLabel, m_fmtTiny, modeChip,
                cfg.appsAndWuOnlyMode ? Palette::Blue : Palette::TextSecondary, rtl, DWRITE_TEXT_ALIGNMENT_CENTER);
    addHit(modeChip, HitAction::ToggleUsageMode);

    std::wstring limLabel = cfg.limitEnabled
        ? (FormatBytes(totalUsedForLimit, cfg.lang) + L" / " + FormatBytes(cfg.limitBytes, cfg.lang))
        : (std::wstring(S.limitTitle) + L": " + S.limitOff);
    D2D1_RECT_F limTxtR = rtl
        ? D2D1::RectF(modeChip.right + 8, limR.top + 6, limR.right - 10, limR.bottom - 10)
        : D2D1::RectF(limR.left + 10, limR.top + 6, modeChip.left - 8, limR.bottom - 10);
    DrawTextWithHalo(m_mainRt, limLabel, m_fmtSmall, limTxtR, limState,
                     !cfg.limitEnabled && rtl,
                     rtl ? DWRITE_TEXT_ALIGNMENT_TRAILING : DWRITE_TEXT_ALIGNMENT_LEADING, false);

    if (cfg.limitEnabled) {
        float bx1 = limR.left + 10.0f;
        float bx2 = limR.right - 10.0f;
        float fillW = std::max(4.0f, (bx2 - bx1) * frac);
        m_mainRt->FillRoundedRectangle(RRect(bx1, limR.bottom - 6.0f, bx2, limR.bottom - 2.5f, 1.5f),
                                       Brush(m_mainRt, Palette::BgHeader));
        m_mainRt->FillRoundedRectangle(RRect(rtl ? (bx2 - fillW) : bx1, limR.bottom - 6.0f,
                                             rtl ? bx2 : (bx1 + fillW), limR.bottom - 2.5f, 1.5f),
                                       Brush(m_mainRt, (limState == LimitState::Reached) ? Palette::Red : Palette::Green));
    }

    // ========================================================
    // 5. Tab Bar (4 Tabs: Apps | History | Settings | About)
    // ========================================================
    const float tabTop = limR.bottom + 8.0f;
    const float tabH = 32.0f;
    const float tabW = (W - 2 * pad) / 4.0f;
    m_mainRt->DrawLine(D2D1::Point2F(pad, tabTop + tabH), D2D1::Point2F(W - pad, tabTop + tabH),
                       Brush(m_mainRt, Palette::Divider), 1.0f);

    struct TabDef { Tab id; const wchar_t* label; };
    TabDef tabs[4] = {
        {Tab::Apps, S.tabApps},
        {Tab::History, S.tabHistory},
        {Tab::Settings, S.tabSettings},
        {Tab::About, S.tabAbout}
    };
    for (int i = 0; i < 4; ++i) {
        int slot = rtl ? (3 - i) : i;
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
            m_mainRt->FillRoundedRectangle(RRect(tr.left + 8, tr.bottom - 2.5f, tr.right - 8, tr.bottom, 1.5f),
                                           Brush(m_mainRt, Palette::Green));
        }
        addHit(tr, HitAction::SelectTab, static_cast<int>(tabs[i].id));
    }

    // ========================================================
    // 6. Tab Content Area
    // ========================================================
    float contentTop = tabTop + tabH + 8.0f;
    const float contentBottom = H - 10.0f;
    outMaxScroll = 0.0f;

    if (activeTab == Tab::Apps) {
        if (!snap.etwActive) {
            D2D1_RECT_F banR = D2D1::RectF(pad, contentTop, W - pad, contentTop + 34.0f);
            m_mainRt->FillRoundedRectangle(RRect(banR.left, banR.top, banR.right, banR.bottom, 8.0f),
                                           Brush(m_mainRt, Color(0xFBBF24, 0.12f)));
            m_mainRt->DrawRoundedRectangle(RRect(banR.left, banR.top, banR.right, banR.bottom, 8.0f),
                                           Brush(m_mainRt, Color(0xFBBF24, 0.45f)), 1.0f);
            D2D1_RECT_F btnR = rtl
                ? D2D1::RectF(banR.left + 6, banR.top + 5, banR.left + 84, banR.bottom - 5)
                : D2D1::RectF(banR.right - 84, banR.top + 5, banR.right - 6, banR.bottom - 5);
            m_mainRt->FillRoundedRectangle(RRect(btnR.left, btnR.top, btnR.right, btnR.bottom, 6.0f),
                                           Brush(m_mainRt, isHov(HitAction::EnableAdmin) ? Palette::Green : Palette::Amber));
            DrawTextStr(m_mainRt, S.adminBannerBtn, m_fmtTiny, btnR, Palette::BgHeader, rtl, DWRITE_TEXT_ALIGNMENT_CENTER);
            addHit(btnR, HitAction::EnableAdmin);

            D2D1_RECT_F msgR = rtl
                ? D2D1::RectF(btnR.right + 8, banR.top + 2, banR.right - 8, banR.bottom - 2)
                : D2D1::RectF(banR.left + 8, banR.top + 2, btnR.left - 8, banR.bottom - 2);
            DrawTextStr(m_mainRt, S.adminBannerTitle, m_fmtTiny, msgR, Palette::Amber, rtl,
                        DWRITE_TEXT_ALIGNMENT_LEADING, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, true);
            contentTop += 40.0f;
        }

        // 4 Manual Filter Chips: All | Apps + WinUpdate | Apps Only | Services
        const float chipH = 26.0f;
        struct FilterDef { AppFilter id; const wchar_t* label; float width; };
        FilterDef filters[4] = {
            {AppFilter::All, S.filterAll, 84.0f},
            {AppFilter::AppsAndWinUpdate, S.filterAppsWu, 114.0f},
            {AppFilter::AppsOnly, S.filterApps, 88.0f},
            {AppFilter::Services, S.filterServices, 78.0f}
        };
        float cx = rtl ? (W - pad) : pad;
        for (int i = 0; i < 4; ++i) {
            float cw = filters[i].width;
            D2D1_RECT_F fr = rtl
                ? D2D1::RectF(cx - cw, contentTop, cx, contentTop + chipH)
                : D2D1::RectF(cx, contentTop, cx + cw, contentTop + chipH);
            bool sel = (filter == filters[i].id);
            bool hov = isHov(HitAction::SelectFilter, static_cast<int>(filters[i].id));
            m_mainRt->FillRoundedRectangle(RRect(fr.left, fr.top, fr.right, fr.bottom, 12.0f),
                                           Brush(m_mainRt, sel ? Color(0x2EE58C, 0.20f)
                                                               : (hov ? Palette::BgCardHover : Palette::BgCard)));
            m_mainRt->DrawRoundedRectangle(RRect(fr.left, fr.top, fr.right, fr.bottom, 12.0f),
                                           Brush(m_mainRt, sel ? Palette::Green : Palette::Border), 1.0f);
            DrawTextStr(m_mainRt, filters[i].label, m_fmtTiny, fr,
                        sel ? Palette::Green : Palette::TextSecondary, rtl, DWRITE_TEXT_ALIGNMENT_CENTER);
            addHit(fr, HitAction::SelectFilter, static_cast<int>(filters[i].id));
            cx += rtl ? -(cw + 6.0f) : (cw + 6.0f);
        }

        std::vector<const ProcessUsage*> filtered;
        uint64_t totalFilteredBytes = 1;
        for (const auto& a : snap.apps) {
            if (filter == AppFilter::AppsAndWinUpdate && a.isService && !a.isWindowsUpdate) continue;
            if (filter == AppFilter::AppsOnly && a.isService) continue;
            if (filter == AppFilter::Services && !a.isService) continue;
            totalFilteredBytes += (a.sinceInstallRx + a.sinceInstallTx);
            filtered.push_back(&a);
        }

        float listTop = contentTop + chipH + 8.0f;
        float viewH = std::max(40.0f, contentBottom - listTop);
        const float rowH = 52.0f;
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

                float avSz = 30.0f;
                float avX = rtl ? (rr.right - 10 - avSz) : (rr.left + 10);
                float avY = rr.top + (rowH - avSz) * 0.5f;
                Color avCol = a.isWindowsUpdate ? Palette::Amber : (a.isService ? Palette::Blue : Palette::Green);
                m_mainRt->FillRoundedRectangle(RRect(avX, avY, avX + avSz, avY + avSz, 8.0f),
                                               Brush(m_mainRt, Color(avCol.r, avCol.g, avCol.b, 0.16f)));
                std::wstring letter = a.displayName.empty() ? L"A" : a.displayName.substr(0, 1);
                DrawTextStr(m_mainRt, letter, m_fmtHeading, D2D1::RectF(avX, avY, avX + avSz, avY + avSz),
                            avCol, false, DWRITE_TEXT_ALIGNMENT_CENTER);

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
                uint64_t appTot = a.sinceInstallRx + a.sinceInstallTx;
                std::wstring totStr = (appTot > 0) ? FormatBytes(appTot, cfg.lang) : L"—";

                if (rtl) {
                    DrawTextStr(m_mainRt, a.displayName, m_fmtBodyBold,
                                D2D1::RectF(rr.left + 128, rr.top + 5, avX - 10, rr.top + 26),
                                Palette::White, true, DWRITE_TEXT_ALIGNMENT_LEADING);
                    DrawTextStr(m_mainRt, a.subtitle, m_fmtTiny,
                                D2D1::RectF(rr.left + 128, rr.top + 25, avX - 10, rr.bottom - 7),
                                Palette::TextSecondary, false, DWRITE_TEXT_ALIGNMENT_TRAILING);
                    DrawTextStr(m_mainRt, speedStr, m_fmtSmall,
                                D2D1::RectF(rr.left + 10, rr.top + 5, rr.left + 124, rr.top + 26),
                                (a.rxSpeed > 0) ? Palette::Green : (a.activeConns > 0 ? Palette::Blue : Palette::TextMuted),
                                false, DWRITE_TEXT_ALIGNMENT_LEADING);
                    DrawTextStr(m_mainRt, totStr, m_fmtTiny,
                                D2D1::RectF(rr.left + 10, rr.top + 25, rr.left + 124, rr.bottom - 7),
                                Palette::TextSecondary, false, DWRITE_TEXT_ALIGNMENT_LEADING);
                } else {
                    DrawTextStr(m_mainRt, a.displayName, m_fmtBodyBold,
                                D2D1::RectF(avX + avSz + 10, rr.top + 5, rr.right - 128, rr.top + 26),
                                Palette::White, false, DWRITE_TEXT_ALIGNMENT_LEADING);
                    DrawTextStr(m_mainRt, a.subtitle, m_fmtTiny,
                                D2D1::RectF(avX + avSz + 10, rr.top + 25, rr.right - 128, rr.bottom - 7),
                                Palette::TextSecondary, false, DWRITE_TEXT_ALIGNMENT_LEADING);
                    DrawTextStr(m_mainRt, speedStr, m_fmtSmall,
                                D2D1::RectF(rr.right - 124, rr.top + 5, rr.right - 10, rr.top + 26),
                                (a.rxSpeed > 0) ? Palette::Green : (a.activeConns > 0 ? Palette::Blue : Palette::TextMuted),
                                false, DWRITE_TEXT_ALIGNMENT_TRAILING);
                    DrawTextStr(m_mainRt, totStr, m_fmtTiny,
                                D2D1::RectF(rr.right - 124, rr.top + 25, rr.right - 10, rr.bottom - 7),
                                Palette::TextSecondary, false, DWRITE_TEXT_ALIGNMENT_TRAILING);
                }

                float bf = (appTot > 0) ? std::clamp(static_cast<float>(appTot) / static_cast<float>(totalFilteredBytes), 0.02f, 1.0f) : 0.0f;
                if (bf > 0.0f) {
                    float barW = (rr.right - rr.left - 16.0f) * bf;
                    float bx1 = rtl ? (rr.right - 8.0f - barW) : (rr.left + 8.0f);
                    float bx2 = rtl ? (rr.right - 8.0f) : (rr.left + 8.0f + barW);
                    m_mainRt->FillRoundedRectangle(RRect(bx1, rr.bottom - 3.5f, bx2, rr.bottom - 1.2f, 1.0f),
                                                   Brush(m_mainRt, avCol));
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

        if (outMaxScroll > 0.0f) {
            float barH = std::max(24.0f, viewH * (viewH / (viewH + outMaxScroll)));
            float barY = listTop + (scroll / outMaxScroll) * (viewH - barH);
            m_mainRt->FillRoundedRectangle(RRect(W - pad - 3.5f, barY, W - pad, barY + barH, 1.5f),
                                           Brush(m_mainRt, Palette::Border));
        }
    } else if (activeTab == Tab::History) {
        D2D1_RECT_F hCard = D2D1::RectF(pad, contentTop, W - pad, contentTop + 42.0f);
        m_mainRt->FillRoundedRectangle(RRect(hCard.left, hCard.top, hCard.right, hCard.bottom, 8.0f),
                                       Brush(m_mainRt, Palette::BgCard));

        D2D1_RECT_F rstR = rtl
            ? D2D1::RectF(hCard.left + 8, hCard.top + 7, hCard.left + 122, hCard.bottom - 7)
            : D2D1::RectF(hCard.right - 122, hCard.top + 7, hCard.right - 8, hCard.bottom - 7);
        m_mainRt->FillRoundedRectangle(RRect(rstR.left, rstR.top, rstR.right, rstR.bottom, 6.0f),
                                       Brush(m_mainRt, isHov(HitAction::ResetHistory) ? Color(0xEF4444, 0.30f) : Color(0xEF4444, 0.16f)));
        DrawTextStr(m_mainRt, S.resetHistory, m_fmtTiny, rstR, Palette::RedBright, rtl, DWRITE_TEXT_ALIGNMENT_CENTER);
        addHit(rstR, HitAction::ResetHistory);

        D2D1_RECT_F infoR = rtl
            ? D2D1::RectF(rstR.right + 10, hCard.top + 4, hCard.right - 10, hCard.bottom - 4)
            : D2D1::RectF(hCard.left + 10, hCard.top + 4, rstR.left - 10, hCard.bottom - 4);
        DrawTextWithHalo(m_mainRt, std::wstring(S.totalTracked) + L": " + FormatBytes(snap.sinceInstallRx + snap.sinceInstallTx, cfg.lang),
                         m_fmtBodyBold, infoR, limState, rtl, DWRITE_TEXT_ALIGNMENT_LEADING, false);

        float chartTop = hCard.bottom + 8.0f;
        float chartH = 86.0f;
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
                float totH = std::max(3.0f, (static_cast<float>(d.rxBytes + d.txBytes) / maxDay) * (chartH - 26.0f));
                float by = chartR.bottom - 18.0f;
                m_mainRt->FillRoundedRectangle(RRect(bx, by - totH, bx + bw, by, 3.0f),
                                               Brush(m_mainRt, (bars - 1 - i == 0) ? Palette::Green : Palette::Blue));
                std::wstring dayNum = (d.date.size() >= 10) ? d.date.substr(8, 2) : d.date;
                DrawTextStr(m_mainRt, dayNum, m_fmtTiny,
                            D2D1::RectF(bx - 4, by + 1, bx + bw + 4, chartR.bottom - 2),
                            Palette::TextMuted, false, DWRITE_TEXT_ALIGNMENT_CENTER);
            }
        }

        float listTop = chartR.bottom + 8.0f;
        float viewH = std::max(40.0f, contentBottom - listTop);
        const float rowH = 36.0f;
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
            m_mainRt->FillRoundedRectangle(RRect(rr.left, rr.top, rr.right, rr.bottom, 7.0f), Brush(m_mainRt, Palette::BgCard));
            std::wstring dlul = L"↓ " + FormatBytes(d.rxBytes, cfg.lang) + L"   ↑ " + FormatBytes(d.txBytes, cfg.lang);
            std::wstring tot = FormatBytes(d.rxBytes + d.txBytes, cfg.lang);
            if (rtl) {
                DrawTextStr(m_mainRt, d.date, m_fmtBodyBold, D2D1::RectF(rr.right - 98, rr.top, rr.right - 10, rr.bottom),
                            Palette::White, false, DWRITE_TEXT_ALIGNMENT_TRAILING);
                DrawTextStr(m_mainRt, dlul, m_fmtSmall, D2D1::RectF(rr.left + 84, rr.top, rr.right - 102, rr.bottom),
                            Palette::TextSecondary, false, DWRITE_TEXT_ALIGNMENT_CENTER);
                DrawTextStr(m_mainRt, tot, m_fmtBodyBold, D2D1::RectF(rr.left + 10, rr.top, rr.left + 82, rr.bottom),
                            Palette::Green, false, DWRITE_TEXT_ALIGNMENT_LEADING);
            } else {
                DrawTextStr(m_mainRt, d.date, m_fmtBodyBold, D2D1::RectF(rr.left + 10, rr.top, rr.left + 98, rr.bottom),
                            Palette::White, false, DWRITE_TEXT_ALIGNMENT_LEADING);
                DrawTextStr(m_mainRt, dlul, m_fmtSmall, D2D1::RectF(rr.left + 102, rr.top, rr.right - 84, rr.bottom),
                            Palette::TextSecondary, false, DWRITE_TEXT_ALIGNMENT_CENTER);
                DrawTextStr(m_mainRt, tot, m_fmtBodyBold, D2D1::RectF(rr.right - 82, rr.top, rr.right - 10, rr.bottom),
                            Palette::Green, false, DWRITE_TEXT_ALIGNMENT_TRAILING);
            }
        }
        m_mainRt->PopAxisAlignedClip();
    } else if (activeTab == Tab::Settings) {
        // Scrollable Settings: Limit Configurator Card (150px) + 9 Setting Rows
        const float limCardH = 152.0f;
        const float rowH = 42.0f;
        const float rowGap = 5.0f;
        const int numRows = 9;
        float totalH = limCardH + 8.0f + numRows * (rowH + rowGap) - rowGap;
        float viewH = std::max(40.0f, contentBottom - contentTop);
        outMaxScroll = std::max(0.0f, totalH - viewH);
        float scroll = std::clamp(scrollOffset, 0.0f, outMaxScroll);

        m_mainRt->PushAxisAlignedClip(D2D1::RectF(pad, contentTop, W - pad, contentBottom), D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);

        // --- Limit Configurator Card ---
        float ly = contentTop - scroll;
        D2D1_RECT_F lc = D2D1::RectF(pad, ly, W - pad - (outMaxScroll > 0 ? 6.0f : 0.0f), ly + limCardH);
        if (lc.bottom >= contentTop && lc.top <= contentBottom) {
            m_mainRt->FillRoundedRectangle(RRect(lc.left, lc.top, lc.right, lc.bottom, 10.0f), Brush(m_mainRt, Palette::BgCard));
            m_mainRt->DrawRoundedRectangle(RRect(lc.left, lc.top, lc.right, lc.bottom, 10.0f),
                                           Brush(m_mainRt, cfg.limitEnabled ? Palette::BorderActive : Palette::Border), 1.0f);

            // Row 1: Enable Limit toggle
            D2D1_RECT_F enSw = rtl
                ? D2D1::RectF(lc.left + 10, lc.top + 8, lc.left + 48, lc.top + 28)
                : D2D1::RectF(lc.right - 48, lc.top + 8, lc.right - 10, lc.top + 28);
            DrawToggleSwitch(m_mainRt, enSw, cfg.limitEnabled, isHov(HitAction::ToggleLimitEnabled));
            DrawTextStr(m_mainRt, S.limitEnable, m_fmtBodyBold,
                        rtl ? D2D1::RectF(enSw.right + 8, lc.top + 6, lc.right - 12, lc.top + 30)
                            : D2D1::RectF(lc.left + 12, lc.top + 6, enSw.left - 8, lc.top + 30),
                        Palette::White, rtl, DWRITE_TEXT_ALIGNMENT_LEADING);
            addHit(D2D1::RectF(lc.left + 6, lc.top + 6, lc.right - 6, lc.top + 32), HitAction::ToggleLimitEnabled);

            // Row 2: Auto-cutoff toggle
            D2D1_RECT_F cuSw = rtl
                ? D2D1::RectF(lc.left + 10, lc.top + 36, lc.left + 48, lc.top + 56)
                : D2D1::RectF(lc.right - 48, lc.top + 36, lc.right - 10, lc.top + 56);
            DrawToggleSwitch(m_mainRt, cuSw, cfg.autoCutoff, isHov(HitAction::ToggleAutoCutoff));
            DrawTextStr(m_mainRt, S.limitAutoCutoff, m_fmtSmall,
                        rtl ? D2D1::RectF(cuSw.right + 8, lc.top + 34, lc.right - 12, lc.top + 58)
                            : D2D1::RectF(lc.left + 12, lc.top + 34, cuSw.left - 8, lc.top + 58),
                        Palette::TextSecondary, rtl, DWRITE_TEXT_ALIGNMENT_LEADING);
            addHit(D2D1::RectF(lc.left + 6, lc.top + 34, lc.right - 6, lc.top + 60), HitAction::ToggleAutoCutoff);

            // Row 3: Numeric input box + Unit toggle (MB/GB) + Apply button
            float iy = lc.top + 66.0f;
            D2D1_RECT_F applyBtn = rtl
                ? D2D1::RectF(lc.left + 10, iy, lc.left + 72, iy + 30)
                : D2D1::RectF(lc.right - 72, iy, lc.right - 10, iy + 30);
            m_mainRt->FillRoundedRectangle(RRect(applyBtn.left, applyBtn.top, applyBtn.right, applyBtn.bottom, 6.0f),
                                           Brush(m_mainRt, isHov(HitAction::ApplyLimitInput) ? Color(0x40F29C) : Palette::Green));
            DrawTextStr(m_mainRt, S.limitApply, m_fmtSmall, applyBtn, Palette::BgHeader, rtl, DWRITE_TEXT_ALIGNMENT_CENTER);
            addHit(applyBtn, HitAction::ApplyLimitInput);

            D2D1_RECT_F unitBtn = rtl
                ? D2D1::RectF(applyBtn.right + 6, iy, applyBtn.right + 52, iy + 30)
                : D2D1::RectF(applyBtn.left - 52, iy, applyBtn.left - 6, iy + 30);
            m_mainRt->FillRoundedRectangle(RRect(unitBtn.left, unitBtn.top, unitBtn.right, unitBtn.bottom, 6.0f),
                                           Brush(m_mainRt, Palette::BgElevated));
            DrawTextStr(m_mainRt, limitInputGb ? L"GB" : L"MB", m_fmtBodyBold, unitBtn, Palette::Blue, false, DWRITE_TEXT_ALIGNMENT_CENTER);
            addHit(unitBtn, HitAction::ToggleLimitUnit);

            D2D1_RECT_F inpBox = rtl
                ? D2D1::RectF(unitBtn.right + 6, iy, unitBtn.right + 90, iy + 30)
                : D2D1::RectF(unitBtn.left - 90, iy, unitBtn.left - 6, iy + 30);
            m_mainRt->FillRoundedRectangle(RRect(inpBox.left, inpBox.top, inpBox.right, inpBox.bottom, 6.0f),
                                           Brush(m_mainRt, Palette::BgHeader));
            m_mainRt->DrawRoundedRectangle(RRect(inpBox.left, inpBox.top, inpBox.right, inpBox.bottom, 6.0f),
                                           Brush(m_mainRt, limitInputFocused ? Palette::Green : Palette::Border), 1.3f);
            std::wstring dispInp = limitInputText + (limitInputFocused ? L"|" : L"");
            DrawTextStr(m_mainRt, dispInp.empty() ? L"0" : dispInp, m_fmtBodyBold, inpBox, Palette::White, false, DWRITE_TEXT_ALIGNMENT_CENTER);
            addHit(inpBox, HitAction::FocusLimitInput);

            D2D1_RECT_F inpLbl = rtl
                ? D2D1::RectF(inpBox.right + 8, iy, lc.right - 12, iy + 30)
                : D2D1::RectF(lc.left + 12, iy, inpBox.left - 8, iy + 30);
            DrawTextStr(m_mainRt, S.limitAmountLabel, m_fmtTiny, inpLbl, Palette::TextSecondary, rtl, DWRITE_TEXT_ALIGNMENT_LEADING);

            // Row 4: Quick Presets (500 MB | 1 GB | 5 GB | 10 GB)
            float py = lc.top + 106.0f;
            const wchar_t* pLabels[4] = {L"500 MB", L"1 GB", L"5 GB", L"10 GB"};
            const int pValsMb[4] = {500, 1024, 5120, 10240};
            float pw = ((lc.right - lc.left) - 20.0f - 18.0f) / 4.0f;
            for (int i = 0; i < 4; ++i) {
                float px = lc.left + 10.0f + i * (pw + 6.0f);
                D2D1_RECT_F pr = D2D1::RectF(px, py, px + pw, py + 32.0f);
                m_mainRt->FillRoundedRectangle(RRect(pr.left, pr.top, pr.right, pr.bottom, 6.0f),
                                               Brush(m_mainRt, isHov(HitAction::ApplyLimitPreset, pValsMb[i]) ? Palette::BgCardHover : Palette::BgHeader));
                m_mainRt->DrawRoundedRectangle(RRect(pr.left, pr.top, pr.right, pr.bottom, 6.0f),
                                               Brush(m_mainRt, Palette::Border), 1.0f);
                DrawTextStr(m_mainRt, pLabels[i], m_fmtSmall, pr, Palette::White, false, DWRITE_TEXT_ALIGNMENT_CENTER);
                addHit(pr, HitAction::ApplyLimitPreset, pValsMb[i]);
            }
        }

        // --- Setting Rows ---
        struct SettingRow {
            const wchar_t* title;
            const wchar_t* desc;
            HitAction action;
            bool isToggle;
            bool state;
            const wchar_t* btnText;
        };
        SettingRow rows[9] = {
            {S.setAutostart, S.setAutostartDesc, HitAction::ToggleAutoStart, true, cfg.autoStart, nullptr},
            {S.setWidget, S.setWidgetDesc, HitAction::ToggleWidget, true, cfg.showWidget, nullptr},
            {S.setTaskbarWidget, S.setTaskbarWidgetDesc, HitAction::ToggleTaskbarWidget, true, cfg.showTaskbarWidget, nullptr},
            {S.setUsageMode, S.setUsageModeDesc, HitAction::ToggleUsageMode, false, cfg.appsAndWuOnlyMode, cfg.appsAndWuOnlyMode ? S.filterAppsWu : S.filterAll},
            {S.setTopMost, S.setTopMostDesc, HitAction::ToggleTopMost, true, cfg.widgetTopMost, nullptr},
            {S.setUnitBits, S.setUnitBitsDesc, HitAction::ToggleBitsUnit, true, cfg.speedInBits, nullptr},
            {S.setLang, S.setLangDesc, HitAction::ToggleLang, false, false, (cfg.lang == Lang::FA ? L"فارسی" : L"English")},
            {S.setAdminTask, S.setAdminTaskDesc, HitAction::InstallAdminTask, false, adminTaskActive, adminTaskActive ? L"✓" : S.adminBannerBtn},
            {S.openDataFolder, L"Desktop\\netviwe\\V 0.0.2\\data", HitAction::OpenDataDir, false, false, S.openFolder}
        };

        float syStart = ly + limCardH + 8.0f;
        for (int i = 0; i < numRows; ++i) {
            float y = syStart + i * (rowH + rowGap);
            if (y + rowH < contentTop || y > contentBottom) continue;
            D2D1_RECT_F rr = D2D1::RectF(pad, y, W - pad - (outMaxScroll > 0 ? 6.0f : 0.0f), y + rowH);
            bool hov = isHov(rows[i].action);
            m_mainRt->FillRoundedRectangle(RRect(rr.left, rr.top, rr.right, rr.bottom, 8.0f),
                                           Brush(m_mainRt, hov ? Palette::BgCardHover : Palette::BgCard));

            D2D1_RECT_F ctrlR = rtl
                ? D2D1::RectF(rr.left + 10, rr.top + 10, rr.left + (rows[i].isToggle ? 50.0f : 108.0f), rr.bottom - 10)
                : D2D1::RectF(rr.right - (rows[i].isToggle ? 50.0f : 108.0f), rr.top + 10, rr.right - 10, rr.bottom - 10);

            if (rows[i].isToggle) {
                DrawToggleSwitch(m_mainRt, ctrlR, rows[i].state, hov);
            } else {
                Color bg = (rows[i].action == HitAction::InstallAdminTask && rows[i].state)
                           ? Color(0x2EE58C, 0.22f) : Palette::BgElevated;
                m_mainRt->FillRoundedRectangle(RRect(ctrlR.left, ctrlR.top, ctrlR.right, ctrlR.bottom, 6.0f), Brush(m_mainRt, bg));
                DrawTextStr(m_mainRt, rows[i].btnText ? rows[i].btnText : L"", m_fmtTiny, ctrlR,
                            (rows[i].state ? Palette::Green : Palette::White), rtl, DWRITE_TEXT_ALIGNMENT_CENTER);
            }

            D2D1_RECT_F tR = rtl
                ? D2D1::RectF(ctrlR.right + 10, rr.top + 3, rr.right - 12, rr.top + 22)
                : D2D1::RectF(rr.left + 12, rr.top + 3, ctrlR.left - 10, rr.top + 22);
            D2D1_RECT_F dR = rtl
                ? D2D1::RectF(ctrlR.right + 10, rr.top + 21, rr.right - 12, rr.bottom - 3)
                : D2D1::RectF(rr.left + 12, rr.top + 21, ctrlR.left - 10, rr.bottom - 3);
            DrawTextStr(m_mainRt, rows[i].title, m_fmtBodyBold, tR, Palette::White, rtl, DWRITE_TEXT_ALIGNMENT_LEADING);
            DrawTextStr(m_mainRt, rows[i].desc, m_fmtTiny, dR, Palette::TextSecondary,
                        (i == 8 ? false : rtl), (i == 8 && rtl) ? DWRITE_TEXT_ALIGNMENT_TRAILING : DWRITE_TEXT_ALIGNMENT_LEADING);

            D2D1_RECT_F clipped = rr;
            clipped.top = std::max(rr.top, contentTop);
            clipped.bottom = std::min(rr.bottom, contentBottom);
            if (clipped.bottom > clipped.top) addHit(clipped, rows[i].action);
        }
        m_mainRt->PopAxisAlignedClip();

        if (outMaxScroll > 0.0f) {
            float barH = std::max(24.0f, viewH * (viewH / (viewH + outMaxScroll)));
            float barY = contentTop + (scroll / outMaxScroll) * (viewH - barH);
            m_mainRt->FillRoundedRectangle(RRect(W - pad - 3.5f, barY, W - pad, barY + barH, 1.5f),
                                           Brush(m_mainRt, Palette::Border));
        }
    } else {
        // Tab::About
        D2D1_RECT_F card1 = D2D1::RectF(pad, contentTop, W - pad, contentTop + 132.0f);
        m_mainRt->FillRoundedRectangle(RRect(card1.left, card1.top, card1.right, card1.bottom, 10.0f),
                                       Brush(m_mainRt, Palette::BgCard));
        m_mainRt->DrawRoundedRectangle(RRect(card1.left, card1.top, card1.right, card1.bottom, 10.0f),
                                       Brush(m_mainRt, Palette::BorderActive), 1.0f);

        // Title + Version pill
        DrawTextStr(m_mainRt, S.aboutTitle, m_fmtTitle,
                    D2D1::RectF(card1.left + 14, card1.top + 10, card1.right - 14, card1.top + 36),
                    Palette::White, rtl, rtl ? DWRITE_TEXT_ALIGNMENT_LEADING : DWRITE_TEXT_ALIGNMENT_LEADING);

        // Developer & Version pills
        D2D1_RECT_F devR = D2D1::RectF(card1.left + 14, card1.top + 42, card1.right - 14, card1.top + 64);
        std::wstring devLine = std::wstring(S.aboutDevLabel) + L"  " + kDeveloperName;
        DrawTextStr(m_mainRt, devLine, m_fmtBodyBold, devR, Palette::Green, rtl, DWRITE_TEXT_ALIGNMENT_LEADING);

        D2D1_RECT_F verR = D2D1::RectF(card1.left + 14, card1.top + 64, card1.right - 14, card1.top + 84);
        std::wstring verLine = std::wstring(S.aboutVerLabel) + L"  " + kAppVersion;
        DrawTextStr(m_mainRt, verLine, m_fmtSmall, verR, Palette::Blue, rtl, DWRITE_TEXT_ALIGNMENT_LEADING);

        D2D1_RECT_F descR = D2D1::RectF(card1.left + 14, card1.top + 86, card1.right - 14, card1.bottom - 6);
        DrawTextStr(m_mainRt, S.aboutDesc, m_fmtTiny, descR, Palette::TextSecondary, rtl,
                    DWRITE_TEXT_ALIGNMENT_LEADING, DWRITE_PARAGRAPH_ALIGNMENT_NEAR, true);

        D2D1_RECT_F card2 = D2D1::RectF(pad, card1.bottom + 10.0f, W - pad, contentBottom - 8.0f);
        m_mainRt->FillRoundedRectangle(RRect(card2.left, card2.top, card2.right, card2.bottom, 10.0f),
                                       Brush(m_mainRt, Palette::BgCard));
        m_mainRt->DrawRoundedRectangle(RRect(card2.left, card2.top, card2.right, card2.bottom, 10.0f),
                                       Brush(m_mainRt, Palette::Border), 1.0f);

        DrawTextStr(m_mainRt, S.aboutGoalsTitle, m_fmtBodyBold,
                    D2D1::RectF(card2.left + 14, card2.top + 10, card2.right - 14, card2.top + 32),
                    Palette::White, rtl, DWRITE_TEXT_ALIGNMENT_LEADING);
        DrawTextStr(m_mainRt, S.aboutGoals, m_fmtSmall,
                    D2D1::RectF(card2.left + 14, card2.top + 36, card2.right - 14, card2.bottom - 10),
                    Palette::TextSecondary, rtl, DWRITE_TEXT_ALIGNMENT_LEADING, DWRITE_PARAGRAPH_ALIGNMENT_NEAR, true);
    }

    HRESULT hr = m_mainRt->EndDraw();
    if (hr == D2DERR_RECREATE_TARGET) DiscardMainTarget();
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

    uint64_t effRx = cfg.appsAndWuOnlyMode ? snap.filteredRxSpeed : snap.rxSpeed;
    uint64_t effTx = cfg.appsAndWuOnlyMode ? snap.filteredTxSpeed : snap.txSpeed;
    uint64_t effSinceInstall = cfg.appsAndWuOnlyMode ? snap.filteredSinceInstall : (snap.sinceInstallRx + snap.sinceInstallTx);
    LimitState limState = ComputeLimitState(cfg, snap.sinceInstallRx + snap.sinceInstallTx);

    m_widgetRt->BeginDraw();
    m_widgetRt->Clear(ToD2D(Palette::BgMain));

    Color borderCol = (limState == LimitState::Reached) ? Palette::Red
                      : (hovered || limState == LimitState::Active ? Palette::Green : Palette::Border);
    m_widgetRt->FillRoundedRectangle(RRect(1, 1, W - 1, H - 1, 12.0f), Brush(m_widgetRt, Palette::BgHeader));
    m_widgetRt->DrawRoundedRectangle(RRect(1, 1, W - 1, H - 1, 12.0f), Brush(m_widgetRt, borderCol), 1.4f);

    float stripX = rtl ? (W - 6.0f) : 2.0f;
    Color stripCol = (limState == LimitState::Reached) ? Palette::Red : (cfg.monitoring ? Palette::Green : Palette::Amber);
    m_widgetRt->FillRoundedRectangle(RRect(stripX, 10.0f, stripX + 4.0f, H - 10.0f, 2.0f), Brush(m_widgetRt, stripCol));

    std::wstring dl = L"↓ " + FormatSpeed(effRx, cfg.speedInBits);
    std::wstring ul = L"↑ " + FormatSpeed(effTx, cfg.speedInBits);
    DrawTextWithHalo(m_widgetRt, dl, m_fmtWidgetBig, D2D1::RectF(12, 7, 140, 30),
                     limState, false, DWRITE_TEXT_ALIGNMENT_LEADING, true);
    DrawTextWithHalo(m_widgetRt, ul, m_fmtSmall, D2D1::RectF(138, 8, W - 32, 29),
                     limState, false, DWRITE_TEXT_ALIGNMENT_TRAILING, false);

    D2D1_RECT_F openBtn = D2D1::RectF(W - 30, 8, W - 10, 28);
    if (hovered) {
        m_widgetRt->FillRoundedRectangle(RRect(openBtn.left, openBtn.top, openBtn.right, openBtn.bottom, 5.0f),
                                         Brush(m_widgetRt, Palette::BgCardHover));
    }
    DrawTextStr(m_widgetRt, L"⤢", m_fmtSmall, openBtn, Palette::TextSecondary, false, DWRITE_TEXT_ALIGNMENT_CENTER);
    m_widgetHits.push_back({openBtn, HitAction::WidgetOpenMain, 0, L""});

    std::wstring bottomInfo;
    if (cfg.cutoffActive) {
        bottomInfo = S.statusCutoff;
    } else if (!snap.apps.empty() && (snap.apps[0].rxSpeed > 0 || snap.apps[0].txSpeed > 0)) {
        bottomInfo = snap.apps[0].displayName + L" • " + FormatBytes(effSinceInstall, cfg.lang);
    } else {
        bottomInfo = std::wstring(S.sinceInstall) + L": " + FormatBytes(effSinceInstall, cfg.lang);
    }

    DrawTextWithHalo(m_widgetRt, bottomInfo, m_fmtTiny, D2D1::RectF(12, 36, W - 76, H - 8),
                     limState, rtl, rtl ? DWRITE_TEXT_ALIGNMENT_TRAILING : DWRITE_TEXT_ALIGNMENT_LEADING, false);

    DrawSparkline(m_widgetRt, D2D1::RectF(W - 72, 36, W - 12, H - 8), snap.rxHistory, snap.txHistory, 24);

    if (m_widgetRt->EndDraw() == D2DERR_RECREATE_TARGET) DiscardWidgetTarget();
}

void UiRenderer::RenderTaskbarWidget(HWND hwnd,
                                     const TrafficSnapshot& snap,
                                     const AppConfig& cfg,
                                     bool hovered) {
    if (!EnsureTaskbarTarget(hwnd)) return;
    D2D1_SIZE_F sz = m_taskbarRt->GetSize();
    const float W = sz.width;
    const float H = sz.height;

    uint64_t effRx = cfg.appsAndWuOnlyMode ? snap.filteredRxSpeed : snap.rxSpeed;
    uint64_t effTx = cfg.appsAndWuOnlyMode ? snap.filteredTxSpeed : snap.txSpeed;
    uint64_t effSinceInstall = cfg.appsAndWuOnlyMode ? snap.filteredSinceInstall : (snap.sinceInstallRx + snap.sinceInstallTx);
    LimitState limState = ComputeLimitState(cfg, snap.sinceInstallRx + snap.sinceInstallTx);

    m_taskbarRt->BeginDraw();
    // Blend cleanly into Windows 11 dark taskbar
    m_taskbarRt->Clear(ToD2D(Color(0x161B22)));

    Color borderCol = (limState == LimitState::Reached) ? Palette::Red
                      : (limState == LimitState::Active ? Color(0x2EE58C, 0.70f)
                         : (hovered ? Color(0xFFFFFF, 0.25f) : Color(0xFFFFFF, 0.10f)));
    m_taskbarRt->FillRoundedRectangle(RRect(1, 1, W - 1, H - 1, 7.0f),
                                      Brush(m_taskbarRt, hovered ? Color(0x222A36) : Color(0x181E27)));
    m_taskbarRt->DrawRoundedRectangle(RRect(1, 1, W - 1, H - 1, 7.0f), Brush(m_taskbarRt, borderCol), 1.0f);

    // Status dot
    Color dotCol = (limState == LimitState::Reached) ? Palette::Red : (cfg.monitoring ? Palette::Green : Palette::Amber);
    m_taskbarRt->FillEllipse(D2D1::Ellipse(D2D1::Point2F(10.0f, H * 0.5f), 3.5f, 3.5f), Brush(m_taskbarRt, dotCol));

    std::wstring line1 = L"↓ " + FormatSpeed(effRx, cfg.speedInBits) + L"   ↑ " + FormatSpeed(effTx, cfg.speedInBits);
    std::wstring line2 = FormatBytes(effSinceInstall, cfg.lang) +
                         (cfg.limitEnabled ? (L" / " + FormatBytes(cfg.limitBytes, cfg.lang)) : L"");

    DrawTextWithHalo(m_taskbarRt, line1, m_fmtSmall, D2D1::RectF(18, 2, W - 8, H * 0.55f),
                     limState, false, DWRITE_TEXT_ALIGNMENT_LEADING, true);
    DrawTextWithHalo(m_taskbarRt, line2, m_fmtTiny, D2D1::RectF(18, H * 0.48f, W - 8, H - 2),
                     limState, false, DWRITE_TEXT_ALIGNMENT_LEADING, false);

    if (m_taskbarRt->EndDraw() == D2DERR_RECREATE_TARGET) DiscardTaskbarTarget();
}

} // namespace nv
