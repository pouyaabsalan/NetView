#pragma once
#include "netviwe_types.h"
#include <d2d1.h>
#include <dwrite.h>
#include <vector>

namespace nv {

enum class HitAction {
    None = 0,
    CloseToTray,
    MinimizeWindow,
    ToggleLang,
    ToggleWidget,
    ToggleMonitor,
    SelectTab,
    SelectFilter,
    EnableAdmin,
    OpenAppFolder,
    ToggleAutoStart,
    ToggleTopMost,
    ToggleBitsUnit,
    InstallAdminTask,
    OpenDataDir,
    ResetHistory,
    WidgetOpenMain,
    WidgetClose
};

struct HitRegion {
    D2D1_RECT_F rect{};
    HitAction action = HitAction::None;
    int payload = 0;
    std::wstring extraPath;
};

class UiRenderer {
public:
    UiRenderer();
    ~UiRenderer();

    bool InitFactory();
    void Shutdown();

    bool EnsureMainTarget(HWND hwnd);
    void ResizeMain(UINT width, UINT height);
    void DiscardMainTarget();

    bool EnsureWidgetTarget(HWND hwnd);
    void ResizeWidget(UINT width, UINT height);
    void DiscardWidgetTarget();

    void RenderMain(HWND hwnd,
                    const TrafficSnapshot& snap,
                    const AppConfig& cfg,
                    Tab activeTab,
                    AppFilter filter,
                    float scrollOffset,
                    float& outMaxScroll,
                    HitAction hoveredAction,
                    int hoveredPayload,
                    bool adminTaskActive);

    void RenderWidget(HWND hwnd,
                      const TrafficSnapshot& snap,
                      const AppConfig& cfg,
                      bool hovered);

    const std::vector<HitRegion>& GetMainHits() const { return m_mainHits; }
    const std::vector<HitRegion>& GetWidgetHits() const { return m_widgetHits; }
    float GetMainHeaderHeight() const { return 48.0f; }

private:
    bool CreateTextFormats();
    ID2D1SolidColorBrush* Brush(ID2D1HwndRenderTarget* rt, Color c);
    void DrawTextStr(ID2D1HwndRenderTarget* rt,
                     const std::wstring& text,
                     IDWriteTextFormat* fmt,
                     D2D1_RECT_F rect,
                     Color color,
                     bool rtl,
                     DWRITE_TEXT_ALIGNMENT align = DWRITE_TEXT_ALIGNMENT_LEADING,
                     DWRITE_PARAGRAPH_ALIGNMENT valign = DWRITE_PARAGRAPH_ALIGNMENT_CENTER,
                     bool wrap = false);
    void DrawSparkline(ID2D1HwndRenderTarget* rt,
                       D2D1_RECT_F rect,
                       const std::vector<uint64_t>& rx,
                       const std::vector<uint64_t>& tx,
                       int count);
    void DrawToggleSwitch(ID2D1HwndRenderTarget* rt, D2D1_RECT_F rect, bool on, bool hovered);

    ID2D1Factory* m_d2dFactory = nullptr;
    IDWriteFactory* m_dwriteFactory = nullptr;

    ID2D1HwndRenderTarget* m_mainRt = nullptr;
    ID2D1HwndRenderTarget* m_widgetRt = nullptr;
    ID2D1SolidColorBrush* m_scratchBrush = nullptr;
    ID2D1SolidColorBrush* m_widgetBrush = nullptr;

    std::wstring m_fontFamily = L"Peyda";
    IDWriteTextFormat* m_fmtTitle = nullptr;
    IDWriteTextFormat* m_fmtHeroSpeed = nullptr;
    IDWriteTextFormat* m_fmtSubSpeed = nullptr;
    IDWriteTextFormat* m_fmtHeading = nullptr;
    IDWriteTextFormat* m_fmtBody = nullptr;
    IDWriteTextFormat* m_fmtBodyBold = nullptr;
    IDWriteTextFormat* m_fmtSmall = nullptr;
    IDWriteTextFormat* m_fmtTiny = nullptr;
    IDWriteTextFormat* m_fmtWidgetBig = nullptr;

    std::vector<HitRegion> m_mainHits;
    std::vector<HitRegion> m_widgetHits;
};

} // namespace nv
