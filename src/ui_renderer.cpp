#include "ui_renderer.h"
#include <algorithm>
#include <cmath>

namespace nv {

template <typename T>
static void SafeRelease(T*& p) {
    if (p) { p->Release(); p = nullptr; }
}

static D2D1_COLOR_F ToD2D(Color c) { return D2D1::ColorF(c.r, c.g, c.b, c.a); }

static D2D1_ROUNDED_RECT RRect(float l, float t, float r, float b, float rx) {
    return D2D1::RoundedRect(D2D1::RectF(l, t, r, b), rx, rx);
}

UiRenderer::UiRenderer() = default;
UiRenderer::~UiRenderer() { Shutdown(); }

bool UiRenderer::InitFactory() {
    if (FAILED(D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, &m_d2dFactory))) return false;
    if (FAILED(DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory),
                                   reinterpret_cast<IUnknown**>(&m_dwriteFactory)))) return false;

    IDWriteFontCollection* sysFonts = nullptr;
    if (SUCCEEDED(m_dwriteFactory->GetSystemFontCollection(&sysFonts, TRUE)) && sysFonts) {
        UINT32 idx = 0; BOOL exists = FALSE;
        if (SUCCEEDED(sysFonts->FindFamilyName(L"Peyda", &idx, &exists)) && exists) m_fontFamily = L"Peyda";
        else m_fontFamily = L"Segoe UI";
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
    ok &= makeFmt(15.5f, DWRITE_FONT_WEIGHT_BOLD, &m_fmtTitle);
    ok &= makeFmt(22.0f, DWRITE_FONT_WEIGHT_BOLD, &m_fmtHeroSpeed);
    ok &= makeFmt(13.5f, DWRITE_FONT_WEIGHT_SEMI_BOLD, &m_fmtSubSpeed);
    ok &= makeFmt(13.0f, DWRITE_FONT_WEIGHT_SEMI_BOLD, &m_fmtHeading);
    ok &= makeFmt(11.8f, DWRITE_FONT_WEIGHT_REGULAR, &m_fmtBody);
    ok &= makeFmt(11.8f, DWRITE_FONT_WEIGHT_SEMI_BOLD, &m_fmtBodyBold);
    ok &= makeFmt(10.5f, DWRITE_FONT_WEIGHT_REGULAR, &m_fmtSmall);
    ok &= makeFmt(9.2f,  DWRITE_FONT_WEIGHT_MEDIUM, &m_fmtTiny);
    ok &= makeFmt(12.5f, DWRITE_FONT_WEIGHT_BOLD, &m_fmtWidgetBig);
    return ok;
}

void UiRenderer::Shutdown() {
    DiscardMainTarget();
    DiscardWidgetTarget();
    DiscardTaskbarTarget();
    SafeRelease(m_fmtTitle); SafeRelease(m_fmtHeroSpeed); SafeRelease(m_fmtSubSpeed);
    SafeRelease(m_fmtHeading); SafeRelease(m_fmtBody); SafeRelease(m_fmtBodyBold);
    SafeRelease(m_fmtSmall); SafeRelease(m_fmtTiny); SafeRelease(m_fmtWidgetBig);
    SafeRelease(m_dwriteFactory); SafeRelease(m_d2dFactory);
}

bool UiRenderer::EnsureMainTarget(HWND hwnd) {
    if (m_mainRt) return true;
    RECT rc{}; GetClientRect(hwnd, &rc);
    D2D1_SIZE_U sz = D2D1::SizeU(std::max(1L, rc.right - rc.left), std::max(1L, rc.bottom - rc.top));
    if (FAILED(m_d2dFactory->CreateHwndRenderTarget(D2D1::RenderTargetProperties(),
                                                    D2D1::HwndRenderTargetProperties(hwnd, sz), &m_mainRt))) return false;
    m_mainRt->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_CLEARTYPE);
    m_mainRt->CreateSolidColorBrush(ToD2D(Palette::White), &m_scratchBrush);
    float dx = 96.0f, dy = 96.0f;
    m_mainRt->GetDpi(&dx, &dy);
    int wantW = MulDiv(452, static_cast<int>(dx), 96);
    int wantH = MulDiv(720, static_cast<int>(dy), 96);
    if ((rc.right - rc.left) != wantW || (rc.bottom - rc.top) != wantH) {
        RECT wa{}; SystemParametersInfoW(SPI_GETWORKAREA, 0, &wa, 0);
        int nx = wa.left + ((wa.right - wa.left) - wantW) / 2;
        int ny = wa.top + ((wa.bottom - wa.top) - wantH) / 2;
        SetWindowPos(hwnd, nullptr, nx, ny, wantW, wantH, SWP_NOZORDER | SWP_NOACTIVATE);
        m_mainRt->Resize(D2D1::SizeU(wantW, wantH));
    }
    return true;
}
void UiRenderer::ResizeMain(UINT width, UINT height) { if (m_mainRt) m_mainRt->Resize(D2D1::SizeU(std::max(1U, width), std::max(1U, height))); }
void UiRenderer::DiscardMainTarget() { SafeRelease(m_scratchBrush); SafeRelease(m_mainRt); }

bool UiRenderer::EnsureWidgetTarget(HWND hwnd) {
    if (m_widgetRt) return true;
    RECT rc{}; GetClientRect(hwnd, &rc);
    D2D1_SIZE_U sz = D2D1::SizeU(std::max(1L, rc.right - rc.left), std::max(1L, rc.bottom - rc.top));
    if (FAILED(m_d2dFactory->CreateHwndRenderTarget(D2D1::RenderTargetProperties(),
                                                    D2D1::HwndRenderTargetProperties(hwnd, sz), &m_widgetRt))) return false;
    m_widgetRt->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_CLEARTYPE);
    m_widgetRt->CreateSolidColorBrush(ToD2D(Palette::White), &m_widgetBrush);
    float dx = 96.0f, dy = 96.0f;
    m_widgetRt->GetDpi(&dx, &dy);
    int wantW = MulDiv(284, static_cast<int>(dx), 96);
    int curH = std::max<int>(MulDiv(80, static_cast<int>(dy), 96), rc.bottom - rc.top);
    if ((rc.right - rc.left) != wantW || (rc.bottom - rc.top) != curH) {
        SetWindowPos(hwnd, nullptr, 0, 0, wantW, curH, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
        m_widgetRt->Resize(D2D1::SizeU(wantW, curH));
    }
    return true;
}
void UiRenderer::ResizeWidget(UINT width, UINT height) { if (m_widgetRt) m_widgetRt->Resize(D2D1::SizeU(std::max(1U, width), std::max(1U, height))); }
void UiRenderer::DiscardWidgetTarget() { SafeRelease(m_widgetBrush); SafeRelease(m_widgetRt); }

bool UiRenderer::EnsureTaskbarTarget(HWND hwnd) {
    if (m_taskbarRt) return true;
    RECT rc{}; GetClientRect(hwnd, &rc);
    D2D1_SIZE_U sz = D2D1::SizeU(std::max(1L, rc.right - rc.left), std::max(1L, rc.bottom - rc.top));
    if (FAILED(m_d2dFactory->CreateHwndRenderTarget(D2D1::RenderTargetProperties(),
                                                    D2D1::HwndRenderTargetProperties(hwnd, sz), &m_taskbarRt))) return false;
    m_taskbarRt->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_CLEARTYPE);
    m_taskbarRt->CreateSolidColorBrush(ToD2D(Palette::White), &m_taskbarBrush);
    return true;
}
void UiRenderer::ResizeTaskbar(UINT width, UINT height) { if (m_taskbarRt) m_taskbarRt->Resize(D2D1::SizeU(std::max(1U, width), std::max(1U, height))); }
void UiRenderer::DiscardTaskbarTarget() { SafeRelease(m_taskbarBrush); SafeRelease(m_taskbarRt); }

D2D1_SIZE_F UiRenderer::GetTargetDpi(HWND) {
    float dx = 96.0f, dy = 96.0f;
    if (m_mainRt) m_mainRt->GetDpi(&dx, &dy);
    else if (m_d2dFactory) {
        m_d2dFactory->ReloadSystemMetrics();
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wdeprecated-declarations"
        m_d2dFactory->GetDesktopDpi(&dx, &dy);
#pragma GCC diagnostic pop
    }
    return D2D1::SizeF(dx > 0 ? dx : 96.0f, dy > 0 ? dy : 96.0f);
}

D2D1_SIZE_F UiRenderer::GetMainDipSize(HWND hwnd) {
    if (m_mainRt) return m_mainRt->GetSize();
    RECT rc{}; GetClientRect(hwnd, &rc);
    auto dpi = GetTargetDpi(hwnd);
    return D2D1::SizeF((rc.right - rc.left) * 96.0f / dpi.width, (rc.bottom - rc.top) * 96.0f / dpi.height);
}

D2D1_SIZE_F UiRenderer::GetWidgetDipSize(HWND hwnd) {
    if (m_widgetRt) return m_widgetRt->GetSize();
    RECT rc{}; GetClientRect(hwnd, &rc);
    auto dpi = GetTargetDpi(hwnd);
    return D2D1::SizeF((rc.right - rc.left) * 96.0f / dpi.width, (rc.bottom - rc.top) * 96.0f / dpi.height);
}

ID2D1SolidColorBrush* UiRenderer::Brush(ID2D1HwndRenderTarget* rt, Color c) {
    ID2D1SolidColorBrush* b = m_scratchBrush;
    if (rt == m_widgetRt) b = m_widgetBrush;
    else if (rt == m_taskbarRt) b = m_taskbarBrush;
    if (b) b->SetColor(ToD2D(c));
    return b;
}

void UiRenderer::DrawTextStr(ID2D1HwndRenderTarget* rt, const std::wstring& text, IDWriteTextFormat* fmt,
                             D2D1_RECT_F rect, Color color, bool rtl,
                             DWRITE_TEXT_ALIGNMENT align, DWRITE_PARAGRAPH_ALIGNMENT valign, bool wrap) {
    if (!m_dwriteFactory || !fmt || text.empty()) return;
    float w = std::max(1.0f, rect.right - rect.left);
    float h = std::max(1.0f, rect.bottom - rect.top);
    IDWriteTextLayout* layout = nullptr;
    if (FAILED(m_dwriteFactory->CreateTextLayout(text.c_str(), static_cast<UINT32>(text.size()),
                                                 fmt, w, h, &layout)) || !layout) return;
    layout->SetWordWrapping(wrap ? DWRITE_WORD_WRAPPING_WRAP : DWRITE_WORD_WRAPPING_NO_WRAP);
    layout->SetReadingDirection(rtl ? DWRITE_READING_DIRECTION_RIGHT_TO_LEFT : DWRITE_READING_DIRECTION_LEFT_TO_RIGHT);
    layout->SetTextAlignment(align);
    layout->SetParagraphAlignment(valign);
    rt->DrawTextLayout(D2D1::Point2F(rect.left, rect.top), layout, Brush(rt, color), D2D1_DRAW_TEXT_OPTIONS_CLIP);
    layout->Release();
}

void UiRenderer::DrawTextWithHalo(ID2D1HwndRenderTarget* rt, const std::wstring& text, IDWriteTextFormat* fmt,
                                  D2D1_RECT_F rect, LimitState limitState, bool rtl,
                                  DWRITE_TEXT_ALIGNMENT align, bool drawUnderlineHalo) {
    if (!m_dwriteFactory || !fmt || text.empty()) return;
    float w = std::max(1.0f, rect.right - rect.left);
    float h = std::max(1.0f, rect.bottom - rect.top);
    IDWriteTextLayout* layout = nullptr;
    if (FAILED(m_dwriteFactory->CreateTextLayout(text.c_str(), static_cast<UINT32>(text.size()),
                                                 fmt, w, h, &layout)) || !layout) return;
    layout->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
    layout->SetReadingDirection(rtl ? DWRITE_READING_DIRECTION_RIGHT_TO_LEFT : DWRITE_READING_DIRECTION_LEFT_TO_RIGHT);
    layout->SetTextAlignment(align);
    layout->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);

    if (limitState != LimitState::None) {
        uint32_t hex = (limitState == LimitState::Reached) ? 0xEF4444 : 0x2EE58C;
        DWRITE_TEXT_METRICS tm{};
        if (SUCCEEDED(layout->GetMetrics(&tm))) {
            float gx1 = rect.left + tm.left;
            float gx2 = gx1 + std::min(w, tm.widthIncludingTrailingWhitespace);
            float gy2 = rect.top + tm.top + tm.height;
            if (gx2 > gx1 + 4.0f) {
                rt->FillRoundedRectangle(RRect(gx1 - 4.0f, gy2 - 8.0f, gx2 + 4.0f, gy2 + 3.0f, 5.0f),
                                         Brush(rt, Color(hex, 0.16f)));
                if (drawUnderlineHalo) {
                    rt->FillRoundedRectangle(RRect(gx1, gy2 - 1.5f, gx2, gy2 + 1.5f, 1.5f),
                                             Brush(rt, Color(hex, 0.55f)));
                }
            }
        }
        const float offsets[3][2] = {{0.0f, 2.2f}, {-1.0f, 1.2f}, {1.0f, 1.2f}};
        const float alphas[3] = {0.18f, 0.14f, 0.14f};
        for (int i = 0; i < 3; ++i) {
            rt->DrawTextLayout(D2D1::Point2F(rect.left + offsets[i][0], rect.top + offsets[i][1]),
                               layout, Brush(rt, Color(hex, alphas[i])), D2D1_DRAW_TEXT_OPTIONS_CLIP);
        }
    }
    rt->DrawTextLayout(D2D1::Point2F(rect.left, rect.top), layout, Brush(rt, Palette::White), D2D1_DRAW_TEXT_OPTIONS_CLIP);
    layout->Release();
}

void UiRenderer::DrawSparkline(ID2D1HwndRenderTarget* rt, D2D1_RECT_F rect,
                               const std::vector<uint64_t>& rx, const std::vector<uint64_t>& tx, int count) {
    if (rx.empty() || count < 2) return;
    int n = std::min<int>(count, static_cast<int>(rx.size()));
    int startIdx = static_cast<int>(rx.size()) - n;
    uint64_t maxVal = 1024;
    for (int i = startIdx; i < (int)rx.size(); ++i) {
        if (rx[i] > maxVal) maxVal = rx[i];
        if (i < (int)tx.size() && tx[i] > maxVal) maxVal = tx[i];
    }
    float w = rect.right - rect.left, h = rect.bottom - rect.top;
    float stepX = w / static_cast<float>(n - 1);

    ID2D1PathGeometry* areaGeo = nullptr;
    ID2D1PathGeometry* lineGeo = nullptr;
    if (SUCCEEDED(m_d2dFactory->CreatePathGeometry(&areaGeo)) && SUCCEEDED(m_d2dFactory->CreatePathGeometry(&lineGeo))) {
        ID2D1GeometrySink* aSink = nullptr; ID2D1GeometrySink* lSink = nullptr;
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
            aSink->EndFigure(D2D1_FIGURE_END_CLOSED); lSink->EndFigure(D2D1_FIGURE_END_OPEN);
            aSink->Close(); lSink->Close();
        }
        SafeRelease(aSink); SafeRelease(lSink);
        rt->FillGeometry(areaGeo, Brush(rt, Color(0x2EE58C, 0.14f)));
        rt->DrawGeometry(lineGeo, Brush(rt, Palette::Green), 1.6f);
        SafeRelease(areaGeo); SafeRelease(lineGeo);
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
                sink->EndFigure(D2D1_FIGURE_END_OPEN); sink->Close();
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
    rt->FillEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy), knobR, knobR), Brush(rt, on ? Palette::BgHeader : Palette::White));
}

void UiRenderer::DrawCheckbox(ID2D1HwndRenderTarget* rt, D2D1_RECT_F rect, bool checked, bool hovered) {
    rt->FillRoundedRectangle(RRect(rect.left, rect.top, rect.right, rect.bottom, 5.0f),
                             Brush(rt, checked ? Palette::Green : (hovered ? Palette::BgElevated : Palette::BgHeader)));
    if (!checked) {
        rt->DrawRoundedRectangle(RRect(rect.left, rect.top, rect.right, rect.bottom, 5.0f),
                                 Brush(rt, Palette::Border), 1.2f);
    } else {
        DrawTextStr(rt, L"✓", m_fmtSmall, rect, Palette::BgHeader, false, DWRITE_TEXT_ALIGNMENT_CENTER);
    }
}

void UiRenderer::DrawEyeIcon(ID2D1HwndRenderTarget* rt, D2D1_RECT_F rect, bool hidden, bool hovered) {
    float cx = (rect.left + rect.right) * 0.5f;
    float cy = (rect.top + rect.bottom) * 0.5f;
    if (hovered) {
        rt->FillRoundedRectangle(RRect(rect.left, rect.top, rect.right, rect.bottom, 4.0f),
                                 Brush(rt, Palette::BgElevated));
    }
    Color col = hidden ? Palette::Amber : (hovered ? Palette::Green : Palette::TextSecondary);
    rt->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy), 6.2f, 3.6f), Brush(rt, col), 1.3f);
    rt->FillEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy), 2.0f, 2.0f), Brush(rt, col));
    if (hidden) {
        rt->DrawLine(D2D1::Point2F(cx - 5.5f, cy + 4.5f), D2D1::Point2F(cx + 5.5f, cy - 4.5f),
                     Brush(rt, Palette::RedBright), 1.5f);
    }
}

void UiRenderer::DrawTelegramIcon(ID2D1HwndRenderTarget* rt, D2D1_RECT_F rect, Color col) {
    float cx = (rect.left + rect.right) * 0.5f;
    float cy = (rect.top + rect.bottom) * 0.5f;
    ID2D1PathGeometry* geo = nullptr;
    if (SUCCEEDED(m_d2dFactory->CreatePathGeometry(&geo))) {
        ID2D1GeometrySink* sink = nullptr;
        if (SUCCEEDED(geo->Open(&sink))) {
            sink->BeginFigure(D2D1::Point2F(cx - 7.0f, cy), D2D1_FIGURE_BEGIN_FILLED);
            sink->AddLine(D2D1::Point2F(cx + 7.0f, cy - 5.5f));
            sink->AddLine(D2D1::Point2F(cx + 4.0f, cy + 6.0f));
            sink->AddLine(D2D1::Point2F(cx - 0.5f, cy + 2.0f));
            sink->AddLine(D2D1::Point2F(cx - 3.0f, cy + 4.0f));
            sink->AddLine(D2D1::Point2F(cx - 2.5f, cy + 0.5f));
            sink->EndFigure(D2D1_FIGURE_END_CLOSED);
            sink->Close();
        }
        SafeRelease(sink);
        rt->FillGeometry(geo, Brush(rt, col));
        SafeRelease(geo);
    }
}

void UiRenderer::DrawGitHubIcon(ID2D1HwndRenderTarget* rt, D2D1_RECT_F rect, Color col) {
    float cx = (rect.left + rect.right) * 0.5f;
    float cy = (rect.top + rect.bottom) * 0.5f;
    rt->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy), 7.5f, 7.5f), Brush(rt, col), 1.4f);
    // Stylized commit/repo branch inside circle
    rt->DrawLine(D2D1::Point2F(cx - 2.5f, cy - 3.5f), D2D1::Point2F(cx - 2.5f, cy + 3.5f), Brush(rt, col), 1.5f);
    rt->DrawLine(D2D1::Point2F(cx - 2.5f, cy + 1.0f), D2D1::Point2F(cx + 2.5f, cy - 2.0f), Brush(rt, col), 1.4f);
    rt->FillEllipse(D2D1::Ellipse(D2D1::Point2F(cx - 2.5f, cy - 3.5f), 1.8f, 1.8f), Brush(rt, col));
    rt->FillEllipse(D2D1::Ellipse(D2D1::Point2F(cx + 2.5f, cy - 2.0f), 1.8f, 1.8f), Brush(rt, col));
    rt->FillEllipse(D2D1::Ellipse(D2D1::Point2F(cx - 2.5f, cy + 3.5f), 1.8f, 1.8f), Brush(rt, col));
}

void UiRenderer::DrawAppRow(ID2D1HwndRenderTarget* rt, D2D1_RECT_F rr, const ProcessUsage& a,
                            uint64_t normDenom, const AppConfig& cfg, const Strings& S, bool rtl,
                            const UiRenderState& uiState, int rowIdx, std::vector<HitRegion>& hits) {
    auto isHov = [&](HitAction act) {
        return uiState.hoveredAction == act && uiState.hoveredKey == a.exeKey;
    };
    bool rowHov = (uiState.hoveredAction == HitAction::OpenAppFolder && uiState.hoveredPayload == rowIdx);

    rt->FillRoundedRectangle(RRect(rr.left, rr.top, rr.right, rr.bottom, 8.0f),
                             Brush(rt, rowHov ? Palette::BgCardHover : Palette::BgCard));
    Color rowBorder = a.rule.blocked ? Color(0xEF4444, 0.55f)
                      : ((a.rule.dlLimitKbps > 0 || a.rule.ulLimitKbps > 0) ? Color(0xFBBF24, 0.45f)
                         : (a.isActiveNow ? Color(0x2EE58C, 0.30f) : Palette::Border));
    rt->DrawRoundedRectangle(RRect(rr.left, rr.top, rr.right, rr.bottom, 8.0f), Brush(rt, rowBorder), 1.0f);

    float rowH = rr.bottom - rr.top;
    float avSz = 30.0f;
    float avX = rtl ? (rr.right - 9.0f - avSz) : (rr.left + 9.0f);
    float avY = rr.top + (rowH - avSz) * 0.5f;
    Color avCol = a.rule.blocked ? Palette::Red : (a.isWindowsUpdate ? Palette::Amber : (a.isService ? Palette::Blue : Palette::Green));
    rt->FillRoundedRectangle(RRect(avX, avY, avX + avSz, avY + avSz, 8.0f),
                             Brush(rt, Color(avCol.r, avCol.g, avCol.b, 0.16f)));
    std::wstring letter = a.displayName.empty() ? L"A" : a.displayName.substr(0, 1);
    DrawTextStr(rt, letter, m_fmtHeading, D2D1::RectF(avX, avY, avX + avSz, avY + avSz),
                avCol, false, DWRITE_TEXT_ALIGNMENT_CENTER);

    // 3 compact inline action buttons: ★ (Pin) | ⚡ (Speed Cap) | 🔒 (Block)
    const float btnW = 24.0f, btnH = 22.0f, btnGap = 4.0f;
    float btnTop = rr.top + 6.0f;
    float bStart = rtl ? (rr.left + 8.0f) : (rr.right - 8.0f - (3 * btnW + 2 * btnGap));

    D2D1_RECT_F rBlk = {bStart, btnTop, bStart + btnW, btnTop + btnH};
    D2D1_RECT_F rCap = {bStart + btnW + btnGap, btnTop, bStart + 2 * btnW + btnGap, btnTop + btnH};
    D2D1_RECT_F rPin = {bStart + 2 * (btnW + btnGap), btnTop, bStart + 3 * btnW + 2 * btnGap, btnTop + btnH};

    // Block button
    rt->FillRoundedRectangle(RRect(rBlk.left, rBlk.top, rBlk.right, rBlk.bottom, 5.0f),
                             Brush(rt, a.rule.blocked ? Color(0xEF4444, 0.28f)
                                                      : (isHov(HitAction::ToggleBlockApp) ? Palette::BgElevated : Palette::BgHeader)));
    DrawTextStr(rt, a.rule.blocked ? L"🔒" : L"🔓", m_fmtTiny, rBlk,
                a.rule.blocked ? Palette::RedBright : Palette::TextSecondary, false, DWRITE_TEXT_ALIGNMENT_CENTER);
    hits.push_back({rBlk, HitAction::ToggleBlockApp, rowIdx, a.exeKey});

    // Speed Cap button
    bool hasCap = (a.rule.dlLimitKbps > 0 || a.rule.ulLimitKbps > 0);
    rt->FillRoundedRectangle(RRect(rCap.left, rCap.top, rCap.right, rCap.bottom, 5.0f),
                             Brush(rt, hasCap ? Color(0xFBBF24, 0.24f)
                                              : (isHov(HitAction::OpenSpeedCapModal) ? Palette::BgElevated : Palette::BgHeader)));
    DrawTextStr(rt, L"⚡", m_fmtTiny, rCap, hasCap ? Palette::Amber : Palette::TextSecondary, false, DWRITE_TEXT_ALIGNMENT_CENTER);
    hits.push_back({rCap, HitAction::OpenSpeedCapModal, rowIdx, a.exeKey});

    // Pin / Watchlist Star button
    rt->FillRoundedRectangle(RRect(rPin.left, rPin.top, rPin.right, rPin.bottom, 5.0f),
                             Brush(rt, a.rule.pinned ? Color(0x2EE58C, 0.24f)
                                                     : (isHov(HitAction::TogglePinApp) ? Palette::BgElevated : Palette::BgHeader)));
    DrawTextStr(rt, a.rule.pinned ? L"★" : L"☆", m_fmtSmall, rPin,
                a.rule.pinned ? Palette::Green : Palette::TextSecondary, false, DWRITE_TEXT_ALIGNMENT_CENTER);
    hits.push_back({rPin, HitAction::TogglePinApp, rowIdx, a.exeKey});

    // Speed & Today total below/beside buttons
    std::wstring speedStr;
    if (a.rule.blocked) {
        speedStr = S.blockedBadge;
    } else if (a.rxSpeed > 0 || a.txSpeed > 0) {
        speedStr = L"↓ " + FormatSpeed(a.rxSpeed, cfg.speedInBits);
        if (a.txSpeed > 0) speedStr += L" | ↑ " + FormatSpeed(a.txSpeed, cfg.speedInBits);
    } else if (a.activeConns > 0) {
        wchar_t cb[32]; swprintf_s(cb, L"%d %s", a.activeConns, S.activeConnLabel);
        speedStr = cb;
    } else {
        speedStr = L"Idle";
    }
    uint64_t appTot = a.todayRx + a.todayTx;
    std::wstring totStr = (appTot > 0) ? FormatBytes(appTot) : L"—";
    if (hasCap && !a.rule.blocked) {
        wchar_t capBuf[48];
        if (a.rule.dlLimitKbps > 0) swprintf_s(capBuf, L"⚡%lluK  %s", (unsigned long long)a.rule.dlLimitKbps, totStr.c_str());
        else swprintf_s(capBuf, L"⚡↑%lluK  %s", (unsigned long long)a.rule.ulLimitKbps, totStr.c_str());
        totStr = capBuf;
    }

    if (rtl) {
        float textLeft = rPin.right + 8.0f;
        float textRight = avX - 8.0f;
        float midX = textLeft + 92.0f;
        DrawTextStr(rt, a.displayName, m_fmtBodyBold, D2D1::RectF(midX, rr.top + 5, textRight, rr.top + 25),
                    Palette::White, true, DWRITE_TEXT_ALIGNMENT_LEADING);
        DrawTextStr(rt, a.subtitle, m_fmtTiny, D2D1::RectF(midX, rr.top + 26, textRight, rr.bottom - 7),
                    Palette::TextSecondary, false, DWRITE_TEXT_ALIGNMENT_TRAILING);
        DrawTextStr(rt, speedStr, m_fmtTiny, D2D1::RectF(rr.left + 8, rr.top + 30, rr.left + 124, rr.bottom - 6),
                    a.rule.blocked ? Palette::RedBright : (a.rxSpeed > 0 ? Palette::Green : Palette::TextSecondary),
                    a.rule.blocked, DWRITE_TEXT_ALIGNMENT_LEADING);
        DrawTextStr(rt, totStr, m_fmtTiny, D2D1::RectF(textLeft, rr.top + 6, midX - 4, rr.top + 25),
                    hasCap ? Palette::Amber : Palette::TextSecondary, false, DWRITE_TEXT_ALIGNMENT_LEADING);
    } else {
        float textLeft = avX + avSz + 8.0f;
        float textRight = rBlk.left - 8.0f;
        float midX = textRight - 96.0f;
        DrawTextStr(rt, a.displayName, m_fmtBodyBold, D2D1::RectF(textLeft, rr.top + 5, midX, rr.top + 25),
                    Palette::White, false, DWRITE_TEXT_ALIGNMENT_LEADING);
        DrawTextStr(rt, a.subtitle, m_fmtTiny, D2D1::RectF(textLeft, rr.top + 26, midX, rr.bottom - 7),
                    Palette::TextSecondary, false, DWRITE_TEXT_ALIGNMENT_LEADING);
        DrawTextStr(rt, speedStr, m_fmtTiny, D2D1::RectF(rr.right - 130, rr.top + 30, rr.right - 8, rr.bottom - 6),
                    a.rule.blocked ? Palette::RedBright : (a.rxSpeed > 0 ? Palette::Green : Palette::TextSecondary),
                    false, DWRITE_TEXT_ALIGNMENT_TRAILING);
        DrawTextStr(rt, totStr, m_fmtTiny, D2D1::RectF(midX + 4, rr.top + 6, textRight, rr.top + 25),
                    hasCap ? Palette::Amber : Palette::TextSecondary, false, DWRITE_TEXT_ALIGNMENT_TRAILING);
    }

    float bf = (appTot > 0 && normDenom > 0) ? std::clamp(static_cast<float>(appTot) / static_cast<float>(normDenom), 0.02f, 1.0f) : 0.0f;
    if (bf > 0.0f) {
        float barW = (rr.right - rr.left - 16.0f) * bf;
        float bx1 = rtl ? (rr.right - 8.0f - barW) : (rr.left + 8.0f);
        float bx2 = rtl ? (rr.right - 8.0f) : (rr.left + 8.0f + barW);
        rt->FillRoundedRectangle(RRect(bx1, rr.bottom - 3.2f, bx2, rr.bottom - 1.2f, 1.0f), Brush(rt, avCol));
    }

    if (!a.exePath.empty()) {
        // Clicking row name area opens folder
        D2D1_RECT_F clickArea = rtl
            ? D2D1::RectF(rPin.right + 4, rr.top, rr.right, rr.bottom)
            : D2D1::RectF(rr.left, rr.top, rBlk.left - 4, rr.bottom);
        hits.push_back({clickArea, HitAction::OpenAppFolder, rowIdx, a.exePath});
    }
}

void UiRenderer::RenderMain(HWND hwnd, const TrafficSnapshot& snap, const AppConfig& cfg,
                            UiRenderState& uiState, const UpdateInfo& updInfo) {
    if (!EnsureMainTarget(hwnd)) return;

    m_mainHits.clear();
    const bool rtl = IsRtlLang(cfg.lang);
    const Strings& S = GetStrings(cfg.lang);
    D2D1_SIZE_F sz = m_mainRt->GetSize();
    const float W = sz.width;
    const float H = sz.height;
    const float pad = 16.0f;

    LimitState limState = ComputeLimitState(cfg, snap);

    auto isHov = [&](HitAction a, int p = 0) { return uiState.hoveredAction == a && uiState.hoveredPayload == p; };
    auto addHit = [&](D2D1_RECT_F r, HitAction a, int p = 0, const std::wstring& key = L"") {
        m_mainHits.push_back({r, a, p, key});
    };

    m_mainRt->BeginDraw();
    m_mainRt->Clear(ToD2D(Palette::BgMain));

    if (cfg.monitoring || limState == LimitState::Reached) {
        Color glowTop = (limState == LimitState::Reached) ? Color(0xEF4444, 0.18f) : Color(0x2EE58C, 0.13f);
        D2D1_GRADIENT_STOP stops[2] = {{0.0f, ToD2D(glowTop)}, {1.0f, ToD2D(Color(0x0D1524, 0.0f))}};
        ID2D1GradientStopCollection* gsc = nullptr;
        if (SUCCEEDED(m_mainRt->CreateGradientStopCollection(stops, 2, &gsc)) && gsc) {
            ID2D1LinearGradientBrush* lgb = nullptr;
            if (SUCCEEDED(m_mainRt->CreateLinearGradientBrush(
                    D2D1::LinearGradientBrushProperties(D2D1::Point2F(0, 48), D2D1::Point2F(0, 220)), gsc, &lgb)) && lgb) {
                m_mainRt->FillRectangle(D2D1::RectF(0, 48, W, 220), lgb);
                lgb->Release();
            }
            gsc->Release();
        }
    }

    // ========================================================
    // 1. Header Bar (48px) with Collapsible Hamburger Button (☰)
    // ========================================================
    const float hdrH = 48.0f;
    m_mainRt->FillRectangle(D2D1::RectF(0, 0, W, hdrH), Brush(m_mainRt, Palette::BgHeader));
    m_mainRt->DrawLine(D2D1::Point2F(0, hdrH), D2D1::Point2F(W, hdrH), Brush(m_mainRt, Palette::Divider), 1.0f);

    D2D1_RECT_F rHam = rtl ? D2D1::RectF(W - pad - 30, 10, W - pad, 38) : D2D1::RectF(pad, 10, pad + 30, 38);
    if (isHov(HitAction::ToggleDrawer) || uiState.drawerOpen) {
        m_mainRt->FillRoundedRectangle(RRect(rHam.left, rHam.top, rHam.right, rHam.bottom, 6.0f),
                                       Brush(m_mainRt, uiState.drawerOpen ? Color(0x2EE58C, 0.20f) : Palette::BgCardHover));
    }
    DrawTextStr(m_mainRt, L"☰", m_fmtHeading, rHam, uiState.drawerOpen ? Palette::Green : Palette::White,
                false, DWRITE_TEXT_ALIGNMENT_CENTER);
    if (updInfo.state == UpdateState::Available) {
        m_mainRt->FillEllipse(D2D1::Ellipse(D2D1::Point2F(rHam.right - 4.0f, rHam.top + 5.0f), 3.5f, 3.5f),
                              Brush(m_mainRt, Palette::Green));
    }
    addHit(rHam, HitAction::ToggleDrawer);

    float brandX = rtl ? (rHam.left - 8.0f - 24.0f) : (rHam.right + 8.0f);
    D2D1_RECT_F badgeR = {brandX, 12.0f, brandX + 24.0f, 36.0f};
    m_mainRt->FillRoundedRectangle(RRect(badgeR.left, badgeR.top, badgeR.right, badgeR.bottom, 6.0f), Brush(m_mainRt, Palette::BgCard));
    m_mainRt->DrawRoundedRectangle(RRect(badgeR.left, badgeR.top, badgeR.right, badgeR.bottom, 6.0f),
                                   Brush(m_mainRt, (limState == LimitState::Reached) ? Palette::Red : Palette::Green), 1.5f);
    m_mainRt->DrawLine(D2D1::Point2F(badgeR.left + 5, 25), D2D1::Point2F(badgeR.left + 9, 25), Brush(m_mainRt, Palette::Green), 1.8f);
    m_mainRt->DrawLine(D2D1::Point2F(badgeR.left + 9, 25), D2D1::Point2F(badgeR.left + 12, 18), Brush(m_mainRt, Palette::Green), 1.8f);
    m_mainRt->DrawLine(D2D1::Point2F(badgeR.left + 12, 18), D2D1::Point2F(badgeR.left + 15, 29), Brush(m_mainRt, Palette::Blue), 1.8f);
    m_mainRt->DrawLine(D2D1::Point2F(badgeR.left + 15, 29), D2D1::Point2F(badgeR.left + 19, 23), Brush(m_mainRt, Palette::Blue), 1.8f);

    D2D1_RECT_F titleR = rtl
        ? D2D1::RectF(brandX - 110.0f, 8.0f, brandX - 6.0f, 40.0f)
        : D2D1::RectF(brandX + 30.0f, 8.0f, brandX + 135.0f, 40.0f);
    DrawTextStr(m_mainRt, kAppName, m_fmtTitle, titleR, Palette::White, false,
                rtl ? DWRITE_TEXT_ALIGNMENT_TRAILING : DWRITE_TEXT_ALIGNMENT_LEADING);

    auto drawHdrBtn = [&](D2D1_RECT_F r, const std::wstring& txt, HitAction act, Color fg, bool activeBg = false) {
        bool hov = isHov(act);
        if (hov || activeBg) {
            Color bg = (act == HitAction::CloseToTray && hov) ? Color(0xF87171, 0.25f)
                       : (activeBg ? Color(0x2EE58C, 0.18f) : Palette::BgCardHover);
            m_mainRt->FillRoundedRectangle(RRect(r.left, r.top, r.right, r.bottom, 6.0f), Brush(m_mainRt, bg));
        }
        DrawTextStr(m_mainRt, txt, m_fmtTiny, r, fg, false, DWRITE_TEXT_ALIGNMENT_CENTER);
        addHit(r, act);
    };

    if (rtl) {
        drawHdrBtn({pad, 11, pad + 24, 37}, L"✕", HitAction::CloseToTray, isHov(HitAction::CloseToTray) ? Palette::RedBright : Palette::TextSecondary);
        drawHdrBtn({pad + 28, 11, pad + 52, 37}, L"—", HitAction::MinimizeWindow, Palette::TextSecondary);
        drawHdrBtn({pad + 56, 11, pad + 114, 37}, (cfg.lang == Lang::FA ? L"کنار ساعت" : L"Taskbar"), HitAction::ToggleTaskbarWidget, cfg.showTaskbarWidget ? Palette::Green : Palette::TextSecondary, cfg.showTaskbarWidget);
        drawHdrBtn({pad + 118, 11, pad + 162, 37}, (cfg.lang == Lang::FA ? L"ویجت" : L"Widget"), HitAction::ToggleWidget, cfg.showWidget ? Palette::Green : Palette::TextSecondary, cfg.showWidget);
    } else {
        drawHdrBtn({W - pad - 24, 11, W - pad, 37}, L"✕", HitAction::CloseToTray, isHov(HitAction::CloseToTray) ? Palette::RedBright : Palette::TextSecondary);
        drawHdrBtn({W - pad - 52, 11, W - pad - 28, 37}, L"—", HitAction::MinimizeWindow, Palette::TextSecondary);
        drawHdrBtn({W - pad - 114, 11, W - pad - 56, 37}, L"Taskbar", HitAction::ToggleTaskbarWidget, cfg.showTaskbarWidget ? Palette::Green : Palette::TextSecondary, cfg.showTaskbarWidget);
        drawHdrBtn({W - pad - 162, 11, W - pad - 118, 37}, L"Widget", HitAction::ToggleWidget, cfg.showWidget ? Palette::Green : Palette::TextSecondary, cfg.showWidget);
    }

    // ========================================================
    // 2. Hero Card (Status + Ping Badge + Masked/Visible IP + Speed + Sparkline)
    // ========================================================
    const float heroTop = hdrH + 10.0f;
    const float heroH = cfg.cutoffActive ? 174.0f : 140.0f;
    D2D1_RECT_F heroR = D2D1::RectF(pad, heroTop, W - pad, heroTop + heroH);
    m_mainRt->FillRoundedRectangle(RRect(heroR.left, heroR.top, heroR.right, heroR.bottom, 12.0f), Brush(m_mainRt, Palette::BgCard));
    Color heroBorder = (limState == LimitState::Reached) ? Color(0xEF4444, 0.70f)
                       : (limState == LimitState::Active ? Palette::BorderActive : Palette::Border);
    m_mainRt->DrawRoundedRectangle(RRect(heroR.left, heroR.top, heroR.right, heroR.bottom, 12.0f), Brush(m_mainRt, heroBorder), 1.0f);

    std::wstring statusTxt = cfg.cutoffActive ? (std::wstring(L"● ") + S.statusCutoff)
        : (cfg.hotspotMode ? (std::wstring(L"● ") + S.statusHotspot)
           : (cfg.monitoring ? (std::wstring(L"● ") + S.statusMonitoring) : (std::wstring(L"● ") + S.statusPaused)));
    Color statusCol = cfg.cutoffActive ? Palette::RedBright : (cfg.hotspotMode ? Palette::Amber : (cfg.monitoring ? Palette::Green : Palette::Amber));

    // Ping badge
    Color pingCol = Palette::TextMuted;
    std::wstring pingTxt = L"Ping: Off";
    if (snap.ping.health == PingHealth::Online) {
        pingCol = Palette::Green;
        wchar_t pb[24]; swprintf_s(pb, L"● %d ms", snap.ping.latencyMs);
        pingTxt = pb;
    } else if (snap.ping.health == PingHealth::HighLatency) {
        pingCol = Palette::Amber;
        wchar_t pb[24]; swprintf_s(pb, L"● %d ms", snap.ping.latencyMs);
        pingTxt = pb;
    } else if (snap.ping.health == PingHealth::Offline) {
        pingCol = Palette::RedBright;
        pingTxt = L"● Offline";
    }

    std::wstring rawIp = cfg.showPublicIp
        ? (snap.publicIp.empty() ? L"..." : snap.publicIp)
        : snap.localIp;
    std::wstring ipPrefix = cfg.showPublicIp ? L"WAN " : L"LAN ";
    std::wstring dispIp = cfg.hideIp ? L"•••.•••.•••.•••" : (rawIp.empty() ? L"" : (ipPrefix + rawIp));
    std::wstring adapterStr = snap.hasInternet
        ? (dispIp.empty() ? snap.adapterName : (snap.adapterName.empty() ? dispIp : (dispIp + L" • " + snap.adapterName)))
        : ((cfg.showPublicIp && !snap.publicIp.empty()) ? dispIp : S.disconnected);

    if (rtl) {
        DrawTextStr(m_mainRt, statusTxt, m_fmtTiny, {heroR.right - 130, heroR.top + 8, heroR.right - 12, heroR.top + 25},
                    statusCol, true, DWRITE_TEXT_ALIGNMENT_LEADING);
        DrawTextStr(m_mainRt, pingTxt, m_fmtTiny, {heroR.right - 198, heroR.top + 8, heroR.right - 133, heroR.top + 25},
                    pingCol, false, DWRITE_TEXT_ALIGNMENT_CENTER);
        D2D1_RECT_F eyeR = {heroR.left + 10, heroR.top + 7, heroR.left + 30, heroR.top + 25};
        DrawEyeIcon(m_mainRt, eyeR, cfg.hideIp, isHov(HitAction::ToggleHideIp));
        addHit(eyeR, HitAction::ToggleHideIp);
        DrawTextStr(m_mainRt, adapterStr, m_fmtTiny, {eyeR.right + 4, heroR.top + 8, heroR.right - 201, heroR.top + 25},
                    Palette::TextSecondary, false, DWRITE_TEXT_ALIGNMENT_LEADING);
    } else {
        DrawTextStr(m_mainRt, statusTxt, m_fmtTiny, {heroR.left + 12, heroR.top + 8, heroR.left + 130, heroR.top + 25},
                    statusCol, false, DWRITE_TEXT_ALIGNMENT_LEADING);
        DrawTextStr(m_mainRt, pingTxt, m_fmtTiny, {heroR.left + 133, heroR.top + 8, heroR.left + 198, heroR.top + 25},
                    pingCol, false, DWRITE_TEXT_ALIGNMENT_CENTER);
        D2D1_RECT_F eyeR = {heroR.right - 30, heroR.top + 7, heroR.right - 10, heroR.top + 25};
        DrawEyeIcon(m_mainRt, eyeR, cfg.hideIp, isHov(HitAction::ToggleHideIp));
        addHit(eyeR, HitAction::ToggleHideIp);
        DrawTextStr(m_mainRt, adapterStr, m_fmtTiny, {heroR.left + 201, heroR.top + 8, eyeR.left - 4, heroR.top + 25},
                    Palette::TextSecondary, false, DWRITE_TEXT_ALIGNMENT_TRAILING);
    }

    float ringR = 23.0f;
    float ringCx = rtl ? (heroR.left + 16 + ringR) : (heroR.right - 16 - ringR);
    float ringCy = heroR.top + 54.0f;
    addHit({ringCx - ringR - 4, ringCy - ringR - 4, ringCx + ringR + 4, ringCy + ringR + 4}, HitAction::ToggleMonitor);

    if (cfg.monitoring) {
        Color ringGlow = (limState == LimitState::Reached) ? Color(0xEF4444, 0.20f) : Color(0x2EE58C, isHov(HitAction::ToggleMonitor) ? 0.24f : 0.14f);
        m_mainRt->FillEllipse(D2D1::Ellipse(D2D1::Point2F(ringCx, ringCy), ringR + 4, ringR + 4), Brush(m_mainRt, ringGlow));
    }
    m_mainRt->FillEllipse(D2D1::Ellipse(D2D1::Point2F(ringCx, ringCy), ringR, ringR), Brush(m_mainRt, Palette::BgHeader));
    Color ringCol = (limState == LimitState::Reached) ? Palette::Red : (cfg.monitoring ? Palette::Green : Palette::TextMuted);
    m_mainRt->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(ringCx, ringCy), ringR, ringR), Brush(m_mainRt, ringCol), 2.3f);
    m_mainRt->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(ringCx, ringCy + 1), 8.0f, 8.0f), Brush(m_mainRt, ringCol), 2.0f);
    m_mainRt->FillRectangle({ringCx - 3.0f, ringCy - 10.0f, ringCx + 3.0f, ringCy - 2.0f}, Brush(m_mainRt, Palette::BgHeader));
    m_mainRt->DrawLine(D2D1::Point2F(ringCx, ringCy - 10.0f), D2D1::Point2F(ringCx, ringCy - 1.0f), Brush(m_mainRt, ringCol), 2.1f);

    uint64_t heroRx = cfg.appsAndWuOnlyMode ? snap.filteredRxSpeed : snap.rxSpeed;
    uint64_t heroTx = cfg.appsAndWuOnlyMode ? snap.filteredTxSpeed : snap.txSpeed;
    std::wstring dlTxt = L"↓ " + FormatSpeed(heroRx, cfg.speedInBits);
    std::wstring ulTxt = L"↑ " + FormatSpeed(heroTx, cfg.speedInBits);
    if (rtl) {
        DrawTextWithHalo(m_mainRt, dlTxt, m_fmtHeroSpeed, {ringCx + ringR + 12, heroR.top + 28, heroR.right - 14, heroR.top + 59},
                         limState, false, DWRITE_TEXT_ALIGNMENT_TRAILING, true);
        DrawTextWithHalo(m_mainRt, ulTxt, m_fmtSubSpeed, {ringCx + ringR + 12, heroR.top + 59, heroR.right - 14, heroR.top + 80},
                         limState, false, DWRITE_TEXT_ALIGNMENT_TRAILING, false);
    } else {
        DrawTextWithHalo(m_mainRt, dlTxt, m_fmtHeroSpeed, {heroR.left + 14, heroR.top + 28, ringCx - ringR - 12, heroR.top + 59},
                         limState, false, DWRITE_TEXT_ALIGNMENT_LEADING, true);
        DrawTextWithHalo(m_mainRt, ulTxt, m_fmtSubSpeed, {heroR.left + 14, heroR.top + 59, ringCx - ringR - 12, heroR.top + 80},
                         limState, false, DWRITE_TEXT_ALIGNMENT_LEADING, false);
    }

    float sparkBottom = cfg.cutoffActive ? (heroR.bottom - 42.0f) : (heroR.bottom - 10.0f);
    D2D1_RECT_F sparkR = {heroR.left + 12, heroR.top + 84, heroR.right - 12, sparkBottom};
    m_mainRt->FillRoundedRectangle(RRect(sparkR.left, sparkR.top, sparkR.right, sparkR.bottom, 6.0f), Brush(m_mainRt, Palette::BgHeader));
    DrawSparkline(m_mainRt, {sparkR.left + 4, sparkR.top + 4, sparkR.right - 4, sparkR.bottom - 3}, snap.rxHistory, snap.txHistory, 60);

    if (cfg.cutoffActive) {
        D2D1_RECT_F cutBar = {heroR.left + 12, heroR.bottom - 36.0f, heroR.right - 12, heroR.bottom - 6.0f};
        m_mainRt->FillRoundedRectangle(RRect(cutBar.left, cutBar.top, cutBar.right, cutBar.bottom, 7.0f), Brush(m_mainRt, Color(0xEF4444, 0.22f)));
        D2D1_RECT_F rstBtn = rtl
            ? D2D1::RectF(cutBar.left + 4, cutBar.top + 4, cutBar.left + 114, cutBar.bottom - 4)
            : D2D1::RectF(cutBar.right - 114, cutBar.top + 4, cutBar.right - 4, cutBar.bottom - 4);
        m_mainRt->FillRoundedRectangle(RRect(rstBtn.left, rstBtn.top, rstBtn.right, rstBtn.bottom, 5.0f),
                                       Brush(m_mainRt, isHov(HitAction::RestoreInternet) ? Palette::Green : Palette::Red));
        DrawTextStr(m_mainRt, S.restoreInternet, m_fmtTiny, rstBtn, Palette::White, rtl, DWRITE_TEXT_ALIGNMENT_CENTER);
        addHit(rstBtn, HitAction::RestoreInternet);
        D2D1_RECT_F cutMsg = rtl ? D2D1::RectF(rstBtn.right + 8, cutBar.top, cutBar.right - 8, cutBar.bottom)
                                 : D2D1::RectF(cutBar.left + 8, cutBar.top, rstBtn.left - 8, cutBar.bottom);
        DrawTextStr(m_mainRt, S.quotaReachedBody, m_fmtTiny, cutMsg, Palette::White, rtl, DWRITE_TEXT_ALIGNMENT_LEADING);
    }

    // ========================================================
    // 3. Summary Cards Row (SESSION | TODAY | THIS MONTH)
    //    Clean spacing + vertical separator `|` + per-card Reset button
    // ========================================================
    const float sumTop = heroR.bottom + 8.0f;
    const float sumH = 66.0f;
    const float gap = 8.0f;
    const float pillW = (W - 2 * pad - 2 * gap) / 3.0f;

    struct SumCard { const wchar_t* label; uint64_t rx; uint64_t tx; ConfirmTarget rstTarget; };
    SumCard cards[3] = {
        {S.session, snap.sessionRx, snap.sessionTx, ConfirmTarget::Session},
        {S.today, snap.todayRx, snap.todayTx, ConfirmTarget::Today},
        {S.thisMonth, snap.monthRx, snap.monthTx, ConfirmTarget::Month}
    };
    for (int i = 0; i < 3; ++i) {
        int idx = rtl ? (2 - i) : i;
        float x = pad + i * (pillW + gap);
        D2D1_RECT_F cr = {x, sumTop, x + pillW, sumTop + sumH};
        m_mainRt->FillRoundedRectangle(RRect(cr.left, cr.top, cr.right, cr.bottom, 9.0f), Brush(m_mainRt, Palette::BgCard));
        m_mainRt->DrawRoundedRectangle(RRect(cr.left, cr.top, cr.right, cr.bottom, 9.0f), Brush(m_mainRt, Palette::Border), 1.0f);

        // Card header + subtle per-card Reset button (↺)
        D2D1_RECT_F rstR = rtl
            ? D2D1::RectF(cr.left + 4, cr.top + 3, cr.left + 20, cr.top + 19)
            : D2D1::RectF(cr.right - 20, cr.top + 3, cr.right - 4, cr.top + 19);
        bool rHov = (uiState.hoveredAction == HitAction::PromptReset &&
                     uiState.hoveredPayload == static_cast<int>(cards[idx].rstTarget));
        if (rHov) m_mainRt->FillRoundedRectangle(RRect(rstR.left, rstR.top, rstR.right, rstR.bottom, 4.0f), Brush(m_mainRt, Palette::BgElevated));
        DrawTextStr(m_mainRt, L"↺", m_fmtTiny, rstR, rHov ? Palette::RedBright : Palette::TextMuted, false, DWRITE_TEXT_ALIGNMENT_CENTER);
        addHit(rstR, HitAction::PromptReset, static_cast<int>(cards[idx].rstTarget));

        D2D1_RECT_F lblR = rtl
            ? D2D1::RectF(rstR.right + 2, cr.top + 3, cr.right - 6, cr.top + 19)
            : D2D1::RectF(cr.left + 6, cr.top + 3, rstR.left - 2, cr.top + 19);
        DrawTextStr(m_mainRt, cards[idx].label, m_fmtTiny, lblR, Palette::TextSecondary, rtl, DWRITE_TEXT_ALIGNMENT_CENTER);

        DrawTextWithHalo(m_mainRt, FormatBytes(cards[idx].rx + cards[idx].tx), m_fmtBodyBold,
                         {cr.left + 4, cr.top + 19, cr.right - 4, cr.top + 40},
                         limState, false, DWRITE_TEXT_ALIGNMENT_CENTER, (idx == 0));

        // Clean spaced DL | UL split with subtle vertical divider line
        float midX = (cr.left + cr.right) * 0.5f;
        m_mainRt->DrawLine(D2D1::Point2F(midX, cr.top + 44.0f), D2D1::Point2F(midX, cr.bottom - 6.0f),
                           Brush(m_mainRt, Palette::Divider), 1.0f);
        DrawTextStr(m_mainRt, L"↓ " + FormatBytes(cards[idx].rx), m_fmtTiny,
                    {cr.left + 2, cr.top + 41, midX - 2, cr.bottom - 3},
                    Palette::Green, false, DWRITE_TEXT_ALIGNMENT_CENTER);
        DrawTextStr(m_mainRt, L"↑ " + FormatBytes(cards[idx].tx), m_fmtTiny,
                    {midX + 2, cr.top + 41, cr.right - 2, cr.bottom - 3},
                    Palette::Blue, false, DWRITE_TEXT_ALIGNMENT_CENTER);
    }

    // ========================================================
    // 4. Page Content Area (driven by Hamburger Menu Navigation)
    // ========================================================
    float contentTop = sumTop + sumH + 10.0f;
    const float contentBottom = H - 10.0f;
    uiState.maxScroll = 0.0f;

    // Compact page title bar
    const wchar_t* pageTitles[7] = {
        S.navDashboard, S.navWatchlist, S.navLimits, S.navHistory, S.navSettings, S.navUpdates, S.navAbout
    };
    D2D1_RECT_F pgHdr = {pad, contentTop, W - pad, contentTop + 22.0f};
    DrawTextStr(m_mainRt, pageTitles[static_cast<int>(uiState.activePage)], m_fmtHeading, pgHdr,
                Palette::White, rtl, DWRITE_TEXT_ALIGNMENT_LEADING);

    std::wstring sinceStr = std::wstring(S.sinceInstall) + L": " + FormatBytes(snap.sinceInstallRx + snap.sinceInstallTx);
    DrawTextWithHalo(m_mainRt, sinceStr, m_fmtTiny, pgHdr, limState, rtl,
                     DWRITE_TEXT_ALIGNMENT_TRAILING, false);
    contentTop += 26.0f;

    // Update Available notification banner (when not already on Updates page)
    if (updInfo.state == UpdateState::Available && uiState.activePage != Page::Updates) {
        D2D1_RECT_F upBan = {pad, contentTop, W - pad, contentTop + 26.0f};
        m_mainRt->FillRoundedRectangle(RRect(upBan.left, upBan.top, upBan.right, upBan.bottom, 7.0f),
                                       Brush(m_mainRt, Color(0x2EE58C, 0.16f)));
        m_mainRt->DrawRoundedRectangle(RRect(upBan.left, upBan.top, upBan.right, upBan.bottom, 7.0f),
                                       Brush(m_mainRt, Palette::Green), 1.0f);
        std::wstring banTxt = std::wstring(L"↑ V ") + updInfo.latestVersion + L" — " + S.updBanner;
        DrawTextStr(m_mainRt, banTxt, m_fmtTiny, upBan, Palette::Green, rtl, DWRITE_TEXT_ALIGNMENT_CENTER);
        addHit(upBan, HitAction::NavigatePage, static_cast<int>(Page::Updates));
        contentTop += 32.0f;
    }

    if (uiState.activePage == Page::Dashboard) {
        if (!snap.etwActive) {
            D2D1_RECT_F banR = {pad, contentTop, W - pad, contentTop + 34.0f};
            m_mainRt->FillRoundedRectangle(RRect(banR.left, banR.top, banR.right, banR.bottom, 8.0f), Brush(m_mainRt, Color(0xFBBF24, 0.12f)));
            m_mainRt->DrawRoundedRectangle(RRect(banR.left, banR.top, banR.right, banR.bottom, 8.0f), Brush(m_mainRt, Color(0xFBBF24, 0.45f)), 1.0f);
            D2D1_RECT_F btnR = rtl ? D2D1::RectF(banR.left + 6, banR.top + 5, banR.left + 84, banR.bottom - 5)
                                   : D2D1::RectF(banR.right - 84, banR.top + 5, banR.right - 6, banR.bottom - 5);
            m_mainRt->FillRoundedRectangle(RRect(btnR.left, btnR.top, btnR.right, btnR.bottom, 6.0f),
                                           Brush(m_mainRt, isHov(HitAction::EnableAdmin) ? Palette::Green : Palette::Amber));
            DrawTextStr(m_mainRt, S.adminBannerBtn, m_fmtTiny, btnR, Palette::BgHeader, rtl, DWRITE_TEXT_ALIGNMENT_CENTER);
            addHit(btnR, HitAction::EnableAdmin);
            D2D1_RECT_F msgR = rtl ? D2D1::RectF(btnR.right + 8, banR.top + 2, banR.right - 8, banR.bottom - 2)
                                   : D2D1::RectF(banR.left + 8, banR.top + 2, btnR.left - 8, banR.bottom - 2);
            DrawTextStr(m_mainRt, S.adminBannerTitle, m_fmtTiny, msgR, Palette::Amber, rtl, DWRITE_TEXT_ALIGNMENT_LEADING, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, true);
            contentTop += 40.0f;
        }

        // Filter chips + Stable Sort toggle + Watchlist shortcut pill
        const float chipH = 25.0f;
        struct FilterDef { AppFilter id; const wchar_t* label; float w; };
        FilterDef filters[4] = {
            {AppFilter::All, S.filterAll, 38.0f},
            {AppFilter::AppsAndWinUpdate, S.filterAppsWu, 74.0f},
            {AppFilter::AppsOnly, S.filterApps, 62.0f},
            {AppFilter::Services, S.filterServices, 56.0f}
        };
        float cx = rtl ? (W - pad) : pad;
        for (int i = 0; i < 4; ++i) {
            D2D1_RECT_F fr = rtl ? D2D1::RectF(cx - filters[i].w, contentTop, cx, contentTop + chipH)
                                 : D2D1::RectF(cx, contentTop, cx + filters[i].w, contentTop + chipH);
            bool sel = (uiState.filter == filters[i].id);
            bool hov = isHov(HitAction::SelectFilter, static_cast<int>(filters[i].id));
            m_mainRt->FillRoundedRectangle(RRect(fr.left, fr.top, fr.right, fr.bottom, 12.0f),
                                           Brush(m_mainRt, sel ? Color(0x2EE58C, 0.20f) : (hov ? Palette::BgCardHover : Palette::BgCard)));
            m_mainRt->DrawRoundedRectangle(RRect(fr.left, fr.top, fr.right, fr.bottom, 12.0f),
                                           Brush(m_mainRt, sel ? Palette::Green : Palette::Border), 1.0f);
            DrawTextStr(m_mainRt, filters[i].label, m_fmtTiny, fr, sel ? Palette::Green : Palette::TextSecondary, rtl, DWRITE_TEXT_ALIGNMENT_CENTER);
            addHit(fr, HitAction::SelectFilter, static_cast<int>(filters[i].id));
            cx += rtl ? -(filters[i].w + 4.0f) : (filters[i].w + 4.0f);
        }

        // Stable App Sort toggle chip (High->Low vs Low->High)
        const float sortW = 84.0f;
        D2D1_RECT_F sortChip = rtl ? D2D1::RectF(cx - sortW, contentTop, cx, contentTop + chipH)
                                   : D2D1::RectF(cx, contentTop, cx + sortW, contentTop + chipH);
        bool sortHov = isHov(HitAction::ToggleAppSortOrder);
        m_mainRt->FillRoundedRectangle(RRect(sortChip.left, sortChip.top, sortChip.right, sortChip.bottom, 12.0f),
                                       Brush(m_mainRt, sortHov ? Palette::BgCardHover : Palette::BgCard));
        m_mainRt->DrawRoundedRectangle(RRect(sortChip.left, sortChip.top, sortChip.right, sortChip.bottom, 12.0f),
                                       Brush(m_mainRt, Palette::Blue), 0.9f);
        DrawTextStr(m_mainRt, cfg.appSortAsc ? S.sortLowHigh : S.sortHighLow, m_fmtTiny, sortChip,
                    Palette::Blue, rtl, DWRITE_TEXT_ALIGNMENT_CENTER);
        addHit(sortChip, HitAction::ToggleAppSortOrder);

        // Quick Watchlist jump pill
        wchar_t wlTxt[32]; swprintf_s(wlTxt, L"★ %d", snap.watchlistCount);
        D2D1_RECT_F wlChip = rtl ? D2D1::RectF(pad, contentTop, pad + 46, contentTop + chipH)
                                 : D2D1::RectF(W - pad - 46, contentTop, W - pad, contentTop + chipH);
        m_mainRt->FillRoundedRectangle(RRect(wlChip.left, wlChip.top, wlChip.right, wlChip.bottom, 12.0f),
                                       Brush(m_mainRt, Color(0x2EE58C, 0.14f)));
        DrawTextStr(m_mainRt, wlTxt, m_fmtTiny, wlChip, Palette::Green, false, DWRITE_TEXT_ALIGNMENT_CENTER);
        addHit(wlChip, HitAction::NavigatePage, static_cast<int>(Page::Watchlist));

        std::vector<const ProcessUsage*> list;
        uint64_t denom = 1;
        for (const auto& a : snap.apps) {
            if (uiState.filter == AppFilter::AppsAndWinUpdate && a.isService && !a.isWindowsUpdate) continue;
            if (uiState.filter == AppFilter::AppsOnly && a.isService) continue;
            if (uiState.filter == AppFilter::Services && !a.isService) continue;
            denom += (a.todayRx + a.todayTx);
            list.push_back(&a);
        }

        float listTop = contentTop + chipH + 8.0f;
        float viewH = std::max(40.0f, contentBottom - listTop);
        const float rowH = 54.0f, rowGap = 6.0f;
        float totalH = list.empty() ? 0.0f : (list.size() * (rowH + rowGap) - rowGap);
        uiState.maxScroll = std::max(0.0f, totalH - viewH);
        float scroll = std::clamp(uiState.scrollOffset, 0.0f, uiState.maxScroll);

        m_mainRt->PushAxisAlignedClip({pad, listTop, W - pad, contentBottom}, D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
        if (list.empty()) {
            DrawTextStr(m_mainRt, S.noAppsYet, m_fmtBody, {pad, listTop + 24, W - pad, listTop + 60},
                        Palette::TextSecondary, rtl, DWRITE_TEXT_ALIGNMENT_CENTER);
        } else {
            std::vector<HitRegion> rowHits;
            for (size_t i = 0; i < list.size(); ++i) {
                float y = listTop + i * (rowH + rowGap) - scroll;
                if (y + rowH < listTop || y > contentBottom) continue;
                D2D1_RECT_F rr = {pad, y, W - pad - (uiState.maxScroll > 0 ? 6.0f : 0.0f), y + rowH};
                DrawAppRow(m_mainRt, rr, *list[i], denom, cfg, S, rtl, uiState, static_cast<int>(i), rowHits);
            }
            for (auto& h : rowHits) {
                h.rect.top = std::max(h.rect.top, listTop);
                h.rect.bottom = std::min(h.rect.bottom, contentBottom);
                if (h.rect.bottom > h.rect.top) m_mainHits.push_back(h);
            }
        }
        m_mainRt->PopAxisAlignedClip();

        if (uiState.maxScroll > 0.0f) {
            float barH = std::max(24.0f, viewH * (viewH / (viewH + uiState.maxScroll)));
            float barY = listTop + (scroll / uiState.maxScroll) * (viewH - barH);
            m_mainRt->FillRoundedRectangle(RRect(W - pad - 3.5f, barY, W - pad, barY + barH, 1.5f), Brush(m_mainRt, Palette::Border));
        }
    } else if (uiState.activePage == Page::Watchlist) {
        // Watchlist Hero Card (Watchlist speed + Watchlist Sparkline + Watchlist totals + Reset)
        D2D1_RECT_F wHero = {pad, contentTop, W - pad, contentTop + 136.0f};
        m_mainRt->FillRoundedRectangle(RRect(wHero.left, wHero.top, wHero.right, wHero.bottom, 10.0f), Brush(m_mainRt, Palette::BgCard));
        m_mainRt->DrawRoundedRectangle(RRect(wHero.left, wHero.top, wHero.right, wHero.bottom, 10.0f), Brush(m_mainRt, Palette::BorderActive), 1.0f);

        D2D1_RECT_F rstWl = rtl
            ? D2D1::RectF(wHero.left + 10, wHero.top + 8, wHero.left + 114, wHero.top + 32)
            : D2D1::RectF(wHero.right - 114, wHero.top + 8, wHero.right - 10, wHero.top + 32);
        m_mainRt->FillRoundedRectangle(RRect(rstWl.left, rstWl.top, rstWl.right, rstWl.bottom, 6.0f),
                                       Brush(m_mainRt, Color(0xEF4444, 0.16f)));
        DrawTextStr(m_mainRt, S.resetWatchlist, m_fmtTiny, rstWl, Palette::RedBright, rtl, DWRITE_TEXT_ALIGNMENT_CENTER);
        addHit(rstWl, HitAction::PromptReset, static_cast<int>(ConfirmTarget::Watchlist));

        std::wstring wlSpd = L"↓ " + FormatSpeed(snap.watchlistRxSpeed, cfg.speedInBits) +
                             L"   |   ↑ " + FormatSpeed(snap.watchlistTxSpeed, cfg.speedInBits);
        DrawTextStr(m_mainRt, wlSpd, m_fmtSubSpeed,
                    rtl ? D2D1::RectF(rstWl.right + 8, wHero.top + 8, wHero.right - 12, wHero.top + 32)
                        : D2D1::RectF(wHero.left + 12, wHero.top + 8, rstWl.left - 8, wHero.top + 32),
                    Palette::Green, false, rtl ? DWRITE_TEXT_ALIGNMENT_TRAILING : DWRITE_TEXT_ALIGNMENT_LEADING);

        std::wstring wlTotals = std::wstring(S.session) + L": " + FormatBytes(snap.watchlistSessionRx + snap.watchlistSessionTx) +
                                L"   •   " + S.today + L": " + FormatBytes(snap.watchlistTodayRx + snap.watchlistTodayTx) +
                                L"   •   " + S.thisMonth + L": " + FormatBytes(snap.watchlistMonthRx + snap.watchlistMonthTx);
        DrawTextStr(m_mainRt, wlTotals, m_fmtTiny, {wHero.left + 12, wHero.top + 34, wHero.right - 12, wHero.top + 52},
                    Palette::TextSecondary, rtl, rtl ? DWRITE_TEXT_ALIGNMENT_TRAILING : DWRITE_TEXT_ALIGNMENT_LEADING);

        D2D1_RECT_F wSpark = {wHero.left + 10, wHero.top + 56, wHero.right - 10, wHero.bottom - 10};
        m_mainRt->FillRoundedRectangle(RRect(wSpark.left, wSpark.top, wSpark.right, wSpark.bottom, 6.0f), Brush(m_mainRt, Palette::BgHeader));
        DrawSparkline(m_mainRt, {wSpark.left + 4, wSpark.top + 4, wSpark.right - 4, wSpark.bottom - 3},
                      snap.watchlistRxHistory, snap.watchlistTxHistory, 60);

        std::vector<const ProcessUsage*> wlApps;
        uint64_t denom = 1;
        for (const auto& a : snap.apps) {
            if (!a.rule.pinned) continue;
            denom += (a.todayRx + a.todayTx);
            wlApps.push_back(&a);
        }

        float listTop = wHero.bottom + 8.0f;
        float viewH = std::max(40.0f, contentBottom - listTop);
        const float rowH = 54.0f, rowGap = 6.0f;
        float totalH = wlApps.empty() ? 0.0f : (wlApps.size() * (rowH + rowGap) - rowGap);
        uiState.maxScroll = std::max(0.0f, totalH - viewH);
        float scroll = std::clamp(uiState.scrollOffset, 0.0f, uiState.maxScroll);

        m_mainRt->PushAxisAlignedClip({pad, listTop, W - pad, contentBottom}, D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
        if (wlApps.empty()) {
            DrawTextStr(m_mainRt, S.noWatchlistYet, m_fmtSmall, {pad + 12, listTop + 24, W - pad - 12, listTop + 74},
                        Palette::TextSecondary, rtl, DWRITE_TEXT_ALIGNMENT_CENTER, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, true);
        } else {
            std::vector<HitRegion> rowHits;
            for (size_t i = 0; i < wlApps.size(); ++i) {
                float y = listTop + i * (rowH + rowGap) - scroll;
                if (y + rowH < listTop || y > contentBottom) continue;
                D2D1_RECT_F rr = {pad, y, W - pad - (uiState.maxScroll > 0 ? 6.0f : 0.0f), y + rowH};
                DrawAppRow(m_mainRt, rr, *wlApps[i], denom, cfg, S, rtl, uiState, static_cast<int>(i), rowHits);
            }
            for (auto& h : rowHits) {
                h.rect.top = std::max(h.rect.top, listTop);
                h.rect.bottom = std::min(h.rect.bottom, contentBottom);
                if (h.rect.bottom > h.rect.top) m_mainHits.push_back(h);
            }
        }
        m_mainRt->PopAxisAlignedClip();
    } else if (uiState.activePage == Page::Limits) {
        // Scrollable Limits & Quotas page
        std::vector<const ProcessUsage*> ruledApps;
        for (const auto& a : snap.apps) {
            if (a.rule.blocked || a.rule.dlLimitKbps > 0 || a.rule.ulLimitKbps > 0) ruledApps.push_back(&a);
        }

        const float hotH = 62.0f, quotaH = 228.0f, actHdrH = 30.0f;
        float rulesH = ruledApps.empty() ? 36.0f : (ruledApps.size() * 44.0f);
        float totalH = hotH + 8.0f + quotaH + 10.0f + actHdrH + rulesH + 8.0f;
        float viewH = std::max(40.0f, contentBottom - contentTop);
        uiState.maxScroll = std::max(0.0f, totalH - viewH);
        float scroll = std::clamp(uiState.scrollOffset, 0.0f, uiState.maxScroll);

        m_mainRt->PushAxisAlignedClip({pad, contentTop, W - pad, contentBottom}, D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
        float curY = contentTop - scroll;
        float rightEdge = W - pad - (uiState.maxScroll > 0 ? 6.0f : 0.0f);

        // 1) Metered / Hotspot Mode 1-Click Card
        D2D1_RECT_F hc = {pad, curY, rightEdge, curY + hotH};
        m_mainRt->FillRoundedRectangle(RRect(hc.left, hc.top, hc.right, hc.bottom, 10.0f), Brush(m_mainRt, Palette::BgCard));
        m_mainRt->DrawRoundedRectangle(RRect(hc.left, hc.top, hc.right, hc.bottom, 10.0f),
                                       Brush(m_mainRt, cfg.hotspotMode ? Palette::Amber : Palette::Border), 1.0f);
        D2D1_RECT_F hSw = rtl ? D2D1::RectF(hc.left + 10, hc.top + 18, hc.left + 50, hc.top + 38)
                              : D2D1::RectF(hc.right - 50, hc.top + 18, hc.right - 10, hc.top + 38);
        DrawToggleSwitch(m_mainRt, hSw, cfg.hotspotMode, isHov(HitAction::ToggleHotspotMode));
        DrawTextStr(m_mainRt, S.hotspotMode, m_fmtBodyBold,
                    rtl ? D2D1::RectF(hSw.right + 10, hc.top + 6, hc.right - 12, hc.top + 26)
                        : D2D1::RectF(hc.left + 12, hc.top + 6, hSw.left - 10, hc.top + 26),
                    cfg.hotspotMode ? Palette::Amber : Palette::White, rtl, DWRITE_TEXT_ALIGNMENT_LEADING);
        DrawTextStr(m_mainRt, S.hotspotDesc, m_fmtTiny,
                    rtl ? D2D1::RectF(hSw.right + 10, hc.top + 25, hc.right - 12, hc.bottom - 5)
                        : D2D1::RectF(hc.left + 12, hc.top + 25, hSw.left - 10, hc.bottom - 5),
                    Palette::TextSecondary, rtl, DWRITE_TEXT_ALIGNMENT_LEADING, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, true);
        addHit(hc, HitAction::ToggleHotspotMode);
        curY += hotH + 8.0f;

        // 2) System Data Quota Card
        D2D1_RECT_F qc = {pad, curY, rightEdge, curY + quotaH};
        m_mainRt->FillRoundedRectangle(RRect(qc.left, qc.top, qc.right, qc.bottom, 10.0f), Brush(m_mainRt, Palette::BgCard));
        m_mainRt->DrawRoundedRectangle(RRect(qc.left, qc.top, qc.right, qc.bottom, 10.0f),
                                       Brush(m_mainRt, (limState == LimitState::Reached) ? Palette::Red : (cfg.limitEnabled ? Palette::BorderActive : Palette::Border)), 1.0f);

        D2D1_RECT_F qSw = rtl ? D2D1::RectF(qc.left + 10, qc.top + 8, qc.left + 50, qc.top + 28)
                              : D2D1::RectF(qc.right - 50, qc.top + 8, qc.right - 10, qc.top + 28);
        DrawToggleSwitch(m_mainRt, qSw, cfg.limitEnabled, isHov(HitAction::ToggleQuotaEnabled));
        uint64_t qUsed = GetQuotaUsedBytes(cfg, snap);
        std::wstring qHdrTxt = std::wstring(S.quotaEnable) + (cfg.limitEnabled ? (L"  (" + FormatBytes(qUsed) + L" / " + FormatBytes(cfg.limitBytes) + L")") : L"");
        DrawTextWithHalo(m_mainRt, qHdrTxt, m_fmtBodyBold,
                         rtl ? D2D1::RectF(qSw.right + 8, qc.top + 6, qc.right - 12, qc.top + 30)
                             : D2D1::RectF(qc.left + 12, qc.top + 6, qSw.left - 8, qc.top + 30),
                         limState, rtl, DWRITE_TEXT_ALIGNMENT_LEADING, false);
        addHit({qc.left + 8, qc.top + 6, qc.right - 8, qc.top + 32}, HitAction::ToggleQuotaEnabled);

        // Period selector (Daily | Weekly | Monthly | Custom)
        float qy = qc.top + 36.0f;
        const wchar_t* pLbls[4] = {S.periodDaily, S.periodWeekly, S.periodMonthly, S.periodCustom};
        float pw4 = ((qc.right - qc.left) - 20.0f - 15.0f) / 4.0f;
        for (int i = 0; i < 4; ++i) {
            float px = qc.left + 10.0f + i * (pw4 + 5.0f);
            D2D1_RECT_F pr = {px, qy, px + pw4, qy + 24.0f};
            bool sel = (static_cast<int>(cfg.quotaPeriod) == i);
            m_mainRt->FillRoundedRectangle(RRect(pr.left, pr.top, pr.right, pr.bottom, 6.0f),
                                           Brush(m_mainRt, sel ? Color(0x2EE58C, 0.22f) : Palette::BgHeader));
            DrawTextStr(m_mainRt, pLbls[i], m_fmtTiny, pr, sel ? Palette::Green : Palette::TextSecondary, rtl, DWRITE_TEXT_ALIGNMENT_CENTER);
            addHit(pr, HitAction::SetQuotaPeriod, i);
        }

        // Action selector (Notify | Throttle | Block Non-WL | Block System)
        qy += 30.0f;
        const wchar_t* aLbls[4] = {S.actNotify, S.actThrottle, S.actBlockNonWl, S.actBlockAll};
        for (int i = 0; i < 4; ++i) {
            float px = qc.left + 10.0f + i * (pw4 + 5.0f);
            D2D1_RECT_F ar = {px, qy, px + pw4, qy + 24.0f};
            bool sel = (static_cast<int>(cfg.quotaAction) == i);
            m_mainRt->FillRoundedRectangle(RRect(ar.left, ar.top, ar.right, ar.bottom, 6.0f),
                                           Brush(m_mainRt, sel ? Color(0x38BDF8, 0.22f) : Palette::BgHeader));
            DrawTextStr(m_mainRt, aLbls[i], m_fmtTiny, ar, sel ? Palette::Blue : Palette::TextSecondary, rtl, DWRITE_TEXT_ALIGNMENT_CENTER);
            addHit(ar, HitAction::SetQuotaAction, i);
        }

        // Auto Reset Schedule selector (Daily | Weekly | Monthly | Manual)
        qy += 30.0f;
        const wchar_t* sLbls[4] = {S.periodDaily, S.periodWeekly, S.periodMonthly, S.schedManual};
        DrawTextStr(m_mainRt, S.quotaSchedLbl, m_fmtTiny,
                    rtl ? D2D1::RectF(qc.right - 90, qy, qc.right - 10, qy + 24)
                        : D2D1::RectF(qc.left + 10, qy, qc.left + 90, qy + 24),
                    Palette::TextSecondary, rtl, DWRITE_TEXT_ALIGNMENT_LEADING);
        float sw4 = ((qc.right - qc.left) - 100.0f - 15.0f) / 4.0f;
        for (int i = 0; i < 4; ++i) {
            float sx = (rtl ? (qc.left + 10.0f) : (qc.left + 94.0f)) + i * (sw4 + 5.0f);
            D2D1_RECT_F sr = {sx, qy, sx + sw4, qy + 24.0f};
            bool sel = (static_cast<int>(cfg.quotaResetSchedule) == i);
            m_mainRt->FillRoundedRectangle(RRect(sr.left, sr.top, sr.right, sr.bottom, 6.0f),
                                           Brush(m_mainRt, sel ? Color(0x2EE58C, 0.18f) : Palette::BgHeader));
            DrawTextStr(m_mainRt, sLbls[i], m_fmtTiny, sr, sel ? Palette::Green : Palette::TextSecondary, rtl, DWRITE_TEXT_ALIGNMENT_CENTER);
            addHit(sr, HitAction::SetQuotaSchedule, i);
        }

        // Custom Cap Input + Unit + Apply
        qy += 32.0f;
        D2D1_RECT_F applyBtn = rtl ? D2D1::RectF(qc.left + 10, qy, qc.left + 72, qy + 28)
                                   : D2D1::RectF(qc.right - 72, qy, qc.right - 10, qy + 28);
        m_mainRt->FillRoundedRectangle(RRect(applyBtn.left, applyBtn.top, applyBtn.right, applyBtn.bottom, 6.0f), Brush(m_mainRt, Palette::Green));
        DrawTextStr(m_mainRt, S.apply, m_fmtTiny, applyBtn, Palette::BgHeader, rtl, DWRITE_TEXT_ALIGNMENT_CENTER);
        addHit(applyBtn, HitAction::ApplyQuotaInput);

        D2D1_RECT_F unitBtn = rtl ? D2D1::RectF(applyBtn.right + 6, qy, applyBtn.right + 50, qy + 28)
                                  : D2D1::RectF(applyBtn.left - 50, qy, applyBtn.left - 6, qy + 28);
        m_mainRt->FillRoundedRectangle(RRect(unitBtn.left, unitBtn.top, unitBtn.right, unitBtn.bottom, 6.0f), Brush(m_mainRt, Palette::BgElevated));
        DrawTextStr(m_mainRt, uiState.quotaInputGb ? L"GB" : L"MB", m_fmtSmall, unitBtn, Palette::Blue, false, DWRITE_TEXT_ALIGNMENT_CENTER);
        addHit(unitBtn, HitAction::ToggleQuotaUnit);

        D2D1_RECT_F inpBox = rtl ? D2D1::RectF(unitBtn.right + 6, qy, unitBtn.right + 90, qy + 28)
                                 : D2D1::RectF(unitBtn.left - 90, qy, unitBtn.left - 6, qy + 28);
        m_mainRt->FillRoundedRectangle(RRect(inpBox.left, inpBox.top, inpBox.right, inpBox.bottom, 6.0f), Brush(m_mainRt, Palette::BgHeader));
        m_mainRt->DrawRoundedRectangle(RRect(inpBox.left, inpBox.top, inpBox.right, inpBox.bottom, 6.0f),
                                       Brush(m_mainRt, uiState.focusedField == TextFieldId::QuotaCap ? Palette::Green : Palette::Border), 1.3f);
        std::wstring dInp = uiState.quotaInputText + (uiState.focusedField == TextFieldId::QuotaCap ? L"|" : L"");
        DrawTextStr(m_mainRt, dInp.empty() ? L"0" : dInp, m_fmtBodyBold, inpBox, Palette::White, false, DWRITE_TEXT_ALIGNMENT_CENTER);
        addHit(inpBox, HitAction::FocusField, static_cast<int>(TextFieldId::QuotaCap));

        DrawTextStr(m_mainRt, S.quotaAmountLbl, m_fmtTiny,
                    rtl ? D2D1::RectF(inpBox.right + 6, qy, qc.right - 12, qy + 28)
                        : D2D1::RectF(qc.left + 12, qy, inpBox.left - 6, qy + 28),
                    Palette::TextSecondary, rtl, DWRITE_TEXT_ALIGNMENT_LEADING);

        // Quick Presets
        qy += 34.0f;
        const wchar_t* qPres[4] = {L"500 MB", L"1 GB", L"5 GB", L"10 GB"};
        const int qPresMb[4] = {500, 1024, 5120, 10240};
        for (int i = 0; i < 4; ++i) {
            float px = qc.left + 10.0f + i * (pw4 + 5.0f);
            D2D1_RECT_F pr = {px, qy, px + pw4, qy + 26.0f};
            m_mainRt->FillRoundedRectangle(RRect(pr.left, pr.top, pr.right, pr.bottom, 6.0f), Brush(m_mainRt, Palette::BgHeader));
            m_mainRt->DrawRoundedRectangle(RRect(pr.left, pr.top, pr.right, pr.bottom, 6.0f), Brush(m_mainRt, Palette::Border), 1.0f);
            DrawTextStr(m_mainRt, qPres[i], m_fmtTiny, pr, Palette::White, false, DWRITE_TEXT_ALIGNMENT_CENTER);
            addHit(pr, HitAction::ApplyQuotaPreset, qPresMb[i]);
        }
        curY += quotaH + 10.0f;

        // 3) Active Per-App Rules Summary + Browse (.exe) Button
        D2D1_RECT_F rh = {pad, curY, rightEdge, curY + actHdrH};
        float xBtn = rtl ? rh.left : rh.right;
        D2D1_RECT_F addBtn = rtl ? D2D1::RectF(xBtn, rh.top + 2, xBtn + 114, rh.bottom - 2)
                                 : D2D1::RectF(xBtn - 114, rh.top + 2, xBtn, rh.bottom - 2);
        m_mainRt->FillRoundedRectangle(RRect(addBtn.left, addBtn.top, addBtn.right, addBtn.bottom, 5.0f),
                                       Brush(m_mainRt, Color(0x2EE58C, 0.18f)));
        DrawTextStr(m_mainRt, S.addAppRuleBtn, m_fmtTiny, addBtn, Palette::Green, rtl, DWRITE_TEXT_ALIGNMENT_CENTER);
        addHit(addBtn, HitAction::BrowseAndBlockApp);

        if (!ruledApps.empty()) {
            D2D1_RECT_F clrBtn = rtl ? D2D1::RectF(addBtn.right + 6, rh.top + 2, addBtn.right + 82, rh.bottom - 2)
                                     : D2D1::RectF(addBtn.left - 82, rh.top + 2, addBtn.left - 6, rh.bottom - 2);
            m_mainRt->FillRoundedRectangle(RRect(clrBtn.left, clrBtn.top, clrBtn.right, clrBtn.bottom, 5.0f), Brush(m_mainRt, Color(0xEF4444, 0.18f)));
            DrawTextStr(m_mainRt, S.clear, m_fmtTiny, clrBtn, Palette::RedBright, rtl, DWRITE_TEXT_ALIGNMENT_CENTER);
            addHit(clrBtn, HitAction::ClearAllAppRules);
        }
        DrawTextStr(m_mainRt, S.activeRulesTitle, m_fmtBodyBold,
                    rtl ? D2D1::RectF(addBtn.right + 88, rh.top, rh.right, rh.bottom)
                        : D2D1::RectF(rh.left, rh.top, addBtn.left - 88, rh.bottom),
                    Palette::White, rtl, DWRITE_TEXT_ALIGNMENT_LEADING);
        curY += actHdrH;

        if (ruledApps.empty()) {
            DrawTextStr(m_mainRt, S.noActiveRules, m_fmtTiny, {pad, curY, rightEdge, curY + 30},
                        Palette::TextSecondary, rtl, DWRITE_TEXT_ALIGNMENT_CENTER);
        } else {
            for (const auto* ap : ruledApps) {
                D2D1_RECT_F rr = {pad, curY, rightEdge, curY + 38.0f};
                m_mainRt->FillRoundedRectangle(RRect(rr.left, rr.top, rr.right, rr.bottom, 7.0f), Brush(m_mainRt, Palette::BgCard));
                std::wstring st;
                if (ap->rule.blocked) st = S.blockedBadge;
                else {
                    wchar_t b[64];
                    swprintf_s(b, L"↓ %llu KB/s  |  ↑ %llu KB/s",
                               (unsigned long long)ap->rule.dlLimitKbps, (unsigned long long)ap->rule.ulLimitKbps);
                    st = b;
                }
                DrawTextStr(m_mainRt, ap->displayName, m_fmtSmall, {rr.left + 10, rr.top, rr.right - 10, rr.bottom},
                            Palette::White, rtl, DWRITE_TEXT_ALIGNMENT_LEADING);
                DrawTextStr(m_mainRt, st, m_fmtTiny, {rr.left + 10, rr.top, rr.right - 10, rr.bottom},
                            ap->rule.blocked ? Palette::RedBright : Palette::Amber, ap->rule.blocked && rtl, DWRITE_TEXT_ALIGNMENT_TRAILING);
                curY += 44.0f;
            }
        }
        m_mainRt->PopAxisAlignedClip();
    } else if (uiState.activePage == Page::History) {
        // Period switcher + Export CSV / JSON
        const float ctrlH = 30.0f;
        const wchar_t* hLbls[3] = {S.histDaily, S.histWeekly, S.histMonthly};
        float x = rtl ? (W - pad) : pad;
        for (int i = 0; i < 3; ++i) {
            float cw = 64.0f;
            D2D1_RECT_F pr = rtl ? D2D1::RectF(x - cw, contentTop, x, contentTop + ctrlH)
                                 : D2D1::RectF(x, contentTop, x + cw, contentTop + ctrlH);
            bool sel = (static_cast<int>(uiState.historyPeriod) == i);
            m_mainRt->FillRoundedRectangle(RRect(pr.left, pr.top, pr.right, pr.bottom, 6.0f),
                                           Brush(m_mainRt, sel ? Color(0x2EE58C, 0.22f) : Palette::BgCard));
            DrawTextStr(m_mainRt, hLbls[i], m_fmtTiny, pr, sel ? Palette::Green : Palette::TextSecondary, rtl, DWRITE_TEXT_ALIGNMENT_CENTER);
            addHit(pr, HitAction::SetHistoryPeriod, i);
            x += rtl ? -(cw + 5.0f) : (cw + 5.0f);
        }

        D2D1_RECT_F btnJson = rtl ? D2D1::RectF(pad, contentTop, pad + 82, contentTop + ctrlH)
                                  : D2D1::RectF(W - pad - 82, contentTop, W - pad, contentTop + ctrlH);
        D2D1_RECT_F btnCsv  = rtl ? D2D1::RectF(btnJson.right + 5, contentTop, btnJson.right + 87, contentTop + ctrlH)
                                  : D2D1::RectF(btnJson.left - 87, contentTop, btnJson.left - 5, contentTop + ctrlH);
        m_mainRt->FillRoundedRectangle(RRect(btnCsv.left, btnCsv.top, btnCsv.right, btnCsv.bottom, 6.0f), Brush(m_mainRt, Palette::BgElevated));
        m_mainRt->FillRoundedRectangle(RRect(btnJson.left, btnJson.top, btnJson.right, btnJson.bottom, 6.0f), Brush(m_mainRt, Palette::BgElevated));
        DrawTextStr(m_mainRt, S.exportCsv, m_fmtTiny, btnCsv, Palette::Green, rtl, DWRITE_TEXT_ALIGNMENT_CENTER);
        DrawTextStr(m_mainRt, S.exportJson, m_fmtTiny, btnJson, Palette::Blue, rtl, DWRITE_TEXT_ALIGNMENT_CENTER);
        addHit(btnCsv, HitAction::ExportCsv);
        addHit(btnJson, HitAction::ExportJson);

        // 14-day chart
        float chartTop = contentTop + ctrlH + 8.0f;
        D2D1_RECT_F chartR = {pad, chartTop, W - pad, chartTop + 84.0f};
        m_mainRt->FillRoundedRectangle(RRect(chartR.left, chartR.top, chartR.right, chartR.bottom, 8.0f), Brush(m_mainRt, Palette::BgCard));
        int bars = std::min<int>(14, static_cast<int>(snap.daily.size()));
        uint64_t maxDay = 1024 * 1024;
        for (int i = 0; i < bars; ++i) maxDay = std::max(maxDay, snap.daily[i].rxBytes + snap.daily[i].txBytes);
        if (bars > 0) {
            float slotW = ((chartR.right - chartR.left) - 24.0f) / 14.0f;
            float bw = std::max(6.0f, slotW * 0.55f);
            for (int i = 0; i < bars; ++i) {
                const auto& d = snap.daily[bars - 1 - i];
                float bx = chartR.left + 12.0f + i * slotW + (slotW - bw) * 0.5f;
                float totH = std::max(3.0f, (static_cast<float>(d.rxBytes + d.txBytes) / maxDay) * 56.0f);
                float by = chartR.bottom - 18.0f;
                m_mainRt->FillRoundedRectangle(RRect(bx, by - totH, bx + bw, by, 3.0f),
                                               Brush(m_mainRt, (bars - 1 - i == 0) ? Palette::Green : Palette::Blue));
                std::wstring dayNum = (d.date.size() >= 10) ? d.date.substr(8, 2) : d.date;
                DrawTextStr(m_mainRt, dayNum, m_fmtTiny, {bx - 4, by + 1, bx + bw + 4, chartR.bottom - 2},
                            Palette::TextMuted, false, DWRITE_TEXT_ALIGNMENT_CENTER);
            }
        }

        // App breakdown for selected period (Daily / Weekly / Monthly)
        float listTop = chartR.bottom + 8.0f;
        float viewH = std::max(40.0f, contentBottom - listTop);
        const float rowH = 38.0f, rowGap = 5.0f;
        float totalH = snap.apps.empty() ? 0.0f : (snap.apps.size() * (rowH + rowGap) - rowGap);
        uiState.maxScroll = std::max(0.0f, totalH - viewH);
        float scroll = std::clamp(uiState.scrollOffset, 0.0f, uiState.maxScroll);

        m_mainRt->PushAxisAlignedClip({pad, listTop, W - pad, contentBottom}, D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
        for (size_t i = 0; i < snap.apps.size(); ++i) {
            float y = listTop + i * (rowH + rowGap) - scroll;
            if (y + rowH < listTop || y > contentBottom) continue;
            const auto& a = snap.apps[i];
            uint64_t rx = a.todayRx, tx = a.todayTx;
            if (uiState.historyPeriod == HistoryPeriod::Weekly) { rx = a.weekRx; tx = a.weekTx; }
            else if (uiState.historyPeriod == HistoryPeriod::Monthly) { rx = a.monthRx; tx = a.monthTx; }
            D2D1_RECT_F rr = {pad, y, W - pad, y + rowH};
            m_mainRt->FillRoundedRectangle(RRect(rr.left, rr.top, rr.right, rr.bottom, 7.0f), Brush(m_mainRt, Palette::BgCard));
            std::wstring dlul = L"↓ " + FormatBytes(rx) + L"  |  ↑ " + FormatBytes(tx);
            std::wstring tot = FormatBytes(rx + tx);
            if (rtl) {
                DrawTextStr(m_mainRt, a.displayName, m_fmtSmall, {rr.right - 145, rr.top, rr.right - 10, rr.bottom}, Palette::White, true, DWRITE_TEXT_ALIGNMENT_LEADING);
                DrawTextStr(m_mainRt, dlul, m_fmtTiny, {rr.left + 74, rr.top, rr.right - 148, rr.bottom}, Palette::TextSecondary, false, DWRITE_TEXT_ALIGNMENT_CENTER);
                DrawTextStr(m_mainRt, tot, m_fmtSmall, {rr.left + 10, rr.top, rr.left + 72, rr.bottom}, Palette::Green, false, DWRITE_TEXT_ALIGNMENT_LEADING);
            } else {
                DrawTextStr(m_mainRt, a.displayName, m_fmtSmall, {rr.left + 10, rr.top, rr.left + 145, rr.bottom}, Palette::White, false, DWRITE_TEXT_ALIGNMENT_LEADING);
                DrawTextStr(m_mainRt, dlul, m_fmtTiny, {rr.left + 148, rr.top, rr.right - 74, rr.bottom}, Palette::TextSecondary, false, DWRITE_TEXT_ALIGNMENT_CENTER);
                DrawTextStr(m_mainRt, tot, m_fmtSmall, {rr.right - 72, rr.top, rr.right - 10, rr.bottom}, Palette::Green, false, DWRITE_TEXT_ALIGNMENT_TRAILING);
            }
        }
        m_mainRt->PopAxisAlignedClip();
    } else if (uiState.activePage == Page::Settings) {
        // Categorized Collapsible Settings (5 categories with clear sub-items)
        const int targetRows = std::max<int>(1, static_cast<int>(cfg.pingTargets.size()));
        const float catHdrH = 36.0f, catGap = 8.0f;
        const float bodyHeights[5] = {
            196.0f,                         // Cat 0: Language (3x2 grid) + Autostart + Admin + Portable
            152.0f,                         // Cat 1: IP Mode (Local/Public) + Hide IP + Mbps + App Sort Order
            108.0f + targetRows * 28.0f,    // Cat 2: Connection & Multi-IP Ping
            262.0f,                         // Cat 3: Taskbar (incl. Slider) & Floating Widget Mode
            122.0f                          // Cat 4: Hotkey, Data Folder, Reset All
        };
        float totalH = 0.0f;
        for (int c = 0; c < 5; ++c) {
            totalH += catHdrH + (uiState.setCatOpen[c] ? bodyHeights[c] : 0.0f) + catGap;
        }
        float viewH = std::max(40.0f, contentBottom - contentTop);
        uiState.maxScroll = std::max(0.0f, totalH - viewH);
        float scroll = std::clamp(uiState.scrollOffset, 0.0f, uiState.maxScroll);

        m_mainRt->PushAxisAlignedClip({pad, contentTop, W - pad, contentBottom}, D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
        float curY = contentTop - scroll;
        float rightEdge = W - pad - (uiState.maxScroll > 0 ? 6.0f : 0.0f);
        auto addClippedHit = [&](D2D1_RECT_F r, HitAction a, int p = 0, const std::wstring& k = L"") {
            D2D1_RECT_F cr = r;
            cr.top = std::max(cr.top, contentTop);
            cr.bottom = std::min(cr.bottom, contentBottom);
            if (cr.bottom > cr.top) addHit(cr, a, p, k);
        };

        const wchar_t* catTitles[5] = {
            S.catGeneral, S.catPrivacy, S.catPing, S.catTaskbarWidget, S.catDataMaint
        };
        const wchar_t* catIcons[5] = {L"⚙", L"👁", L"📡", L"🖥", L"🗄"};
        const wchar_t* hkTxt = (cfg.resetHotkey == HotkeyMode::CtrlShiftR) ? L"Ctrl+Shift+R"
                             : (cfg.resetHotkey == HotkeyMode::CtrlAltR ? L"Ctrl+Alt+R" : L"Off");
        std::wstring catBadges[5] = {
            LangNativeName(cfg.lang),
            std::wstring(cfg.showPublicIp ? S.ipPublic : S.ipLocal),
            cfg.pingEnabled ? (std::to_wstring(cfg.pingTargets.size()) + L" • " + std::to_wstring(cfg.pingIntervalSec) + L"s") : S.pingDisabled,
            cfg.showTaskbarWidget ? (cfg.tbPingSlider ? L"Slider" : S.tbPing) : S.quotaOff,
            hkTxt
        };

        for (int c = 0; c < 5; ++c) {
            bool open = uiState.setCatOpen[c];
            float cardH = catHdrH + (open ? bodyHeights[c] : 0.0f);
            D2D1_RECT_F card = {pad, curY, rightEdge, curY + cardH};
            if (card.bottom >= contentTop && card.top <= contentBottom) {
                m_mainRt->FillRoundedRectangle(RRect(card.left, card.top, card.right, card.bottom, 10.0f),
                                               Brush(m_mainRt, Palette::BgCard));
                m_mainRt->DrawRoundedRectangle(RRect(card.left, card.top, card.right, card.bottom, 10.0f),
                                               Brush(m_mainRt, open ? Palette::BorderActive : Palette::Border), 1.0f);

                // Category header
                D2D1_RECT_F hdr = {card.left, card.top, card.right, card.top + catHdrH};
                if (isHov(HitAction::ToggleSettingsCat, c)) {
                    m_mainRt->FillRoundedRectangle(RRect(hdr.left + 1, hdr.top + 1, hdr.right - 1, hdr.bottom - 1, 9.0f),
                                                   Brush(m_mainRt, Palette::BgCardHover));
                }
                std::wstring hTitle = std::wstring(catIcons[c]) + L"  " + catTitles[c];
                D2D1_RECT_F chevR = rtl ? D2D1::RectF(hdr.left + 8, hdr.top, hdr.left + 28, hdr.bottom)
                                        : D2D1::RectF(hdr.right - 28, hdr.top, hdr.right - 8, hdr.bottom);
                DrawTextStr(m_mainRt, open ? L"▾" : L"▸", m_fmtSmall, chevR, Palette::Green, false, DWRITE_TEXT_ALIGNMENT_CENTER);

                D2D1_RECT_F bdgR = rtl ? D2D1::RectF(chevR.right + 4, hdr.top + 7, chevR.right + 96, hdr.bottom - 7)
                                       : D2D1::RectF(chevR.left - 96, hdr.top + 7, chevR.left - 4, hdr.bottom - 7);
                m_mainRt->FillRoundedRectangle(RRect(bdgR.left, bdgR.top, bdgR.right, bdgR.bottom, 6.0f),
                                               Brush(m_mainRt, Palette::BgHeader));
                DrawTextStr(m_mainRt, catBadges[c], m_fmtTiny, bdgR, Palette::TextSecondary, rtl, DWRITE_TEXT_ALIGNMENT_CENTER);

                D2D1_RECT_F titR = rtl ? D2D1::RectF(bdgR.right + 8, hdr.top, hdr.right - 12, hdr.bottom)
                                       : D2D1::RectF(hdr.left + 12, hdr.top, bdgR.left - 8, hdr.bottom);
                DrawTextStr(m_mainRt, hTitle, m_fmtBodyBold, titR, Palette::White, rtl, DWRITE_TEXT_ALIGNMENT_LEADING);
                addClippedHit(hdr, HitAction::ToggleSettingsCat, c);

                if (open) {
                    m_mainRt->DrawLine(D2D1::Point2F(card.left + 10, hdr.bottom),
                                       D2D1::Point2F(card.right - 10, hdr.bottom),
                                       Brush(m_mainRt, Palette::Divider), 1.0f);

                    float sy = hdr.bottom + 8.0f;
                    auto drawSubToggle = [&](const wchar_t* label, bool state, HitAction act) {
                        D2D1_RECT_F rr = {card.left + 10, sy, card.right - 10, sy + 32.0f};
                        m_mainRt->FillRoundedRectangle(RRect(rr.left, rr.top, rr.right, rr.bottom, 7.0f),
                                                       Brush(m_mainRt, isHov(act) ? Palette::BgElevated : Palette::BgHeader));
                        D2D1_RECT_F sw = rtl ? D2D1::RectF(rr.left + 8, rr.top + 6, rr.left + 46, rr.top + 26)
                                             : D2D1::RectF(rr.right - 46, rr.top + 6, rr.right - 8, rr.top + 26);
                        DrawToggleSwitch(m_mainRt, sw, state, isHov(act));
                        D2D1_RECT_F tr = rtl ? D2D1::RectF(sw.right + 8, rr.top, rr.right - 10, rr.bottom)
                                             : D2D1::RectF(rr.left + 10, rr.top, sw.left - 8, rr.bottom);
                        DrawTextStr(m_mainRt, label, m_fmtTiny, tr, Palette::White, rtl, DWRITE_TEXT_ALIGNMENT_LEADING);
                        addClippedHit(rr, act);
                        sy += 36.0f;
                    };

                    if (c == 0) {
                        // Language label + 3x2 grid of 6 languages
                        DrawTextStr(m_mainRt, S.setLang, m_fmtTiny, {card.left + 12, sy, card.right - 12, sy + 18},
                                    Palette::TextSecondary, rtl, DWRITE_TEXT_ALIGNMENT_LEADING);
                        sy += 20.0f;
                        float lw = ((card.right - card.left) - 32.0f) / 3.0f;
                        const Lang langOrder[6] = {Lang::FA, Lang::EN, Lang::AR, Lang::RU, Lang::ZH, Lang::HI};
                        for (int li = 0; li < 6; ++li) {
                            int col = li % 3, row = li / 3;
                            float lx = card.left + 10.0f + col * (lw + 6.0f);
                            float ly = sy + row * 30.0f;
                            D2D1_RECT_F lr = {lx, ly, lx + lw, ly + 25.0f};
                            bool sel = (cfg.lang == langOrder[li]);
                            bool hov = isHov(HitAction::SetLang, static_cast<int>(langOrder[li]));
                            m_mainRt->FillRoundedRectangle(RRect(lr.left, lr.top, lr.right, lr.bottom, 6.0f),
                                                           Brush(m_mainRt, sel ? Color(0x2EE58C, 0.22f) : (hov ? Palette::BgElevated : Palette::BgHeader)));
                            m_mainRt->DrawRoundedRectangle(RRect(lr.left, lr.top, lr.right, lr.bottom, 6.0f),
                                                           Brush(m_mainRt, sel ? Palette::Green : Palette::Border), 1.0f);
                            DrawTextStr(m_mainRt, LangNativeName(langOrder[li]), m_fmtTiny, lr,
                                        sel ? Palette::Green : Palette::White, false, DWRITE_TEXT_ALIGNMENT_CENTER);
                            addClippedHit(lr, HitAction::SetLang, static_cast<int>(langOrder[li]));
                        }
                        sy += 64.0f;
                        drawSubToggle(S.setAutostart, cfg.autoStart, HitAction::ToggleAutoStart);
                        // Admin task button row
                        D2D1_RECT_F admR = {card.left + 10, sy, card.right - 10, sy + 32.0f};
                        m_mainRt->FillRoundedRectangle(RRect(admR.left, admR.top, admR.right, admR.bottom, 7.0f),
                                                       Brush(m_mainRt, isHov(HitAction::InstallAdminTask) ? Palette::BgElevated : Palette::BgHeader));
                        D2D1_RECT_F abtn = rtl ? D2D1::RectF(admR.left + 8, admR.top + 5, admR.left + 88, admR.bottom - 5)
                                               : D2D1::RectF(admR.right - 88, admR.top + 5, admR.right - 8, admR.bottom - 5);
                        m_mainRt->FillRoundedRectangle(RRect(abtn.left, abtn.top, abtn.right, abtn.bottom, 5.0f),
                                                       Brush(m_mainRt, uiState.adminTaskActive ? Color(0x2EE58C, 0.18f) : Palette::BgCardHover));
                        DrawTextStr(m_mainRt, uiState.adminTaskActive ? L"✓" : S.adminBannerBtn, m_fmtTiny, abtn,
                                    uiState.adminTaskActive ? Palette::Green : Palette::White, rtl, DWRITE_TEXT_ALIGNMENT_CENTER);
                        DrawTextStr(m_mainRt, S.setAdminTask, m_fmtTiny,
                                    rtl ? D2D1::RectF(abtn.right + 8, admR.top, admR.right - 10, admR.bottom)
                                        : D2D1::RectF(admR.left + 10, admR.top, abtn.left - 8, admR.bottom),
                                    Palette::White, rtl, DWRITE_TEXT_ALIGNMENT_LEADING);
                        addClippedHit(admR, HitAction::InstallAdminTask);
                        sy += 36.0f;
                        drawSubToggle(S.setPortable, cfg.portableMode, HitAction::TogglePortable);
                    } else if (c == 1) {
                        // Privacy, Header IP Display & Stable App Sorting
                        auto drawTwoPillRow = [&](const wchar_t* lbl, const wchar_t* optA, const wchar_t* optB,
                                                  bool selB, HitAction act) {
                            D2D1_RECT_F rr = {card.left + 10, sy, card.right - 10, sy + 32.0f};
                            m_mainRt->FillRoundedRectangle(RRect(rr.left, rr.top, rr.right, rr.bottom, 7.0f), Brush(m_mainRt, Palette::BgHeader));
                            float pw = 76.0f;
                            D2D1_RECT_F p1 = rtl ? D2D1::RectF(rr.left + 6, rr.top + 4, rr.left + 6 + pw, rr.bottom - 4)
                                                 : D2D1::RectF(rr.right - 12 - 2 * pw, rr.top + 4, rr.right - 12 - pw, rr.bottom - 4);
                            D2D1_RECT_F p2 = rtl ? D2D1::RectF(p1.right + 4, rr.top + 4, p1.right + 4 + pw, rr.bottom - 4)
                                                 : D2D1::RectF(p1.right + 4, rr.top + 4, rr.right - 6, rr.bottom - 4);
                            m_mainRt->FillRoundedRectangle(RRect(p1.left, p1.top, p1.right, p1.bottom, 5.0f),
                                                           Brush(m_mainRt, !selB ? Color(0x2EE58C, 0.22f) : Palette::BgCard));
                            m_mainRt->FillRoundedRectangle(RRect(p2.left, p2.top, p2.right, p2.bottom, 5.0f),
                                                           Brush(m_mainRt, selB ? Color(0x38BDF8, 0.22f) : Palette::BgCard));
                            DrawTextStr(m_mainRt, optA, m_fmtTiny, p1, !selB ? Palette::Green : Palette::TextSecondary, rtl, DWRITE_TEXT_ALIGNMENT_CENTER);
                            DrawTextStr(m_mainRt, optB, m_fmtTiny, p2, selB ? Palette::Blue : Palette::TextSecondary, rtl, DWRITE_TEXT_ALIGNMENT_CENTER);
                            D2D1_RECT_F tr = rtl ? D2D1::RectF(p2.right + 8, rr.top, rr.right - 10, rr.bottom)
                                                 : D2D1::RectF(rr.left + 10, rr.top, p1.left - 8, rr.bottom);
                            DrawTextStr(m_mainRt, lbl, m_fmtTiny, tr, Palette::White, rtl, DWRITE_TEXT_ALIGNMENT_LEADING);
                            addClippedHit(rr, act);
                            sy += 36.0f;
                        };
                        drawTwoPillRow(S.ipModeLbl, S.ipLocal, S.ipPublic, cfg.showPublicIp, HitAction::ToggleShowPublicIp);
                        drawSubToggle(S.hideIp, cfg.hideIp, HitAction::ToggleHideIp);
                        drawSubToggle(S.setUnitBits, cfg.speedInBits, HitAction::ToggleBitsUnit);
                        drawTwoPillRow(S.sortOrderLbl, S.sortHighLow, S.sortLowHigh, cfg.appSortAsc, HitAction::ToggleAppSortOrder);
                    } else if (c == 2) {
                        // Connection & Multi-IP Ping
                        drawSubToggle(S.pingEnable, cfg.pingEnabled, HitAction::TogglePingEnabled);

                        D2D1_RECT_F pAdd = rtl ? D2D1::RectF(card.left + 10, sy, card.left + 76, sy + 26)
                                               : D2D1::RectF(card.right - 76, sy, card.right - 10, sy + 26);
                        m_mainRt->FillRoundedRectangle(RRect(pAdd.left, pAdd.top, pAdd.right, pAdd.bottom, 6.0f), Brush(m_mainRt, Palette::Green));
                        DrawTextStr(m_mainRt, S.pingAddBtn, m_fmtTiny, pAdd, Palette::BgHeader, rtl, DWRITE_TEXT_ALIGNMENT_CENTER);
                        addClippedHit(pAdd, HitAction::AddPingTarget);

                        D2D1_RECT_F pInp = rtl ? D2D1::RectF(pAdd.right + 6, sy, pAdd.right + 150, sy + 26)
                                               : D2D1::RectF(pAdd.left - 150, sy, pAdd.left - 6, sy + 26);
                        m_mainRt->FillRoundedRectangle(RRect(pInp.left, pInp.top, pInp.right, pInp.bottom, 6.0f), Brush(m_mainRt, Palette::BgHeader));
                        m_mainRt->DrawRoundedRectangle(RRect(pInp.left, pInp.top, pInp.right, pInp.bottom, 6.0f),
                                                       Brush(m_mainRt, uiState.focusedField == TextFieldId::PingTarget ? Palette::Green : Palette::Border), 1.3f);
                        std::wstring pDisp = uiState.pingInputText + (uiState.focusedField == TextFieldId::PingTarget ? L"|" : L"");
                        DrawTextStr(m_mainRt, pDisp, m_fmtSmall, pInp, Palette::White, false, DWRITE_TEXT_ALIGNMENT_CENTER);
                        addClippedHit(pInp, HitAction::FocusField, static_cast<int>(TextFieldId::PingTarget));

                        DrawTextStr(m_mainRt, S.pingTargetLbl, m_fmtTiny,
                                    rtl ? D2D1::RectF(pInp.right + 6, sy, card.right - 12, sy + 26)
                                        : D2D1::RectF(card.left + 12, sy, pInp.left - 6, sy + 26),
                                    Palette::TextSecondary, rtl, DWRITE_TEXT_ALIGNMENT_LEADING);

                        sy += 32.0f;
                        const int ivals[3] = {1, 2, 5};
                        const wchar_t* iLbls[3] = {L"1s", L"2s", L"5s"};
                        float ix = rtl ? (card.right - 12) : (card.left + 12);
                        DrawTextStr(m_mainRt, S.pingIntervalLbl, m_fmtTiny,
                                    rtl ? D2D1::RectF(ix - 82, sy, ix, sy + 24) : D2D1::RectF(ix, sy, ix + 82, sy + 24),
                                    Palette::TextSecondary, rtl, DWRITE_TEXT_ALIGNMENT_LEADING);
                        ix += rtl ? -86.0f : 86.0f;
                        for (int i = 0; i < 3; ++i) {
                            D2D1_RECT_F ir = rtl ? D2D1::RectF(ix - 36, sy, ix, sy + 24) : D2D1::RectF(ix, sy, ix + 36, sy + 24);
                            bool sel = (cfg.pingIntervalSec == ivals[i]);
                            m_mainRt->FillRoundedRectangle(RRect(ir.left, ir.top, ir.right, ir.bottom, 5.0f),
                                                           Brush(m_mainRt, sel ? Color(0x2EE58C, 0.22f) : Palette::BgHeader));
                            DrawTextStr(m_mainRt, iLbls[i], m_fmtTiny, ir, sel ? Palette::Green : Palette::TextSecondary, false, DWRITE_TEXT_ALIGNMENT_CENTER);
                            addClippedHit(ir, HitAction::SetPingInterval, ivals[i]);
                            ix += rtl ? -40.0f : 40.0f;
                        }

                        sy += 30.0f;
                        if (cfg.pingTargets.empty()) {
                            DrawTextStr(m_mainRt, S.pingNoTargets, m_fmtTiny, {card.left + 12, sy, card.right - 12, sy + 24},
                                        Palette::TextMuted, rtl, DWRITE_TEXT_ALIGNMENT_CENTER);
                        } else {
                            for (size_t i = 0; i < cfg.pingTargets.size(); ++i) {
                                D2D1_RECT_F tr = {card.left + 10, sy + i * 28.0f, card.right - 10, sy + i * 28.0f + 24.0f};
                                bool isPrim = (static_cast<int>(i) == cfg.primaryPingIdx);
                                m_mainRt->FillRoundedRectangle(RRect(tr.left, tr.top, tr.right, tr.bottom, 5.0f),
                                                               Brush(m_mainRt, isPrim ? Color(0x2EE58C, 0.12f) : Palette::BgHeader));

                                D2D1_RECT_F delR = rtl ? D2D1::RectF(tr.left + 4, tr.top + 2, tr.left + 24, tr.bottom - 2)
                                                       : D2D1::RectF(tr.right - 24, tr.top + 2, tr.right - 4, tr.bottom - 2);
                                DrawTextStr(m_mainRt, L"✕", m_fmtTiny, delR, Palette::RedBright, false, DWRITE_TEXT_ALIGNMENT_CENTER);
                                addClippedHit(delR, HitAction::RemovePingTarget, static_cast<int>(i));

                                D2D1_RECT_F starR = rtl ? D2D1::RectF(tr.right - 24, tr.top + 2, tr.right - 4, tr.bottom - 2)
                                                        : D2D1::RectF(tr.left + 4, tr.top + 2, tr.left + 24, tr.bottom - 2);
                                DrawTextStr(m_mainRt, isPrim ? L"★" : L"☆", m_fmtTiny, starR, isPrim ? Palette::Green : Palette::TextMuted, false, DWRITE_TEXT_ALIGNMENT_CENTER);
                                addClippedHit(starR, HitAction::SetPrimaryPingTarget, static_cast<int>(i));

                                PingHealth h = PingHealth::Disabled;
                                int ms = -1;
                                if (cfg.pingEnabled && i < snap.ping.targets.size()) {
                                    h = snap.ping.targets[i].health;
                                    ms = snap.ping.targets[i].latencyMs;
                                }
                                Color pCol = Palette::TextMuted;
                                std::wstring msTxt = S.pingDisabled;
                                if (cfg.pingEnabled) {
                                    if (h == PingHealth::Online) { pCol = Palette::Green; msTxt = L"● " + std::to_wstring(ms) + L" ms"; }
                                    else if (h == PingHealth::HighLatency) { pCol = Palette::Amber; msTxt = L"● " + std::to_wstring(ms) + L" ms"; }
                                    else if (h == PingHealth::Offline) { pCol = Palette::RedBright; msTxt = L"● Timeout"; }
                                    else { msTxt = L"● ..."; }
                                }
                                std::wstring numHost = std::to_wstring(i + 1) + L". " + cfg.pingTargets[i];
                                if (rtl) {
                                    DrawTextStr(m_mainRt, numHost, m_fmtSmall, {delR.right + 86, tr.top, starR.left - 6, tr.bottom},
                                                Palette::White, false, DWRITE_TEXT_ALIGNMENT_TRAILING);
                                    DrawTextStr(m_mainRt, msTxt, m_fmtTiny, {delR.right + 6, tr.top, delR.right + 84, tr.bottom},
                                                pCol, false, DWRITE_TEXT_ALIGNMENT_LEADING);
                                } else {
                                    DrawTextStr(m_mainRt, numHost, m_fmtSmall, {starR.right + 6, tr.top, delR.left - 86, tr.bottom},
                                                Palette::White, false, DWRITE_TEXT_ALIGNMENT_LEADING);
                                    DrawTextStr(m_mainRt, msTxt, m_fmtTiny, {delR.left - 84, tr.top, delR.left - 6, tr.bottom},
                                                pCol, false, DWRITE_TEXT_ALIGNMENT_TRAILING);
                                }
                            }
                        }
                    } else if (c == 3) {
                        // Taskbar Readout (incl. Ping Slider) & Floating Widget Mode
                        drawSubToggle(S.tbEnable, cfg.showTaskbarWidget, HitAction::ToggleTaskbarWidget);

                        struct TbChk { const wchar_t* lbl; bool checked; HitAction act; };
                        TbChk chks[5] = {
                            {S.tbPing,       cfg.tbShowPing,   HitAction::ToggleTbShowPing},
                            {S.tbPingSlider, cfg.tbPingSlider, HitAction::ToggleTbPingSlider},
                            {S.tbDl,         cfg.tbShowDl,     HitAction::ToggleTbShowDl},
                            {S.tbUl,         cfg.tbShowUl,     HitAction::ToggleTbShowUl},
                            {S.tbData,       cfg.tbShowData,   HitAction::ToggleTbShowData}
                        };
                        float halfW = ((card.right - card.left) - 24.0f) * 0.5f;
                        for (int i = 0; i < 5; ++i) {
                            int col = i % 2, row = i / 2;
                            float cx0 = card.left + 10.0f + (rtl ? (1 - col) : col) * (halfW + 4.0f);
                            float cy0 = sy + row * 28.0f;
                            D2D1_RECT_F cr = {cx0, cy0, cx0 + halfW, cy0 + 24.0f};
                            D2D1_RECT_F box = rtl ? D2D1::RectF(cr.right - 20, cr.top + 3, cr.right - 2, cr.top + 21)
                                                  : D2D1::RectF(cr.left + 2, cr.top + 3, cr.left + 20, cr.top + 21);
                            DrawCheckbox(m_mainRt, box, chks[i].checked, isHov(chks[i].act));
                            DrawTextStr(m_mainRt, chks[i].lbl, m_fmtTiny,
                                        rtl ? D2D1::RectF(cr.left + 2, cr.top, box.left - 5, cr.bottom)
                                            : D2D1::RectF(box.right + 5, cr.top, cr.right - 2, cr.bottom),
                                        Palette::White, rtl, DWRITE_TEXT_ALIGNMENT_LEADING);
                            addClippedHit(cr, chks[i].act);
                        }
                        sy += 86.0f;

                        // Data source selector
                        DrawTextStr(m_mainRt, S.tbSourceLbl, m_fmtTiny,
                                    rtl ? D2D1::RectF(card.right - 84, sy, card.right - 12, sy + 24)
                                        : D2D1::RectF(card.left + 12, sy, card.left + 84, sy + 24),
                                    Palette::TextSecondary, rtl, DWRITE_TEXT_ALIGNMENT_LEADING);
                        const wchar_t* dsLbls[3] = {S.session, S.today, S.widgetWatch};
                        float dsw = ((card.right - card.left) - 96.0f - 10.0f) / 3.0f;
                        for (int i = 0; i < 3; ++i) {
                            float dx = (rtl ? (card.left + 10.0f) : (card.left + 88.0f)) + i * (dsw + 5.0f);
                            D2D1_RECT_F dr = {dx, sy, dx + dsw, sy + 24.0f};
                            bool sel = (static_cast<int>(cfg.tbDataSource) == i);
                            m_mainRt->FillRoundedRectangle(RRect(dr.left, dr.top, dr.right, dr.bottom, 5.0f),
                                                           Brush(m_mainRt, sel ? Color(0x38BDF8, 0.22f) : Palette::BgHeader));
                            DrawTextStr(m_mainRt, dsLbls[i], m_fmtTiny, dr, sel ? Palette::Blue : Palette::TextSecondary, rtl, DWRITE_TEXT_ALIGNMENT_CENTER);
                            addClippedHit(dr, HitAction::SetTbDataSource, i);
                        }
                        sy += 30.0f;

                        drawSubToggle(S.setWidget, cfg.showWidget, HitAction::ToggleWidget);

                        // Widget mode selector (All | Watch | Ping)
                        DrawTextStr(m_mainRt, S.setWidgetMode, m_fmtTiny,
                                    rtl ? D2D1::RectF(card.right - 110, sy, card.right - 12, sy + 24)
                                        : D2D1::RectF(card.left + 12, sy, card.left + 110, sy + 24),
                                    Palette::TextSecondary, rtl, DWRITE_TEXT_ALIGNMENT_LEADING);
                        const wchar_t* wmLbls[3] = {S.widgetAll, S.widgetWatch, S.widgetPings};
                        float wmw = ((card.right - card.left) - 122.0f - 10.0f) / 3.0f;
                        for (int i = 0; i < 3; ++i) {
                            float wx = (rtl ? (card.left + 10.0f) : (card.left + 114.0f)) + i * (wmw + 5.0f);
                            D2D1_RECT_F wr = {wx, sy, wx + wmw, sy + 24.0f};
                            bool sel = (static_cast<int>(cfg.widgetMode) == i);
                            m_mainRt->FillRoundedRectangle(RRect(wr.left, wr.top, wr.right, wr.bottom, 5.0f),
                                                           Brush(m_mainRt, sel ? Color(0x2EE58C, 0.22f) : Palette::BgHeader));
                            DrawTextStr(m_mainRt, wmLbls[i], m_fmtTiny, wr, sel ? Palette::Green : Palette::TextSecondary, rtl, DWRITE_TEXT_ALIGNMENT_CENTER);
                            addClippedHit(wr, HitAction::SetWidgetMode, i);
                        }
                        sy += 30.0f;

                        drawSubToggle(S.setTopMost, cfg.widgetTopMost, HitAction::ToggleTopMost);
                    } else if (c == 4) {
                        // Hotkey, Open Data Folder & Reset All Stats
                        auto drawBtnRow = [&](const wchar_t* lbl, const wchar_t* btnTxt, HitAction act, int pay, Color bg, Color fg) {
                            D2D1_RECT_F rr = {card.left + 10, sy, card.right - 10, sy + 32.0f};
                            m_mainRt->FillRoundedRectangle(RRect(rr.left, rr.top, rr.right, rr.bottom, 7.0f),
                                                           Brush(m_mainRt, isHov(act, pay) ? Palette::BgElevated : Palette::BgHeader));
                            D2D1_RECT_F br = rtl ? D2D1::RectF(rr.left + 6, rr.top + 4, rr.left + 96, rr.bottom - 4)
                                                 : D2D1::RectF(rr.right - 96, rr.top + 4, rr.right - 6, rr.bottom - 4);
                            m_mainRt->FillRoundedRectangle(RRect(br.left, br.top, br.right, br.bottom, 5.0f), Brush(m_mainRt, bg));
                            DrawTextStr(m_mainRt, btnTxt, m_fmtTiny, br, fg, rtl, DWRITE_TEXT_ALIGNMENT_CENTER);
                            D2D1_RECT_F tr = rtl ? D2D1::RectF(br.right + 8, rr.top, rr.right - 10, rr.bottom)
                                                 : D2D1::RectF(rr.left + 10, rr.top, br.left - 8, rr.bottom);
                            DrawTextStr(m_mainRt, lbl, m_fmtTiny, tr, Palette::White, rtl, DWRITE_TEXT_ALIGNMENT_LEADING);
                            addClippedHit(rr, act, pay);
                            sy += 36.0f;
                        };
                        drawBtnRow(S.setHotkey, hkTxt, HitAction::CycleHotkey, 0, Palette::BgElevated, Palette::White);
                        drawBtnRow(S.openDataFolder, S.openFolder, HitAction::OpenDataDir, 0, Palette::BgElevated, Palette::White);

                        D2D1_RECT_F rstAll = {card.left + 10, sy, card.right - 10, sy + 32.0f};
                        m_mainRt->FillRoundedRectangle(RRect(rstAll.left, rstAll.top, rstAll.right, rstAll.bottom, 7.0f),
                                                       Brush(m_mainRt, isHov(HitAction::PromptReset, static_cast<int>(ConfirmTarget::AllStats))
                                                             ? Color(0xEF4444, 0.28f) : Color(0xEF4444, 0.16f)));
                        DrawTextStr(m_mainRt, S.resetAllStats, m_fmtSmall, rstAll, Palette::RedBright, rtl, DWRITE_TEXT_ALIGNMENT_CENTER);
                        addClippedHit(rstAll, HitAction::PromptReset, static_cast<int>(ConfirmTarget::AllStats));
                    }
                }
            }
            curY += cardH + catGap;
        }
        m_mainRt->PopAxisAlignedClip();

        if (uiState.maxScroll > 0.0f) {
            float barH = std::max(24.0f, viewH * (viewH / (viewH + uiState.maxScroll)));
            float barY = contentTop + (scroll / uiState.maxScroll) * (viewH - barH);
            m_mainRt->FillRoundedRectangle(RRect(W - pad - 3.5f, barY, W - pad, barY + barH, 1.5f), Brush(m_mainRt, Palette::Border));
        }
    } else if (uiState.activePage == Page::Updates) {
        D2D1_RECT_F uc = {pad, contentTop, W - pad, contentTop + 190.0f};
        m_mainRt->FillRoundedRectangle(RRect(uc.left, uc.top, uc.right, uc.bottom, 10.0f), Brush(m_mainRt, Palette::BgCard));
        m_mainRt->DrawRoundedRectangle(RRect(uc.left, uc.top, uc.right, uc.bottom, 10.0f),
                                       Brush(m_mainRt, (updInfo.state == UpdateState::Available) ? Palette::Green : Palette::Border), 1.0f);

        DrawTextStr(m_mainRt, S.updTitle, m_fmtBodyBold, {uc.left + 14, uc.top + 10, uc.right - 14, uc.top + 32},
                    Palette::White, rtl, DWRITE_TEXT_ALIGNMENT_LEADING);
        DrawTextStr(m_mainRt, std::wstring(S.updCurrent) + L"  " + kAppVersion, m_fmtSmall,
                    {uc.left + 14, uc.top + 34, uc.right - 14, uc.top + 54}, Palette::TextSecondary, rtl, DWRITE_TEXT_ALIGNMENT_LEADING);
        std::wstring latStr = updInfo.latestVersion.empty() ? L"—" : (L"V " + updInfo.latestVersion);
        DrawTextStr(m_mainRt, std::wstring(S.updLatest) + L"  " + latStr, m_fmtSmall,
                    {uc.left + 14, uc.top + 54, uc.right - 14, uc.top + 74}, Palette::Blue, rtl, DWRITE_TEXT_ALIGNMENT_LEADING);

        const wchar_t* stMsg = S.updUpToDate;
        Color stCol = Palette::TextSecondary;
        if (updInfo.state == UpdateState::Checking) { stMsg = S.updChecking; stCol = Palette::Blue; }
        else if (updInfo.state == UpdateState::Available) { stMsg = S.updAvailable; stCol = Palette::Green; }
        else if (updInfo.state == UpdateState::Downloading) { stMsg = S.updDownloading; stCol = Palette::Green; }
        else if (updInfo.state == UpdateState::ReadyToRestart) { stMsg = S.updReady; stCol = Palette::Green; }
        else if (updInfo.state == UpdateState::Error) { stMsg = S.updError; stCol = Palette::RedBright; }

        std::wstring fullSt = stMsg;
        if (updInfo.state == UpdateState::Downloading) fullSt += L" " + std::to_wstring(updInfo.downloadProgress) + L"%";
        DrawTextStr(m_mainRt, fullSt, m_fmtSmall, {uc.left + 14, uc.top + 80, uc.right - 14, uc.top + 102},
                    stCol, rtl, DWRITE_TEXT_ALIGNMENT_LEADING);

        if (updInfo.state == UpdateState::Downloading || updInfo.state == UpdateState::ReadyToRestart) {
            float bx1 = uc.left + 14, bx2 = uc.right - 14;
            float fillW = std::max(6.0f, (bx2 - bx1) * (updInfo.downloadProgress / 100.0f));
            m_mainRt->FillRoundedRectangle(RRect(bx1, uc.top + 106, bx2, uc.top + 114, 4.0f), Brush(m_mainRt, Palette::BgHeader));
            m_mainRt->FillRoundedRectangle(RRect(bx1, uc.top + 106, bx1 + fillW, uc.top + 114, 4.0f), Brush(m_mainRt, Palette::Green));
        }

        DrawTextStr(m_mainRt, S.updDataKeepNote, m_fmtTiny, {uc.left + 14, uc.top + 118, uc.right - 14, uc.top + 142},
                    Palette::TextMuted, rtl, DWRITE_TEXT_ALIGNMENT_LEADING, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, true);

        float bw2 = ((uc.right - uc.left) - 36.0f) * 0.5f;
        D2D1_RECT_F bChk = {uc.left + 14, uc.bottom - 44, uc.left + 14 + bw2, uc.bottom - 12};
        D2D1_RECT_F bUpd = {uc.right - 14 - bw2, uc.bottom - 44, uc.right - 14, uc.bottom - 12};
        m_mainRt->FillRoundedRectangle(RRect(bChk.left, bChk.top, bChk.right, bChk.bottom, 7.0f), Brush(m_mainRt, Palette::BgElevated));
        DrawTextStr(m_mainRt, S.updCheckBtn, m_fmtSmall, bChk, Palette::White, rtl, DWRITE_TEXT_ALIGNMENT_CENTER);
        addHit(bChk, HitAction::CheckUpdates);

        bool canDl = (updInfo.state == UpdateState::Available);
        m_mainRt->FillRoundedRectangle(RRect(bUpd.left, bUpd.top, bUpd.right, bUpd.bottom, 7.0f),
                                       Brush(m_mainRt, canDl ? Palette::Green : Palette::Border));
        DrawTextStr(m_mainRt, S.updInstallBtn, m_fmtSmall, bUpd, canDl ? Palette::BgHeader : Palette::TextMuted, rtl, DWRITE_TEXT_ALIGNMENT_CENTER);
        if (canDl) addHit(bUpd, HitAction::DownloadUpdate);

        if (!updInfo.releaseNotes.empty()) {
            D2D1_RECT_F rnc = {pad, uc.bottom + 10.0f, W - pad, contentBottom - 8.0f};
            m_mainRt->FillRoundedRectangle(RRect(rnc.left, rnc.top, rnc.right, rnc.bottom, 10.0f), Brush(m_mainRt, Palette::BgCard));
            DrawTextStr(m_mainRt, updInfo.releaseNotes, m_fmtTiny, {rnc.left + 12, rnc.top + 10, rnc.right - 12, rnc.bottom - 10},
                        Palette::TextSecondary, false, DWRITE_TEXT_ALIGNMENT_LEADING, DWRITE_PARAGRAPH_ALIGNMENT_NEAR, true);
        }
    } else {
        // Page::About (clean software description, Copyright, GitHub icon + Telegram icon)
        D2D1_RECT_F card1 = {pad, contentTop, W - pad, contentTop + 194.0f};
        m_mainRt->FillRoundedRectangle(RRect(card1.left, card1.top, card1.right, card1.bottom, 10.0f), Brush(m_mainRt, Palette::BgCard));
        m_mainRt->DrawRoundedRectangle(RRect(card1.left, card1.top, card1.right, card1.bottom, 10.0f), Brush(m_mainRt, Palette::BorderActive), 1.0f);

        DrawTextStr(m_mainRt, L"NetView", m_fmtTitle, {card1.left + 14, card1.top + 10, card1.right - 14, card1.top + 36},
                    Palette::White, false, rtl ? DWRITE_TEXT_ALIGNMENT_TRAILING : DWRITE_TEXT_ALIGNMENT_LEADING);
        DrawTextStr(m_mainRt, std::wstring(S.aboutDev) + L"  " + kDeveloperName, m_fmtBodyBold,
                    {card1.left + 14, card1.top + 38, card1.right - 14, card1.top + 60}, Palette::Green, rtl, DWRITE_TEXT_ALIGNMENT_LEADING);
        DrawTextStr(m_mainRt, std::wstring(S.aboutVer) + L"  " + kAppVersion, m_fmtSmall,
                    {card1.left + 14, card1.top + 60, card1.right - 14, card1.top + 80}, Palette::Blue, rtl, DWRITE_TEXT_ALIGNMENT_LEADING);
        DrawTextStr(m_mainRt, S.aboutDesc, m_fmtTiny,
                    {card1.left + 14, card1.top + 84, card1.right - 14, card1.bottom - 30},
                    Palette::TextSecondary, rtl, DWRITE_TEXT_ALIGNMENT_LEADING, DWRITE_PARAGRAPH_ALIGNMENT_NEAR, true);
        DrawTextStr(m_mainRt, (cfg.lang == Lang::FA) ? kCopyrightFa : kCopyrightEn, m_fmtTiny,
                    {card1.left + 14, card1.bottom - 26, card1.right - 14, card1.bottom - 6},
                    Palette::TextMuted, rtl, DWRITE_TEXT_ALIGNMENT_LEADING);

        // GitHub + Telegram Icon Buttons side-by-side
        float bw2 = ((W - 2 * pad) - 8.0f) * 0.5f;
        float by = card1.bottom + 12.0f;
        D2D1_RECT_F ghBtn = {pad, by, pad + bw2, by + 44.0f};
        D2D1_RECT_F tgBtn = {pad + bw2 + 8.0f, by, W - pad, by + 44.0f};

        m_mainRt->FillRoundedRectangle(RRect(ghBtn.left, ghBtn.top, ghBtn.right, ghBtn.bottom, 8.0f),
                                       Brush(m_mainRt, isHov(HitAction::OpenGitHub) ? Palette::BgCardHover : Palette::BgElevated));
        m_mainRt->DrawRoundedRectangle(RRect(ghBtn.left, ghBtn.top, ghBtn.right, ghBtn.bottom, 8.0f), Brush(m_mainRt, Palette::BorderActive), 1.0f);
        DrawGitHubIcon(m_mainRt, {ghBtn.left + 12, ghBtn.top + 12, ghBtn.left + 32, ghBtn.bottom - 12}, Palette::Green);
        DrawTextStr(m_mainRt, S.aboutGithub, m_fmtSmall, {ghBtn.left + 38, ghBtn.top, ghBtn.right - 8, ghBtn.bottom},
                    Palette::White, rtl, DWRITE_TEXT_ALIGNMENT_CENTER);
        addHit(ghBtn, HitAction::OpenGitHub);

        m_mainRt->FillRoundedRectangle(RRect(tgBtn.left, tgBtn.top, tgBtn.right, tgBtn.bottom, 8.0f),
                                       Brush(m_mainRt, isHov(HitAction::OpenTelegram) ? Palette::BgCardHover : Palette::BgElevated));
        m_mainRt->DrawRoundedRectangle(RRect(tgBtn.left, tgBtn.top, tgBtn.right, tgBtn.bottom, 8.0f), Brush(m_mainRt, Color(0x38BDF8, 0.55f)), 1.0f);
        DrawTelegramIcon(m_mainRt, {tgBtn.left + 12, tgBtn.top + 12, tgBtn.left + 32, tgBtn.bottom - 12}, Palette::Blue);
        DrawTextStr(m_mainRt, S.aboutTelegram, m_fmtSmall, {tgBtn.left + 38, tgBtn.top, tgBtn.right - 8, tgBtn.bottom},
                    Palette::White, rtl, DWRITE_TEXT_ALIGNMENT_CENTER);
        addHit(tgBtn, HitAction::OpenTelegram);

        D2D1_RECT_F rstAll = {pad, by + 54.0f, W - pad, by + 90.0f};
        m_mainRt->FillRoundedRectangle(RRect(rstAll.left, rstAll.top, rstAll.right, rstAll.bottom, 8.0f),
                                       Brush(m_mainRt, Color(0xEF4444, 0.16f)));
        DrawTextStr(m_mainRt, S.resetAllStats, m_fmtSmall, rstAll, Palette::RedBright, rtl, DWRITE_TEXT_ALIGNMENT_CENTER);
        addHit(rstAll, HitAction::PromptReset, static_cast<int>(ConfirmTarget::AllStats));
    }

    // ========================================================
    // 5. Slide-Over Collapsible Hamburger Drawer (☰)
    // ========================================================
    if (uiState.drawerProgress > 0.01f) {
        // Replace background hits when drawer is open so clicks outside close drawer
        std::vector<HitRegion> drawerHits;
        m_mainRt->FillRectangle({0, hdrH, W, H}, Brush(m_mainRt, Color(0x050912, 0.58f * uiState.drawerProgress)));
        drawerHits.push_back({{0, hdrH, W, H}, HitAction::CloseDrawer, 0, L""});

        const float dw = 236.0f;
        float dx = rtl ? (W - dw * uiState.drawerProgress) : (-dw + dw * uiState.drawerProgress);
        D2D1_RECT_F dr = {dx, hdrH, dx + dw, H};
        m_mainRt->FillRectangle(dr, Brush(m_mainRt, Palette::BgDrawer));
        m_mainRt->DrawLine(D2D1::Point2F(rtl ? dr.left : dr.right, hdrH),
                           D2D1::Point2F(rtl ? dr.left : dr.right, H), Brush(m_mainRt, Palette::BorderActive), 1.0f);

        struct NavItem { Page page; const wchar_t* icon; const wchar_t* label; };
        NavItem items[7] = {
            {Page::Dashboard, L"◉", S.navDashboard},
            {Page::Watchlist, L"★", S.navWatchlist},
            {Page::Limits,    L"⚡", S.navLimits},
            {Page::History,   L"◷", S.navHistory},
            {Page::Settings,  L"⚙", S.navSettings},
            {Page::Updates,   L"↻", S.navUpdates},
            {Page::About,     L"ⓘ", S.navAbout}
        };
        float ny = hdrH + 12.0f;
        for (int i = 0; i < 7; ++i) {
            D2D1_RECT_F ir = {dr.left + 10, ny, dr.right - 10, ny + 36.0f};
            bool active = (uiState.activePage == items[i].page);
            bool hov = isHov(HitAction::NavigatePage, static_cast<int>(items[i].page));
            if (active || hov) {
                m_mainRt->FillRoundedRectangle(RRect(ir.left, ir.top, ir.right, ir.bottom, 8.0f),
                                               Brush(m_mainRt, active ? Color(0x2EE58C, 0.18f) : Palette::BgCardHover));
            }
            std::wstring lbl = std::wstring(items[i].icon) + L"   " + items[i].label;
            if (items[i].page == Page::Updates && updInfo.state == UpdateState::Available) {
                lbl += L"  ●";
            }
            DrawTextStr(m_mainRt, lbl, active ? m_fmtBodyBold : m_fmtBody,
                        {ir.left + 10, ir.top, ir.right - 10, ir.bottom},
                        (items[i].page == Page::Updates && updInfo.state == UpdateState::Available)
                            ? Palette::Green : (active ? Palette::Green : Palette::White),
                        rtl, DWRITE_TEXT_ALIGNMENT_LEADING);
            drawerHits.push_back({ir, HitAction::NavigatePage, static_cast<int>(items[i].page), L""});
            ny += 39.0f;
        }

        // Quick Drawer Toggles: Hide IP & Hotspot Mode & Export CSV
        m_mainRt->DrawLine(D2D1::Point2F(dr.left + 12, H - 148), D2D1::Point2F(dr.right - 12, H - 148), Brush(m_mainRt, Palette::Divider), 1.0f);

        D2D1_RECT_F rHideIp = {dr.left + 10, H - 138, dr.right - 10, H - 102};
        D2D1_RECT_F sw1 = rtl ? D2D1::RectF(rHideIp.left + 6, rHideIp.top + 8, rHideIp.left + 44, rHideIp.top + 28)
                              : D2D1::RectF(rHideIp.right - 44, rHideIp.top + 8, rHideIp.right - 6, rHideIp.top + 28);
        DrawToggleSwitch(m_mainRt, sw1, cfg.hideIp, isHov(HitAction::ToggleHideIp));
        DrawTextStr(m_mainRt, S.hideIp, m_fmtSmall,
                    rtl ? D2D1::RectF(sw1.right + 8, rHideIp.top, rHideIp.right - 8, rHideIp.bottom)
                        : D2D1::RectF(rHideIp.left + 8, rHideIp.top, sw1.left - 8, rHideIp.bottom),
                    Palette::White, rtl, DWRITE_TEXT_ALIGNMENT_LEADING);
        drawerHits.push_back({rHideIp, HitAction::ToggleHideIp, 0, L""});

        D2D1_RECT_F rHot = {dr.left + 10, H - 96, dr.right - 10, H - 60};
        D2D1_RECT_F sw2 = rtl ? D2D1::RectF(rHot.left + 6, rHot.top + 8, rHot.left + 44, rHot.top + 28)
                              : D2D1::RectF(rHot.right - 44, rHot.top + 8, rHot.right - 6, rHot.top + 28);
        DrawToggleSwitch(m_mainRt, sw2, cfg.hotspotMode, isHov(HitAction::ToggleHotspotMode));
        DrawTextStr(m_mainRt, S.hotspotMode, m_fmtTiny,
                    rtl ? D2D1::RectF(sw2.right + 8, rHot.top, rHot.right - 8, rHot.bottom)
                        : D2D1::RectF(rHot.left + 8, rHot.top, sw2.left - 8, rHot.bottom),
                    cfg.hotspotMode ? Palette::Amber : Palette::White, rtl, DWRITE_TEXT_ALIGNMENT_LEADING);
        drawerHits.push_back({rHot, HitAction::ToggleHotspotMode, 0, L""});

        D2D1_RECT_F rExp = {dr.left + 10, H - 50, dr.right - 10, H - 16};
        m_mainRt->FillRoundedRectangle(RRect(rExp.left, rExp.top, rExp.right, rExp.bottom, 7.0f), Brush(m_mainRt, Palette::BgElevated));
        DrawTextStr(m_mainRt, S.exportCsv, m_fmtSmall, rExp, Palette::Green, rtl, DWRITE_TEXT_ALIGNMENT_CENTER);
        drawerHits.push_back({rExp, HitAction::ExportCsv, 0, L""});

        // Allow header hamburger button to stay clickable above drawer
        drawerHits.push_back({rHam, HitAction::ToggleDrawer, 0, L""});
        m_mainHits = std::move(drawerHits);
    }

    // ========================================================
    // 6. Modals (Confirmation Modal OR Speed Cap Modal)
    // ========================================================
    if (uiState.confirmReset != ConfirmTarget::None) {
        std::vector<HitRegion> modHits;
        m_mainRt->FillRectangle({0, 0, W, H}, Brush(m_mainRt, Color(0x050912, 0.72f)));
        D2D1_RECT_F mb = {36, H * 0.5f - 82, W - 36, H * 0.5f + 82};
        m_mainRt->FillRoundedRectangle(RRect(mb.left, mb.top, mb.right, mb.bottom, 12.0f), Brush(m_mainRt, Palette::BgCard));
        m_mainRt->DrawRoundedRectangle(RRect(mb.left, mb.top, mb.right, mb.bottom, 12.0f), Brush(m_mainRt, Palette::Red), 1.3f);

        DrawTextStr(m_mainRt, S.confirmTitle, m_fmtHeading, {mb.left + 16, mb.top + 14, mb.right - 16, mb.top + 38},
                    Palette::White, rtl, DWRITE_TEXT_ALIGNMENT_CENTER);

        const wchar_t* msg = S.confirmMsgSession;
        if (uiState.confirmReset == ConfirmTarget::Today) msg = S.confirmMsgToday;
        else if (uiState.confirmReset == ConfirmTarget::Month) msg = S.confirmMsgMonth;
        else if (uiState.confirmReset == ConfirmTarget::Watchlist) msg = S.confirmMsgWatchlist;
        else if (uiState.confirmReset == ConfirmTarget::AllStats) msg = S.confirmMsgAll;

        DrawTextStr(m_mainRt, msg, m_fmtSmall, {mb.left + 18, mb.top + 44, mb.right - 18, mb.bottom - 56},
                    Palette::TextSecondary, rtl, DWRITE_TEXT_ALIGNMENT_CENTER, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, true);

        float bw = ((mb.right - mb.left) - 42.0f) * 0.5f;
        D2D1_RECT_F bYes = {mb.left + 16, mb.bottom - 46, mb.left + 16 + bw, mb.bottom - 14};
        D2D1_RECT_F bNo  = {mb.right - 16 - bw, mb.bottom - 46, mb.right - 16, mb.bottom - 14};
        m_mainRt->FillRoundedRectangle(RRect(bYes.left, bYes.top, bYes.right, bYes.bottom, 7.0f), Brush(m_mainRt, Palette::Red));
        m_mainRt->FillRoundedRectangle(RRect(bNo.left, bNo.top, bNo.right, bNo.bottom, 7.0f), Brush(m_mainRt, Palette::BgElevated));
        DrawTextStr(m_mainRt, S.confirmYes, m_fmtSmall, bYes, Palette::White, rtl, DWRITE_TEXT_ALIGNMENT_CENTER);
        DrawTextStr(m_mainRt, S.confirmCancel, m_fmtSmall, bNo, Palette::White, rtl, DWRITE_TEXT_ALIGNMENT_CENTER);
        modHits.push_back({bYes, HitAction::ConfirmResetYes, 0, L""});
        modHits.push_back({bNo, HitAction::ConfirmResetCancel, 0, L""});
        m_mainHits = std::move(modHits);
    } else if (uiState.speedCapModalOpen) {
        std::vector<HitRegion> modHits;
        m_mainRt->FillRectangle({0, 0, W, H}, Brush(m_mainRt, Color(0x050912, 0.72f)));
        D2D1_RECT_F mb = {30, H * 0.5f - 118, W - 30, H * 0.5f + 118};
        m_mainRt->FillRoundedRectangle(RRect(mb.left, mb.top, mb.right, mb.bottom, 12.0f), Brush(m_mainRt, Palette::BgCard));
        m_mainRt->DrawRoundedRectangle(RRect(mb.left, mb.top, mb.right, mb.bottom, 12.0f), Brush(m_mainRt, Palette::Amber), 1.3f);

        DrawTextStr(m_mainRt, std::wstring(S.speedCapTitle) + L": " + uiState.speedCapAppName, m_fmtBodyBold,
                    {mb.left + 14, mb.top + 12, mb.right - 14, mb.top + 36}, Palette::White, rtl, DWRITE_TEXT_ALIGNMENT_CENTER);

        // Download Cap Box
        float fy = mb.top + 46.0f;
        DrawTextStr(m_mainRt, S.speedCapDlLbl, m_fmtTiny, {mb.left + 14, fy, mb.right - 14, fy + 20}, Palette::TextSecondary, rtl, DWRITE_TEXT_ALIGNMENT_LEADING);
        D2D1_RECT_F dlBox = {mb.left + 14, fy + 22, mb.right - 14, fy + 50};
        m_mainRt->FillRoundedRectangle(RRect(dlBox.left, dlBox.top, dlBox.right, dlBox.bottom, 6.0f), Brush(m_mainRt, Palette::BgHeader));
        m_mainRt->DrawRoundedRectangle(RRect(dlBox.left, dlBox.top, dlBox.right, dlBox.bottom, 6.0f),
                                       Brush(m_mainRt, uiState.focusedField == TextFieldId::AppDlLimit ? Palette::Green : Palette::Border), 1.3f);
        DrawTextStr(m_mainRt, uiState.speedCapDlText + (uiState.focusedField == TextFieldId::AppDlLimit ? L"|" : L""),
                    m_fmtBodyBold, dlBox, Palette::Green, false, DWRITE_TEXT_ALIGNMENT_CENTER);
        modHits.push_back({dlBox, HitAction::FocusField, static_cast<int>(TextFieldId::AppDlLimit), L""});

        // Upload Cap Box
        fy += 58.0f;
        DrawTextStr(m_mainRt, S.speedCapUlLbl, m_fmtTiny, {mb.left + 14, fy, mb.right - 14, fy + 20}, Palette::TextSecondary, rtl, DWRITE_TEXT_ALIGNMENT_LEADING);
        D2D1_RECT_F ulBox = {mb.left + 14, fy + 22, mb.right - 14, fy + 50};
        m_mainRt->FillRoundedRectangle(RRect(ulBox.left, ulBox.top, ulBox.right, ulBox.bottom, 6.0f), Brush(m_mainRt, Palette::BgHeader));
        m_mainRt->DrawRoundedRectangle(RRect(ulBox.left, ulBox.top, ulBox.right, ulBox.bottom, 6.0f),
                                       Brush(m_mainRt, uiState.focusedField == TextFieldId::AppUlLimit ? Palette::Blue : Palette::Border), 1.3f);
        DrawTextStr(m_mainRt, uiState.speedCapUlText + (uiState.focusedField == TextFieldId::AppUlLimit ? L"|" : L""),
                    m_fmtBodyBold, ulBox, Palette::Blue, false, DWRITE_TEXT_ALIGNMENT_CENTER);
        modHits.push_back({ulBox, HitAction::FocusField, static_cast<int>(TextFieldId::AppUlLimit), L""});

        DrawTextStr(m_mainRt, S.speedCapHint, m_fmtTiny, {mb.left + 14, mb.bottom - 66, mb.right - 14, mb.bottom - 48},
                    Palette::Amber, rtl, DWRITE_TEXT_ALIGNMENT_CENTER);

        float bw3 = ((mb.right - mb.left) - 40.0f) / 3.0f;
        D2D1_RECT_F bApp = {mb.left + 14, mb.bottom - 44, mb.left + 14 + bw3, mb.bottom - 14};
        D2D1_RECT_F bClr = {bApp.right + 6, mb.bottom - 44, bApp.right + 6 + bw3, mb.bottom - 14};
        D2D1_RECT_F bCan = {bClr.right + 6, mb.bottom - 44, mb.right - 14, mb.bottom - 14};
        m_mainRt->FillRoundedRectangle(RRect(bApp.left, bApp.top, bApp.right, bApp.bottom, 6.0f), Brush(m_mainRt, Palette::Green));
        m_mainRt->FillRoundedRectangle(RRect(bClr.left, bClr.top, bClr.right, bClr.bottom, 6.0f), Brush(m_mainRt, Color(0xEF4444, 0.25f)));
        m_mainRt->FillRoundedRectangle(RRect(bCan.left, bCan.top, bCan.right, bCan.bottom, 6.0f), Brush(m_mainRt, Palette::BgElevated));
        DrawTextStr(m_mainRt, S.apply, m_fmtTiny, bApp, Palette::BgHeader, rtl, DWRITE_TEXT_ALIGNMENT_CENTER);
        DrawTextStr(m_mainRt, S.clear, m_fmtTiny, bClr, Palette::RedBright, rtl, DWRITE_TEXT_ALIGNMENT_CENTER);
        DrawTextStr(m_mainRt, S.confirmCancel, m_fmtTiny, bCan, Palette::White, rtl, DWRITE_TEXT_ALIGNMENT_CENTER);
        modHits.push_back({bApp, HitAction::ApplySpeedCap, 0, L""});
        modHits.push_back({bClr, HitAction::ClearSpeedCap, 0, L""});
        modHits.push_back({bCan, HitAction::CancelSpeedCap, 0, L""});
        m_mainHits = std::move(modHits);
    }

    if (m_mainRt->EndDraw() == D2DERR_RECREATE_TARGET) DiscardMainTarget();
}

float UiRenderer::ComputeWidgetHeightDip(const TrafficSnapshot& snap, const AppConfig& cfg) {
    if (cfg.widgetMode == WidgetMode::Pings) {
        size_t cnt = !snap.ping.targets.empty() ? snap.ping.targets.size() : cfg.pingTargets.size();
        int rows = std::min<int>(6, std::max<int>(1, static_cast<int>(cnt)));
        return std::max(84.0f, 38.0f + rows * 19.0f);
    }
    return 80.0f;
}

void UiRenderer::RenderWidget(HWND hwnd, const TrafficSnapshot& snap, const AppConfig& cfg, bool hovered) {
    if (!EnsureWidgetTarget(hwnd)) return;
    m_widgetHits.clear();
    const bool rtl = IsRtlLang(cfg.lang);
    const Strings& S = GetStrings(cfg.lang);
    D2D1_SIZE_F sz = m_widgetRt->GetSize();
    const float W = sz.width, H = sz.height;

    bool wl = (cfg.widgetMode == WidgetMode::Watchlist);
    bool isPings = (cfg.widgetMode == WidgetMode::Pings);
    uint64_t effRx = wl ? snap.watchlistRxSpeed : snap.rxSpeed;
    uint64_t effTx = wl ? snap.watchlistTxSpeed : snap.txSpeed;
    uint64_t effTot = wl ? (snap.watchlistTodayRx + snap.watchlistTodayTx) : (snap.todayRx + snap.todayTx);
    LimitState limState = ComputeLimitState(cfg, snap);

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
    DrawTextWithHalo(m_widgetRt, dl, m_fmtWidgetBig, {12, 7, 120, 30}, limState, false, DWRITE_TEXT_ALIGNMENT_LEADING, true);
    DrawTextWithHalo(m_widgetRt, ul, m_fmtSmall, {120, 8, W - 82, 29}, limState, false, DWRITE_TEXT_ALIGNMENT_LEADING, false);

    // Mode toggle pill: All / Watchlist / Ping
    D2D1_RECT_F modeBtn = {W - 80, 8, W - 32, 27};
    Color modeBg = isPings ? Color(0x38BDF8, 0.22f) : (wl ? Color(0x2EE58C, 0.22f) : Palette::BgCard);
    Color modeFg = isPings ? Palette::Blue : (wl ? Palette::Green : Palette::TextSecondary);
    const wchar_t* modeLbl = isPings ? S.widgetPings : (wl ? S.widgetWatch : S.widgetAll);
    m_widgetRt->FillRoundedRectangle(RRect(modeBtn.left, modeBtn.top, modeBtn.right, modeBtn.bottom, 6.0f), Brush(m_widgetRt, modeBg));
    DrawTextStr(m_widgetRt, modeLbl, m_fmtTiny, modeBtn, modeFg, rtl, DWRITE_TEXT_ALIGNMENT_CENTER);
    m_widgetHits.push_back({modeBtn, HitAction::CycleWidgetMode, 0, L""});

    D2D1_RECT_F openBtn = {W - 29, 8, W - 9, 27};
    if (hovered) m_widgetRt->FillRoundedRectangle(RRect(openBtn.left, openBtn.top, openBtn.right, openBtn.bottom, 5.0f), Brush(m_widgetRt, Palette::BgCardHover));
    DrawTextStr(m_widgetRt, L"⤢", m_fmtSmall, openBtn, Palette::TextSecondary, false, DWRITE_TEXT_ALIGNMENT_CENTER);
    m_widgetHits.push_back({openBtn, HitAction::WidgetOpenMain, 0, L""});

    if (isPings) {
        m_widgetRt->DrawLine(D2D1::Point2F(12, 32), D2D1::Point2F(W - 12, 32), Brush(m_widgetRt, Palette::Divider), 1.0f);
        size_t count = !snap.ping.targets.empty() ? snap.ping.targets.size() : cfg.pingTargets.size();
        if (count == 0) {
            DrawTextStr(m_widgetRt, S.pingNoTargets, m_fmtTiny, {12, 38, W - 12, H - 8},
                        Palette::TextMuted, rtl, DWRITE_TEXT_ALIGNMENT_CENTER);
        } else {
            size_t maxShow = std::min<size_t>(6, count);
            float py = 36.0f;
            for (size_t i = 0; i < maxShow; ++i) {
                std::wstring host = (i < snap.ping.targets.size()) ? snap.ping.targets[i].host : cfg.pingTargets[i];
                PingHealth ph = (cfg.pingEnabled && i < snap.ping.targets.size()) ? snap.ping.targets[i].health : PingHealth::Disabled;
                int pms = (cfg.pingEnabled && i < snap.ping.targets.size()) ? snap.ping.targets[i].latencyMs : -1;

                Color pCol = Palette::TextMuted;
                std::wstring msTxt = S.pingDisabled;
                if (cfg.pingEnabled) {
                    if (ph == PingHealth::Online) { pCol = Palette::Green; msTxt = L"● " + std::to_wstring(pms) + L" ms"; }
                    else if (ph == PingHealth::HighLatency) { pCol = Palette::Amber; msTxt = L"● " + std::to_wstring(pms) + L" ms"; }
                    else if (ph == PingHealth::Offline) { pCol = Palette::RedBright; msTxt = L"● Timeout"; }
                    else { msTxt = L"● ..."; }
                }
                std::wstring rowHost = std::to_wstring(i + 1) + L". " + host;
                DrawTextStr(m_widgetRt, rowHost, m_fmtTiny, {12, py, W - 82, py + 17}, Palette::White, false, DWRITE_TEXT_ALIGNMENT_LEADING);
                DrawTextStr(m_widgetRt, msTxt, m_fmtTiny, {W - 80, py, W - 12, py + 17}, pCol, false, DWRITE_TEXT_ALIGNMENT_TRAILING);
                py += 19.0f;
            }
        }
    } else {
        const ProcessUsage* topApp = nullptr;
        uint64_t bestMetric = 0;
        for (const auto& a : snap.apps) {
            uint64_t m = (a.rxSpeed + a.txSpeed) * 1000000ULL + (a.todayRx + a.todayTx);
            if (!topApp || m > bestMetric) { bestMetric = m; topApp = &a; }
        }
        std::wstring bottomInfo = wl
            ? (std::wstring(L"★ ") + FormatBytes(effTot))
            : ((topApp && (topApp->rxSpeed > 0 || topApp->txSpeed > 0))
                ? (topApp->displayName + L" • " + FormatBytes(effTot))
                : (std::wstring(S.today) + L": " + FormatBytes(effTot)));
        DrawTextWithHalo(m_widgetRt, bottomInfo, m_fmtTiny, {12, 38, W - 78, H - 8},
                         limState, rtl, rtl ? DWRITE_TEXT_ALIGNMENT_TRAILING : DWRITE_TEXT_ALIGNMENT_LEADING, false);

        DrawSparkline(m_widgetRt, {W - 74, 36, W - 10, H - 8},
                      wl ? snap.watchlistRxHistory : snap.rxHistory,
                      wl ? snap.watchlistTxHistory : snap.txHistory, 24);
    }

    if (m_widgetRt->EndDraw() == D2DERR_RECREATE_TARGET) DiscardWidgetTarget();
}

float UiRenderer::ComputeTaskbarWidthDip(const TrafficSnapshot& snap, const AppConfig& cfg) {
    float w = 18.0f;
    bool sliderMulti = (cfg.tbPingSlider && snap.ping.targets.size() > 1);
    if (cfg.tbShowPing) w += sliderMulti ? 76.0f : 56.0f;
    if (cfg.tbShowDl)   w += 84.0f;
    if (cfg.tbShowUl)   w += 80.0f;
    if (cfg.tbShowData) w += 74.0f;
    return std::max(72.0f, w);
}

void UiRenderer::RenderTaskbarWidget(HWND hwnd, const TrafficSnapshot& snap, const AppConfig& cfg, bool hovered) {
    if (!EnsureTaskbarTarget(hwnd)) return;
    D2D1_SIZE_F sz = m_taskbarRt->GetSize();
    const float W = sz.width, H = sz.height;
    LimitState limState = ComputeLimitState(cfg, snap);

    bool sliderMulti = (cfg.tbPingSlider && snap.ping.targets.size() > 1);
    PingHealth activeHealth = snap.ping.health;
    int activeLatency = snap.ping.latencyMs;
    size_t sliderIdx = 0;
    if (sliderMulti) {
        sliderIdx = snap.pingSliderStep % snap.ping.targets.size();
        activeHealth = snap.ping.targets[sliderIdx].health;
        activeLatency = snap.ping.targets[sliderIdx].latencyMs;
    }

    m_taskbarRt->BeginDraw();
    m_taskbarRt->Clear(ToD2D(Color(0x161B22)));

    Color borderCol = (limState == LimitState::Reached) ? Palette::Red
                      : (limState == LimitState::Active ? Color(0x2EE58C, 0.70f)
                         : (hovered ? Color(0xFFFFFF, 0.25f) : Color(0xFFFFFF, 0.12f)));
    m_taskbarRt->FillRoundedRectangle(RRect(1, 1, W - 1, H - 1, 7.0f),
                                      Brush(m_taskbarRt, hovered ? Color(0x222A36) : Color(0x181E27)));
    m_taskbarRt->DrawRoundedRectangle(RRect(1, 1, W - 1, H - 1, 7.0f), Brush(m_taskbarRt, borderCol), 1.0f);

    Color dotCol = cfg.monitoring ? Palette::Green : Palette::Amber;
    if (cfg.pingEnabled) {
        if (activeHealth == PingHealth::Online) dotCol = Palette::Green;
        else if (activeHealth == PingHealth::HighLatency) dotCol = Palette::Amber;
        else if (activeHealth == PingHealth::Offline) dotCol = Palette::Red;
    }
    m_taskbarRt->FillEllipse(D2D1::Ellipse(D2D1::Point2F(10.0f, H * 0.5f), 3.3f, 3.3f), Brush(m_taskbarRt, dotCol));

    float x = 18.0f;
    bool first = true;
    auto drawSep = [&]() {
        if (!first) {
            m_taskbarRt->DrawLine(D2D1::Point2F(x - 3.0f, 8.0f), D2D1::Point2F(x - 3.0f, H - 8.0f),
                                  Brush(m_taskbarRt, Palette::Divider), 1.0f);
        }
        first = false;
    };

    if (cfg.tbShowPing) {
        drawSep();
        float slotW = sliderMulti ? 70.0f : 50.0f;
        std::wstring pVal;
        if (sliderMulti) {
            std::wstring num = std::to_wstring(sliderIdx + 1) + L": ";
            pVal = num + ((cfg.pingEnabled && activeLatency >= 0) ? (std::to_wstring(activeLatency) + L"ms") : L"--");
        } else {
            pVal = (cfg.pingEnabled && activeLatency >= 0) ? (std::to_wstring(activeLatency) + L" ms") : L"-- ms";
        }
        Color pTint = (activeHealth == PingHealth::Online) ? Palette::Green
                      : (activeHealth == PingHealth::HighLatency ? Palette::Amber
                         : (activeHealth == PingHealth::Offline ? Palette::RedBright : Palette::TextSecondary));
        if (limState != LimitState::None) {
            DrawTextWithHalo(m_taskbarRt, pVal, m_fmtSmall, {x, 2, x + slotW, H - 2}, limState, false, DWRITE_TEXT_ALIGNMENT_CENTER, false);
        } else {
            DrawTextStr(m_taskbarRt, pVal, m_fmtSmall, {x, 2, x + slotW, H - 2}, pTint, false, DWRITE_TEXT_ALIGNMENT_CENTER);
        }
        x += (slotW + 6.0f);
    }

    if (cfg.tbShowDl) {
        drawSep();
        std::wstring dl = L"↓ " + FormatSpeed(snap.rxSpeed, cfg.speedInBits);
        DrawTextWithHalo(m_taskbarRt, dl, m_fmtSmall, {x, 2, x + 78, H - 2}, limState, false, DWRITE_TEXT_ALIGNMENT_CENTER, false);
        x += 84.0f;
    }

    if (cfg.tbShowUl) {
        drawSep();
        std::wstring ul = L"↑ " + FormatSpeed(snap.txSpeed, cfg.speedInBits);
        DrawTextWithHalo(m_taskbarRt, ul, m_fmtSmall, {x, 2, x + 74, H - 2}, limState, false, DWRITE_TEXT_ALIGNMENT_CENTER, false);
        x += 80.0f;
    }

    if (cfg.tbShowData) {
        drawSep();
        uint64_t bytes = snap.sessionRx + snap.sessionTx;
        if (cfg.tbDataSource == TaskbarDataSource::Today) bytes = snap.todayRx + snap.todayTx;
        else if (cfg.tbDataSource == TaskbarDataSource::Watchlist) bytes = snap.watchlistSessionRx + snap.watchlistSessionTx;
        DrawTextWithHalo(m_taskbarRt, FormatBytes(bytes), m_fmtSmall, {x, 2, x + 68, H - 2}, limState, false, DWRITE_TEXT_ALIGNMENT_CENTER, false);
    }

    if (m_taskbarRt->EndDraw() == D2DERR_RECREATE_TARGET) DiscardTaskbarTarget();
}

} // namespace nv
