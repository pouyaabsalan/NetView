#pragma once
#include "netview_types.h"
#include "updater.h"
#include <d2d1.h>
#include <dwrite.h>
#include <vector>

namespace nv {

enum class TextFieldId : int {
    None = 0,
    QuotaCap   = 1,
    PingTarget = 2,
    AppDlLimit = 3,
    AppUlLimit = 4
};

enum class HitAction {
    None = 0,
    CloseToTray,
    MinimizeWindow,
    ToggleDrawer,
    CloseDrawer,
    NavigatePage,
    SetLang,
    ToggleHideIp,
    ToggleShowPublicIp,
    ToggleHotspotMode,
    ToggleWidget,
    CycleWidgetMode,
    SetWidgetMode,
    ToggleTaskbarWidget,
    ToggleMonitor,
    SelectFilter,
    ToggleAppSortOrder,
    EnableAdmin,
    OpenAppFolder,
    TogglePinApp,
    ToggleBlockApp,
    OpenSpeedCapModal,
    PromptReset,
    ConfirmResetYes,
    ConfirmResetCancel,
    ApplySpeedCap,
    ClearSpeedCap,
    CancelSpeedCap,
    RestoreInternet,
    ToggleQuotaEnabled,
    SetQuotaPeriod,
    SetQuotaAction,
    SetQuotaSchedule,
    FocusField,
    ToggleQuotaUnit,
    ApplyQuotaInput,
    ApplyQuotaPreset,
    ClearAllAppRules,
    BrowseAndBlockApp,
    SetHistoryPeriod,
    ExportCsv,
    ExportJson,
    ToggleAutoStart,
    TogglePortable,
    ToggleTopMost,
    ToggleBitsUnit,
    CycleHotkey,
    InstallAdminTask,
    OpenDataDir,
    TogglePingEnabled,
    SetPingInterval,
    AddPingTarget,
    RemovePingTarget,
    SetPrimaryPingTarget,
    ToggleTbShowPing,
    ToggleTbPingSlider,
    ToggleTbShowDl,
    ToggleTbShowUl,
    ToggleTbShowData,
    SetTbDataSource,
    ToggleSettingsCat,
    CheckUpdates,
    DownloadUpdate,
    OpenGitHub,
    OpenTelegram,
    WidgetOpenMain
};

struct HitRegion {
    D2D1_RECT_F rect{};
    HitAction action = HitAction::None;
    int payload = 0;
    std::wstring extraKey;
};

struct UiRenderState {
    Page activePage = Page::Dashboard;
    AppFilter filter = AppFilter::All;
    HistoryPeriod historyPeriod = HistoryPeriod::Daily;
    float scrollOffset = 0.0f;
    float maxScroll = 0.0f;
    float drawerProgress = 0.0f; // 0 = closed, 1 = open
    bool drawerOpen = false;
    HitAction hoveredAction = HitAction::None;
    int hoveredPayload = 0;
    std::wstring hoveredKey;
    bool adminTaskActive = false;

    TextFieldId focusedField = TextFieldId::None;
    std::wstring quotaInputText = L"5";
    bool quotaInputGb = true;
    std::wstring pingInputText = L"8.8.8.8";

    // Modals
    ConfirmTarget confirmReset = ConfirmTarget::None;
    bool setCatOpen[5] = {true, true, true, false, false};
    bool speedCapModalOpen = false;
    std::wstring speedCapExeKey;
    std::wstring speedCapAppName;
    std::wstring speedCapDlText = L"0";
    std::wstring speedCapUlText = L"0";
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
    D2D1_SIZE_F GetMainDipSize(HWND hwnd);

    bool EnsureWidgetTarget(HWND hwnd);
    void ResizeWidget(UINT width, UINT height);
    void DiscardWidgetTarget();

    bool EnsureTaskbarTarget(HWND hwnd);
    void ResizeTaskbar(UINT width, UINT height);
    void DiscardTaskbarTarget();
    D2D1_SIZE_F GetWidgetDipSize(HWND hwnd);
    D2D1_SIZE_F GetTargetDpi(HWND hwnd);

    float ComputeTaskbarWidthDip(const TrafficSnapshot& snap, const AppConfig& cfg);
    float ComputeWidgetHeightDip(const TrafficSnapshot& snap, const AppConfig& cfg);

    void RenderMain(HWND hwnd,
                    const TrafficSnapshot& snap,
                    const AppConfig& cfg,
                    UiRenderState& uiState,
                    const UpdateInfo& updInfo);

    void RenderWidget(HWND hwnd,
                      const TrafficSnapshot& snap,
                      const AppConfig& cfg,
                      bool hovered);

    void RenderTaskbarWidget(HWND hwnd,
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
    void DrawTextWithHalo(ID2D1HwndRenderTarget* rt,
                          const std::wstring& text,
                          IDWriteTextFormat* fmt,
                          D2D1_RECT_F rect,
                          LimitState limitState,
                          bool rtl,
                          DWRITE_TEXT_ALIGNMENT align = DWRITE_TEXT_ALIGNMENT_LEADING,
                          bool drawUnderlineHalo = true);
    void DrawSparkline(ID2D1HwndRenderTarget* rt,
                       D2D1_RECT_F rect,
                       const std::vector<uint64_t>& rx,
                       const std::vector<uint64_t>& tx,
                       int count);
    void DrawToggleSwitch(ID2D1HwndRenderTarget* rt, D2D1_RECT_F rect, bool on, bool hovered);
    void DrawCheckbox(ID2D1HwndRenderTarget* rt, D2D1_RECT_F rect, bool checked, bool hovered);
    void DrawEyeIcon(ID2D1HwndRenderTarget* rt, D2D1_RECT_F rect, bool hidden, bool hovered);
    void DrawTelegramIcon(ID2D1HwndRenderTarget* rt, D2D1_RECT_F rect, Color col);
    void DrawGitHubIcon(ID2D1HwndRenderTarget* rt, D2D1_RECT_F rect, Color col);
    void DrawAppRow(ID2D1HwndRenderTarget* rt,
                    D2D1_RECT_F rr,
                    const ProcessUsage& a,
                    uint64_t normDenom,
                    const AppConfig& cfg,
                    const Strings& S,
                    bool rtl,
                    const UiRenderState& uiState,
                    int rowIdx,
                    std::vector<HitRegion>& hits);

    ID2D1Factory* m_d2dFactory = nullptr;
    IDWriteFactory* m_dwriteFactory = nullptr;

    ID2D1HwndRenderTarget* m_mainRt = nullptr;
    ID2D1HwndRenderTarget* m_widgetRt = nullptr;
    ID2D1HwndRenderTarget* m_taskbarRt = nullptr;
    ID2D1SolidColorBrush* m_scratchBrush = nullptr;
    ID2D1SolidColorBrush* m_widgetBrush = nullptr;
    ID2D1SolidColorBrush* m_taskbarBrush = nullptr;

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
