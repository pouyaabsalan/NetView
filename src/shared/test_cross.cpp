#include "netview_ui.h"
#ifdef __APPLE__
#include "../macos/mac_canvas.h"
#else
#include "../linux/linux_canvas.h"
#endif
#include <cassert>
#include <filesystem>
#include <iostream>

using namespace nv::cross;

int main() {
    std::string tdir = "/tmp/netview_cross_test";
    std::filesystem::remove_all(tdir);
    std::filesystem::create_directories(tdir);

    assert(IsRtlLang(Lang::FA) == true);
    assert(IsRtlLang(Lang::AR) == true);
    assert(IsRtlLang(Lang::EN) == false);
    assert(IsRtlLang(Lang::RU) == false);
    assert(IsRtlLang(Lang::ZH) == false);
    assert(IsRtlLang(Lang::HI) == false);

    NetStore store;
    assert(store.Initialize(tdir, [](const std::string&) { return std::string{}; }));

    AppConfig cfg;
    cfg.lang = Lang::RU;
    cfg.showPublicIp = true;
    cfg.widgetMode = WidgetMode::Pings;
    cfg.appSortAsc = true;
    cfg.tbPingSlider = true;
    cfg.pingTargets = {"8.8.8.8", "1.1.1.1", "github.com"};
    store.SaveConfig(cfg);

    AppConfig loaded = store.LoadConfig();
    assert(loaded.lang == Lang::RU);
    assert(loaded.showPublicIp == true);
    assert(loaded.widgetMode == WidgetMode::Pings);
    assert(loaded.appSortAsc == true);
    assert(loaded.tbPingSlider == true);
    assert(loaded.pingTargets.size() == 3);

    // Check 6 languages strings non-empty & config round-trip
    for (int li = 0; li < kLangCount; ++li) {
        Lang l = static_cast<Lang>(li);
        cfg.lang = l;
        store.SaveConfig(cfg);
        assert(store.LoadConfig().lang == l);
        const Strings& S = GetStrings(l);
        assert(S.statusMonitoring && S.catGeneral && S.tbPingSlider && S.ipPublic);
    }

    // Check stable sorting High->Low vs Low->High
    SystemSample s;
    s.rxSpeed = 3000; s.txSpeed = 500;
    s.localIp = "192.168.1.10"; s.adapterName = "eth0"; s.hasInternet = true;
    s.apps = {
        {101, "small.app", "Small", "", false, 1, 1000, 100, 1000, 100},
        {102, "big.app",   "Big",   "", false, 2, 50000, 5000, 50000, 5000}
    };
    store.IngestSample(s);

    auto descSnap = store.GetSnapshot(false, 1);
    assert(descSnap.apps.size() == 2);
    assert(descSnap.apps[0].exeKey == "big.app");

    auto ascSnap = store.GetSnapshot(true, 1);
    assert(ascSnap.apps[0].exeKey == "small.app");

    descSnap.ping.health = PingHealth::Online;
    descSnap.ping.latencyMs = 42;
    descSnap.ping.targets = {
        {"8.8.8.8", PingHealth::Online, 42, true},
        {"1.1.1.1", PingHealth::HighLatency, 165, false}
    };

    assert(store.ExportReportCsv(tdir + "/r.csv", HistoryPeriod::Daily));
    assert(store.ExportReportJson(tdir + "/r.json", HistoryPeriod::Daily));
    assert(std::filesystem::exists(tdir + "/r.csv"));
    assert(std::filesystem::exists(tdir + "/r.json"));

    CrossUiRenderer ui;
    assert(ui.ComputeTaskbarWidthDip(descSnap, cfg) > 250.0f);
    assert(ui.ComputeWidgetHeightDip(descSnap, cfg) >= 84.0f);

    UiState st;
    UpdateInfo upd;

#ifdef __APPLE__
    CGColorSpaceRef cs = CGColorSpaceCreateDeviceRGB();
    CGContextRef ctx = CGBitmapContextCreate(nullptr, 452, 720, 8, 452 * 4, cs, kCGImageAlphaPremultipliedLast);
    assert(ctx != nullptr);
    nv::mac_os::QuartzCanvas qCanvas(ctx, 720.0f);
    for (int li = 0; li < kLangCount; ++li) {
        cfg.lang = static_cast<Lang>(li);
        st.activePage = Page::Dashboard;
        ui.RenderMain(qCanvas, 452, 720, descSnap, cfg, st, upd);
        st.activePage = Page::Settings;
        ui.RenderMain(qCanvas, 452, 720, descSnap, cfg, st, upd);
    }
    ui.RenderWidget(qCanvas, 284, ui.ComputeWidgetHeightDip(descSnap, cfg), descSnap, cfg, true);
    ui.RenderTaskbar(qCanvas, ui.ComputeTaskbarWidthDip(descSnap, cfg), 22, descSnap, cfg, false);
    CGContextRelease(ctx);
    CGColorSpaceRelease(cs);
#else
    cairo_surface_t* surf = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, 452, 720);
    cairo_t* cr = cairo_create(surf);
    nv::linux_os::CairoCanvas cCanvas(cr);
    for (int li = 0; li < kLangCount; ++li) {
        cfg.lang = static_cast<Lang>(li);
        st.activePage = Page::Dashboard;
        ui.RenderMain(cCanvas, 452, 720, descSnap, cfg, st, upd);
        st.activePage = Page::Settings;
        ui.RenderMain(cCanvas, 452, 720, descSnap, cfg, st, upd);
    }
    ui.RenderWidget(cCanvas, 284, ui.ComputeWidgetHeightDip(descSnap, cfg), descSnap, cfg, true);
    ui.RenderTaskbar(cCanvas, ui.ComputeTaskbarWidthDip(descSnap, cfg), 34, descSnap, cfg, false);
    cairo_destroy(cr);
    cairo_surface_destroy(surf);
#endif

    store.Shutdown();
    std::cout << "CROSS_TESTS_PASSED\n";
    return 0;
}
