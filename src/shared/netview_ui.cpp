#include "netview_ui.h"

namespace nv::cross {

static void DrawLimitText(Canvas2D& c, const std::string& txt, FontRole role, RectF r,
                          LimitState lim, bool rtl, TextAlign align, bool halo) {
    Color fg = Palette::White;
    if (lim == LimitState::Active && halo) {
        c.FillRoundRect({r.l + 6, r.b - 4.0f, r.r - 6, r.b}, 2.0f, Color(0x2EE58C, 0.30f));
        fg = Palette::Green;
    } else if (lim == LimitState::Reached && halo) {
        c.FillRoundRect({r.l + 6, r.b - 4.0f, r.r - 6, r.b}, 2.0f, Color(0xEF4444, 0.35f));
        fg = Palette::RedBright;
    }
    c.DrawTextStr(txt, role, r, fg, rtl, align);
}

void CrossUiRenderer::DrawToggle(Canvas2D& c, RectF r, bool on, bool hov) {
    Color bg = on ? (hov ? Color(0x40F29C) : Palette::Green) : (hov ? Palette::BgCardHover : Palette::BgHeader);
    c.FillRoundRect(r, 9.0f, bg);
    if (!on) c.StrokeRoundRect(r, 9.0f, Palette::Border, 1.0f);
    float rad = 7.0f;
    float cx = on ? (r.r - 10.0f) : (r.l + 10.0f);
    c.FillCircle(cx, (r.t + r.b) * 0.5f, rad, on ? Palette::BgHeader : Palette::TextSecondary);
}

void CrossUiRenderer::DrawCheckbox(Canvas2D& c, RectF r, bool checked, bool hov) {
    Color bg = checked ? Palette::Green : (hov ? Palette::BgCardHover : Palette::BgHeader);
    c.FillRoundRect(r, 4.0f, bg);
    c.StrokeRoundRect(r, 4.0f, checked ? Palette::Green : (hov ? Palette::Blue : Palette::Border), 1.2f);
    if (checked) {
        float w = r.width(), h = r.height();
        c.DrawLine(r.l + w * 0.22f, r.t + h * 0.52f, r.l + w * 0.44f, r.t + h * 0.74f, Palette::BgHeader, 2.0f);
        c.DrawLine(r.l + w * 0.44f, r.t + h * 0.74f, r.l + w * 0.78f, r.t + h * 0.28f, Palette::BgHeader, 2.0f);
    }
}

void CrossUiRenderer::DrawEye(Canvas2D& c, RectF r, bool hidden, bool hov) {
    float cx = (r.l + r.r) * 0.5f, cy = (r.t + r.b) * 0.5f;
    if (hov) c.FillRoundRect(r, 4.0f, Palette::BgCardHover);
    Color col = hidden ? Palette::Amber : Palette::TextSecondary;
    c.StrokeRoundRect({cx - 7.0f, cy - 4.0f, cx + 7.0f, cy + 4.0f}, 4.0f, col, 1.3f);
    c.FillCircle(cx, cy, 2.2f, col);
    if (hidden) c.DrawLine(r.l + 3.0f, r.b - 3.0f, r.r - 3.0f, r.t + 3.0f, Palette::RedBright, 1.5f);
}

void CrossUiRenderer::DrawSparkline(Canvas2D& c, RectF r, const std::vector<uint64_t>& rx,
                                    const std::vector<uint64_t>& tx, int count) {
    if (rx.empty() || count < 2) return;
    int avail = static_cast<int>(rx.size());
    int start = std::max(0, avail - count);
    int n = avail - start;
    if (n < 2) return;

    uint64_t maxV = 10240;
    for (int i = start; i < avail; ++i) {
        maxV = std::max(maxV, rx[i]);
        if (i < static_cast<int>(tx.size())) maxV = std::max(maxV, tx[i]);
    }
    float w = std::max(1.0f, r.width()), h = std::max(1.0f, r.height());
    std::vector<std::pair<float, float>> rxPts, txPts;
    rxPts.reserve(n); txPts.reserve(n);
    for (int k = 0; k < n; ++k) {
        float x = r.l + (w * k) / std::max(1, n - 1);
        float yR = r.b - std::clamp(static_cast<float>(rx[start + k]) / maxV, 0.0f, 1.0f) * (h - 2.0f);
        rxPts.emplace_back(x, yR);
        uint64_t tv = (start + k < static_cast<int>(tx.size())) ? tx[start + k] : 0;
        float yT = r.b - std::clamp(static_cast<float>(tv) / maxV, 0.0f, 1.0f) * (h - 2.0f);
        txPts.emplace_back(x, yT);
    }
    c.DrawPolyline(txPts, Color(0x38BDF8, 0.65f), 1.2f);
    c.DrawPolyline(rxPts, Palette::Green, 1.7f);
}

void CrossUiRenderer::DrawAppRow(Canvas2D& c, RectF rr, const ProcessUsage& a, uint64_t denom,
                                 const AppConfig& cfg, const Strings& S, bool rtl, const UiState& st,
                                 std::vector<HitRegion>& hits) {
    auto isHov = [&](HitAction act) { return st.hoveredAction == act && st.hoveredKey == a.exeKey; };
    Color borderCol = a.rule.blocked ? Color(0xEF4444, 0.55f) : (a.isActiveNow ? Color(0x2EE58C, 0.35f) : Palette::Border);
    c.FillRoundRect(rr, 9.0f, Palette::BgCard);
    c.StrokeRoundRect(rr, 9.0f, borderCol, 1.0f);

    RectF av = rtl ? RectF{rr.r - 40, rr.t + 10, rr.r - 10, rr.t + 40}
                   : RectF{rr.l + 10, rr.t + 10, rr.l + 40, rr.t + 40};
    c.FillRoundRect(av, 7.0f, a.rule.blocked ? Color(0xEF4444, 0.16f) : (a.isService ? Color(0xFBBF24, 0.14f) : Color(0x2EE58C, 0.14f)));
    std::string initStr = a.displayName.empty() ? "?" : a.displayName.substr(0, 1);
    if (initStr[0] >= 'a' && initStr[0] <= 'z') initStr[0] = static_cast<char>(initStr[0] - 'a' + 'A');
    c.DrawTextStr(initStr, FontRole::BodyBold, av,
                  a.rule.blocked ? Palette::RedBright : (a.isService ? Palette::Amber : Palette::Green), false, TextAlign::Center);

    float btnSz = 24.0f, gap = 4.0f;
    float bx0 = rtl ? (rr.l + 8.0f) : (rr.r - 8.0f - btnSz * 3 - gap * 2);
    RectF bBlk = {bx0, rr.t + 7, bx0 + btnSz, rr.t + 7 + btnSz};
    RectF bSpd = {bBlk.r + gap, rr.t + 7, bBlk.r + gap + btnSz, rr.t + 7 + btnSz};
    RectF bPin = {bSpd.r + gap, rr.t + 7, bSpd.r + gap + btnSz, rr.t + 7 + btnSz};
    if (!rtl) { std::swap(bBlk, bPin); bBlk.l = rr.r - 8 - btnSz*3 - gap*2; bBlk.r = bBlk.l + btnSz;
        bSpd = {bBlk.r + gap, rr.t + 7, bBlk.r + gap + btnSz, rr.t + 7 + btnSz};
        bPin = {bSpd.r + gap, rr.t + 7, bSpd.r + gap + btnSz, rr.t + 7 + btnSz}; }

    auto drawAct = [&](RectF br, const char* ic, HitAction act, bool active, Color actCol) {
        Color bg = active ? Color(actCol.r, actCol.g, actCol.b, 0.25f) : (isHov(act) ? Palette::BgCardHover : Palette::BgHeader);
        c.FillRoundRect(br, 6.0f, bg);
        c.DrawTextStr(ic, FontRole::Tiny, br, active ? actCol : Palette::TextSecondary, false, TextAlign::Center);
        hits.push_back({br, act, 0, a.exeKey});
    };
    drawAct(bBlk, a.rule.blocked ? "🔒" : "🔓", HitAction::ToggleBlockApp, a.rule.blocked, Palette::RedBright);
    drawAct(bSpd, "⚡", HitAction::OpenSpeedCapModal, (a.rule.dlLimitKbps > 0 || a.rule.ulLimitKbps > 0), Palette::Amber);
    drawAct(bPin, a.rule.pinned ? "★" : "☆", HitAction::TogglePinApp, a.rule.pinned, Palette::Green);

    float totX1 = rtl ? (bPin.r + 6) : (bBlk.l - 72);
    float totX2 = rtl ? (bPin.r + 74) : (bBlk.l - 6);
    std::string totStr = FormatBytes(a.todayRx + a.todayTx);
    c.DrawTextStr(totStr, FontRole::Tiny, {totX1, rr.t + 6, totX2, rr.t + 24}, Palette::White, false, rtl ? TextAlign::Leading : TextAlign::Trailing);

    std::string spdStr = a.rule.blocked ? S.blockedBadge
        : ((a.rxSpeed > 0 || a.txSpeed > 0) ? ("↓" + FormatSpeed(a.rxSpeed, cfg.speedInBits)) : (std::to_string(a.activeConns) + " conn"));
    Color spdCol = a.rule.blocked ? Palette::RedBright : ((a.rxSpeed > 0 || a.txSpeed > 0) ? Palette::Green : Palette::TextMuted);
    c.DrawTextStr(spdStr, FontRole::Tiny, {totX1 - 8, rr.t + 24, totX2 + 8, rr.t + 42}, spdCol, rtl, rtl ? TextAlign::Leading : TextAlign::Trailing);

    RectF nameR = rtl ? RectF{totX2 + 6, rr.t + 6, av.l - 10, rr.t + 24}
                      : RectF{av.r + 10, rr.t + 6, totX1 - 6, rr.t + 24};
    RectF subR  = {nameR.l, rr.t + 23, nameR.r, rr.t + 39};
    c.DrawTextStr(a.displayName, FontRole::BodyBold, nameR, Palette::White, rtl, TextAlign::Leading);
    c.DrawTextStr(a.subtitle, FontRole::Tiny, subR, Palette::TextMuted, false, rtl ? TextAlign::Trailing : TextAlign::Leading);

    float barL = rtl ? (rr.l + 10) : (av.r + 10), barR = rtl ? (av.l - 10) : (rr.r - 10);
    float frac = std::clamp(static_cast<float>(a.todayRx + a.todayTx) / std::max<uint64_t>(1, denom), 0.0f, 1.0f);
    if (frac > 0.0f) {
        float bw = std::max(3.0f, (barR - barL) * frac);
        c.FillRoundRect({rtl ? (barR - bw) : barL, rr.b - 6.0f, rtl ? barR : (barL + bw), rr.b - 3.0f}, 1.5f,
                        a.rule.blocked ? Palette::RedBright : (a.isService ? Palette::Amber : Palette::Green));
    }
}

void CrossUiRenderer::RenderMain(Canvas2D& c, float W, float H,
                                 const TrafficSnapshot& snap, const AppConfig& cfg,
                                 UiState& st, const UpdateInfo& upd) {
    m_mainHits.clear();
    const bool rtl = IsRtlLang(cfg.lang);
    const Strings& S = GetStrings(cfg.lang);
    const float pad = 16.0f;
    LimitState lim = ComputeLimitState(cfg, snap);

    auto isHov = [&](HitAction a, int p = 0) { return st.hoveredAction == a && st.hoveredPayload == p; };
    auto addHit = [&](RectF r, HitAction a, int p = 0, const std::string& k = "") {
        m_mainHits.push_back({r, a, p, k});
    };

    c.Clear(Palette::BgMain);
    if (cfg.monitoring || lim == LimitState::Reached) {
        c.FillGradientV({0, 48, W, 220}, lim == LimitState::Reached ? Color(0xEF4444, 0.18f) : Color(0x2EE58C, 0.13f),
                        Color(0x0D1524, 0.0f));
    }

    // 1. Header Bar (48px - NO language toggle in header)
    const float hdrH = 48.0f;
    c.FillRect({0, 0, W, hdrH}, Palette::BgHeader);
    c.DrawLine(0, hdrH, W, hdrH, Palette::Divider, 1.0f);

    RectF rHam = rtl ? RectF{W - pad - 30, 10, W - pad, 38} : RectF{pad, 10, pad + 30, 38};
    if (isHov(HitAction::ToggleDrawer) || st.drawerOpen) {
        c.FillRoundRect(rHam, 6.0f, st.drawerOpen ? Color(0x2EE58C, 0.20f) : Palette::BgCardHover);
    }
    c.DrawTextStr("☰", FontRole::Heading, rHam, st.drawerOpen ? Palette::Green : Palette::White, false, TextAlign::Center);
    if (upd.state == UpdateState::Available) c.FillCircle(rHam.r - 4.0f, rHam.t + 5.0f, 3.5f, Palette::Green);
    addHit(rHam, HitAction::ToggleDrawer);

    float brandX = rtl ? (rHam.l - 32.0f) : (rHam.r + 8.0f);
    RectF badgeR = {brandX, 12.0f, brandX + 24.0f, 36.0f};
    c.FillRoundRect(badgeR, 6.0f, Palette::BgCard);
    c.StrokeRoundRect(badgeR, 6.0f, lim == LimitState::Reached ? Palette::Red : Palette::Green, 1.5f);
    c.DrawLine(badgeR.l + 5, 25, badgeR.l + 9, 25, Palette::Green, 1.8f);
    c.DrawLine(badgeR.l + 9, 25, badgeR.l + 12, 18, Palette::Green, 1.8f);
    c.DrawLine(badgeR.l + 12, 18, badgeR.l + 15, 29, Palette::Blue, 1.8f);
    c.DrawLine(badgeR.l + 15, 29, badgeR.l + 19, 23, Palette::Blue, 1.8f);

    RectF titleR = rtl ? RectF{brandX - 110, 8, brandX - 6, 40} : RectF{brandX + 30, 8, brandX + 135, 40};
    c.DrawTextStr(kAppName, FontRole::Title, titleR, Palette::White, false, rtl ? TextAlign::Trailing : TextAlign::Leading);

    auto drawHdrBtn = [&](RectF r, const char* txt, HitAction act, Color fg, bool activeBg = false) {
        bool hov = isHov(act);
        if (hov || activeBg) {
            Color bg = (act == HitAction::CloseToTray && hov) ? Color(0xF87171, 0.25f)
                       : (activeBg ? Color(0x2EE58C, 0.18f) : Palette::BgCardHover);
            c.FillRoundRect(r, 6.0f, bg);
        }
        c.DrawTextStr(txt, FontRole::Tiny, r, fg, false, TextAlign::Center);
        addHit(r, act);
    };
    if (rtl) {
        drawHdrBtn({pad, 11, pad + 24, 37}, "✕", HitAction::CloseToTray, isHov(HitAction::CloseToTray) ? Palette::RedBright : Palette::TextSecondary);
        drawHdrBtn({pad + 28, 11, pad + 52, 37}, "—", HitAction::MinimizeWindow, Palette::TextSecondary);
        drawHdrBtn({pad + 56, 11, pad + 114, 37}, cfg.lang == Lang::FA ? "کنار ساعت" : "Taskbar", HitAction::ToggleTaskbarWidget, cfg.showTaskbarWidget ? Palette::Green : Palette::TextSecondary, cfg.showTaskbarWidget);
        drawHdrBtn({pad + 118, 11, pad + 162, 37}, cfg.lang == Lang::FA ? "ویجت" : "Widget", HitAction::ToggleWidget, cfg.showWidget ? Palette::Green : Palette::TextSecondary, cfg.showWidget);
    } else {
        drawHdrBtn({W - pad - 24, 11, W - pad, 37}, "✕", HitAction::CloseToTray, isHov(HitAction::CloseToTray) ? Palette::RedBright : Palette::TextSecondary);
        drawHdrBtn({W - pad - 52, 11, W - pad - 28, 37}, "—", HitAction::MinimizeWindow, Palette::TextSecondary);
        drawHdrBtn({W - pad - 114, 11, W - pad - 56, 37}, "Taskbar", HitAction::ToggleTaskbarWidget, cfg.showTaskbarWidget ? Palette::Green : Palette::TextSecondary, cfg.showTaskbarWidget);
        drawHdrBtn({W - pad - 162, 11, W - pad - 118, 37}, "Widget", HitAction::ToggleWidget, cfg.showWidget ? Palette::Green : Palette::TextSecondary, cfg.showWidget);
    }

    // 2. Hero Card
    const float heroTop = hdrH + 10.0f;
    const float heroH = cfg.cutoffActive ? 174.0f : 140.0f;
    RectF heroR = {pad, heroTop, W - pad, heroTop + heroH};
    c.FillRoundRect(heroR, 12.0f, Palette::BgCard);
    c.StrokeRoundRect(heroR, 12.0f, lim == LimitState::Reached ? Color(0xEF4444, 0.70f) : (lim == LimitState::Active ? Palette::BorderActive : Palette::Border), 1.0f);

    std::string statusTxt = std::string("● ") + (cfg.cutoffActive ? S.statusCutoff : (cfg.hotspotMode ? S.statusHotspot : (cfg.monitoring ? S.statusMonitoring : S.statusPaused)));
    Color statusCol = cfg.cutoffActive ? Palette::RedBright : (cfg.hotspotMode ? Palette::Amber : (cfg.monitoring ? Palette::Green : Palette::Amber));

    Color pingCol = Palette::TextMuted;
    std::string pingTxt = "Ping: Off";
    if (cfg.pingEnabled) {
        if (snap.ping.health == PingHealth::Online) { pingCol = Palette::Green; pingTxt = "● " + std::to_string(snap.ping.latencyMs) + " ms"; }
        else if (snap.ping.health == PingHealth::HighLatency) { pingCol = Palette::Amber; pingTxt = "● " + std::to_string(snap.ping.latencyMs) + " ms"; }
        else if (snap.ping.health == PingHealth::Offline) { pingCol = Palette::RedBright; pingTxt = "● Offline"; }
    }

    std::string rawIp = cfg.showPublicIp ? (snap.publicIp.empty() ? "..." : snap.publicIp) : snap.localIp;
    std::string dispIp = cfg.hideIp ? "•••.•••.•••.•••" : (rawIp.empty() ? "" : ((cfg.showPublicIp ? "WAN " : "LAN ") + rawIp));
    std::string adapterStr = snap.hasInternet
        ? (dispIp.empty() ? snap.adapterName : (snap.adapterName.empty() ? dispIp : (dispIp + " • " + snap.adapterName)))
        : ((cfg.showPublicIp && !snap.publicIp.empty()) ? dispIp : S.disconnected);

    if (rtl) {
        c.DrawTextStr(statusTxt, FontRole::Tiny, {heroR.r - 130, heroR.t + 8, heroR.r - 12, heroR.t + 25}, statusCol, true, TextAlign::Leading);
        c.DrawTextStr(pingTxt, FontRole::Tiny, {heroR.r - 198, heroR.t + 8, heroR.r - 133, heroR.t + 25}, pingCol, false, TextAlign::Center);
        RectF eyeR = {heroR.l + 10, heroR.t + 7, heroR.l + 30, heroR.t + 25};
        DrawEye(c, eyeR, cfg.hideIp, isHov(HitAction::ToggleHideIp));
        addHit(eyeR, HitAction::ToggleHideIp);
        c.DrawTextStr(adapterStr, FontRole::Tiny, {eyeR.r + 4, heroR.t + 8, heroR.r - 201, heroR.t + 25}, Palette::TextSecondary, false, TextAlign::Leading);
    } else {
        c.DrawTextStr(statusTxt, FontRole::Tiny, {heroR.l + 12, heroR.t + 8, heroR.l + 130, heroR.t + 25}, statusCol, false, TextAlign::Leading);
        c.DrawTextStr(pingTxt, FontRole::Tiny, {heroR.l + 133, heroR.t + 8, heroR.l + 198, heroR.t + 25}, pingCol, false, TextAlign::Center);
        RectF eyeR = {heroR.r - 30, heroR.t + 7, heroR.r - 10, heroR.t + 25};
        DrawEye(c, eyeR, cfg.hideIp, isHov(HitAction::ToggleHideIp));
        addHit(eyeR, HitAction::ToggleHideIp);
        c.DrawTextStr(adapterStr, FontRole::Tiny, {heroR.l + 201, heroR.t + 8, eyeR.l - 4, heroR.t + 25}, Palette::TextSecondary, false, TextAlign::Trailing);
    }

    float ringR = 23.0f, ringCx = rtl ? (heroR.l + 16 + ringR) : (heroR.r - 16 - ringR), ringCy = heroR.t + 54.0f;
    addHit({ringCx - ringR - 4, ringCy - ringR - 4, ringCx + ringR + 4, ringCy + ringR + 4}, HitAction::ToggleMonitor);
    if (cfg.monitoring) c.FillCircle(ringCx, ringCy, ringR + 4, lim == LimitState::Reached ? Color(0xEF4444, 0.20f) : Color(0x2EE58C, 0.14f));
    c.FillCircle(ringCx, ringCy, ringR, Palette::BgHeader);
    Color ringCol = lim == LimitState::Reached ? Palette::Red : (cfg.monitoring ? Palette::Green : Palette::TextMuted);
    c.StrokeCircle(ringCx, ringCy, ringR, ringCol, 2.3f);
    c.StrokeCircle(ringCx, ringCy + 1, 8.0f, ringCol, 2.0f);
    c.FillRect({ringCx - 3, ringCy - 10, ringCx + 3, ringCy - 2}, Palette::BgHeader);
    c.DrawLine(ringCx, ringCy - 10, ringCx, ringCy - 1, ringCol, 2.1f);

    std::string dlTxt = "↓ " + FormatSpeed(snap.rxSpeed, cfg.speedInBits);
    std::string ulTxt = "↑ " + FormatSpeed(snap.txSpeed, cfg.speedInBits);
    if (rtl) {
        DrawLimitText(c, dlTxt, FontRole::HeroSpeed, {ringCx + ringR + 12, heroR.t + 28, heroR.r - 14, heroR.t + 59}, lim, false, TextAlign::Trailing, true);
        DrawLimitText(c, ulTxt, FontRole::SubSpeed, {ringCx + ringR + 12, heroR.t + 59, heroR.r - 14, heroR.t + 80}, lim, false, TextAlign::Trailing, false);
    } else {
        DrawLimitText(c, dlTxt, FontRole::HeroSpeed, {heroR.l + 14, heroR.t + 28, ringCx - ringR - 12, heroR.t + 59}, lim, false, TextAlign::Leading, true);
        DrawLimitText(c, ulTxt, FontRole::SubSpeed, {heroR.l + 14, heroR.t + 59, ringCx - ringR - 12, heroR.t + 80}, lim, false, TextAlign::Leading, false);
    }

    float sparkBottom = cfg.cutoffActive ? (heroR.b - 42.0f) : (heroR.b - 10.0f);
    RectF sparkR = {heroR.l + 12, heroR.t + 84, heroR.r - 12, sparkBottom};
    c.FillRoundRect(sparkR, 6.0f, Palette::BgHeader);
    DrawSparkline(c, {sparkR.l + 4, sparkR.t + 4, sparkR.r - 4, sparkR.b - 3}, snap.rxHistory, snap.txHistory, 60);

    // 3. Summary Cards
    const float sumTop = heroR.b + 8.0f, sumH = 66.0f, gap = 8.0f, pillW = (W - 2 * pad - 2 * gap) / 3.0f;
    struct SumCard { const char* lbl; uint64_t rx, tx; ConfirmTarget rst; };
    SumCard cards[3] = {
        {S.session, snap.sessionRx, snap.sessionTx, ConfirmTarget::Session},
        {S.today, snap.todayRx, snap.todayTx, ConfirmTarget::Today},
        {S.thisMonth, snap.monthRx, snap.monthTx, ConfirmTarget::Month}
    };
    for (int i = 0; i < 3; ++i) {
        int idx = rtl ? (2 - i) : i;
        float x = pad + i * (pillW + gap);
        RectF cr = {x, sumTop, x + pillW, sumTop + sumH};
        c.FillRoundRect(cr, 9.0f, Palette::BgCard);
        c.StrokeRoundRect(cr, 9.0f, Palette::Border, 1.0f);
        RectF rstR = rtl ? RectF{cr.l + 4, cr.t + 3, cr.l + 20, cr.t + 19} : RectF{cr.r - 20, cr.t + 3, cr.r - 4, cr.t + 19};
        c.DrawTextStr("↺", FontRole::Tiny, rstR, isHov(HitAction::PromptReset, static_cast<int>(cards[idx].rst)) ? Palette::RedBright : Palette::TextMuted, false, TextAlign::Center);
        addHit(rstR, HitAction::PromptReset, static_cast<int>(cards[idx].rst));
        RectF lblR = rtl ? RectF{rstR.r + 2, cr.t + 3, cr.r - 6, cr.t + 19} : RectF{cr.l + 6, cr.t + 3, rstR.l - 2, cr.t + 19};
        c.DrawTextStr(cards[idx].lbl, FontRole::Tiny, lblR, Palette::TextSecondary, rtl, TextAlign::Center);
        DrawLimitText(c, FormatBytes(cards[idx].rx + cards[idx].tx), FontRole::BodyBold, {cr.l + 4, cr.t + 19, cr.r - 4, cr.t + 40}, lim, false, TextAlign::Center, idx == 0);
        float midX = (cr.l + cr.r) * 0.5f;
        c.DrawLine(midX, cr.t + 44, midX, cr.b - 6, Palette::Divider, 1.0f);
        c.DrawTextStr("↓ " + FormatBytes(cards[idx].rx), FontRole::Tiny, {cr.l + 2, cr.t + 41, midX - 2, cr.b - 3}, Palette::Green, false, TextAlign::Center);
        c.DrawTextStr("↑ " + FormatBytes(cards[idx].tx), FontRole::Tiny, {midX + 2, cr.t + 41, cr.r - 2, cr.b - 3}, Palette::Blue, false, TextAlign::Center);
    }

    // 4. Active Page Area
    float contentTop = sumTop + sumH + 10.0f;
    const float contentBottom = H - 10.0f;
    st.maxScroll = 0.0f;

    const char* pageTitles[7] = {S.navDashboard, S.navWatchlist, S.navLimits, S.navHistory, S.navSettings, S.navUpdates, S.navAbout};
    RectF pgHdr = {pad, contentTop, W - pad, contentTop + 22.0f};
    c.DrawTextStr(pageTitles[static_cast<int>(st.activePage)], FontRole::Heading, pgHdr, Palette::White, rtl, TextAlign::Leading);
    c.DrawTextStr(std::string(S.sinceInstall) + ": " + FormatBytes(snap.sinceInstallRx + snap.sinceInstallTx),
                  FontRole::Tiny, pgHdr, Palette::TextSecondary, rtl, TextAlign::Trailing);
    contentTop += 26.0f;

    auto addClippedHit = [&](RectF r, HitAction a, int p = 0, const std::string& k = "") {
        r.t = std::max(r.t, contentTop); r.b = std::min(r.b, contentBottom);
        if (r.b > r.t) addHit(r, a, p, k);
    };

    if (st.activePage == Page::Dashboard) {
        if (!snap.etwActive) {
            RectF banR = {pad, contentTop, W - pad, contentTop + 34.0f};
            c.FillRoundRect(banR, 8.0f, Color(0xFBBF24, 0.12f));
            c.StrokeRoundRect(banR, 8.0f, Color(0xFBBF24, 0.45f), 1.0f);
            RectF btnR = rtl ? RectF{banR.l + 6, banR.t + 5, banR.l + 84, banR.b - 5} : RectF{banR.r - 84, banR.t + 5, banR.r - 6, banR.b - 5};
            c.FillRoundRect(btnR, 6.0f, isHov(HitAction::EnableAdmin) ? Palette::Green : Palette::Amber);
            c.DrawTextStr(S.adminBannerBtn, FontRole::Tiny, btnR, Palette::BgHeader, rtl, TextAlign::Center);
            addHit(btnR, HitAction::EnableAdmin);
            RectF msgR = rtl ? RectF{btnR.r + 8, banR.t + 2, banR.r - 8, banR.b - 2} : RectF{banR.l + 8, banR.t + 2, btnR.l - 8, banR.b - 2};
            c.DrawTextStr(S.adminBannerTitle, FontRole::Tiny, msgR, Palette::Amber, rtl, TextAlign::Leading, true);
            contentTop += 40.0f;
        }

        const float chipH = 25.0f;
        struct FDef { AppFilter id; const char* lbl; float w; };
        FDef fdefs[4] = {{AppFilter::All, S.filterAll, 38}, {AppFilter::AppsAndWinUpdate, S.filterAppsWu, 74},
                         {AppFilter::AppsOnly, S.filterApps, 62}, {AppFilter::Services, S.filterServices, 56}};
        float cx = rtl ? (W - pad) : pad;
        for (int i = 0; i < 4; ++i) {
            RectF fr = rtl ? RectF{cx - fdefs[i].w, contentTop, cx, contentTop + chipH} : RectF{cx, contentTop, cx + fdefs[i].w, contentTop + chipH};
            bool sel = (st.filter == fdefs[i].id);
            c.FillRoundRect(fr, 12.0f, sel ? Color(0x2EE58C, 0.20f) : Palette::BgCard);
            c.StrokeRoundRect(fr, 12.0f, sel ? Palette::Green : Palette::Border, 1.0f);
            c.DrawTextStr(fdefs[i].lbl, FontRole::Tiny, fr, sel ? Palette::Green : Palette::TextSecondary, rtl, TextAlign::Center);
            addHit(fr, HitAction::SelectFilter, static_cast<int>(fdefs[i].id));
            cx += rtl ? -(fdefs[i].w + 4.0f) : (fdefs[i].w + 4.0f);
        }
        RectF sortChip = rtl ? RectF{cx - 84, contentTop, cx, contentTop + chipH} : RectF{cx, contentTop, cx + 84, contentTop + chipH};
        c.FillRoundRect(sortChip, 12.0f, Palette::BgCard);
        c.StrokeRoundRect(sortChip, 12.0f, Palette::Blue, 0.9f);
        c.DrawTextStr(cfg.appSortAsc ? S.sortLowHigh : S.sortHighLow, FontRole::Tiny, sortChip, Palette::Blue, rtl, TextAlign::Center);
        addHit(sortChip, HitAction::ToggleAppSortOrder);

        RectF wlChip = rtl ? RectF{pad, contentTop, pad + 46, contentTop + chipH} : RectF{W - pad - 46, contentTop, W - pad, contentTop + chipH};
        c.FillRoundRect(wlChip, 12.0f, Color(0x2EE58C, 0.14f));
        c.DrawTextStr("★ " + std::to_string(snap.watchlistCount), FontRole::Tiny, wlChip, Palette::Green, false, TextAlign::Center);
        addHit(wlChip, HitAction::NavigatePage, static_cast<int>(Page::Watchlist));

        std::vector<const ProcessUsage*> list;
        uint64_t denom = 1;
        for (const auto& a : snap.apps) {
            if (st.filter == AppFilter::AppsAndWinUpdate && a.isService && !a.isWindowsUpdate) continue;
            if (st.filter == AppFilter::AppsOnly && a.isService) continue;
            if (st.filter == AppFilter::Services && !a.isService) continue;
            denom += (a.todayRx + a.todayTx);
            list.push_back(&a);
        }
        float listTop = contentTop + chipH + 8.0f, viewH = std::max(40.0f, contentBottom - listTop), rowH = 54.0f, rowGap = 6.0f;
        float totalH = list.empty() ? 0.0f : (list.size() * (rowH + rowGap) - rowGap);
        st.maxScroll = std::max(0.0f, totalH - viewH);
        float scroll = std::clamp(st.scrollOffset, 0.0f, st.maxScroll);

        c.PushClip({pad, listTop, W - pad, contentBottom});
        if (list.empty()) {
            c.DrawTextStr(S.noAppsYet, FontRole::Body, {pad, listTop + 24, W - pad, listTop + 60}, Palette::TextSecondary, rtl, TextAlign::Center);
        } else {
            std::vector<HitRegion> rHits;
            for (size_t i = 0; i < list.size(); ++i) {
                float y = listTop + i * (rowH + rowGap) - scroll;
                if (y + rowH < listTop || y > contentBottom) continue;
                DrawAppRow(c, {pad, y, W - pad - (st.maxScroll > 0 ? 6.0f : 0.0f), y + rowH}, *list[i], denom, cfg, S, rtl, st, rHits);
            }
            for (auto& h : rHits) {
                h.rect.t = std::max(h.rect.t, listTop); h.rect.b = std::min(h.rect.b, contentBottom);
                if (h.rect.b > h.rect.t) m_mainHits.push_back(h);
            }
        }
        c.PopClip();
    } else if (st.activePage == Page::Watchlist) {
        RectF wHero = {pad, contentTop, W - pad, contentTop + 136.0f};
        c.FillRoundRect(wHero, 10.0f, Palette::BgCard);
        c.StrokeRoundRect(wHero, 10.0f, Palette::BorderActive, 1.0f);
        RectF rstWl = rtl ? RectF{wHero.l + 10, wHero.t + 8, wHero.l + 114, wHero.t + 32} : RectF{wHero.r - 114, wHero.t + 8, wHero.r - 10, wHero.t + 32};
        c.FillRoundRect(rstWl, 6.0f, Color(0xEF4444, 0.16f));
        c.DrawTextStr(S.resetWatchlist, FontRole::Tiny, rstWl, Palette::RedBright, rtl, TextAlign::Center);
        addHit(rstWl, HitAction::PromptReset, static_cast<int>(ConfirmTarget::Watchlist));
        std::string wlSpd = "↓ " + FormatSpeed(snap.watchlistRxSpeed, cfg.speedInBits) + "   |   ↑ " + FormatSpeed(snap.watchlistTxSpeed, cfg.speedInBits);
        c.DrawTextStr(wlSpd, FontRole::SubSpeed, rtl ? RectF{rstWl.r + 8, wHero.t + 8, wHero.r - 12, wHero.t + 32} : RectF{wHero.l + 12, wHero.t + 8, rstWl.l - 8, wHero.t + 32},
                      Palette::Green, false, rtl ? TextAlign::Trailing : TextAlign::Leading);
        RectF wSpark = {wHero.l + 10, wHero.t + 56, wHero.r - 10, wHero.b - 10};
        c.FillRoundRect(wSpark, 6.0f, Palette::BgHeader);
        DrawSparkline(c, {wSpark.l + 4, wSpark.t + 4, wSpark.r - 4, wSpark.b - 3}, snap.watchlistRxHistory, snap.watchlistTxHistory, 60);

        std::vector<const ProcessUsage*> wlApps;
        uint64_t denom = 1;
        for (const auto& a : snap.apps) if (a.rule.pinned) { denom += (a.todayRx + a.todayTx); wlApps.push_back(&a); }
        float listTop = wHero.b + 8.0f, viewH = std::max(40.0f, contentBottom - listTop), rowH = 54.0f, rowGap = 6.0f;
        st.maxScroll = std::max(0.0f, (wlApps.empty() ? 0.0f : (wlApps.size() * (rowH + rowGap) - rowGap)) - viewH);
        float scroll = std::clamp(st.scrollOffset, 0.0f, st.maxScroll);
        c.PushClip({pad, listTop, W - pad, contentBottom});
        if (wlApps.empty()) {
            c.DrawTextStr(S.noWatchlistYet, FontRole::Small, {pad + 12, listTop + 24, W - pad - 12, listTop + 74}, Palette::TextSecondary, rtl, TextAlign::Center, true);
        } else {
            std::vector<HitRegion> rHits;
            for (size_t i = 0; i < wlApps.size(); ++i) {
                float y = listTop + i * (rowH + rowGap) - scroll;
                if (y + rowH < listTop || y > contentBottom) continue;
                DrawAppRow(c, {pad, y, W - pad, y + rowH}, *wlApps[i], denom, cfg, S, rtl, st, rHits);
            }
            for (auto& h : rHits) {
                h.rect.t = std::max(h.rect.t, listTop); h.rect.b = std::min(h.rect.b, contentBottom);
                if (h.rect.b > h.rect.t) m_mainHits.push_back(h);
            }
        }
        c.PopClip();
    } else if (st.activePage == Page::Limits) {
        RectF hot = {pad, contentTop, W - pad, contentTop + 60.0f};
        c.FillRoundRect(hot, 10.0f, Palette::BgCard);
        c.StrokeRoundRect(hot, 10.0f, cfg.hotspotMode ? Palette::Amber : Palette::Border, 1.0f);
        RectF swH = rtl ? RectF{hot.l + 10, hot.t + 16, hot.l + 48, hot.t + 36} : RectF{hot.r - 48, hot.t + 16, hot.r - 10, hot.t + 36};
        DrawToggle(c, swH, cfg.hotspotMode, isHov(HitAction::ToggleHotspotMode));
        c.DrawTextStr(S.hotspotMode, FontRole::BodyBold, rtl ? RectF{swH.r + 8, hot.t + 6, hot.r - 12, hot.t + 26} : RectF{hot.l + 12, hot.t + 6, swH.l - 8, hot.t + 26},
                      cfg.hotspotMode ? Palette::Amber : Palette::White, rtl, TextAlign::Leading);
        c.DrawTextStr(S.hotspotDesc, FontRole::Tiny, rtl ? RectF{swH.r + 8, hot.t + 26, hot.r - 12, hot.b - 4} : RectF{hot.l + 12, hot.t + 26, swH.l - 8, hot.b - 4},
                      Palette::TextSecondary, rtl, TextAlign::Leading, true);
        addHit(hot, HitAction::ToggleHotspotMode);

        RectF qc = {pad, hot.b + 8.0f, W - pad, hot.b + 190.0f};
        c.FillRoundRect(qc, 10.0f, Palette::BgCard);
        c.StrokeRoundRect(qc, 10.0f, Palette::Border, 1.0f);
        RectF qSw = rtl ? RectF{qc.l + 10, qc.t + 8, qc.l + 48, qc.t + 28} : RectF{qc.r - 48, qc.t + 8, qc.r - 10, qc.t + 28};
        DrawToggle(c, qSw, cfg.limitEnabled, isHov(HitAction::ToggleQuotaEnabled));
        c.DrawTextStr(S.quotaEnable, FontRole::BodyBold, rtl ? RectF{qSw.r + 8, qc.t + 6, qc.r - 12, qc.t + 28} : RectF{qc.l + 12, qc.t + 6, qSw.l - 8, qc.t + 28}, Palette::White, rtl, TextAlign::Leading);
        addHit({qc.l + 8, qc.t + 6, qc.r - 8, qc.t + 30}, HitAction::ToggleQuotaEnabled);

        float qy = qc.t + 38.0f;
        const char* pLbls[4] = {S.periodDaily, S.periodWeekly, S.periodMonthly, S.periodCustom};
        float pw = ((qc.r - qc.l) - 36.0f) / 4.0f;
        for (int i = 0; i < 4; ++i) {
            float px = qc.l + 10.0f + i * (pw + 5.0f);
            RectF pr = {px, qy, px + pw, qy + 24.0f};
            bool sel = (static_cast<int>(cfg.quotaPeriod) == i);
            c.FillRoundRect(pr, 5.0f, sel ? Color(0x2EE58C, 0.22f) : Palette::BgHeader);
            c.DrawTextStr(pLbls[i], FontRole::Tiny, pr, sel ? Palette::Green : Palette::TextSecondary, rtl, TextAlign::Center);
            addHit(pr, HitAction::SetQuotaPeriod, i);
        }
        qy += 32.0f;
        RectF inp = {qc.l + 12, qy, qc.l + 140, qy + 28};
        c.FillRoundRect(inp, 6.0f, Palette::BgHeader);
        c.StrokeRoundRect(inp, 6.0f, st.focusedField == TextFieldId::QuotaCap ? Palette::Green : Palette::Border, 1.2f);
        c.DrawTextStr(st.quotaInputText + (st.focusedField == TextFieldId::QuotaCap ? "|" : ""), FontRole::Small, inp, Palette::White, false, TextAlign::Center);
        addHit(inp, HitAction::FocusField, static_cast<int>(TextFieldId::QuotaCap));

        RectF uBtn = {inp.r + 6, qy, inp.r + 54, qy + 28};
        c.FillRoundRect(uBtn, 6.0f, Palette::BgElevated);
        c.DrawTextStr(st.quotaInputGb ? "GB" : "MB", FontRole::Tiny, uBtn, Palette::Blue, false, TextAlign::Center);
        addHit(uBtn, HitAction::ToggleQuotaUnit);

        RectF apBtn = {uBtn.r + 6, qy, qc.r - 12, qy + 28};
        c.FillRoundRect(apBtn, 6.0f, Palette::Green);
        c.DrawTextStr(S.apply, FontRole::Tiny, apBtn, Palette::BgHeader, rtl, TextAlign::Center);
        addHit(apBtn, HitAction::ApplyQuotaInput);

        qy += 36.0f;
        const int preMb[4] = {1024, 5120, 10240, 25600};
        const char* preTxt[4] = {"1 GB", "5 GB", "10 GB", "25 GB"};
        for (int i = 0; i < 4; ++i) {
            float px = qc.l + 10.0f + i * (pw + 5.0f);
            RectF pr = {px, qy, px + pw, qy + 24.0f};
            c.FillRoundRect(pr, 5.0f, Palette::BgHeader);
            c.DrawTextStr(preTxt[i], FontRole::Tiny, pr, Palette::TextSecondary, false, TextAlign::Center);
            addHit(pr, HitAction::ApplyQuotaPreset, preMb[i]);
        }
    } else if (st.activePage == Page::History) {
        const char* hLbls[3] = {S.histDaily, S.histWeekly, S.histMonthly};
        float x = pad;
        for (int i = 0; i < 3; ++i) {
            RectF hr = {x, contentTop, x + 64.0f, contentTop + 26.0f};
            bool sel = (static_cast<int>(st.historyPeriod) == i);
            c.FillRoundRect(hr, 6.0f, sel ? Color(0x2EE58C, 0.22f) : Palette::BgCard);
            c.DrawTextStr(hLbls[i], FontRole::Tiny, hr, sel ? Palette::Green : Palette::TextSecondary, rtl, TextAlign::Center);
            addHit(hr, HitAction::SetHistoryPeriod, i);
            x += 68.0f;
        }
        RectF bCsv = {W - pad - 156, contentTop, W - pad - 80, contentTop + 26.0f};
        RectF bJson = {W - pad - 76, contentTop, W - pad, contentTop + 26.0f};
        c.FillRoundRect(bCsv, 6.0f, Palette::BgElevated); c.DrawTextStr("CSV", FontRole::Tiny, bCsv, Palette::Green, false, TextAlign::Center); addHit(bCsv, HitAction::ExportCsv);
        c.FillRoundRect(bJson, 6.0f, Palette::BgElevated); c.DrawTextStr("JSON", FontRole::Tiny, bJson, Palette::Blue, false, TextAlign::Center); addHit(bJson, HitAction::ExportJson);

        RectF chartR = {pad, contentTop + 34.0f, W - pad, contentTop + 118.0f};
        c.FillRoundRect(chartR, 8.0f, Palette::BgCard);
        int bars = std::min<int>(14, static_cast<int>(snap.daily.size()));
        uint64_t maxD = 1024 * 1024;
        for (int i = 0; i < bars; ++i) maxD = std::max(maxD, snap.daily[i].rxBytes + snap.daily[i].txBytes);
        if (bars > 0) {
            float slotW = (chartR.width() - 24.0f) / 14.0f, bw = std::max(6.0f, slotW * 0.55f);
            for (int i = 0; i < bars; ++i) {
                const auto& d = snap.daily[bars - 1 - i];
                float bx = chartR.l + 12.0f + i * slotW + (slotW - bw) * 0.5f;
                float th = std::max(3.0f, (static_cast<float>(d.rxBytes + d.txBytes) / maxD) * 56.0f);
                float by = chartR.b - 18.0f;
                c.FillRoundRect({bx, by - th, bx + bw, by}, 3.0f, (bars - 1 - i == 0) ? Palette::Green : Palette::Blue);
            }
        }
        float listTop = chartR.b + 8.0f, viewH = std::max(40.0f, contentBottom - listTop), rowH = 38.0f;
        st.maxScroll = std::max(0.0f, static_cast<float>(snap.apps.size()) * 43.0f - viewH);
        float scroll = std::clamp(st.scrollOffset, 0.0f, st.maxScroll);
        c.PushClip({pad, listTop, W - pad, contentBottom});
        for (size_t i = 0; i < snap.apps.size(); ++i) {
            float y = listTop + i * 43.0f - scroll;
            if (y + rowH < listTop || y > contentBottom) continue;
            const auto& a = snap.apps[i];
            uint64_t rx = a.todayRx, tx = a.todayTx;
            if (st.historyPeriod == HistoryPeriod::Weekly) { rx = a.weekRx; tx = a.weekTx; }
            else if (st.historyPeriod == HistoryPeriod::Monthly) { rx = a.monthRx; tx = a.monthTx; }
            RectF rr = {pad, y, W - pad, y + rowH};
            c.FillRoundRect(rr, 7.0f, Palette::BgCard);
            c.DrawTextStr(a.displayName, FontRole::Small, {rr.l + 10, rr.t, rr.l + 150, rr.b}, Palette::White, rtl, TextAlign::Leading);
            c.DrawTextStr("↓ " + FormatBytes(rx) + " | ↑ " + FormatBytes(tx), FontRole::Tiny, {rr.l + 152, rr.t, rr.r - 74, rr.b}, Palette::TextSecondary, false, TextAlign::Center);
            c.DrawTextStr(FormatBytes(rx + tx), FontRole::Small, {rr.r - 72, rr.t, rr.r - 10, rr.b}, Palette::Green, false, TextAlign::Trailing);
        }
        c.PopClip();
    } else if (st.activePage == Page::Settings) {
        const int targetRows = std::max<int>(1, static_cast<int>(cfg.pingTargets.size()));
        const float catHdrH = 36.0f, catGap = 8.0f;
        const float bodyHeights[5] = {160.0f, 152.0f, 108.0f + targetRows * 28.0f, 262.0f, 122.0f};
        float totalH = 0.0f;
        for (int ci = 0; ci < 5; ++ci) totalH += catHdrH + (st.setCatOpen[ci] ? bodyHeights[ci] : 0.0f) + catGap;
        float viewH = std::max(40.0f, contentBottom - contentTop);
        st.maxScroll = std::max(0.0f, totalH - viewH);
        float scroll = std::clamp(st.scrollOffset, 0.0f, st.maxScroll);

        c.PushClip({pad, contentTop, W - pad, contentBottom});
        float curY = contentTop - scroll, rightEdge = W - pad - (st.maxScroll > 0 ? 6.0f : 0.0f);
        const char* catTitles[5] = {S.catGeneral, S.catPrivacy, S.catPing, S.catTaskbarWidget, S.catDataMaint};
        const char* catIcons[5] = {"⚙", "👁", "📡", "🖥", "🗄"};
        const char* hkTxt = (cfg.resetHotkey == HotkeyMode::CtrlShiftR) ? "Ctrl+Shift+R" : (cfg.resetHotkey == HotkeyMode::CtrlAltR ? "Ctrl+Alt+R" : "Off");
        std::string catBadges[5] = {
            LangNativeName(cfg.lang),
            cfg.showPublicIp ? S.ipPublic : S.ipLocal,
            cfg.pingEnabled ? (std::to_string(cfg.pingTargets.size()) + " • " + std::to_string(cfg.pingIntervalSec) + "s") : S.pingDisabled,
            cfg.showTaskbarWidget ? (cfg.tbPingSlider ? "Slider" : S.tbPing) : S.quotaOff,
            hkTxt
        };

        for (int ci = 0; ci < 5; ++ci) {
            bool open = st.setCatOpen[ci];
            RectF card = {pad, curY, rightEdge, curY + catHdrH + (open ? bodyHeights[ci] : 0.0f)};
            if (card.b >= contentTop && card.t <= contentBottom) {
                c.FillRoundRect(card, 10.0f, Palette::BgCard);
                c.StrokeRoundRect(card, 10.0f, open ? Palette::BorderActive : Palette::Border, 1.0f);
                RectF hdr = {card.l, card.t, card.r, card.t + catHdrH};
                RectF chevR = rtl ? RectF{hdr.l + 8, hdr.t, hdr.l + 28, hdr.b} : RectF{hdr.r - 28, hdr.t, hdr.r - 8, hdr.b};
                c.DrawTextStr(open ? "▾" : "▸", FontRole::Small, chevR, Palette::Green, false, TextAlign::Center);
                RectF bdgR = rtl ? RectF{chevR.r + 4, hdr.t + 7, chevR.r + 96, hdr.b - 7} : RectF{chevR.l - 96, hdr.t + 7, chevR.l - 4, hdr.b - 7};
                c.FillRoundRect(bdgR, 6.0f, Palette::BgHeader);
                c.DrawTextStr(catBadges[ci], FontRole::Tiny, bdgR, Palette::TextSecondary, rtl, TextAlign::Center);
                RectF titR = rtl ? RectF{bdgR.r + 8, hdr.t, hdr.r - 12, hdr.b} : RectF{hdr.l + 12, hdr.t, bdgR.l - 8, hdr.b};
                c.DrawTextStr(std::string(catIcons[ci]) + "  " + catTitles[ci], FontRole::BodyBold, titR, Palette::White, rtl, TextAlign::Leading);
                addClippedHit(hdr, HitAction::ToggleSettingsCat, ci);

                if (open) {
                    c.DrawLine(card.l + 10, hdr.b, card.r - 10, hdr.b, Palette::Divider, 1.0f);
                    float sy = hdr.b + 8.0f;
                    auto subToggle = [&](const char* lbl, bool state, HitAction act) {
                        RectF rr = {card.l + 10, sy, card.r - 10, sy + 32.0f};
                        c.FillRoundRect(rr, 7.0f, Palette::BgHeader);
                        RectF sw = rtl ? RectF{rr.l + 8, rr.t + 6, rr.l + 46, rr.t + 26} : RectF{rr.r - 46, rr.t + 6, rr.r - 8, rr.t + 26};
                        DrawToggle(c, sw, state, isHov(act));
                        c.DrawTextStr(lbl, FontRole::Tiny, rtl ? RectF{sw.r + 8, rr.t, rr.r - 10, rr.b} : RectF{rr.l + 10, rr.t, sw.l - 8, rr.b}, Palette::White, rtl, TextAlign::Leading);
                        addClippedHit(rr, act);
                        sy += 36.0f;
                    };
                    auto twoPills = [&](const char* lbl, const char* oA, const char* oB, bool selB, HitAction act) {
                        RectF rr = {card.l + 10, sy, card.r - 10, sy + 32.0f};
                        c.FillRoundRect(rr, 7.0f, Palette::BgHeader);
                        float pw = 76.0f;
                        RectF p1 = rtl ? RectF{rr.l + 6, rr.t + 4, rr.l + 6 + pw, rr.b - 4} : RectF{rr.r - 12 - 2 * pw, rr.t + 4, rr.r - 12 - pw, rr.b - 4};
                        RectF p2 = rtl ? RectF{p1.r + 4, rr.t + 4, p1.r + 4 + pw, rr.b - 4} : RectF{p1.r + 4, rr.t + 4, rr.r - 6, rr.b - 4};
                        c.FillRoundRect(p1, 5.0f, !selB ? Color(0x2EE58C, 0.22f) : Palette::BgCard);
                        c.FillRoundRect(p2, 5.0f, selB ? Color(0x38BDF8, 0.22f) : Palette::BgCard);
                        c.DrawTextStr(oA, FontRole::Tiny, p1, !selB ? Palette::Green : Palette::TextSecondary, rtl, TextAlign::Center);
                        c.DrawTextStr(oB, FontRole::Tiny, p2, selB ? Palette::Blue : Palette::TextSecondary, rtl, TextAlign::Center);
                        c.DrawTextStr(lbl, FontRole::Tiny, rtl ? RectF{p2.r + 8, rr.t, rr.r - 10, rr.b} : RectF{rr.l + 10, rr.t, p1.l - 8, rr.b}, Palette::White, rtl, TextAlign::Leading);
                        addClippedHit(rr, act);
                        sy += 36.0f;
                    };

                    if (ci == 0) {
                        c.DrawTextStr(S.setLang, FontRole::Tiny, {card.l + 12, sy, card.r - 12, sy + 18}, Palette::TextSecondary, rtl, TextAlign::Leading);
                        sy += 20.0f;
                        float lw = (card.width() - 32.0f) / 3.0f;
                        const Lang lOrder[6] = {Lang::FA, Lang::EN, Lang::AR, Lang::RU, Lang::ZH, Lang::HI};
                        for (int li = 0; li < 6; ++li) {
                            int col = li % 3, row = li / 3;
                            float lx = card.l + 10.0f + col * (lw + 6.0f), ly = sy + row * 30.0f;
                            RectF lr = {lx, ly, lx + lw, ly + 25.0f};
                            bool sel = (cfg.lang == lOrder[li]);
                            c.FillRoundRect(lr, 6.0f, sel ? Color(0x2EE58C, 0.22f) : Palette::BgHeader);
                            c.StrokeRoundRect(lr, 6.0f, sel ? Palette::Green : Palette::Border, 1.0f);
                            c.DrawTextStr(LangNativeName(lOrder[li]), FontRole::Tiny, lr, sel ? Palette::Green : Palette::White, false, TextAlign::Center);
                            addClippedHit(lr, HitAction::SetLang, static_cast<int>(lOrder[li]));
                        }
                        sy += 64.0f;
                        subToggle(S.setAutostart, cfg.autoStart, HitAction::ToggleAutoStart);
                        subToggle(S.setPortable, cfg.portableMode, HitAction::TogglePortable);
                    } else if (ci == 1) {
                        twoPills(S.ipModeLbl, S.ipLocal, S.ipPublic, cfg.showPublicIp, HitAction::ToggleShowPublicIp);
                        subToggle(S.hideIp, cfg.hideIp, HitAction::ToggleHideIp);
                        subToggle(S.setUnitBits, cfg.speedInBits, HitAction::ToggleBitsUnit);
                        twoPills(S.sortOrderLbl, S.sortHighLow, S.sortLowHigh, cfg.appSortAsc, HitAction::ToggleAppSortOrder);
                    } else if (ci == 2) {
                        subToggle(S.pingEnable, cfg.pingEnabled, HitAction::TogglePingEnabled);
                        RectF pAdd = rtl ? RectF{card.l + 10, sy, card.l + 76, sy + 26} : RectF{card.r - 76, sy, card.r - 10, sy + 26};
                        c.FillRoundRect(pAdd, 6.0f, Palette::Green);
                        c.DrawTextStr(S.pingAddBtn, FontRole::Tiny, pAdd, Palette::BgHeader, rtl, TextAlign::Center);
                        addClippedHit(pAdd, HitAction::AddPingTarget);

                        RectF pInp = rtl ? RectF{pAdd.r + 6, sy, pAdd.r + 150, sy + 26} : RectF{pAdd.l - 150, sy, pAdd.l - 6, sy + 26};
                        c.FillRoundRect(pInp, 6.0f, Palette::BgHeader);
                        c.StrokeRoundRect(pInp, 6.0f, st.focusedField == TextFieldId::PingTarget ? Palette::Green : Palette::Border, 1.3f);
                        c.DrawTextStr(st.pingInputText + (st.focusedField == TextFieldId::PingTarget ? "|" : ""), FontRole::Small, pInp, Palette::White, false, TextAlign::Center);
                        addClippedHit(pInp, HitAction::FocusField, static_cast<int>(TextFieldId::PingTarget));
                        c.DrawTextStr(S.pingTargetLbl, FontRole::Tiny, rtl ? RectF{pInp.r + 6, sy, card.r - 12, sy + 26} : RectF{card.l + 12, sy, pInp.l - 6, sy + 26}, Palette::TextSecondary, rtl, TextAlign::Leading);

                        sy += 32.0f;
                        const int ivs[3] = {1, 2, 5};
                        const char* iLbls[3] = {"1s", "2s", "5s"};
                        float ix = rtl ? (card.r - 12) : (card.l + 12);
                        c.DrawTextStr(S.pingIntervalLbl, FontRole::Tiny, rtl ? RectF{ix - 82, sy, ix, sy + 24} : RectF{ix, sy, ix + 82, sy + 24}, Palette::TextSecondary, rtl, TextAlign::Leading);
                        ix += rtl ? -86.0f : 86.0f;
                        for (int ii = 0; ii < 3; ++ii) {
                            RectF ir = rtl ? RectF{ix - 36, sy, ix, sy + 24} : RectF{ix, sy, ix + 36, sy + 24};
                            bool sel = (cfg.pingIntervalSec == ivs[ii]);
                            c.FillRoundRect(ir, 5.0f, sel ? Color(0x2EE58C, 0.22f) : Palette::BgHeader);
                            c.DrawTextStr(iLbls[ii], FontRole::Tiny, ir, sel ? Palette::Green : Palette::TextSecondary, false, TextAlign::Center);
                            addClippedHit(ir, HitAction::SetPingInterval, ivs[ii]);
                            ix += rtl ? -40.0f : 40.0f;
                        }
                        sy += 30.0f;
                        for (size_t i = 0; i < cfg.pingTargets.size(); ++i) {
                            RectF tr = {card.l + 10, sy + i * 28.0f, card.r - 10, sy + i * 28.0f + 24.0f};
                            bool isPrim = (static_cast<int>(i) == cfg.primaryPingIdx);
                            c.FillRoundRect(tr, 5.0f, isPrim ? Color(0x2EE58C, 0.12f) : Palette::BgHeader);
                            RectF delR = rtl ? RectF{tr.l + 4, tr.t + 2, tr.l + 24, tr.b - 2} : RectF{tr.r - 24, tr.t + 2, tr.r - 4, tr.b - 2};
                            c.DrawTextStr("✕", FontRole::Tiny, delR, Palette::RedBright, false, TextAlign::Center);
                            addClippedHit(delR, HitAction::RemovePingTarget, static_cast<int>(i));
                            RectF starR = rtl ? RectF{tr.r - 24, tr.t + 2, tr.r - 4, tr.b - 2} : RectF{tr.l + 4, tr.t + 2, tr.l + 24, tr.b - 2};
                            c.DrawTextStr(isPrim ? "★" : "☆", FontRole::Tiny, starR, isPrim ? Palette::Green : Palette::TextMuted, false, TextAlign::Center);
                            addClippedHit(starR, HitAction::SetPrimaryPingTarget, static_cast<int>(i));
                            std::string numHost = std::to_string(i + 1) + ". " + cfg.pingTargets[i];
                            std::string msTxt = S.pingDisabled;
                            Color pCol = Palette::TextMuted;
                            if (cfg.pingEnabled && i < snap.ping.targets.size()) {
                                auto h = snap.ping.targets[i].health;
                                int ms = snap.ping.targets[i].latencyMs;
                                if (h == PingHealth::Online) { pCol = Palette::Green; msTxt = "● " + std::to_string(ms) + " ms"; }
                                else if (h == PingHealth::HighLatency) { pCol = Palette::Amber; msTxt = "● " + std::to_string(ms) + " ms"; }
                                else if (h == PingHealth::Offline) { pCol = Palette::RedBright; msTxt = "● Timeout"; }
                            }
                            if (rtl) {
                                c.DrawTextStr(numHost, FontRole::Small, {delR.r + 86, tr.t, starR.l - 6, tr.b}, Palette::White, false, TextAlign::Trailing);
                                c.DrawTextStr(msTxt, FontRole::Tiny, {delR.r + 6, tr.t, delR.r + 84, tr.b}, pCol, false, TextAlign::Leading);
                            } else {
                                c.DrawTextStr(numHost, FontRole::Small, {starR.r + 6, tr.t, delR.l - 86, tr.b}, Palette::White, false, TextAlign::Leading);
                                c.DrawTextStr(msTxt, FontRole::Tiny, {delR.l - 84, tr.t, delR.l - 6, tr.b}, pCol, false, TextAlign::Trailing);
                            }
                        }
                    } else if (ci == 3) {
                        subToggle(S.tbEnable, cfg.showTaskbarWidget, HitAction::ToggleTaskbarWidget);
                        struct TbChk { const char* lbl; bool chk; HitAction act; };
                        TbChk chks[5] = {{S.tbPing, cfg.tbShowPing, HitAction::ToggleTbShowPing}, {S.tbPingSlider, cfg.tbPingSlider, HitAction::ToggleTbPingSlider},
                                         {S.tbDl, cfg.tbShowDl, HitAction::ToggleTbShowDl}, {S.tbUl, cfg.tbShowUl, HitAction::ToggleTbShowUl},
                                         {S.tbData, cfg.tbShowData, HitAction::ToggleTbShowData}};
                        float halfW = (card.width() - 24.0f) * 0.5f;
                        for (int i = 0; i < 5; ++i) {
                            int col = i % 2, row = i / 2;
                            RectF cr = {card.l + 10.0f + (rtl ? (1 - col) : col) * (halfW + 4.0f), sy + row * 28.0f, 0, 0};
                            cr.r = cr.l + halfW; cr.b = cr.t + 24.0f;
                            RectF box = rtl ? RectF{cr.r - 20, cr.t + 3, cr.r - 2, cr.t + 21} : RectF{cr.l + 2, cr.t + 3, cr.l + 20, cr.t + 21};
                            DrawCheckbox(c, box, chks[i].chk, isHov(chks[i].act));
                            c.DrawTextStr(chks[i].lbl, FontRole::Tiny, rtl ? RectF{cr.l + 2, cr.t, box.l - 5, cr.b} : RectF{box.r + 5, cr.t, cr.r - 2, cr.b}, Palette::White, rtl, TextAlign::Leading);
                            addClippedHit(cr, chks[i].act);
                        }
                        sy += 86.0f;
                        c.DrawTextStr(S.tbSourceLbl, FontRole::Tiny, rtl ? RectF{card.r - 84, sy, card.r - 12, sy + 24} : RectF{card.l + 12, sy, card.l + 84, sy + 24}, Palette::TextSecondary, rtl, TextAlign::Leading);
                        const char* dsL[3] = {S.session, S.today, S.widgetWatch};
                        float dsw = (card.width() - 106.0f) / 3.0f;
                        for (int i = 0; i < 3; ++i) {
                            float dx = (rtl ? (card.l + 10.0f) : (card.l + 88.0f)) + i * (dsw + 5.0f);
                            RectF dr = {dx, sy, dx + dsw, sy + 24.0f};
                            bool sel = (static_cast<int>(cfg.tbDataSource) == i);
                            c.FillRoundRect(dr, 5.0f, sel ? Color(0x38BDF8, 0.22f) : Palette::BgHeader);
                            c.DrawTextStr(dsL[i], FontRole::Tiny, dr, sel ? Palette::Blue : Palette::TextSecondary, rtl, TextAlign::Center);
                            addClippedHit(dr, HitAction::SetTbDataSource, i);
                        }
                        sy += 30.0f;
                        subToggle(S.setWidget, cfg.showWidget, HitAction::ToggleWidget);
                        c.DrawTextStr(S.setWidgetMode, FontRole::Tiny, rtl ? RectF{card.r - 110, sy, card.r - 12, sy + 24} : RectF{card.l + 12, sy, card.l + 110, sy + 24}, Palette::TextSecondary, rtl, TextAlign::Leading);
                        const char* wmL[3] = {S.widgetAll, S.widgetWatch, S.widgetPings};
                        float wmw = (card.width() - 132.0f) / 3.0f;
                        for (int i = 0; i < 3; ++i) {
                            float wx = (rtl ? (card.l + 10.0f) : (card.l + 114.0f)) + i * (wmw + 5.0f);
                            RectF wr = {wx, sy, wx + wmw, sy + 24.0f};
                            bool sel = (static_cast<int>(cfg.widgetMode) == i);
                            c.FillRoundRect(wr, 5.0f, sel ? Color(0x2EE58C, 0.22f) : Palette::BgHeader);
                            c.DrawTextStr(wmL[i], FontRole::Tiny, wr, sel ? Palette::Green : Palette::TextSecondary, rtl, TextAlign::Center);
                            addClippedHit(wr, HitAction::SetWidgetMode, i);
                        }
                        sy += 30.0f;
                        subToggle(S.setTopMost, cfg.widgetTopMost, HitAction::ToggleTopMost);
                    } else if (ci == 4) {
                        auto btnRow = [&](const char* lbl, const char* bTxt, HitAction act) {
                            RectF rr = {card.l + 10, sy, card.r - 10, sy + 32.0f};
                            c.FillRoundRect(rr, 7.0f, Palette::BgHeader);
                            RectF br = rtl ? RectF{rr.l + 6, rr.t + 4, rr.l + 96, rr.b - 4} : RectF{rr.r - 96, rr.t + 4, rr.r - 6, rr.b - 4};
                            c.FillRoundRect(br, 5.0f, Palette::BgElevated);
                            c.DrawTextStr(bTxt, FontRole::Tiny, br, Palette::White, rtl, TextAlign::Center);
                            c.DrawTextStr(lbl, FontRole::Tiny, rtl ? RectF{br.r + 8, rr.t, rr.r - 10, rr.b} : RectF{rr.l + 10, rr.t, br.l - 8, rr.b}, Palette::White, rtl, TextAlign::Leading);
                            addClippedHit(rr, act);
                            sy += 36.0f;
                        };
                        btnRow(S.setHotkey, hkTxt, HitAction::CycleHotkey);
                        btnRow(S.openDataFolder, S.openFolder, HitAction::OpenDataDir);
                        RectF rstAll = {card.l + 10, sy, card.r - 10, sy + 32.0f};
                        c.FillRoundRect(rstAll, 7.0f, Color(0xEF4444, 0.16f));
                        c.DrawTextStr(S.resetAllStats, FontRole::Small, rstAll, Palette::RedBright, rtl, TextAlign::Center);
                        addClippedHit(rstAll, HitAction::PromptReset, static_cast<int>(ConfirmTarget::AllStats));
                    }
                }
            }
            curY += catHdrH + (open ? bodyHeights[ci] : 0.0f) + catGap;
        }
        c.PopClip();
    } else if (st.activePage == Page::Updates) {
        RectF uc = {pad, contentTop, W - pad, contentTop + 190.0f};
        c.FillRoundRect(uc, 10.0f, Palette::BgCard);
        c.StrokeRoundRect(uc, 10.0f, upd.state == UpdateState::Available ? Palette::Green : Palette::Border, 1.0f);
        c.DrawTextStr(S.updTitle, FontRole::BodyBold, {uc.l + 14, uc.t + 10, uc.r - 14, uc.t + 32}, Palette::White, rtl, TextAlign::Leading);
        c.DrawTextStr(std::string(S.updCurrent) + "  " + kAppVersion, FontRole::Small, {uc.l + 14, uc.t + 34, uc.r - 14, uc.t + 54}, Palette::TextSecondary, rtl, TextAlign::Leading);
        c.DrawTextStr(std::string(S.updLatest) + "  " + (upd.latestVersion.empty() ? "—" : ("V " + upd.latestVersion)), FontRole::Small, {uc.l + 14, uc.t + 54, uc.r - 14, uc.t + 74}, Palette::Blue, rtl, TextAlign::Leading);
        const char* stMsg = (upd.state == UpdateState::Checking) ? S.updChecking : (upd.state == UpdateState::Available ? S.updAvailable : (upd.state == UpdateState::Error ? S.updError : S.updUpToDate));
        c.DrawTextStr(stMsg, FontRole::Small, {uc.l + 14, uc.t + 84, uc.r - 14, uc.t + 112}, upd.state == UpdateState::Available ? Palette::Green : Palette::TextSecondary, rtl, TextAlign::Leading, true);
        RectF chkB = {uc.l + 14, uc.b - 48, uc.r - 14, uc.b - 14};
        c.FillRoundRect(chkB, 7.0f, upd.state == UpdateState::Available ? Palette::Green : Palette::BgElevated);
        c.DrawTextStr(upd.state == UpdateState::Available ? S.updInstallBtn : S.updCheckBtn, FontRole::Small, chkB,
                      upd.state == UpdateState::Available ? Palette::BgHeader : Palette::White, rtl, TextAlign::Center);
        addHit(chkB, upd.state == UpdateState::Available ? HitAction::DownloadUpdate : HitAction::CheckUpdates);
    } else if (st.activePage == Page::About) {
        RectF card1 = {pad, contentTop, W - pad, contentTop + 194.0f};
        c.FillRoundRect(card1, 10.0f, Palette::BgCard);
        c.StrokeRoundRect(card1, 10.0f, Palette::BorderActive, 1.0f);
        c.DrawTextStr(kAppName, FontRole::Title, {card1.l + 14, card1.t + 10, card1.r - 14, card1.t + 36}, Palette::White, false, rtl ? TextAlign::Trailing : TextAlign::Leading);
        c.DrawTextStr(std::string(S.aboutDev) + "  " + kDeveloperName, FontRole::BodyBold, {card1.l + 14, card1.t + 38, card1.r - 14, card1.t + 60}, Palette::Green, rtl, TextAlign::Leading);
        c.DrawTextStr(std::string(S.aboutVer) + "  " + kAppVersion, FontRole::Small, {card1.l + 14, card1.t + 60, card1.r - 14, card1.t + 80}, Palette::Blue, rtl, TextAlign::Leading);
        c.DrawTextStr(S.aboutDesc, FontRole::Tiny, {card1.l + 14, card1.t + 84, card1.r - 14, card1.b - 30}, Palette::TextSecondary, rtl, TextAlign::Leading, true);
        c.DrawTextStr(cfg.lang == Lang::FA ? kCopyrightFa : kCopyrightEn, FontRole::Tiny, {card1.l + 14, card1.b - 26, card1.r - 14, card1.b - 6}, Palette::TextMuted, rtl, TextAlign::Leading);

        float bw2 = (W - 2 * pad - 8.0f) * 0.5f, by = card1.b + 12.0f;
        RectF ghBtn = {pad, by, pad + bw2, by + 44.0f}, tgBtn = {pad + bw2 + 8.0f, by, W - pad, by + 44.0f};
        c.FillRoundRect(ghBtn, 8.0f, Palette::BgElevated); c.StrokeRoundRect(ghBtn, 8.0f, Palette::BorderActive, 1.0f);
        c.DrawTextStr(S.aboutGithub, FontRole::Small, ghBtn, Palette::White, rtl, TextAlign::Center); addHit(ghBtn, HitAction::OpenGitHub);
        c.FillRoundRect(tgBtn, 8.0f, Palette::BgElevated); c.StrokeRoundRect(tgBtn, 8.0f, Color(0x38BDF8, 0.55f), 1.0f);
        c.DrawTextStr(S.aboutTelegram, FontRole::Small, tgBtn, Palette::White, rtl, TextAlign::Center); addHit(tgBtn, HitAction::OpenTelegram);
    }

    // 5. Slide-over Hamburger Drawer
    if (st.drawerProgress > 0.01f) {
        std::vector<HitRegion> dHits;
        c.FillRect({0, hdrH, W, H}, Color(0x050912, 0.55f * st.drawerProgress));
        dHits.push_back({{0, hdrH, W, H}, HitAction::CloseDrawer, 0, ""});
        const float dw = 236.0f;
        float dx = rtl ? (W - dw * st.drawerProgress) : (-dw + dw * st.drawerProgress);
        RectF dr = {dx, hdrH, dx + dw, H};
        c.FillRect(dr, Palette::BgDrawer);
        c.DrawLine(rtl ? dr.l : dr.r, hdrH, rtl ? dr.l : dr.r, H, Palette::BorderActive, 1.0f);
        struct NItem { Page p; const char* ic; const char* lbl; };
        NItem items[7] = {{Page::Dashboard, "◉", S.navDashboard}, {Page::Watchlist, "★", S.navWatchlist},
                          {Page::Limits, "⚡", S.navLimits}, {Page::History, "◷", S.navHistory},
                          {Page::Settings, "⚙", S.navSettings}, {Page::Updates, "↻", S.navUpdates}, {Page::About, "ⓘ", S.navAbout}};
        float ny = hdrH + 12.0f;
        for (int i = 0; i < 7; ++i) {
            RectF ir = {dr.l + 10, ny, dr.r - 10, ny + 36.0f};
            bool active = (st.activePage == items[i].p);
            if (active) c.FillRoundRect(ir, 8.0f, Color(0x2EE58C, 0.18f));
            c.DrawTextStr(std::string(items[i].ic) + "   " + items[i].lbl, active ? FontRole::BodyBold : FontRole::Body,
                          {ir.l + 10, ir.t, ir.r - 10, ir.b}, active ? Palette::Green : Palette::White, rtl, TextAlign::Leading);
            dHits.push_back({ir, HitAction::NavigatePage, static_cast<int>(items[i].p), ""});
            ny += 39.0f;
        }
        dHits.push_back({rHam, HitAction::ToggleDrawer, 0, ""});
        m_mainHits = std::move(dHits);
    }

    // 6. Modals
    if (st.confirmReset != ConfirmTarget::None) {
        std::vector<HitRegion> mHits;
        c.FillRect({0, 0, W, H}, Color(0x050912, 0.72f));
        RectF mb = {36, H * 0.5f - 82, W - 36, H * 0.5f + 82};
        c.FillRoundRect(mb, 12.0f, Palette::BgCard); c.StrokeRoundRect(mb, 12.0f, Palette::Red, 1.3f);
        c.DrawTextStr(S.confirmTitle, FontRole::Heading, {mb.l + 16, mb.t + 14, mb.r - 16, mb.t + 38}, Palette::White, rtl, TextAlign::Center);
        const char* msg = S.confirmMsgSession;
        if (st.confirmReset == ConfirmTarget::Today) msg = S.confirmMsgToday;
        else if (st.confirmReset == ConfirmTarget::Month) msg = S.confirmMsgMonth;
        else if (st.confirmReset == ConfirmTarget::Watchlist) msg = S.confirmMsgWatchlist;
        else if (st.confirmReset == ConfirmTarget::AllStats) msg = S.confirmMsgAll;
        c.DrawTextStr(msg, FontRole::Small, {mb.l + 18, mb.t + 44, mb.r - 18, mb.b - 56}, Palette::TextSecondary, rtl, TextAlign::Center, true);
        float bw = (mb.width() - 42.0f) * 0.5f;
        RectF bYes = {mb.l + 16, mb.b - 46, mb.l + 16 + bw, mb.b - 14}, bNo = {mb.r - 16 - bw, mb.b - 46, mb.r - 16, mb.b - 14};
        c.FillRoundRect(bYes, 7.0f, Palette::Red); c.FillRoundRect(bNo, 7.0f, Palette::BgElevated);
        c.DrawTextStr(S.confirmYes, FontRole::Small, bYes, Palette::White, rtl, TextAlign::Center);
        c.DrawTextStr(S.confirmCancel, FontRole::Small, bNo, Palette::White, rtl, TextAlign::Center);
        mHits.push_back({bYes, HitAction::ConfirmResetYes, 0, ""}); mHits.push_back({bNo, HitAction::ConfirmResetCancel, 0, ""});
        m_mainHits = std::move(mHits);
    } else if (st.speedCapModalOpen) {
        std::vector<HitRegion> mHits;
        c.FillRect({0, 0, W, H}, Color(0x050912, 0.72f));
        RectF mb = {30, H * 0.5f - 118, W - 30, H * 0.5f + 118};
        c.FillRoundRect(mb, 12.0f, Palette::BgCard); c.StrokeRoundRect(mb, 12.0f, Palette::Amber, 1.3f);
        c.DrawTextStr(std::string(S.speedCapTitle) + ": " + st.speedCapAppName, FontRole::BodyBold, {mb.l + 14, mb.t + 12, mb.r - 14, mb.t + 36}, Palette::White, rtl, TextAlign::Center);
        float fy = mb.t + 46.0f;
        c.DrawTextStr(S.speedCapDlLbl, FontRole::Tiny, {mb.l + 14, fy, mb.r - 14, fy + 20}, Palette::TextSecondary, rtl, TextAlign::Leading);
        RectF dlB = {mb.l + 14, fy + 22, mb.r - 14, fy + 50};
        c.FillRoundRect(dlB, 6.0f, Palette::BgHeader);
        c.DrawTextStr(st.speedCapDlText + (st.focusedField == TextFieldId::AppDlLimit ? "|" : ""), FontRole::BodyBold, dlB, Palette::Green, false, TextAlign::Center);
        mHits.push_back({dlB, HitAction::FocusField, static_cast<int>(TextFieldId::AppDlLimit), ""});
        fy += 58.0f;
        c.DrawTextStr(S.speedCapUlLbl, FontRole::Tiny, {mb.l + 14, fy, mb.r - 14, fy + 20}, Palette::TextSecondary, rtl, TextAlign::Leading);
        RectF ulB = {mb.l + 14, fy + 22, mb.r - 14, fy + 50};
        c.FillRoundRect(ulB, 6.0f, Palette::BgHeader);
        c.DrawTextStr(st.speedCapUlText + (st.focusedField == TextFieldId::AppUlLimit ? "|" : ""), FontRole::BodyBold, ulB, Palette::Blue, false, TextAlign::Center);
        mHits.push_back({ulB, HitAction::FocusField, static_cast<int>(TextFieldId::AppUlLimit), ""});
        float bw3 = (mb.width() - 40.0f) / 3.0f;
        RectF bA = {mb.l + 14, mb.b - 44, mb.l + 14 + bw3, mb.b - 14}, bC = {bA.r + 6, mb.b - 44, bA.r + 6 + bw3, mb.b - 14}, bX = {bC.r + 6, mb.b - 44, mb.r - 14, mb.b - 14};
        c.FillRoundRect(bA, 6.0f, Palette::Green); c.FillRoundRect(bC, 6.0f, Color(0xEF4444, 0.25f)); c.FillRoundRect(bX, 6.0f, Palette::BgElevated);
        c.DrawTextStr(S.apply, FontRole::Tiny, bA, Palette::BgHeader, rtl, TextAlign::Center);
        c.DrawTextStr(S.clear, FontRole::Tiny, bC, Palette::RedBright, rtl, TextAlign::Center);
        c.DrawTextStr(S.confirmCancel, FontRole::Tiny, bX, Palette::White, rtl, TextAlign::Center);
        mHits.push_back({bA, HitAction::ApplySpeedCap, 0, ""}); mHits.push_back({bC, HitAction::ClearSpeedCap, 0, ""}); mHits.push_back({bX, HitAction::CancelSpeedCap, 0, ""});
        m_mainHits = std::move(mHits);
    }
}

float CrossUiRenderer::ComputeWidgetHeightDip(const TrafficSnapshot& snap, const AppConfig& cfg) const {
    if (cfg.widgetMode == WidgetMode::Pings) {
        size_t cnt = !snap.ping.targets.empty() ? snap.ping.targets.size() : cfg.pingTargets.size();
        int rows = std::min<int>(6, std::max<int>(1, static_cast<int>(cnt)));
        return std::max(84.0f, 38.0f + rows * 19.0f);
    }
    return 80.0f;
}

void CrossUiRenderer::RenderWidget(Canvas2D& c, float W, float H,
                                   const TrafficSnapshot& snap, const AppConfig& cfg, bool hovered) {
    m_widgetHits.clear();
    const bool rtl = IsRtlLang(cfg.lang);
    const Strings& S = GetStrings(cfg.lang);
    bool wl = (cfg.widgetMode == WidgetMode::Watchlist), isPings = (cfg.widgetMode == WidgetMode::Pings);
    uint64_t effRx = wl ? snap.watchlistRxSpeed : snap.rxSpeed;
    uint64_t effTx = wl ? snap.watchlistTxSpeed : snap.txSpeed;
    uint64_t effTot = wl ? (snap.watchlistTodayRx + snap.watchlistTodayTx) : (snap.todayRx + snap.todayTx);
    LimitState lim = ComputeLimitState(cfg, snap);

    c.Clear(Palette::BgMain);
    Color borderCol = (lim == LimitState::Reached) ? Palette::Red : (hovered || lim == LimitState::Active ? Palette::Green : Palette::Border);
    c.FillRoundRect({1, 1, W - 1, H - 1}, 12.0f, Palette::BgHeader);
    c.StrokeRoundRect({1, 1, W - 1, H - 1}, 12.0f, borderCol, 1.4f);

    float stripX = rtl ? (W - 6.0f) : 2.0f;
    c.FillRoundRect({stripX, 10, stripX + 4, H - 10}, 2.0f, lim == LimitState::Reached ? Palette::Red : (cfg.monitoring ? Palette::Green : Palette::Amber));

    DrawLimitText(c, "↓ " + FormatSpeed(effRx, cfg.speedInBits), FontRole::WidgetBig, {12, 7, 120, 30}, lim, false, TextAlign::Leading, true);
    DrawLimitText(c, "↑ " + FormatSpeed(effTx, cfg.speedInBits), FontRole::Small, {120, 8, W - 82, 29}, lim, false, TextAlign::Leading, false);

    RectF modeBtn = {W - 80, 8, W - 32, 27};
    c.FillRoundRect(modeBtn, 6.0f, isPings ? Color(0x38BDF8, 0.22f) : (wl ? Color(0x2EE58C, 0.22f) : Palette::BgCard));
    c.DrawTextStr(isPings ? S.widgetPings : (wl ? S.widgetWatch : S.widgetAll), FontRole::Tiny, modeBtn,
                  isPings ? Palette::Blue : (wl ? Palette::Green : Palette::TextSecondary), rtl, TextAlign::Center);
    m_widgetHits.push_back({modeBtn, HitAction::CycleWidgetMode, 0, ""});

    RectF openBtn = {W - 29, 8, W - 9, 27};
    if (hovered) c.FillRoundRect(openBtn, 5.0f, Palette::BgCardHover);
    c.DrawTextStr("⤢", FontRole::Small, openBtn, Palette::TextSecondary, false, TextAlign::Center);
    m_widgetHits.push_back({openBtn, HitAction::WidgetOpenMain, 0, ""});

    if (isPings) {
        c.DrawLine(12, 32, W - 12, 32, Palette::Divider, 1.0f);
        size_t count = !snap.ping.targets.empty() ? snap.ping.targets.size() : cfg.pingTargets.size();
        if (count == 0) {
            c.DrawTextStr(S.pingNoTargets, FontRole::Tiny, {12, 38, W - 12, H - 8}, Palette::TextMuted, rtl, TextAlign::Center);
        } else {
            float py = 36.0f;
            for (size_t i = 0; i < std::min<size_t>(6, count); ++i) {
                std::string host = (i < snap.ping.targets.size()) ? snap.ping.targets[i].host : cfg.pingTargets[i];
                PingHealth ph = (cfg.pingEnabled && i < snap.ping.targets.size()) ? snap.ping.targets[i].health : PingHealth::Disabled;
                int pms = (cfg.pingEnabled && i < snap.ping.targets.size()) ? snap.ping.targets[i].latencyMs : -1;
                Color pCol = Palette::TextMuted;
                std::string msTxt = S.pingDisabled;
                if (cfg.pingEnabled) {
                    if (ph == PingHealth::Online) { pCol = Palette::Green; msTxt = "● " + std::to_string(pms) + " ms"; }
                    else if (ph == PingHealth::HighLatency) { pCol = Palette::Amber; msTxt = "● " + std::to_string(pms) + " ms"; }
                    else if (ph == PingHealth::Offline) { pCol = Palette::RedBright; msTxt = "● Timeout"; }
                    else msTxt = "● ...";
                }
                c.DrawTextStr(std::to_string(i + 1) + ". " + host, FontRole::Tiny, {12, py, W - 82, py + 17}, Palette::White, false, TextAlign::Leading);
                c.DrawTextStr(msTxt, FontRole::Tiny, {W - 80, py, W - 12, py + 17}, pCol, false, TextAlign::Trailing);
                py += 19.0f;
            }
        }
    } else {
        const ProcessUsage* topApp = nullptr;
        uint64_t best = 0;
        for (const auto& a : snap.apps) {
            uint64_t m = (a.rxSpeed + a.txSpeed) * 1000000ULL + (a.todayRx + a.todayTx);
            if (!topApp || m > best) { best = m; topApp = &a; }
        }
        std::string info = wl ? ("★ " + FormatBytes(effTot))
                              : ((topApp && (topApp->rxSpeed > 0 || topApp->txSpeed > 0)) ? (topApp->displayName + " • " + FormatBytes(effTot))
                                                                                         : (std::string(S.today) + ": " + FormatBytes(effTot)));
        DrawLimitText(c, info, FontRole::Tiny, {12, 38, W - 78, H - 8}, lim, rtl, rtl ? TextAlign::Trailing : TextAlign::Leading, false);
        DrawSparkline(c, {W - 74, 36, W - 10, H - 8}, wl ? snap.watchlistRxHistory : snap.rxHistory, wl ? snap.watchlistTxHistory : snap.txHistory, 24);
    }
}

float CrossUiRenderer::ComputeTaskbarWidthDip(const TrafficSnapshot& snap, const AppConfig& cfg) const {
    float w = 18.0f;
    bool sliderMulti = (cfg.tbPingSlider && snap.ping.targets.size() > 1);
    if (cfg.tbShowPing) w += sliderMulti ? 76.0f : 56.0f;
    if (cfg.tbShowDl)   w += 84.0f;
    if (cfg.tbShowUl)   w += 80.0f;
    if (cfg.tbShowData) w += 74.0f;
    return std::max(72.0f, w);
}

void CrossUiRenderer::RenderTaskbar(Canvas2D& c, float W, float H,
                                    const TrafficSnapshot& snap, const AppConfig& cfg, bool hovered) {
    LimitState lim = ComputeLimitState(cfg, snap);
    bool sliderMulti = (cfg.tbPingSlider && snap.ping.targets.size() > 1);
    PingHealth ah = snap.ping.health;
    int ams = snap.ping.latencyMs;
    size_t sidx = 0;
    if (sliderMulti) {
        sidx = snap.pingSliderStep % snap.ping.targets.size();
        ah = snap.ping.targets[sidx].health;
        ams = snap.ping.targets[sidx].latencyMs;
    }

    c.Clear(Color(0x161B22));
    c.FillRoundRect({1, 1, W - 1, H - 1}, 7.0f, hovered ? Color(0x222A36) : Color(0x181E27));
    c.StrokeRoundRect({1, 1, W - 1, H - 1}, 7.0f, lim == LimitState::Reached ? Palette::Red : (lim == LimitState::Active ? Color(0x2EE58C, 0.70f) : Color(0xFFFFFF, 0.14f)), 1.0f);

    Color dotCol = cfg.monitoring ? Palette::Green : Palette::Amber;
    if (cfg.pingEnabled) {
        if (ah == PingHealth::Online) dotCol = Palette::Green;
        else if (ah == PingHealth::HighLatency) dotCol = Palette::Amber;
        else if (ah == PingHealth::Offline) dotCol = Palette::Red;
    }
    c.FillCircle(10.0f, H * 0.5f, 3.3f, dotCol);

    float x = 18.0f;
    bool first = true;
    auto sep = [&]() {
        if (!first) c.DrawLine(x - 3.0f, 8.0f, x - 3.0f, H - 8.0f, Palette::Divider, 1.0f);
        first = false;
    };

    if (cfg.tbShowPing) {
        sep();
        float slotW = sliderMulti ? 70.0f : 50.0f;
        std::string pVal = sliderMulti
            ? (std::to_string(sidx + 1) + ": " + ((cfg.pingEnabled && ams >= 0) ? (std::to_string(ams) + "ms") : "--"))
            : ((cfg.pingEnabled && ams >= 0) ? (std::to_string(ams) + " ms") : "-- ms");
        Color pCol = (ah == PingHealth::Online) ? Palette::Green : (ah == PingHealth::HighLatency ? Palette::Amber : (ah == PingHealth::Offline ? Palette::RedBright : Palette::TextSecondary));
        c.DrawTextStr(pVal, FontRole::Small, {x, 2, x + slotW, H - 2}, pCol, false, TextAlign::Center);
        x += slotW + 6.0f;
    }
    if (cfg.tbShowDl) { sep(); c.DrawTextStr("↓ " + FormatSpeed(snap.rxSpeed, cfg.speedInBits), FontRole::Small, {x, 2, x + 78, H - 2}, Palette::White, false, TextAlign::Center); x += 84.0f; }
    if (cfg.tbShowUl) { sep(); c.DrawTextStr("↑ " + FormatSpeed(snap.txSpeed, cfg.speedInBits), FontRole::Small, {x, 2, x + 74, H - 2}, Palette::White, false, TextAlign::Center); x += 80.0f; }
    if (cfg.tbShowData) {
        sep();
        uint64_t bytes = (cfg.tbDataSource == TaskbarDataSource::Today) ? (snap.todayRx + snap.todayTx)
                       : ((cfg.tbDataSource == TaskbarDataSource::Watchlist) ? (snap.watchlistSessionRx + snap.watchlistSessionTx) : (snap.sessionRx + snap.sessionTx));
        c.DrawTextStr(FormatBytes(bytes), FontRole::Small, {x, 2, x + 68, H - 2}, Palette::White, false, TextAlign::Center);
    }
}

static bool HitSearch(const std::vector<HitRegion>& hits, float x, float y, HitRegion& out) {
    for (auto it = hits.rbegin(); it != hits.rend(); ++it) {
        if (it->rect.contains(x, y)) { out = *it; return true; }
    }
    return false;
}

bool CrossUiRenderer::HitTestMain(float x, float y, HitRegion& out) const { return HitSearch(m_mainHits, x, y, out); }
bool CrossUiRenderer::HitTestWidget(float x, float y, HitRegion& out) const { return HitSearch(m_widgetHits, x, y, out); }

} // namespace nv::cross
