#pragma once
#include "netview_canvas.h"
#include "netview_store.h"
#include <vector>

namespace nv::cross {

enum class TextFieldId : int { None = 0, QuotaCap = 1, PingTarget = 2, AppDlLimit = 3, AppUlLimit = 4 };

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
    SetHistoryPeriod,
    ExportCsv,
    ExportJson,
    ToggleAutoStart,
    TogglePortable,
    ToggleTopMost,
    ToggleBitsUnit,
    CycleHotkey,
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
    RectF rect{};
    HitAction action = HitAction::None;
    int payload = 0;
    std::string extraKey;
};

struct UiState {
    Page activePage = Page::Dashboard;
    AppFilter filter = AppFilter::All;
    HistoryPeriod historyPeriod = HistoryPeriod::Daily;
    float scrollOffset = 0.0f;
    float maxScroll = 0.0f;
    float drawerProgress = 0.0f;
    bool drawerOpen = false;
    HitAction hoveredAction = HitAction::None;
    int hoveredPayload = 0;
    std::string hoveredKey;

    TextFieldId focusedField = TextFieldId::None;
    std::string quotaInputText = "5";
    bool quotaInputGb = true;
    std::string pingInputText = "8.8.8.8";

    ConfirmTarget confirmReset = ConfirmTarget::None;
    bool setCatOpen[5] = {true, true, true, false, false};
    bool speedCapModalOpen = false;
    std::string speedCapExeKey;
    std::string speedCapAppName;
    std::string speedCapDlText = "0";
    std::string speedCapUlText = "0";
};

class CrossUiRenderer {
public:
    void RenderMain(Canvas2D& c, float W, float H,
                    const TrafficSnapshot& snap, const AppConfig& cfg,
                    UiState& st, const UpdateInfo& upd);

    void RenderWidget(Canvas2D& c, float W, float H,
                      const TrafficSnapshot& snap, const AppConfig& cfg, bool hovered);

    float ComputeTaskbarWidthDip(const TrafficSnapshot& snap, const AppConfig& cfg) const;
    float ComputeWidgetHeightDip(const TrafficSnapshot& snap, const AppConfig& cfg) const;

    void RenderTaskbar(Canvas2D& c, float W, float H,
                       const TrafficSnapshot& snap, const AppConfig& cfg, bool hovered);

    bool HitTestMain(float x, float y, HitRegion& out) const;
    bool HitTestWidget(float x, float y, HitRegion& out) const;
    float HeaderHeight() const { return 48.0f; }

private:
    void DrawToggle(Canvas2D& c, RectF r, bool on, bool hov);
    void DrawCheckbox(Canvas2D& c, RectF r, bool checked, bool hov);
    void DrawEye(Canvas2D& c, RectF r, bool hidden, bool hov);
    void DrawSparkline(Canvas2D& c, RectF r, const std::vector<uint64_t>& rx, const std::vector<uint64_t>& tx, int count);
    void DrawAppRow(Canvas2D& c, RectF rr, const ProcessUsage& a, uint64_t denom,
                    const AppConfig& cfg, const Strings& S, bool rtl, const UiState& st,
                    std::vector<HitRegion>& hits);

    std::vector<HitRegion> m_mainHits;
    std::vector<HitRegion> m_widgetHits;
};

} // namespace nv::cross
