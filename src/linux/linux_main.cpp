#include "linux_canvas.h"
#include "linux_sys.h"
#include "../shared/netview_ui.h"
#include <gtk/gtk.h>
#include <unistd.h>
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <sstream>

using namespace nv::cross;
using namespace nv::linux_os;

struct LinuxApp {
    GtkWidget* mainWin = nullptr;
    GtkWidget* mainArea = nullptr;
    GtkWidget* widWin = nullptr;
    GtkWidget* widArea = nullptr;
    GtkWidget* tbWin = nullptr;
    GtkWidget* tbArea = nullptr;

    NetStore store;
    LinuxMonitor monitor;
    CrossUiRenderer ui;
    AppConfig cfg;
    TrafficSnapshot snap;
    UiState st;
    UpdateInfo upd;
    uint32_t sliderTick = 0;
    int lastWidH = 80;
    int lastTbW = 240;

    void RefreshUi() {
        snap = store.GetSnapshot(cfg.appSortAsc, sliderTick / 2);
        upd = store.GetUpdateInfo();
        if (widWin) {
            int wh = static_cast<int>(std::round(ui.ComputeWidgetHeightDip(snap, cfg)));
            if (wh != lastWidH) {
                lastWidH = wh;
                gtk_window_resize(GTK_WINDOW(widWin), 284, wh);
            }
            gtk_window_set_keep_above(GTK_WINDOW(widWin), cfg.widgetTopMost ? TRUE : FALSE);
            if (cfg.showWidget) gtk_widget_show(widWin); else gtk_widget_hide(widWin);
            gtk_widget_queue_draw(widArea);
        }
        if (tbWin) {
            bool anyMetric = (cfg.tbShowPing || cfg.tbShowDl || cfg.tbShowUl || cfg.tbShowData);
            int tw = static_cast<int>(std::round(ui.ComputeTaskbarWidthDip(snap, cfg)));
            if (tw != lastTbW) {
                lastTbW = tw;
                gtk_window_resize(GTK_WINDOW(tbWin), tw, 34);
                GdkDisplay* disp = gdk_display_get_default();
                GdkMonitor* mon = disp ? gdk_display_get_primary_monitor(disp) : nullptr;
                if (mon) {
                    GdkRectangle wa{};
                    gdk_monitor_get_workarea(mon, &wa);
                    gtk_window_move(GTK_WINDOW(tbWin), wa.x + wa.width - tw - 12, wa.y + wa.height - 40);
                }
            }
            if (cfg.showTaskbarWidget && anyMetric) gtk_widget_show(tbWin); else gtk_widget_hide(tbWin);
            gtk_widget_queue_draw(tbArea);
        }
        if (mainArea) gtk_widget_queue_draw(mainArea);
    }

    void ApplyAction(HitAction act, int pay, const std::string& key) {
        if (act != HitAction::FocusField) st.focusedField = TextFieldId::None;
        switch (act) {
            case HitAction::CloseToTray: gtk_widget_hide(mainWin); break;
            case HitAction::MinimizeWindow: gtk_window_iconify(GTK_WINDOW(mainWin)); break;
            case HitAction::ToggleDrawer:
                st.drawerOpen = !st.drawerOpen;
                st.drawerProgress = st.drawerOpen ? 1.0f : 0.0f;
                break;
            case HitAction::CloseDrawer:
                st.drawerOpen = false; st.drawerProgress = 0.0f; break;
            case HitAction::NavigatePage:
                st.activePage = static_cast<Page>(pay); st.scrollOffset = 0.0f;
                st.drawerOpen = false; st.drawerProgress = 0.0f; break;
            case HitAction::SetLang:
                cfg.lang = static_cast<Lang>(std::clamp(pay, 0, kLangCount - 1)); store.SaveConfig(cfg); break;
            case HitAction::ToggleHideIp:
                cfg.hideIp = !cfg.hideIp; store.SaveConfig(cfg); break;
            case HitAction::ToggleShowPublicIp:
                cfg.showPublicIp = !cfg.showPublicIp; store.SetPublicIpEnabled(cfg.showPublicIp); store.SaveConfig(cfg); break;
            case HitAction::ToggleAppSortOrder:
                cfg.appSortAsc = !cfg.appSortAsc; store.SaveConfig(cfg); break;
            case HitAction::ToggleHotspotMode:
                cfg.hotspotMode = !cfg.hotspotMode; store.SaveConfig(cfg);
                monitor.ApplyFirewallRules(store.GetRulesCopy(), cfg.hotspotMode, cfg.cutoffActive); break;
            case HitAction::ToggleWidget:
                cfg.showWidget = !cfg.showWidget; store.SaveConfig(cfg); break;
            case HitAction::CycleWidgetMode:
                cfg.widgetMode = static_cast<WidgetMode>((static_cast<int>(cfg.widgetMode) + 1) % 3); store.SaveConfig(cfg); break;
            case HitAction::SetWidgetMode:
                cfg.widgetMode = static_cast<WidgetMode>(std::clamp(pay, 0, 2)); store.SaveConfig(cfg); break;
            case HitAction::ToggleTaskbarWidget:
                cfg.showTaskbarWidget = !cfg.showTaskbarWidget; store.SaveConfig(cfg); break;
            case HitAction::ToggleTopMost:
                cfg.widgetTopMost = !cfg.widgetTopMost; store.SaveConfig(cfg); break;
            case HitAction::ToggleBitsUnit:
                cfg.speedInBits = !cfg.speedInBits; store.SaveConfig(cfg); break;
            case HitAction::ToggleMonitor:
                cfg.monitoring = !cfg.monitoring; store.SetMonitoring(cfg.monitoring); store.SaveConfig(cfg); break;
            case HitAction::SelectFilter:
                st.filter = static_cast<AppFilter>(pay); st.scrollOffset = 0.0f; break;
            case HitAction::EnableAdmin:
                if (!IsRootNow()) {
                    if (fork() == 0) {
                        std::string exe = GetExePath();
                        execlp("pkexec", "pkexec", "env",
                               ("DISPLAY=" + std::string(getenv("DISPLAY") ? getenv("DISPLAY") : ":0")).c_str(),
                               exe.c_str(), nullptr);
                        _exit(0);
                    }
                    gtk_main_quit();
                }
                break;
            case HitAction::TogglePinApp: {
                bool cur = false;
                for (const auto& a : snap.apps) if (a.exeKey == key) { cur = a.rule.pinned; break; }
                store.SetAppPinned(key, !cur); break;
            }
            case HitAction::ToggleBlockApp: {
                bool cur = false; std::string ep;
                for (const auto& a : snap.apps) if (a.exeKey == key) { cur = a.rule.blocked; ep = a.exePath; break; }
                store.SetAppBlocked(key, !cur, ep);
                monitor.ApplyFirewallRules(store.GetRulesCopy(), cfg.hotspotMode, cfg.cutoffActive);
                break;
            }
            case HitAction::OpenSpeedCapModal:
                st.speedCapModalOpen = true; st.speedCapExeKey = key; st.speedCapAppName = key;
                st.speedCapDlText = "0"; st.speedCapUlText = "0"; st.focusedField = TextFieldId::AppDlLimit; break;
            case HitAction::ApplySpeedCap:
                store.SetAppSpeedLimit(st.speedCapExeKey, std::strtoull(st.speedCapDlText.c_str(), nullptr, 10),
                                       std::strtoull(st.speedCapUlText.c_str(), nullptr, 10));
                st.speedCapModalOpen = false; break;
            case HitAction::ClearSpeedCap:
                store.SetAppSpeedLimit(st.speedCapExeKey, 0, 0); st.speedCapModalOpen = false; break;
            case HitAction::CancelSpeedCap: st.speedCapModalOpen = false; break;
            case HitAction::PromptReset: st.confirmReset = static_cast<ConfirmTarget>(pay); break;
            case HitAction::ConfirmResetCancel: st.confirmReset = ConfirmTarget::None; break;
            case HitAction::ConfirmResetYes: {
                auto t = st.confirmReset; st.confirmReset = ConfirmTarget::None;
                if (t == ConfirmTarget::Session) store.ResetSessionCounter();
                else if (t == ConfirmTarget::Today) store.ResetTodayCounter();
                else if (t == ConfirmTarget::Month) store.ResetMonthCounter();
                else if (t == ConfirmTarget::Watchlist) store.ResetWatchlistCounters();
                else if (t == ConfirmTarget::AllStats) store.ResetAllCounters();
                break;
            }
            case HitAction::ToggleQuotaEnabled:
                cfg.limitEnabled = !cfg.limitEnabled; store.SaveConfig(cfg); break;
            case HitAction::SetQuotaPeriod:
                cfg.quotaPeriod = static_cast<QuotaPeriod>(pay); store.SaveConfig(cfg); break;
            case HitAction::FocusField:
                st.focusedField = static_cast<TextFieldId>(pay); break;
            case HitAction::ToggleQuotaUnit: st.quotaInputGb = !st.quotaInputGb; break;
            case HitAction::ApplyQuotaInput: {
                double v = std::atof(st.quotaInputText.c_str());
                if (v > 0) {
                    cfg.limitBytes = static_cast<uint64_t>(v * (st.quotaInputGb ? (1024.0*1024.0*1024.0) : (1024.0*1024.0)));
                    cfg.limitUnitGb = st.quotaInputGb; cfg.limitEnabled = true; store.SaveConfig(cfg);
                }
                break;
            }
            case HitAction::ApplyQuotaPreset:
                cfg.limitBytes = static_cast<uint64_t>(pay) * 1024ULL * 1024ULL;
                cfg.limitUnitGb = (pay >= 1024); cfg.limitEnabled = true; store.SaveConfig(cfg); break;
            case HitAction::SetHistoryPeriod: st.historyPeriod = static_cast<HistoryPeriod>(pay); break;
            case HitAction::ExportCsv:
            case HitAction::ExportJson: {
                bool js = (act == HitAction::ExportJson);
                GtkWidget* dlg = gtk_file_chooser_dialog_new(js ? "Export JSON" : "Export CSV", GTK_WINDOW(mainWin),
                                                             GTK_FILE_CHOOSER_ACTION_SAVE, "_Cancel", GTK_RESPONSE_CANCEL,
                                                             "_Save", GTK_RESPONSE_ACCEPT, nullptr);
                gtk_file_chooser_set_current_name(GTK_FILE_CHOOSER(dlg), js ? "NetView_Report.json" : "NetView_Report.csv");
                if (gtk_dialog_run(GTK_DIALOG(dlg)) == GTK_RESPONSE_ACCEPT) {
                    char* fn = gtk_file_chooser_get_filename(GTK_FILE_CHOOSER(dlg));
                    if (fn) {
                        if (js) store.ExportReportJson(fn, st.historyPeriod);
                        else store.ExportReportCsv(fn, st.historyPeriod);
                        g_free(fn);
                    }
                }
                gtk_widget_destroy(dlg);
                break;
            }
            case HitAction::ToggleAutoStart:
                cfg.autoStart = !cfg.autoStart; SetAutoStart(cfg.autoStart); store.SaveConfig(cfg); break;
            case HitAction::TogglePortable:
                cfg.portableMode = !cfg.portableMode; store.SaveConfig(cfg); break;
            case HitAction::OpenDataDir: OpenFolder(store.GetDataDir()); break;
            case HitAction::TogglePingEnabled:
                cfg.pingEnabled = !cfg.pingEnabled;
                store.ConfigurePing(cfg.pingEnabled, cfg.pingTargets, cfg.primaryPingIdx, cfg.pingIntervalSec);
                store.SaveConfig(cfg); break;
            case HitAction::SetPingInterval:
                cfg.pingIntervalSec = pay;
                store.ConfigurePing(cfg.pingEnabled, cfg.pingTargets, cfg.primaryPingIdx, cfg.pingIntervalSec);
                store.SaveConfig(cfg); break;
            case HitAction::AddPingTarget:
                if (!st.pingInputText.empty()) {
                    cfg.pingTargets.push_back(st.pingInputText);
                    store.ConfigurePing(cfg.pingEnabled, cfg.pingTargets, cfg.primaryPingIdx, cfg.pingIntervalSec);
                    store.SaveConfig(cfg);
                    st.pingInputText.clear();
                }
                break;
            case HitAction::RemovePingTarget:
                if (pay >= 0 && pay < static_cast<int>(cfg.pingTargets.size())) {
                    cfg.pingTargets.erase(cfg.pingTargets.begin() + pay);
                    if (cfg.primaryPingIdx >= static_cast<int>(cfg.pingTargets.size())) {
                        cfg.primaryPingIdx = std::max(0, static_cast<int>(cfg.pingTargets.size()) - 1);
                    }
                    store.ConfigurePing(cfg.pingEnabled, cfg.pingTargets, cfg.primaryPingIdx, cfg.pingIntervalSec);
                    store.SaveConfig(cfg);
                }
                break;
            case HitAction::SetPrimaryPingTarget:
                if (pay >= 0 && pay < static_cast<int>(cfg.pingTargets.size())) {
                    cfg.primaryPingIdx = pay;
                    store.ConfigurePing(cfg.pingEnabled, cfg.pingTargets, cfg.primaryPingIdx, cfg.pingIntervalSec);
                    store.SaveConfig(cfg);
                }
                break;
            case HitAction::ToggleTbShowPing: cfg.tbShowPing = !cfg.tbShowPing; store.SaveConfig(cfg); break;
            case HitAction::ToggleTbPingSlider: cfg.tbPingSlider = !cfg.tbPingSlider; store.SaveConfig(cfg); break;
            case HitAction::ToggleTbShowDl: cfg.tbShowDl = !cfg.tbShowDl; store.SaveConfig(cfg); break;
            case HitAction::ToggleTbShowUl: cfg.tbShowUl = !cfg.tbShowUl; store.SaveConfig(cfg); break;
            case HitAction::ToggleTbShowData: cfg.tbShowData = !cfg.tbShowData; store.SaveConfig(cfg); break;
            case HitAction::SetTbDataSource: cfg.tbDataSource = static_cast<TaskbarDataSource>(pay); store.SaveConfig(cfg); break;
            case HitAction::ToggleSettingsCat:
                if (pay >= 0 && pay < 5) st.setCatOpen[pay] = !st.setCatOpen[pay]; break;
            case HitAction::CheckUpdates: store.CheckUpdatesAsync("linux"); break;
            case HitAction::DownloadUpdate: OpenUrl(upd.downloadUrl.empty() ? kGitHubUrl : upd.downloadUrl); break;
            case HitAction::OpenGitHub: OpenUrl(kGitHubUrl); break;
            case HitAction::OpenTelegram: OpenUrl(kTelegramUrl); break;
            case HitAction::WidgetOpenMain: gtk_widget_show_all(mainWin); gtk_window_present(GTK_WINDOW(mainWin)); break;
            default: break;
        }
        RefreshUi();
    }
};

static LinuxApp* g_app = nullptr;

static gboolean OnMainDraw(GtkWidget* w, cairo_t* cr, gpointer) {
    CairoCanvas canvas(cr);
    g_app->ui.RenderMain(canvas, static_cast<float>(gtk_widget_get_allocated_width(w)),
                         static_cast<float>(gtk_widget_get_allocated_height(w)),
                         g_app->snap, g_app->cfg, g_app->st, g_app->upd);
    return FALSE;
}

static gboolean OnWidgetDraw(GtkWidget* w, cairo_t* cr, gpointer) {
    CairoCanvas canvas(cr);
    g_app->ui.RenderWidget(canvas, static_cast<float>(gtk_widget_get_allocated_width(w)),
                           static_cast<float>(gtk_widget_get_allocated_height(w)),
                           g_app->snap, g_app->cfg, false);
    return FALSE;
}

static gboolean OnTaskbarDraw(GtkWidget* w, cairo_t* cr, gpointer) {
    CairoCanvas canvas(cr);
    g_app->ui.RenderTaskbar(canvas, static_cast<float>(gtk_widget_get_allocated_width(w)),
                            static_cast<float>(gtk_widget_get_allocated_height(w)),
                            g_app->snap, g_app->cfg, false);
    return FALSE;
}

static void ShowContextPopup(GdkEventButton* ev) {
    const Strings& S = GetStrings(g_app->cfg.lang);
    GtkWidget* menu = gtk_menu_new();
    auto addItem = [&](const char* lbl, GCallback cb) {
        GtkWidget* it = gtk_menu_item_new_with_label(lbl);
        g_signal_connect(it, "activate", cb, nullptr);
        gtk_menu_shell_append(GTK_MENU_SHELL(menu), it);
    };
    addItem(S.trayOpen, G_CALLBACK(+[](GtkMenuItem*, gpointer) {
        gtk_widget_show_all(g_app->mainWin); gtk_window_present(GTK_WINDOW(g_app->mainWin));
    }));
    addItem(S.trayWidget, G_CALLBACK(+[](GtkMenuItem*, gpointer) { g_app->ApplyAction(HitAction::ToggleWidget, 0, ""); }));
    addItem(S.trayTaskbar, G_CALLBACK(+[](GtkMenuItem*, gpointer) { g_app->ApplyAction(HitAction::ToggleTaskbarWidget, 0, ""); }));
    addItem(g_app->cfg.monitoring ? S.trayPause : S.trayResume, G_CALLBACK(+[](GtkMenuItem*, gpointer) { g_app->ApplyAction(HitAction::ToggleMonitor, 0, ""); }));
    gtk_menu_shell_append(GTK_MENU_SHELL(menu), gtk_separator_menu_item_new());
    addItem(S.trayExit, G_CALLBACK(+[](GtkMenuItem*, gpointer) { gtk_main_quit(); }));
    gtk_widget_show_all(menu);
    gtk_menu_popup_at_pointer(GTK_MENU(menu), reinterpret_cast<GdkEvent*>(ev));
}

static gboolean OnMainPress(GtkWidget*, GdkEventButton* ev, gpointer) {
    if (ev->button == 3) { ShowContextPopup(ev); return TRUE; }
    if (ev->button == 1) {
        HitRegion hr;
        if (g_app->ui.HitTestMain(static_cast<float>(ev->x), static_cast<float>(ev->y), hr)) {
            g_app->ApplyAction(hr.action, hr.payload, hr.extraKey);
            return TRUE;
        }
        if (ev->y <= 48.0) {
            gtk_window_begin_move_drag(GTK_WINDOW(g_app->mainWin), ev->button,
                                       static_cast<gint>(ev->x_root), static_cast<gint>(ev->y_root), ev->time);
            return TRUE;
        }
    }
    return FALSE;
}

static gboolean OnWidgetPress(GtkWidget*, GdkEventButton* ev, gpointer) {
    if (ev->button == 3) { ShowContextPopup(ev); return TRUE; }
    if (ev->button == 1) {
        HitRegion hr;
        if (g_app->ui.HitTestWidget(static_cast<float>(ev->x), static_cast<float>(ev->y), hr)) {
            g_app->ApplyAction(hr.action, hr.payload, hr.extraKey);
            return TRUE;
        }
        gtk_window_begin_move_drag(GTK_WINDOW(g_app->widWin), ev->button,
                                   static_cast<gint>(ev->x_root), static_cast<gint>(ev->y_root), ev->time);
        return TRUE;
    }
    return FALSE;
}

static gboolean OnTaskbarPress(GtkWidget*, GdkEventButton* ev, gpointer) {
    if (ev->button == 3) { ShowContextPopup(ev); return TRUE; }
    if (ev->button == 1) {
        if (gtk_widget_get_visible(g_app->mainWin)) gtk_widget_hide(g_app->mainWin);
        else { gtk_widget_show_all(g_app->mainWin); gtk_window_present(GTK_WINDOW(g_app->mainWin)); }
        return TRUE;
    }
    return FALSE;
}

static gboolean OnMainScroll(GtkWidget*, GdkEventScroll* ev, gpointer) {
    float dy = (ev->direction == GDK_SCROLL_UP) ? -32.0f : ((ev->direction == GDK_SCROLL_DOWN) ? 32.0f : static_cast<float>(ev->delta_y * 32.0));
    g_app->st.scrollOffset = std::clamp(g_app->st.scrollOffset + dy, 0.0f, g_app->st.maxScroll);
    gtk_widget_queue_draw(g_app->mainArea);
    return TRUE;
}

static gboolean OnMainKey(GtkWidget*, GdkEventKey* ev, gpointer) {
    if (g_app->st.focusedField == TextFieldId::None) return FALSE;
    std::string* tgt = nullptr;
    if (g_app->st.focusedField == TextFieldId::QuotaCap) tgt = &g_app->st.quotaInputText;
    else if (g_app->st.focusedField == TextFieldId::PingTarget) tgt = &g_app->st.pingInputText;
    else if (g_app->st.focusedField == TextFieldId::AppDlLimit) tgt = &g_app->st.speedCapDlText;
    else if (g_app->st.focusedField == TextFieldId::AppUlLimit) tgt = &g_app->st.speedCapUlText;
    if (!tgt) return FALSE;

    if (ev->keyval == GDK_KEY_BackSpace) {
        if (!tgt->empty()) tgt->pop_back();
    } else if (ev->keyval == GDK_KEY_Return || ev->keyval == GDK_KEY_KP_Enter) {
        if (g_app->st.focusedField == TextFieldId::PingTarget) g_app->ApplyAction(HitAction::AddPingTarget, 0, "");
        else if (g_app->st.focusedField == TextFieldId::QuotaCap) g_app->ApplyAction(HitAction::ApplyQuotaInput, 0, "");
        else g_app->ApplyAction(HitAction::ApplySpeedCap, 0, "");
        return TRUE;
    } else if (ev->keyval >= 32 && ev->keyval < 127 && tgt->size() < 48) {
        tgt->push_back(static_cast<char>(ev->keyval));
    }
    gtk_widget_queue_draw(g_app->mainArea);
    return TRUE;
}

static gboolean OnTickTimer(gpointer) {
    g_app->sliderTick++;
    g_app->RefreshUi();
    return TRUE;
}

int main(int argc, char** argv) {
    gtk_init(&argc, &argv);
    bool startupLaunch = false;
    for (int i = 1; i < argc; ++i) {
        if (std::string(argv[i]) == "--startup") startupLaunch = true;
    }

    g_app = new LinuxApp();
    std::string dataDir = ResolveDataDir(true);
    g_app->store.Initialize(dataDir, HttpGetHttps);
    g_app->cfg = g_app->store.LoadConfig();
    g_app->store.SetMonitoring(g_app->cfg.monitoring);
    g_app->store.SetPublicIpEnabled(g_app->cfg.showPublicIp);
    g_app->store.ConfigurePing(g_app->cfg.pingEnabled, g_app->cfg.pingTargets, g_app->cfg.primaryPingIdx, g_app->cfg.pingIntervalSec);
    if (g_app->cfg.autoStart && !IsAutoStartEnabled()) SetAutoStart(true);

    g_app->monitor.Start(&g_app->store);
    g_app->store.CheckUpdatesAsync("linux");

    // Main Window
    g_app->mainWin = gtk_window_new(GTK_WINDOW_TOPLEVEL);
    gtk_window_set_title(GTK_WINDOW(g_app->mainWin), "NetView V 0.0.6");
    gtk_window_set_default_size(GTK_WINDOW(g_app->mainWin), 452, 720);
    gtk_window_set_resizable(GTK_WINDOW(g_app->mainWin), FALSE);
    gtk_window_set_decorated(GTK_WINDOW(g_app->mainWin), FALSE);
    gtk_window_set_position(GTK_WINDOW(g_app->mainWin), GTK_WIN_POS_CENTER);
    g_app->mainArea = gtk_drawing_area_new();
    gtk_widget_add_events(g_app->mainArea, GDK_BUTTON_PRESS_MASK | GDK_SCROLL_MASK | GDK_KEY_PRESS_MASK);
    gtk_container_add(GTK_CONTAINER(g_app->mainWin), g_app->mainArea);
    g_signal_connect(g_app->mainArea, "draw", G_CALLBACK(OnMainDraw), nullptr);
    g_signal_connect(g_app->mainArea, "button-press-event", G_CALLBACK(OnMainPress), nullptr);
    g_signal_connect(g_app->mainArea, "scroll-event", G_CALLBACK(OnMainScroll), nullptr);
    g_signal_connect(g_app->mainWin, "key-press-event", G_CALLBACK(OnMainKey), nullptr);
    g_signal_connect(g_app->mainWin, "destroy", G_CALLBACK(gtk_main_quit), nullptr);

    // Floating Widget
    g_app->widWin = gtk_window_new(GTK_WINDOW_TOPLEVEL);
    gtk_window_set_title(GTK_WINDOW(g_app->widWin), "NetView Widget");
    gtk_window_set_default_size(GTK_WINDOW(g_app->widWin), 284, 80);
    gtk_window_set_decorated(GTK_WINDOW(g_app->widWin), FALSE);
    gtk_window_set_skip_taskbar_hint(GTK_WINDOW(g_app->widWin), TRUE);
    gtk_window_set_keep_above(GTK_WINDOW(g_app->widWin), g_app->cfg.widgetTopMost ? TRUE : FALSE);
    g_app->widArea = gtk_drawing_area_new();
    gtk_widget_add_events(g_app->widArea, GDK_BUTTON_PRESS_MASK);
    gtk_container_add(GTK_CONTAINER(g_app->widWin), g_app->widArea);
    g_signal_connect(g_app->widArea, "draw", G_CALLBACK(OnWidgetDraw), nullptr);
    g_signal_connect(g_app->widArea, "button-press-event", G_CALLBACK(OnWidgetPress), nullptr);

    // Taskbar / Panel Readout Pill
    g_app->tbWin = gtk_window_new(GTK_WINDOW_TOPLEVEL);
    gtk_window_set_title(GTK_WINDOW(g_app->tbWin), "NetView Panel");
    gtk_window_set_default_size(GTK_WINDOW(g_app->tbWin), 260, 34);
    gtk_window_set_decorated(GTK_WINDOW(g_app->tbWin), FALSE);
    gtk_window_set_skip_taskbar_hint(GTK_WINDOW(g_app->tbWin), TRUE);
    gtk_window_set_keep_above(GTK_WINDOW(g_app->tbWin), TRUE);
    g_app->tbArea = gtk_drawing_area_new();
    gtk_widget_add_events(g_app->tbArea, GDK_BUTTON_PRESS_MASK);
    gtk_container_add(GTK_CONTAINER(g_app->tbWin), g_app->tbArea);
    g_signal_connect(g_app->tbArea, "draw", G_CALLBACK(OnTaskbarDraw), nullptr);
    g_signal_connect(g_app->tbArea, "button-press-event", G_CALLBACK(OnTaskbarPress), nullptr);

    if (!startupLaunch) gtk_widget_show_all(g_app->mainWin);
    gtk_widget_show_all(g_app->widWin);
    gtk_widget_show_all(g_app->tbWin);
    g_app->RefreshUi();

    g_timeout_add_seconds(1, OnTickTimer, nullptr);
    gtk_main();

    g_app->monitor.Stop();
    g_app->store.Shutdown();
    delete g_app;
    return 0;
}
