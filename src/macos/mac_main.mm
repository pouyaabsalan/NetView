#import <Cocoa/Cocoa.h>
#include "mac_canvas.h"
#include "mac_sys.h"
#include "../shared/netview_ui.h"
#include <cstdlib>

using namespace nv::cross;
using namespace nv::mac_os;

@interface NVDelegate : NSObject <NSApplicationDelegate>
@property (strong) NSWindow* mainWin;
@property (strong) NSWindow* widWin;
@property (strong) NSStatusItem* statusItem;
@property (strong) NSTimer* timer;
@end

static NetStore g_store;
static MacMonitor g_mon;
static CrossUiRenderer g_ui;
static AppConfig g_cfg;
static TrafficSnapshot g_snap;
static UiState g_st;
static UpdateInfo g_upd;
static uint32_t g_sliderTick = 0;
static int g_lastWidH = 80;
static NVDelegate* g_del = nil;

static void HandleAction(HitAction act, int pay, const std::string& key);

@interface NVCanvasView : NSView
@property (assign) BOOL isWidget;
@end

@implementation NVCanvasView
- (BOOL)acceptsFirstResponder { return YES; }
- (void)drawRect:(NSRect)dirtyRect {
    CGContextRef ctx = [[NSGraphicsContext currentContext] CGContext];
    float W = static_cast<float>(self.bounds.size.width), H = static_cast<float>(self.bounds.size.height);
    QuartzCanvas canvas(ctx, H);
    if (self.isWidget) g_ui.RenderWidget(canvas, W, H, g_snap, g_cfg, false);
    else g_ui.RenderMain(canvas, W, H, g_snap, g_cfg, g_st, g_upd);
}
- (void)mouseDown:(NSEvent*)ev {
    NSPoint p = [self convertPoint:ev.locationInWindow fromView:nil];
    float H = static_cast<float>(self.bounds.size.height);
    float x = static_cast<float>(p.x), y = H - static_cast<float>(p.y);
    HitRegion hr;
    bool hit = self.isWidget ? g_ui.HitTestWidget(x, y, hr) : g_ui.HitTestMain(x, y, hr);
    if (hit) HandleAction(hr.action, hr.payload, hr.extraKey);
    else if (self.isWidget || y <= 48.0f) [self.window performWindowDragWithEvent:ev];
}
- (void)scrollWheel:(NSEvent*)ev {
    if (self.isWidget) return;
    g_st.scrollOffset = std::clamp(g_st.scrollOffset - static_cast<float>(ev.scrollingDeltaY * 12.0), 0.0f, g_st.maxScroll);
    [self setNeedsDisplay:YES];
}
- (void)keyDown:(NSEvent*)ev {
    if (g_st.focusedField == TextFieldId::None) return;
    std::string* tgt = (g_st.focusedField == TextFieldId::QuotaCap) ? &g_st.quotaInputText
                     : ((g_st.focusedField == TextFieldId::PingTarget) ? &g_st.pingInputText
                     : ((g_st.focusedField == TextFieldId::AppDlLimit) ? &g_st.speedCapDlText : &g_st.speedCapUlText));
    unsigned short kc = ev.keyCode;
    if (kc == 51) { if (!tgt->empty()) tgt->pop_back(); }
    else if (kc == 36 || kc == 76) {
        if (g_st.focusedField == TextFieldId::PingTarget) HandleAction(HitAction::AddPingTarget, 0, "");
        else if (g_st.focusedField == TextFieldId::QuotaCap) HandleAction(HitAction::ApplyQuotaInput, 0, "");
        else HandleAction(HitAction::ApplySpeedCap, 0, "");
        return;
    } else if (ev.characters.length > 0) {
        const char* utf = [ev.characters UTF8String];
        if (utf && utf[0] >= 32 && utf[0] < 127 && tgt->size() < 48) tgt->push_back(utf[0]);
    }
    [self setNeedsDisplay:YES];
}
@end

static void UpdateMenuBarPill() {
    if (!g_del.statusItem) return;
    bool anyMetric = g_cfg.showTaskbarWidget && (g_cfg.tbShowPing || g_cfg.tbShowDl || g_cfg.tbShowUl || g_cfg.tbShowData);
    g_del.statusItem.visible = anyMetric ? YES : NO;
    if (!anyMetric) return;

    float w = g_ui.ComputeTaskbarWidthDip(g_snap, g_cfg);
    float h = 22.0f;
    NSImage* img = [NSImage imageWithSize:NSMakeSize(w, h) flipped:NO drawingHandler:^BOOL(NSRect dst) {
        CGContextRef ctx = [[NSGraphicsContext currentContext] CGContext];
        QuartzCanvas canvas(ctx, h);
        g_ui.RenderTaskbar(canvas, w, h, g_snap, g_cfg, false);
        return YES;
    }];
    g_del.statusItem.button.image = img;
}

static void RefreshUi() {
    g_snap = g_store.GetSnapshot(g_cfg.appSortAsc, g_sliderTick / 2);
    g_upd = g_store.GetUpdateInfo();
    if (g_del.mainWin) [g_del.mainWin.contentView setNeedsDisplay:YES];
    if (g_del.widWin) {
        int wh = static_cast<int>(std::round(g_ui.ComputeWidgetHeightDip(g_snap, g_cfg)));
        if (wh != g_lastWidH) {
            g_lastWidH = wh;
            NSRect f = g_del.widWin.frame;
            f.size.height = wh;
            [g_del.widWin setFrame:f display:YES];
        }
        g_del.widWin.level = g_cfg.widgetTopMost ? NSFloatingWindowLevel : NSNormalWindowLevel;
        if (g_cfg.showWidget) [g_del.widWin orderFront:nil]; else [g_del.widWin orderOut:nil];
        [g_del.widWin.contentView setNeedsDisplay:YES];
    }
    UpdateMenuBarPill();
}

static void HandleAction(HitAction act, int pay, const std::string& key) {
    if (act != HitAction::FocusField) g_st.focusedField = TextFieldId::None;
    switch (act) {
        case HitAction::CloseToTray: [g_del.mainWin orderOut:nil]; break;
        case HitAction::MinimizeWindow: [g_del.mainWin miniaturize:nil]; break;
        case HitAction::ToggleDrawer: g_st.drawerOpen = !g_st.drawerOpen; g_st.drawerProgress = g_st.drawerOpen ? 1.0f : 0.0f; break;
        case HitAction::CloseDrawer: g_st.drawerOpen = false; g_st.drawerProgress = 0.0f; break;
        case HitAction::NavigatePage: g_st.activePage = static_cast<Page>(pay); g_st.scrollOffset = 0.0f; g_st.drawerOpen = false; g_st.drawerProgress = 0.0f; break;
        case HitAction::SetLang: g_cfg.lang = static_cast<Lang>(std::clamp(pay, 0, kLangCount - 1)); g_store.SaveConfig(g_cfg); break;
        case HitAction::ToggleHideIp: g_cfg.hideIp = !g_cfg.hideIp; g_store.SaveConfig(g_cfg); break;
        case HitAction::ToggleShowPublicIp: g_cfg.showPublicIp = !g_cfg.showPublicIp; g_store.SetPublicIpEnabled(g_cfg.showPublicIp); g_store.SaveConfig(g_cfg); break;
        case HitAction::ToggleAppSortOrder: g_cfg.appSortAsc = !g_cfg.appSortAsc; g_store.SaveConfig(g_cfg); break;
        case HitAction::ToggleHotspotMode: g_cfg.hotspotMode = !g_cfg.hotspotMode; g_store.SaveConfig(g_cfg); break;
        case HitAction::ToggleWidget: g_cfg.showWidget = !g_cfg.showWidget; g_store.SaveConfig(g_cfg); break;
        case HitAction::CycleWidgetMode: g_cfg.widgetMode = static_cast<WidgetMode>((static_cast<int>(g_cfg.widgetMode) + 1) % 3); g_store.SaveConfig(g_cfg); break;
        case HitAction::SetWidgetMode: g_cfg.widgetMode = static_cast<WidgetMode>(std::clamp(pay, 0, 2)); g_store.SaveConfig(g_cfg); break;
        case HitAction::ToggleTaskbarWidget: g_cfg.showTaskbarWidget = !g_cfg.showTaskbarWidget; g_store.SaveConfig(g_cfg); break;
        case HitAction::ToggleTopMost: g_cfg.widgetTopMost = !g_cfg.widgetTopMost; g_store.SaveConfig(g_cfg); break;
        case HitAction::ToggleBitsUnit: g_cfg.speedInBits = !g_cfg.speedInBits; g_store.SaveConfig(g_cfg); break;
        case HitAction::ToggleMonitor: g_cfg.monitoring = !g_cfg.monitoring; g_store.SetMonitoring(g_cfg.monitoring); g_store.SaveConfig(g_cfg); break;
        case HitAction::SelectFilter: g_st.filter = static_cast<AppFilter>(pay); g_st.scrollOffset = 0.0f; break;
        case HitAction::TogglePinApp: {
            bool cur = false; for (const auto& a : g_snap.apps) if (a.exeKey == key) { cur = a.rule.pinned; break; }
            g_store.SetAppPinned(key, !cur); break;
        }
        case HitAction::ToggleBlockApp: {
            bool cur = false; std::string ep; for (const auto& a : g_snap.apps) if (a.exeKey == key) { cur = a.rule.blocked; ep = a.exePath; break; }
            g_store.SetAppBlocked(key, !cur, ep);
            g_mon.ApplyFirewallRules(g_store.GetRulesCopy(), g_cfg.hotspotMode, g_cfg.cutoffActive); break;
        }
        case HitAction::OpenSpeedCapModal: g_st.speedCapModalOpen = true; g_st.speedCapExeKey = key; g_st.speedCapAppName = key; g_st.focusedField = TextFieldId::AppDlLimit; break;
        case HitAction::ApplySpeedCap: g_store.SetAppSpeedLimit(g_st.speedCapExeKey, std::strtoull(g_st.speedCapDlText.c_str(), nullptr, 10), std::strtoull(g_st.speedCapUlText.c_str(), nullptr, 10)); g_st.speedCapModalOpen = false; break;
        case HitAction::ClearSpeedCap: g_store.SetAppSpeedLimit(g_st.speedCapExeKey, 0, 0); g_st.speedCapModalOpen = false; break;
        case HitAction::CancelSpeedCap: g_st.speedCapModalOpen = false; break;
        case HitAction::PromptReset: g_st.confirmReset = static_cast<ConfirmTarget>(pay); break;
        case HitAction::ConfirmResetCancel: g_st.confirmReset = ConfirmTarget::None; break;
        case HitAction::ConfirmResetYes: {
            auto t = g_st.confirmReset; g_st.confirmReset = ConfirmTarget::None;
            if (t == ConfirmTarget::Session) g_store.ResetSessionCounter();
            else if (t == ConfirmTarget::Today) g_store.ResetTodayCounter();
            else if (t == ConfirmTarget::Month) g_store.ResetMonthCounter();
            else if (t == ConfirmTarget::Watchlist) g_store.ResetWatchlistCounters();
            else if (t == ConfirmTarget::AllStats) g_store.ResetAllCounters();
            break;
        }
        case HitAction::ToggleQuotaEnabled: g_cfg.limitEnabled = !g_cfg.limitEnabled; g_store.SaveConfig(g_cfg); break;
        case HitAction::SetQuotaPeriod: g_cfg.quotaPeriod = static_cast<QuotaPeriod>(pay); g_store.SaveConfig(g_cfg); break;
        case HitAction::FocusField: g_st.focusedField = static_cast<TextFieldId>(pay); break;
        case HitAction::ToggleQuotaUnit: g_st.quotaInputGb = !g_st.quotaInputGb; break;
        case HitAction::ApplyQuotaInput: {
            double v = std::atof(g_st.quotaInputText.c_str());
            if (v > 0) { g_cfg.limitBytes = static_cast<uint64_t>(v * (g_st.quotaInputGb ? (1024.0*1024.0*1024.0) : (1024.0*1024.0))); g_cfg.limitEnabled = true; g_store.SaveConfig(g_cfg); }
            break;
        }
        case HitAction::ApplyQuotaPreset: g_cfg.limitBytes = static_cast<uint64_t>(pay) * 1024ULL * 1024ULL; g_cfg.limitEnabled = true; g_store.SaveConfig(g_cfg); break;
        case HitAction::SetHistoryPeriod: g_st.historyPeriod = static_cast<HistoryPeriod>(pay); break;
        case HitAction::ExportCsv:
        case HitAction::ExportJson: {
            bool js = (act == HitAction::ExportJson);
            NSSavePanel* sp = [NSSavePanel savePanel];
            sp.nameFieldStringValue = js ? @"NetView_Report.json" : @"NetView_Report.csv";
            if ([sp runModal] == NSModalResponseOK && sp.URL) {
                std::string p([sp.URL.path UTF8String]);
                if (js) g_store.ExportReportJson(p, g_st.historyPeriod);
                else g_store.ExportReportCsv(p, g_st.historyPeriod);
            }
            break;
        }
        case HitAction::ToggleAutoStart: g_cfg.autoStart = !g_cfg.autoStart; SetAutoStart(g_cfg.autoStart); g_store.SaveConfig(g_cfg); break;
        case HitAction::TogglePortable: g_cfg.portableMode = !g_cfg.portableMode; g_store.SaveConfig(g_cfg); break;
        case HitAction::OpenDataDir: OpenFolder(g_store.GetDataDir()); break;
        case HitAction::TogglePingEnabled: g_cfg.pingEnabled = !g_cfg.pingEnabled; g_store.ConfigurePing(g_cfg.pingEnabled, g_cfg.pingTargets, g_cfg.primaryPingIdx, g_cfg.pingIntervalSec); g_store.SaveConfig(g_cfg); break;
        case HitAction::SetPingInterval: g_cfg.pingIntervalSec = pay; g_store.ConfigurePing(g_cfg.pingEnabled, g_cfg.pingTargets, g_cfg.primaryPingIdx, g_cfg.pingIntervalSec); g_store.SaveConfig(g_cfg); break;
        case HitAction::AddPingTarget:
            if (!g_st.pingInputText.empty()) {
                g_cfg.pingTargets.push_back(g_st.pingInputText); g_st.pingInputText.clear();
                g_store.ConfigurePing(g_cfg.pingEnabled, g_cfg.pingTargets, g_cfg.primaryPingIdx, g_cfg.pingIntervalSec); g_store.SaveConfig(g_cfg);
            }
            break;
        case HitAction::RemovePingTarget:
            if (pay >= 0 && pay < static_cast<int>(g_cfg.pingTargets.size())) {
                g_cfg.pingTargets.erase(g_cfg.pingTargets.begin() + pay);
                if (g_cfg.primaryPingIdx >= static_cast<int>(g_cfg.pingTargets.size())) g_cfg.primaryPingIdx = std::max(0, static_cast<int>(g_cfg.pingTargets.size()) - 1);
                g_store.ConfigurePing(g_cfg.pingEnabled, g_cfg.pingTargets, g_cfg.primaryPingIdx, g_cfg.pingIntervalSec); g_store.SaveConfig(g_cfg);
            }
            break;
        case HitAction::SetPrimaryPingTarget:
            if (pay >= 0 && pay < static_cast<int>(g_cfg.pingTargets.size())) {
                g_cfg.primaryPingIdx = pay; g_store.ConfigurePing(g_cfg.pingEnabled, g_cfg.pingTargets, g_cfg.primaryPingIdx, g_cfg.pingIntervalSec); g_store.SaveConfig(g_cfg);
            }
            break;
        case HitAction::ToggleTbShowPing: g_cfg.tbShowPing = !g_cfg.tbShowPing; g_store.SaveConfig(g_cfg); break;
        case HitAction::ToggleTbPingSlider: g_cfg.tbPingSlider = !g_cfg.tbPingSlider; g_store.SaveConfig(g_cfg); break;
        case HitAction::ToggleTbShowDl: g_cfg.tbShowDl = !g_cfg.tbShowDl; g_store.SaveConfig(g_cfg); break;
        case HitAction::ToggleTbShowUl: g_cfg.tbShowUl = !g_cfg.tbShowUl; g_store.SaveConfig(g_cfg); break;
        case HitAction::ToggleTbShowData: g_cfg.tbShowData = !g_cfg.tbShowData; g_store.SaveConfig(g_cfg); break;
        case HitAction::SetTbDataSource: g_cfg.tbDataSource = static_cast<TaskbarDataSource>(pay); g_store.SaveConfig(g_cfg); break;
        case HitAction::ToggleSettingsCat: if (pay >= 0 && pay < 5) g_st.setCatOpen[pay] = !g_st.setCatOpen[pay]; break;
        case HitAction::CheckUpdates: g_store.CheckUpdatesAsync("macOS"); break;
        case HitAction::DownloadUpdate: OpenUrl(g_upd.downloadUrl.empty() ? kGitHubUrl : g_upd.downloadUrl); break;
        case HitAction::OpenGitHub: OpenUrl(kGitHubUrl); break;
        case HitAction::OpenTelegram: OpenUrl(kTelegramUrl); break;
        case HitAction::WidgetOpenMain: [g_del.mainWin makeKeyAndOrderFront:nil]; [NSApp activateIgnoringOtherApps:YES]; break;
        default: break;
    }
    RefreshUi();
}

@implementation NVDelegate
- (void)onStatusClick:(id)sender {
    if (self.mainWin.isVisible) [self.mainWin orderOut:nil];
    else { [self.mainWin makeKeyAndOrderFront:nil]; [NSApp activateIgnoringOtherApps:YES]; }
}
- (void)applicationDidFinishLaunching:(NSNotification*)note {
    g_del = self;
    g_store.Initialize(ResolveDataDir(true), HttpGetHttps);
    g_cfg = g_store.LoadConfig();
    g_store.SetMonitoring(g_cfg.monitoring);
    g_store.SetPublicIpEnabled(g_cfg.showPublicIp);
    g_store.ConfigurePing(g_cfg.pingEnabled, g_cfg.pingTargets, g_cfg.primaryPingIdx, g_cfg.pingIntervalSec);
    if (g_cfg.autoStart && !IsAutoStartEnabled()) SetAutoStart(true);
    g_mon.Start(&g_store);
    g_store.CheckUpdatesAsync("macOS");

    NSRect scr = [[NSScreen mainScreen] visibleFrame];
    self.mainWin = [[NSWindow alloc] initWithContentRect:NSMakeRect(NSMidX(scr) - 226, NSMidY(scr) - 360, 452, 720)
                                               styleMask:NSWindowStyleMaskBorderless | NSWindowStyleMaskMiniaturizable
                                                 backing:NSBackingStoreBuffered defer:NO];
    self.mainWin.backgroundColor = [NSColor clearColor];
    self.mainWin.opaque = NO;
    NVCanvasView* mv = [[NVCanvasView alloc] initWithFrame:NSMakeRect(0, 0, 452, 720)];
    mv.isWidget = NO;
    self.mainWin.contentView = mv;

    self.widWin = [[NSPanel alloc] initWithContentRect:NSMakeRect(NSMaxX(scr) - 300, NSMinY(scr) + 18, 284, 80)
                                             styleMask:NSWindowStyleMaskBorderless | NSWindowStyleMaskNonactivatingPanel
                                               backing:NSBackingStoreBuffered defer:NO];
    self.widWin.backgroundColor = [NSColor clearColor];
    self.widWin.opaque = NO;
    self.widWin.collectionBehavior = NSWindowCollectionBehaviorCanJoinAllSpaces;
    NVCanvasView* wv = [[NVCanvasView alloc] initWithFrame:NSMakeRect(0, 0, 284, 80)];
    wv.isWidget = YES;
    self.widWin.contentView = wv;

    self.statusItem = [[NSStatusBar systemStatusBar] statusItemWithLength:NSVariableStatusItemLength];
    self.statusItem.button.target = self;
    self.statusItem.button.action = @selector(onStatusClick:);

    bool startup = [[[NSProcessInfo processInfo] arguments] containsObject:@"--startup"];
    if (!startup) [self.mainWin makeKeyAndOrderFront:nil];
    RefreshUi();

    self.timer = [NSTimer scheduledTimerWithTimeInterval:1.0 repeats:YES block:^(NSTimer*) {
        g_sliderTick++;
        RefreshUi();
    }];
}
- (void)applicationWillTerminate:(NSNotification*)note {
    g_mon.Stop();
    g_store.Shutdown();
}
@end

int main(int argc, const char* argv[]) {
    @autoreleasepool {
        NSApplication* app = [NSApplication sharedApplication];
        [app setActivationPolicy:NSApplicationActivationPolicyRegular];
        NVDelegate* del = [[NVDelegate alloc] init];
        app.delegate = del;
        [app run];
    }
    return 0;
}
