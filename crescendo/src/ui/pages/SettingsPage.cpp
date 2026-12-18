#include "ui/pages/SettingsPage.h"
#include "ui/Scale.h"
#include "ui/Theme.h"
#include "core/AppStrings.h"
#include "core/Paths.h"
#include "core/Settings.h"
#include "platform/VolumeController.h"
#include <QVariant>

namespace cr {

namespace {
// Shorthand for UTF-8 literals: the descriptions are Chinese text.
inline QString kTr(const char *s) { return QString::fromUtf8(s); }
}

// ---- SettingsPage ----

SettingsPage::SettingsPage(QWidget *parent)
    : Page(parent), list_(new TouchList(this)) {
    connect(list_, SIGNAL(itemActivated(int)), this, SLOT(onItemActivated(int)));
    populate();
}

QString SettingsPage::breadcrumb() const {
    return trStr(Strings::NavHome) + QString::fromUtf8(" > ") + trStr(Strings::NavSettings);
}

void SettingsPage::onShown() {
    populate();
    relayout();
}

void SettingsPage::populate() {
    QVector<TouchListItem> rows;
    static const Strings::Id kTitles[6] = {
        Strings::SetAppearance,
        Strings::SetPlayback,
        Strings::SetSound,
        Strings::SetLibrary,
        Strings::SetScreen,
        Strings::SetAbout
    };
    for (int i = 0; i < 6; ++i) {
        TouchListItem it;
        it.title = trStr(kTitles[i]);
        it.userData = i;
        rows.append(it);
    }
    list_->setItems(rows);
}

void SettingsPage::onItemActivated(int idx) {
    if (idx >= 0 && idx < 6) emit groupSelected(idx);
}

void SettingsPage::relayout() {
    clearLintItems();
    list_->setGeometry(0, 0, width(), height());
    QVector<HitTarget> h;
    QVector<TextItem> t;
    list_->collectLintItems(h, t, QLatin1String("Settings"));
    for (int i = 0; i < h.size(); ++i) addHitTarget(h[i].name, h[i].rect, h[i].allowEdge);
    for (int i = 0; i < t.size(); ++i) addTextItem(t[i].name, t[i].text, t[i].rect, t[i].fontPx, t[i].singleLine);
}

// ---- SettingsSubPage ----

SettingsSubPage::SettingsSubPage(SettingsPage::GroupId group, QWidget *parent)
    : Page(parent), group_(group), scroll_(new ScrollBox(this)) {
    buildGroup();
}

QString SettingsSubPage::pageId() const {
    return QString::fromLatin1("settings_%1").arg((int)group_);
}

QString SettingsSubPage::breadcrumb() const {
    static const Strings::Id kTitles[6] = {
        Strings::SetAppearance,
        Strings::SetPlayback,
        Strings::SetSound,
        Strings::SetLibrary,
        Strings::SetScreen,
        Strings::SetAbout
    };
    return trStr(Strings::NavSettings) + QString::fromUtf8(" > ") + trStr(kTitles[(int)group_]);
}

void SettingsSubPage::onShown() {
    relayout();
}

void SettingsSubPage::buildGroup() {
    QWidget *c = scroll_->contentWidget();
    Settings &st = Settings::instance();

    if (group_ == SettingsPage::GroupAppearance) {
        Chips *theme = new Chips(c);
        theme->setTitle(kTr("主题风格"), kTr("切换整体界面视觉：Metro 扁平 / Walkman 圆角"));
        theme->setOptions(QStringList() << trStr(Strings::ThemeMetro) << trStr(Strings::ThemeWalkman));
        theme->setSelectedIndex((int)st.theme);
        theme->setProperty("key", QString::fromLatin1("theme"));
        connect(theme, SIGNAL(selectedChanged(int)), this, SLOT(onChipsChanged(int)));
        items_ << theme; itemNames_ << QLatin1String("Set.Theme");

        Chips *scheme = new Chips(c);
        scheme->setTitle(kTr("配色"), kTr("深色适合夜间与 OLED 省电，浅色适合强光户外"));
        scheme->setOptions(QStringList() << trStr(Strings::DarkScheme) << trStr(Strings::LightScheme));
        scheme->setSelectedIndex(st.darkMode ? 0 : 1);
        scheme->setProperty("key", QString::fromLatin1("scheme"));
        connect(scheme, SIGNAL(selectedChanged(int)), this, SLOT(onChipsChanged(int)));
        items_ << scheme; itemNames_ << QLatin1String("Set.Scheme");

        Chips *fontSz = new Chips(c);
        fontSz->setTitle(kTr("字体大小"), kTr("影响列表、设置等正文文字大小"));
        fontSz->setOptions(QStringList() << trStr(Strings::FontStandard) << trStr(Strings::FontLarge));
        fontSz->setSelectedIndex((int)st.fontScale);
        fontSz->setProperty("key", QString::fromLatin1("font"));
        connect(fontSz, SIGNAL(selectedChanged(int)), this, SLOT(onChipsChanged(int)));
        items_ << fontSz; itemNames_ << QLatin1String("Set.Font");

        Chips *lang = new Chips(c);
        lang->setTitle(kTr("界面语言"), kTr("切换中英文界面，立即生效"));
        lang->setOptions(QStringList() << QString::fromUtf8("中文") << QLatin1String("English"));
        lang->setSelectedIndex((int)st.language);
        lang->setProperty("key", QString::fromLatin1("lang"));
        connect(lang, SIGNAL(selectedChanged(int)), this, SLOT(onChipsChanged(int)));
        items_ << lang; itemNames_ << QLatin1String("Set.Lang");

        Switch *idle = new Switch(c);
        idle->setText(trStr(Strings::SetIdleAnim), kTr("待机页面的动态背景动画，关闭可减少重绘与耗电"));
        idle->setChecked(st.idleAnimation);
        idle->setProperty("key", QString::fromLatin1("idle"));
        connect(idle, SIGNAL(toggled(bool)), this, SLOT(onSwitchToggled(bool)));
        items_ << idle; itemNames_ << QLatin1String("Set.Idle");

        Switch *perf = new Switch(c);
        perf->setText(trStr(Strings::SetPerfMode), kTr("性能模式：关闭阴影/抗锯齿等视觉特效以换取流畅度"));
        perf->setChecked(st.performanceMode);
        perf->setProperty("key", QString::fromLatin1("perf"));
        connect(perf, SIGNAL(toggled(bool)), this, SLOT(onSwitchToggled(bool)));
        items_ << perf; itemNames_ << QLatin1String("Set.Perf");

        Switch *fps = new Switch(c);
        fps->setText(trStr(Strings::SetShowFps), kTr("在屏幕角落显示实时帧率，用于排查卡顿"));
        fps->setChecked(st.showFps);
        fps->setProperty("key", QString::fromLatin1("fps"));
        connect(fps, SIGNAL(toggled(bool)), this, SLOT(onSwitchToggled(bool)));
        items_ << fps; itemNames_ << QLatin1String("Set.Fps");
    } else if (group_ == SettingsPage::GroupPlayback) {
        Switch *gap = new Switch(c);
        gap->setText(trStr(Strings::SetGapless), kTr("无缝播放： tracks 之间不留空白间隙"));
        gap->setChecked(st.gapless);
        gap->setProperty("key", QString::fromLatin1("gapless"));
        connect(gap, SIGNAL(toggled(bool)), this, SLOT(onSwitchToggled(bool)));
        items_ << gap; itemNames_ << QLatin1String("Set.Gapless");

        Chips *rg = new Chips(c);
        rg->setTitle(trStr(Strings::SetReplayGain), kTr("按专辑/曲目标签统一响度，避免忽大忽小"));
        rg->setOptions(QStringList() << trStr(Strings::RgOff) << trStr(Strings::RgTrack) << trStr(Strings::RgAlbum));
        rg->setSelectedIndex((int)st.replayGain);
        rg->setProperty("key", QString::fromLatin1("rg"));
        connect(rg, SIGNAL(selectedChanged(int)), this, SLOT(onChipsChanged(int)));
        items_ << rg; itemNames_ << QLatin1String("Set.RG");

        Chips *cf = new Chips(c);
        cf->setTitle(trStr(Strings::SetCrossfade), kTr("切歌时的淡入淡出交叉时长，0 秒为直接切换"));
        cf->setOptions(QStringList() << QLatin1String("0s") << QLatin1String("2s") << QLatin1String("4s") << QLatin1String("6s"));
        cf->setSelectedIndex(st.crossfadeSec / 2);
        cf->setProperty("key", QString::fromLatin1("crossfade"));
        connect(cf, SIGNAL(selectedChanged(int)), this, SLOT(onChipsChanged(int)));
        items_ << cf; itemNames_ << QLatin1String("Set.Crossfade");

        Switch *res = new Switch(c);
        res->setText(trStr(Strings::SetResume), kTr("启动时自动恢复上次退出前的曲目与进度"));
        res->setChecked(st.resumeOnStart);
        res->setProperty("key", QString::fromLatin1("resume"));
        connect(res, SIGNAL(toggled(bool)), this, SLOT(onSwitchToggled(bool)));
        items_ << res; itemNames_ << QLatin1String("Set.Resume");

        Switch *hw = new Switch(c);
        hw->setText(trStr(Strings::SetHwMp3), kTr("使用手机硬件解码 MP3，省电但会禁用软件 EQ/音效"));
        hw->setChecked(st.hwMp3Decode);
        hw->setProperty("key", QString::fromLatin1("hwmp3"));
        connect(hw, SIGNAL(toggled(bool)), this, SLOT(onSwitchToggled(bool)));
        items_ << hw; itemNames_ << QLatin1String("Set.HwMp3");

        Chips *slp = new Chips(c);
        slp->setTitle(kTr("睡眠定时"), kTr("到时自动停止播放；「播完当前曲」表示当前曲目结束后停止"));
        slp->setOptions(QStringList() << trStr(Strings::SleepOff) << QLatin1String("15m") << QLatin1String("30m")
                                      << QLatin1String("45m") << QLatin1String("60m") << QLatin1String("90m") << trStr(Strings::SleepAfterTrack));
        slp->setSelectedIndex(0);
        slp->setProperty("key", QString::fromLatin1("sleep"));
        connect(slp, SIGNAL(selectedChanged(int)), this, SLOT(onChipsChanged(int)));
        items_ << slp; itemNames_ << QLatin1String("Set.Sleep");
    } else if (group_ == SettingsPage::GroupSound) {
        Chips *vib = new Chips(c);
        vib->setTitle(trStr(Strings::SetVibra), kTr("触摸操作时的震动反馈强度（低 5ms / 中 10ms / 高 15ms）"));
        vib->setOptions(QStringList() << trStr(Strings::VibraOff) << trStr(Strings::VibraLow)
                                      << trStr(Strings::VibraMid) << trStr(Strings::VibraHigh));
        vib->setSelectedIndex((int)st.vibraLevel);
        vib->setProperty("key", QString::fromLatin1("vibra"));
        connect(vib, SIGNAL(selectedChanged(int)), this, SLOT(onChipsChanged(int)));
        items_ << vib; itemNames_ << QLatin1String("Set.Vibra");

        Chips *vs = new Chips(c);
        vs->setTitle(trStr(Strings::SetVolStep), kTr("每按一次音量键增减的幅度"));
        vs->setOptions(QStringList() << QLatin1String("5%") << QLatin1String("10%"));
        vs->setSelectedIndex(st.volumeStep >= 10 ? 1 : 0);
        vs->setProperty("key", QString::fromLatin1("volstep"));
        connect(vs, SIGNAL(selectedChanged(int)), this, SLOT(onChipsChanged(int)));
        items_ << vs; itemNames_ << QLatin1String("Set.VolStep");

        Switch *hd = new Switch(c);
        hd->setText(trStr(Strings::SetHeadsetMap), kTr("耳机线控双击：开启后切换下一首，关闭为上一首"));
        hd->setChecked(st.headsetDoubleClickNext);
        hd->setProperty("key", QString::fromLatin1("headset"));
        connect(hd, SIGNAL(toggled(bool)), this, SLOT(onSwitchToggled(bool)));
        items_ << hd; itemNames_ << QLatin1String("Set.Headset");

        // Spec section 7: recommended EQ by mood channel. Off = keep the manual EQ.
        Switch *autoEq = new Switch(c);
        autoEq->setText(QString::fromUtf8("情绪 EQ 自动应用"), kTr("根据每首歌的情绪分析结果自动切换 EQ 曲线；与音效页「智能」页签联动"));
        autoEq->setChecked(st.analysisAutoEq);
        autoEq->setProperty("key", QString::fromLatin1("autoeq"));
        connect(autoEq, SIGNAL(toggled(bool)), this, SLOT(onSwitchToggled(bool)));
        items_ << autoEq; itemNames_ << QLatin1String("Set.AutoEq");
    } else if (group_ == SettingsPage::GroupLibrary) {
        ActionButton *dirs = new ActionButton(c);
        dirs->setText(trStr(Strings::SetScanDirs));
        dirs->setSubtitle(kTr("扫描哪些文件夹：默认只扫描 E:/Music 与 E:/Sounds 等常见目录"));
        dirs->setProperty("key", QString::fromLatin1("scandirs"));
        connect(dirs, SIGNAL(clicked()), this, SLOT(onActionClicked()));
        items_ << dirs; itemNames_ << QLatin1String("Set.Dirs");

        Chips *enc = new Chips(c);
        enc->setTitle(trStr(Strings::SetTagEncoding), kTr("歌曲标题/歌手等标签的文本编码，Auto 自动识别；乱码时尝试 GBK"));
        enc->setOptions(QStringList() << QLatin1String("Auto") << QLatin1String("GBK") << QLatin1String("Latin1"));
        enc->setSelectedIndex((int)st.tagEncoding);
        enc->setProperty("key", QString::fromLatin1("encoding"));
        connect(enc, SIGNAL(selectedChanged(int)), this, SLOT(onChipsChanged(int)));
        items_ << enc; itemNames_ << QLatin1String("Set.Enc");

        Switch *whole = new Switch(c);
        whole->setText(QString::fromUtf8("整卡扫描（E:/ 全部目录）"), kTr("扫描整张存储卡，曲目多时耗时较长；关闭则只扫常见音乐目录"));
        whole->setChecked(st.scanWholeCard);
        whole->setProperty("key", QString::fromLatin1("wholecard"));
        connect(whole, SIGNAL(toggled(bool)), this, SLOT(onSwitchToggled(bool)));
        items_ << whole; itemNames_ << QLatin1String("Set.WholeCard");

        ActionButton *rescan = new ActionButton(c);
        rescan->setText(trStr(Strings::SetRescanNow), true);
        rescan->setSubtitle(kTr("立即重新扫描音乐目录，已入库曲目不会丢失"));
        rescan->setProperty("key", QString::fromLatin1("rescan"));
        connect(rescan, SIGNAL(clicked()), this, SLOT(onActionClicked()));
        items_ << rescan; itemNames_ << QLatin1String("Set.Rescan");

        ActionButton *clr = new ActionButton(c);
        clr->setText(trStr(Strings::SetClearCache), false);
        clr->setSubtitle(kTr("清除已缓存的专辑封面缩略图，释放存储卡空间"));
        clr->setProperty("key", QString::fromLatin1("clearcache"));
        connect(clr, SIGNAL(clicked()), this, SLOT(onActionClicked()));
        items_ << clr; itemNames_ << QLatin1String("Set.ClearCache");

        // Spec section 13: analysis related entries are reachable in one step
        // from the settings group, and remain visible even with no data.
        ActionButton *mood = new ActionButton(c);
        mood->setText(QString::fromUtf8("情绪地图"), true);
        mood->setSubtitle(kTr("在情绪-节奏坐标平面上浏览并播放相似情绪的曲目"));
        mood->setProperty("key", QString::fromLatin1("moodmap"));
        connect(mood, SIGNAL(clicked()), this, SLOT(onActionClicked()));
        items_ << mood; itemNames_ << QLatin1String("Set.MoodMap");

        ActionButton *gen = new ActionButton(c);
        gen->setText(QString::fromUtf8("生成分析数据"));
        gen->setSubtitle(kTr("分析曲库中每首歌的情绪与节奏，供情绪地图与智能 EQ 使用"));
        gen->setProperty("key", QString::fromLatin1("analyze"));
        connect(gen, SIGNAL(clicked()), this, SLOT(onActionClicked()));
        items_ << gen; itemNames_ << QLatin1String("Set.Analyze");

        ActionButton *clrA = new ActionButton(c);
        clrA->setText(QString::fromUtf8("清空情绪分析数据"), false, true);
        clrA->setSubtitle(kTr("删除全部情绪分析结果，情绪地图与智能 EQ 将失效"));
        clrA->setProperty("key", QString::fromLatin1("clearanalysis"));
        connect(clrA, SIGNAL(clicked()), this, SLOT(onActionClicked()));
        items_ << clrA; itemNames_ << QLatin1String("Set.ClearAnalysis");

        Switch *ask = new Switch(c);
        ask->setText(QString::fromUtf8("分析前询问"), kTr("每次开始情绪分析前弹窗确认，避免误触"));
        ask->setChecked(st.analysisAsk);
        ask->setProperty("key", QString::fromLatin1("analysisask"));
        connect(ask, SIGNAL(toggled(bool)), this, SLOT(onSwitchToggled(bool)));
        items_ << ask; itemNames_ << QLatin1String("Set.AnalyzeAsk");
    } else if (group_ == SettingsPage::GroupScreen) {
        Chips *ori = new Chips(c);
        ori->setTitle(trStr(Strings::SetOrientation), kTr("屏幕方向：自动随重力感应旋转，或锁定为竖屏/横屏"));
        ori->setOptions(QStringList() << trStr(Strings::OrientAuto) << trStr(Strings::OrientPortrait) << trStr(Strings::OrientLandscape));
        ori->setSelectedIndex((int)st.orientMode);
        ori->setProperty("key", QString::fromLatin1("orient"));
        connect(ori, SIGNAL(selectedChanged(int)), this, SLOT(onChipsChanged(int)));
        items_ << ori; itemNames_ << QLatin1String("Set.Orient");
    } else if (group_ == SettingsPage::GroupAbout) {
        ActionButton *ver = new ActionButton(c);
        ver->setText(trStr(Strings::SetVersion));
        ver->setSubtitle(QLatin1String("Crescendo v2.1 (Symbian^1 Qt 4.7)"));
        items_ << ver; itemNames_ << QLatin1String("Set.Ver");

        ActionButton *lic = new ActionButton(c);
        lic->setText(trStr(Strings::SetLicenses));
        lic->setSubtitle(kTr("查看第三方开源组件的许可协议"));
        lic->setProperty("key", QString::fromLatin1("licenses"));
        connect(lic, SIGNAL(clicked()), this, SLOT(onActionClicked()));
        items_ << lic; itemNames_ << QLatin1String("Set.Licenses");

        ActionButton *exp = new ActionButton(c);
        exp->setText(trStr(Strings::SetExportLogs));
        exp->setSubtitle(kTr("导出运行日志到 %1 以便排查问题").arg(Paths::logsDir()));
        exp->setProperty("key", QString::fromLatin1("exportlogs"));
        connect(exp, SIGNAL(clicked()), this, SLOT(onActionClicked()));
        items_ << exp; itemNames_ << QLatin1String("Set.Logs");

        ActionButton *bench = new ActionButton(c);
        bench->setText(trStr(Strings::SetPerfBench), true);
        bench->setSubtitle(kTr("运行 DSP 性能基准测试，并把结果写入日志"));
        bench->setProperty("key", QString::fromLatin1("bench"));
        connect(bench, SIGNAL(clicked()), this, SLOT(onActionClicked()));
        items_ << bench; itemNames_ << QLatin1String("Set.Bench");
    }
}

void SettingsSubPage::relayout() {
    clearLintItems();
    scroll_->setGeometry(0, 0, width(), height());
    scroll_->clearLintTargets();

    int margin = Scale::edgeMarginPx();
    int gap = Scale::minGapPx();
    int w = qMax(40, width() - 2 * margin);
    int y = gap;

    for (int i = 0; i < items_.size(); ++i) {
        QWidget *item = items_[i];
        int h = Scale::minTouchPx();
        if (Switch *sw = qobject_cast<Switch*>(item)) h = sw->preferredHeight();
        else if (Chips *ch = qobject_cast<Chips*>(item)) h = ch->preferredHeightForWidth(w);
        else if (ActionButton *ab = qobject_cast<ActionButton*>(item)) h = ab->preferredHeight();
        item->setGeometry(margin, y, w, h);
        scroll_->registerLintTarget(item, itemNames_[i]);
        y += h + gap;
    }
    scroll_->setContentHeight(y + gap);

    QVector<HitTarget> h;
    QVector<TextItem> t;
    scroll_->collectLintItems(h, t);
    for (int i = 0; i < h.size(); ++i) addHitTarget(h[i].name, h[i].rect, h[i].allowEdge);
    for (int i = 0; i < t.size(); ++i) addTextItem(t[i].name, t[i].text, t[i].rect, t[i].fontPx, t[i].singleLine);
}

void SettingsSubPage::onChipsChanged(int idx) {
    QObject *s = sender();
    if (!s) return;
    QString key = s->property("key").toString();
    Settings &st = Settings::instance();

    if (key == QLatin1String("theme")) { st.theme = (Settings::ThemeStyle)idx; st.saveSoon(); emit themeOrLayoutChanged(); }
    else if (key == QLatin1String("scheme")) { st.darkMode = (idx == 0); st.saveSoon(); emit themeOrLayoutChanged(); }
    else if (key == QLatin1String("font")) { st.fontScale = (Settings::FontScale)idx; st.saveSoon(); emit themeOrLayoutChanged(); }
    else if (key == QLatin1String("lang")) { st.language = (Settings::Language)idx; st.saveSoon(); emit themeOrLayoutChanged(); }
    else if (key == QLatin1String("rg")) { st.replayGain = (Settings::ReplayGainMode)idx; st.saveSoon(); }
    else if (key == QLatin1String("crossfade")) { st.crossfadeSec = idx * 2; st.saveSoon(); }
    else if (key == QLatin1String("sleep")) {
        static const int kMins[7] = { 0, 15, 30, 45, 60, 90, -1 };
        emit sleepTimerChanged(kMins[qBound(0, idx, 6)]);
    }
    else if (key == QLatin1String("vibra")) { st.vibraLevel = (Settings::VibraLevel)idx; st.saveSoon(); }
    else if (key == QLatin1String("volstep")) {
        int step = (idx == 1) ? 10 : 5;
        VolumeController::instance().setStepSize(step);
    }
    else if (key == QLatin1String("encoding")) { st.tagEncoding = (Settings::TagEncoding)idx; st.saveSoon(); }
    else if (key == QLatin1String("orient")) { st.orientMode = (Settings::OrientMode)idx; st.saveSoon(); emit orientationChanged(); }
}

void SettingsSubPage::onSwitchToggled(bool on) {
    QObject *s = sender();
    if (!s) return;
    QString key = s->property("key").toString();
    Settings &st = Settings::instance();

    if (key == QLatin1String("idle")) st.idleAnimation = on;
    else if (key == QLatin1String("perf")) st.performanceMode = on;
    else if (key == QLatin1String("fps")) { st.showFps = on; emit themeOrLayoutChanged(); }
    else if (key == QLatin1String("gapless")) st.gapless = on;
    else if (key == QLatin1String("resume")) st.resumeOnStart = on;
    else if (key == QLatin1String("hwmp3")) st.hwMp3Decode = on;
    else if (key == QLatin1String("headset")) st.headsetDoubleClickNext = on;
    else if (key == QLatin1String("wholecard")) st.scanWholeCard = on;
    else if (key == QLatin1String("analysisask")) st.analysisAsk = on;
    else if (key == QLatin1String("autoeq")) { st.setAutoEqEnabled(on); emit dspChangedRequested(); }
    st.saveSoon();
}

void SettingsSubPage::onActionClicked() {
    QObject *s = sender();
    if (!s) return;
    QString key = s->property("key").toString();
    if (key == QLatin1String("rescan")) emit rescanRequested();
    else if (key == QLatin1String("moodmap")) emit moodMapRequested();
    else if (key == QLatin1String("analyze")) emit analyzeRequested();
    else if (key == QLatin1String("scandirs")) emit scanDirsRequested();
    else if (key == QLatin1String("clearanalysis")) emit clearAnalysisRequested();
    else if (key == QLatin1String("clearcache")) emit clearCoverCacheRequested();
    else if (key == QLatin1String("licenses")) emit showLicensesRequested();
    else if (key == QLatin1String("exportlogs")) emit exportLogsRequested();
    else if (key == QLatin1String("bench")) emit runBenchmarkRequested();
}

} // namespace cr
