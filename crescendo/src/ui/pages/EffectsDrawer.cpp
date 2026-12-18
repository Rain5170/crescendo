#include "ui/pages/EffectsDrawer.h"
#include "analysis/Mood.h"
#include "dsp/DspChain.h"
#include "ui/Scale.h"
#include "ui/Theme.h"
#include "core/AppStrings.h"
#include "core/Settings.h"
#include "dsp/GraphicEq.h"
#include "dsp/ParametricEq.h"
#include "dsp/Calibration.h"
#include "dsp/Presets.h"
#include "platform/Vibra.h"
#include <QFileInfo>
#include <QHideEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QResizeEvent>
#include <QVariant>
#include <math.h>

namespace cr {

// ---- ActionButton ----

ActionButton::ActionButton(QWidget *parent)
    : QWidget(parent), primary_(false), destructive_(false), pressed_(false) {}

void ActionButton::setText(const QString &text, bool primary, bool destructive) {
    text_ = text;
    primary_ = primary;
    destructive_ = destructive;
    update();
}

void ActionButton::setSubtitle(const QString &sub) {
    sub_ = sub;
    update();
}

int ActionButton::preferredHeight() const {
    return sub_.isEmpty() ? Scale::minTouchPx() : Scale::rowHeightPx();
}

void ActionButton::paintEvent(QPaintEvent *) {
    Theme th = Theme::current();
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, th.style == Settings::Walkman);
    int rad = Scale::px(th.cardRadiusBase);

    p.setPen(primary_ ? th.accent : (destructive_ ? th.danger : th.border));
    p.setBrush(pressed_ ? th.panelPressed : (primary_ ? th.accent : th.panel));
    if (rad > 0) p.drawRoundedRect(rect().adjusted(0, 0, -1, -1), rad, rad);
    else p.drawRect(rect().adjusted(0, 0, -1, -1));

    p.setFont(Scale::font(th.fontList, primary_));
    p.setPen(primary_ ? th.accentText : (destructive_ ? th.danger : th.text));
    if (sub_.isEmpty()) {
        p.drawText(rect().adjusted(10, 0, -10, 0), Qt::AlignCenter, text_);
    } else {
        int h1 = height() * 54 / 100;
        p.drawText(QRect(Scale::px(12), Scale::px(4), width() - Scale::px(24), h1),
                   Qt::AlignVCenter | Qt::AlignLeft, text_);
        p.setFont(Scale::font(th.fontSub, false));
        p.setPen(primary_ ? th.accentText : th.textDim);
        p.drawText(QRect(Scale::px(12), h1, width() - Scale::px(24), height() - h1 - Scale::px(4)),
                   Qt::AlignVCenter | Qt::AlignLeft, sub_);
    }
}

void ActionButton::mousePressEvent(QMouseEvent *) {
    pressed_ = true;
    update();
}

void ActionButton::mouseReleaseEvent(QMouseEvent *e) {
    pressed_ = false;
    update();
    if (rect().contains(e->pos())) {
        Vibra::instance().pulse(Vibra::Tap);
        emit clicked();
    }
}

// ---- CurvePreviewWidget ----

CurvePreviewWidget::CurvePreviewWidget(QWidget *parent)
    : QWidget(parent),
      engine_(0),
      cacheDirty_(true),
      cachedDark_(true),
      cachedAccent_(0) {
    setAttribute(Qt::WA_OpaquePaintEvent, true);
}

void CurvePreviewWidget::setEngine(AudioEngine *engine) {
    if (engine_ == engine) return;
    engine_ = engine;
    invalidate();
}

void CurvePreviewWidget::invalidate() {
    cacheDirty_ = true;
}

void CurvePreviewWidget::resizeEvent(QResizeEvent *) {
    cacheDirty_ = true;
}

void CurvePreviewWidget::rebuildCache() {
    if (width() <= 0 || height() <= 0) return;
    Theme th = Theme::current();
    if (cache_.size() != size()) {
        cache_ = QPixmap(size());
    }
    cache_.fill(th.panelAlt);

    QPainter p(&cache_);
    p.setRenderHint(QPainter::Antialiasing, !Settings::instance().performanceMode);

    p.setPen(th.border);
    p.setBrush(Qt::NoBrush);
    p.drawRect(rect().adjusted(0, 0, -1, -1));

    int padX = Scale::px(8);
    int padY = Scale::px(10);
    int pw = qMax(20, width() - 2 * padX);
    int ph = qMax(20, height() - 2 * padY);
    int midY = padY + ph / 2;

    // 0 dB center line
    p.setPen(QPen(th.border, 1, Qt::DashLine));
    p.drawLine(padX, midY, padX + pw, midY);

    static bool lutReady = false;
    static double sC1[49];
    static double sS1[49];
    static double sC2[49];
    static double sS2[49];
    if (!lutReady) {
        lutReady = true;
        const double twoPiOverFs = 2.0 * 3.14159265358979323846 / 44100.0;
        for (int s = 0; s <= 48; ++s) {
            double f = 20.0 * pow(1000.0, (double)s / 48.0);
            double w = twoPiOverFs * f;
            sC1[s] = cos(w);
            sS1[s] = sin(w);
            sC2[s] = cos(2.0 * w);
            sS2[s] = sin(2.0 * w);
        }
    }

    QPolygon poly;
    poly.reserve(49);
    const DspChain *dsp = engine_ ? &engine_->dsp() : 0;
    bool master = dsp ? dsp->masterEnabled() : false;
    int mode = dsp ? dsp->eqMode() : 0;
    bool smartOn = dsp ? dsp->smartActive() : false;
    bool calOn = dsp && dsp->calibrationEnabled() && dsp->calibration().isLoaded();
    double calPreamp = calOn ? dsp->calibration().preampDbPublic() : 0.0;

    for (int s = 0; s <= 48; ++s) {
        double db = 0.0;
        if (master && dsp) {
            double totNum = 1.0;
            double totDen = 1.0;
            if (mode == 1) {
                dsp->parametricEq().magnitudeSq(sC1[s], sS1[s], sC2[s], sS2[s], totNum, totDen);
            } else if (mode == 0 || smartOn) {
                dsp->graphicEq().magnitudeSq(sC1[s], sS1[s], sC2[s], sS2[s], totNum, totDen);
            }
            if (calOn) {
                double cn = 1.0, cd = 1.0;
                dsp->calibration().magnitudeSq(sC1[s], sS1[s], sC2[s], sS2[s], cn, cd);
                totNum *= cn;
                totDen *= cd;
            }
            if (totDen > 1e-18 && totNum > 1e-18) {
                db = 10.0 * log10(totNum / totDen) + calPreamp;
            }
        }
        if (db > 12.0) db = 12.0;
        if (db < -12.0) db = -12.0;
        int x = padX + (s * pw + 24) / 48;
        int y = midY - qRound((db / 12.0) * (double)(ph / 2 - 2));
        poly.append(QPoint(x, y));
    }

    p.setPen(QPen(th.accent, qMax(2, Scale::px(2))));
    p.drawPolyline(poly);

    p.setFont(Scale::font(th.fontCaption, false));
    p.setPen(th.textDim);
    p.drawText(QRect(padX, 2, pw, Scale::px(16)), Qt::AlignLeft | Qt::AlignTop, QLatin1String("+12dB"));
    p.drawText(QRect(padX, height() - Scale::px(18), pw, Scale::px(16)), Qt::AlignRight | Qt::AlignBottom, QLatin1String("20Hz - 20kHz"));

    cacheDirty_ = false;
    cachedSize_ = size();
    cachedDark_ = th.dark;
    cachedAccent_ = th.accent.rgb();
}

void CurvePreviewWidget::paintEvent(QPaintEvent *) {
    Theme th = Theme::current();
    if (cacheDirty_ || cache_.isNull() || cachedSize_ != size() ||
        cachedDark_ != th.dark || cachedAccent_ != th.accent.rgb()) {
        rebuildCache();
    }
    QPainter p(this);
    if (!cache_.isNull()) {
        p.drawPixmap(0, 0, cache_);
    }
}

// ---- EffectsDrawer ----

static int freqToSlider(int hz) {
    if (hz < 20) hz = 20;
    if (hz > 20000) hz = 20000;
    return qRound(log((double)hz / 20.0) / log(1000.0) * 1000.0);
}

static int sliderToFreq(int sv) {
    double frac = (double)qBound(0, sv, 1000) / 1000.0;
    return qRound(20.0 * pow(1000.0, frac));
}

EffectsDrawer::EffectsDrawer(AudioEngine *engine, QWidget *parent)
    : Page(parent),
      engine_(engine),
      scroll_(new ScrollBox(this)),
      curPeqBand_(0) {
    QWidget *c = scroll_->contentWidget();
    swMaster_ = new Switch(c);
    chMode_ = new Chips(c);
    chDre_ = new Chips(c);
    chSpatial_ = new Chips(c);
    swSpatialAb_ = new Switch(c);
    slWidth_ = new Slider(c);
    slAzimuth_ = new Slider(c);
    slReverb_ = new Slider(c);

    eqTabs_ = new TabStrip(c);
    chPresets_ = new Chips(c);
    btnSavePreset_ = new ActionButton(c);
    smartInfo_ = new ActionButton(c);

    static const char *const kGeqLbls[7] = { "60 Hz", "150 Hz", "400 Hz", "1 kHz", "2.4 kHz", "6 kHz", "15 kHz" };
    for (int i = 0; i < 7; ++i) {
        geqSliders_[i] = new Slider(c);
        geqSliders_[i]->setRange(-12, 12);
        geqSliders_[i]->setLabel(QLatin1String(kGeqLbls[i]));
        geqSliders_[i]->setProperty("geqBand", i);
        connect(geqSliders_[i], SIGNAL(valueChanged(int)), this, SLOT(onGeqChanged(int)));
    }

    chPeqBand_ = new Chips(c);
    QStringList bNames;
    for (int i = 1; i <= 10; ++i) bNames << QString::number(i);
    chPeqBand_->setOptions(bNames);

    slPeqFreq_ = new Slider(c);
    slPeqFreq_->setRange(0, 1000);
    slPeqGain_ = new Slider(c);
    slPeqGain_->setRange(-120, 120);
    slPeqQ_ = new Slider(c);
    slPeqQ_->setRange(3, 100);

    swCalib_ = new Switch(c);
    btnCalibImport_ = new ActionButton(c);
    btnCalibClear_ = new ActionButton(c);
    curve_ = new CurvePreviewWidget(c);
    curve_->setEngine(engine_);

    slWidth_->setRange(0, 150);
    slAzimuth_->setRange(-90, 90);
    slReverb_->setRange(0, 100);

    QStringList eqT; eqT << trStr(Strings::EqGeq7) << trStr(Strings::EqPeq10) << trStr(Strings::EqSmart);
    eqTabs_->setTabs(eqT);

    QStringList modes; modes << trStr(Strings::ModeSeq) << trStr(Strings::ModeListLoop)
                             << trStr(Strings::ModeSingleLoop) << trStr(Strings::ModeShuffle);
    chMode_->setOptions(modes);

    QStringList dreOpts;
    dreOpts << trStr(Strings::SpatialOff) << QLatin1String("DRE 1") << QLatin1String("DRE 2") << QLatin1String("DRE 3");
    chDre_->setOptions(dreOpts);

    QStringList spOpts;
    spOpts << trStr(Strings::SpatialOff) << trStr(Strings::SpatialNear) << trStr(Strings::SpatialRoom)
           << trStr(Strings::SpatialHall) << trStr(Strings::SpatialCustom);
    chSpatial_->setOptions(spOpts);

    QStringList presets;
    presets << QString::fromUtf8("平直") << QString::fromUtf8("低音") << QString::fromUtf8("流行")
            << QString::fromUtf8("摇滚") << QString::fromUtf8("人声") << QString::fromUtf8("古典");
    chPresets_->setOptions(presets);

    connect(swMaster_, SIGNAL(toggled(bool)), this, SLOT(onMasterToggled(bool)));
    connect(chMode_, SIGNAL(selectedChanged(int)), this, SLOT(onModeSelected(int)));
    connect(chDre_, SIGNAL(selectedChanged(int)), this, SLOT(onDreSelected(int)));
    connect(chSpatial_, SIGNAL(selectedChanged(int)), this, SLOT(onSpatialSelected(int)));
    connect(swSpatialAb_, SIGNAL(toggled(bool)), this, SLOT(onSpatialAbToggled(bool)));
    connect(slWidth_, SIGNAL(valueChanged(int)), this, SLOT(onWidthChanged(int)));
    connect(slAzimuth_, SIGNAL(valueChanged(int)), this, SLOT(onAzimuthChanged(int)));
    connect(slReverb_, SIGNAL(valueChanged(int)), this, SLOT(onReverbChanged(int)));

    connect(eqTabs_, SIGNAL(tabSelected(int)), this, SLOT(onEqTabChanged(int)));
    connect(chPresets_, SIGNAL(selectedChanged(int)), this, SLOT(onPresetSelected(int)));
    connect(btnSavePreset_, SIGNAL(clicked()), this, SLOT(onSavePresetClicked()));
    connect(chPeqBand_, SIGNAL(selectedChanged(int)), this, SLOT(onPeqBandSelected(int)));
    connect(slPeqFreq_, SIGNAL(valueChanged(int)), this, SLOT(onPeqFreqChanged(int)));
    connect(slPeqGain_, SIGNAL(valueChanged(int)), this, SLOT(onPeqGainChanged(int)));
    connect(slPeqQ_, SIGNAL(valueChanged(int)), this, SLOT(onPeqQChanged(int)));

    connect(swCalib_, SIGNAL(toggled(bool)), this, SLOT(onCalibToggled(bool)));
    connect(btnCalibImport_, SIGNAL(clicked()), this, SIGNAL(importCalibrationRequested()));
    connect(btnCalibClear_, SIGNAL(clicked()), this, SLOT(onCalibOffClicked()));

    syncFromSettings();
}

QString EffectsDrawer::breadcrumb() const {
    return trStr(Strings::NavNowPlaying) + QString::fromUtf8(" > ") + trStr(Strings::EffectsTitle);
}

EffectsDrawer::~EffectsDrawer() {
    Settings::instance().flushPendingSave();
}

void EffectsDrawer::hideEvent(QHideEvent *e) {
    Settings::instance().flushPendingSave();
    Page::hideEvent(e);
}

void EffectsDrawer::onShown() {
    syncFromSettings();
    relayout();
}

void EffectsDrawer::onTrackChangedForSmartEq() {
    if (Settings::instance().eqMode == 2) {
        syncFromSettings();
        relayout();
    }
}

void EffectsDrawer::applyCalibrationPath(const QString &path) {
    Settings &st = Settings::instance();
    st.calibrationPath = path;
    st.calibrationEnabled = !path.isEmpty();
    applyDspChange();
    syncFromSettings();
    relayout();
}

void EffectsDrawer::syncFromSettings() {
    Settings &st = Settings::instance();
    bool hw = (engine_ && engine_->isHardwarePath());
    bool dspAvail = !hw;
    swMaster_->setText(trStr(Strings::DspMaster), hw ? trStr(Strings::HwDecodeBadge) : QString());
    swMaster_->setChecked(st.dspMaster);
    swMaster_->setEnabled(dspAvail);
    chDre_->setEnabled(dspAvail);
    chSpatial_->setEnabled(dspAvail);
    swSpatialAb_->setEnabled(dspAvail);
    slWidth_->setEnabled(dspAvail);
    slAzimuth_->setEnabled(dspAvail);
    slReverb_->setEnabled(dspAvail);
    eqTabs_->setEnabled(dspAvail);
    chPresets_->setEnabled(dspAvail);
    btnSavePreset_->setEnabled(dspAvail);
    smartInfo_->setEnabled(dspAvail);
    for (int i = 0; i < 7; ++i) geqSliders_[i]->setEnabled(dspAvail);
    chPeqBand_->setEnabled(dspAvail);
    slPeqFreq_->setEnabled(dspAvail);
    slPeqGain_->setEnabled(dspAvail);
    slPeqQ_->setEnabled(dspAvail);
    swCalib_->setEnabled(dspAvail);
    btnCalibImport_->setEnabled(dspAvail);
    btnCalibClear_->setEnabled(dspAvail);

    chMode_->setSelectedIndex(st.playbackMode);
    chDre_->setSelectedIndex(st.dreLevel);
    chSpatial_->setSelectedIndex(st.hrtfPreset);
    swSpatialAb_->setText(trStr(Strings::SpatialAb), trStr(Strings::SpatialLabel));
    swSpatialAb_->setChecked(st.hrtfPreset > 0);

    slWidth_->setLabel(QLatin1String("Width"));
    slWidth_->setValue(st.hrtfWidth);
    slWidth_->setValueText(QString::number(st.hrtfWidth) + QLatin1String("%"));
    slAzimuth_->setLabel(QLatin1String("Azimuth"));
    slAzimuth_->setValue(st.hrtfAzimuth);
    slAzimuth_->setValueText(QString::number(st.hrtfAzimuth) + QString::fromUtf8("\xc2\xb0"));
    slReverb_->setLabel(QLatin1String("Reverb"));
    slReverb_->setValue(st.hrtfReverb);
    slReverb_->setValueText(QString::number(st.hrtfReverb) + QLatin1String("%"));

    int eqMode = qBound(0, st.eqMode, 2);
    eqTabs_->setCurrentIndex(eqMode);
    btnSavePreset_->setText(trStr(Strings::SavePreset), false);
    bool isSmart = (eqMode == 2);
    bool en = (st.language == Settings::LangEn);

    if (isSmart) {
        bool smartOn = (engine_ && engine_->dsp().smartActive());
        if (smartOn) {
            QString chName = Mood::channelName(engine_->dsp().smartChannel());
            smartInfo_->setText(en ? QString::fromLatin1("Smart EQ: %1").arg(chName)
                                   : QString::fromUtf8("智能均衡：%1").arg(chName), true, false);
            smartInfo_->setSubtitle(en ? QString::fromLatin1("Auto-matched 7-band mood curve (read-only)")
                                       : QString::fromUtf8("已按当前曲目情绪自动匹配 7 段曲线（只读）"));
        } else {
            smartInfo_->setText(en ? QString::fromLatin1("Smart EQ: No analysis data")
                                   : QString::fromUtf8("智能均衡：暂无分析数据"), false, false);
            smartInfo_->setSubtitle(en ? QString::fromLatin1("Fallback flat 0 dB (run Mood Analysis in Settings)")
                                       : QString::fromUtf8("当前回退为平直 0 dB（可在设置中分析音乐库）"));
        }
        for (int i = 0; i < 7; ++i) {
            int g = smartOn ? engine_->dsp().smartGain(i) : 0;
            geqSliders_[i]->setReadOnly(true);
            geqSliders_[i]->setValue(g);
            geqSliders_[i]->setValueText(QString::fromLatin1("%1 dB").arg(g));
        }
    } else {
        for (int i = 0; i < 7; ++i) {
            geqSliders_[i]->setReadOnly(false);
            geqSliders_[i]->setValue(st.geqBands[i]);
            geqSliders_[i]->setValueText(QString::fromLatin1("%1 dB").arg(st.geqBands[i]));
        }
    }

    chPeqBand_->setSelectedIndex(curPeqBand_);
    slPeqFreq_->setLabel(QLatin1String("Freq"));
    slPeqFreq_->setValue(freqToSlider(st.peqFreq[curPeqBand_]));
    slPeqFreq_->setValueText(QString::fromLatin1("%1 Hz").arg(st.peqFreq[curPeqBand_]));
    slPeqGain_->setLabel(QLatin1String("Gain"));
    slPeqGain_->setValue(st.peqGain[curPeqBand_]);
    slPeqGain_->setValueText(QString::number((double)st.peqGain[curPeqBand_] / 10.0, 'f', 1) + QLatin1String(" dB"));
    slPeqQ_->setLabel(QLatin1String("Q"));
    slPeqQ_->setValue(st.peqQ[curPeqBand_]);
    slPeqQ_->setValueText(QString::number((double)st.peqQ[curPeqBand_] / 10.0, 'f', 1));

    QString cName = st.calibrationPath.isEmpty() ? trStr(Strings::CalibrationOff) : QFileInfo(st.calibrationPath).fileName();
    swCalib_->setText(trStr(Strings::CalibrationLabel), cName);
    swCalib_->setChecked(st.calibrationEnabled && !st.calibrationPath.isEmpty());
    btnCalibImport_->setText(trStr(Strings::CalibrationImport), true);
    btnCalibClear_->setText(trStr(Strings::CalibrationOff), false, false);
    curve_->invalidate();
    curve_->update();
}

void EffectsDrawer::relayout() {
    clearLintItems();
    scroll_->setGeometry(0, 0, width(), height());
    scroll_->clearLintTargets();

    int margin = Scale::edgeMarginPx();
    int gap = Scale::minGapPx();
    int w = qMax(40, width() - 2 * margin);
    int y = gap;

    Settings &st = Settings::instance();

    swMaster_->setGeometry(margin, y, w, swMaster_->preferredHeight());
    scroll_->registerLintTarget(swMaster_, QLatin1String("Fx.Master"));
    y += swMaster_->height() + gap;

    int hm = chMode_->preferredHeightForWidth(w);
    chMode_->setGeometry(margin, y, w, hm);
    scroll_->registerLintTarget(chMode_, QLatin1String("Fx.Mode"));
    y += hm + gap;

    int hd = chDre_->preferredHeightForWidth(w);
    chDre_->setGeometry(margin, y, w, hd);
    scroll_->registerLintTarget(chDre_, QLatin1String("Fx.Dre"));
    y += hd + gap;

    int hs = chSpatial_->preferredHeightForWidth(w);
    chSpatial_->setGeometry(margin, y, w, hs);
    scroll_->registerLintTarget(chSpatial_, QLatin1String("Fx.Spatial"));
    y += hs + gap;

    swSpatialAb_->setGeometry(margin, y, w, swSpatialAb_->preferredHeight());
    scroll_->registerLintTarget(swSpatialAb_, QLatin1String("Fx.SpatialAb"));
    y += swSpatialAb_->height() + gap;

    bool showCustomSpatial = (st.hrtfPreset == 4);
    slWidth_->setVisible(showCustomSpatial);
    slAzimuth_->setVisible(showCustomSpatial);
    slReverb_->setVisible(showCustomSpatial);
    if (showCustomSpatial) {
        slWidth_->setGeometry(margin, y, w, slWidth_->preferredHeight());
        scroll_->registerLintTarget(slWidth_, QLatin1String("Fx.Width"));
        y += slWidth_->height() + gap;
        slAzimuth_->setGeometry(margin, y, w, slAzimuth_->preferredHeight());
        scroll_->registerLintTarget(slAzimuth_, QLatin1String("Fx.Azimuth"));
        y += slAzimuth_->height() + gap;
        slReverb_->setGeometry(margin, y, w, slReverb_->preferredHeight());
        scroll_->registerLintTarget(slReverb_, QLatin1String("Fx.Reverb"));
        y += slReverb_->height() + gap;
    }

    int curveH = Scale::px(76);
    curve_->setGeometry(margin, y, w, curveH);
    y += curveH + gap;

    int tabH = eqTabs_->preferredHeight();
    eqTabs_->setGeometry(margin, y, w, tabH);
    scroll_->registerLintTarget(eqTabs_, QLatin1String("Fx.EqTabs"));
    y += tabH + gap;

    int eqMode = qBound(0, st.eqMode, 2);
    bool isSmart = (eqMode == 2);
    bool showPresets = !isSmart;
    smartInfo_->setVisible(isSmart);
    if (isSmart) {
        smartInfo_->setGeometry(margin, y, w, smartInfo_->preferredHeight());
        scroll_->registerLintTarget(smartInfo_, QLatin1String("Fx.SmartInfo"));
        y += smartInfo_->height() + gap;
    }

    chPresets_->setVisible(showPresets);
    btnSavePreset_->setVisible(showPresets);
    if (showPresets) {
        int hp = chPresets_->preferredHeightForWidth(w);
        chPresets_->setGeometry(margin, y, w, hp);
        scroll_->registerLintTarget(chPresets_, QLatin1String("Fx.Presets"));
        y += hp + gap;

        btnSavePreset_->setGeometry(margin, y, w, btnSavePreset_->preferredHeight());
        scroll_->registerLintTarget(btnSavePreset_, QLatin1String("Fx.SavePreset"));
        y += btnSavePreset_->height() + gap;
    }

    bool showGeq = (eqMode == 0 || eqMode == 2);
    for (int i = 0; i < 7; ++i) {
        geqSliders_[i]->setVisible(showGeq);
        if (showGeq) {
            geqSliders_[i]->setGeometry(margin, y, w, geqSliders_[i]->preferredHeight());
            scroll_->registerLintTarget(geqSliders_[i], QString::fromLatin1("Fx.Geq.%1").arg(i));
            y += geqSliders_[i]->height() + gap;
        }
    }

    bool showPeq = (eqMode == 1);
    chPeqBand_->setVisible(showPeq);
    slPeqFreq_->setVisible(showPeq);
    slPeqGain_->setVisible(showPeq);
    slPeqQ_->setVisible(showPeq);
    if (showPeq) {
        int hb = chPeqBand_->preferredHeightForWidth(w);
        chPeqBand_->setGeometry(margin, y, w, hb);
        scroll_->registerLintTarget(chPeqBand_, QLatin1String("Fx.PeqBand"));
        y += hb + gap;

        slPeqFreq_->setGeometry(margin, y, w, slPeqFreq_->preferredHeight());
        scroll_->registerLintTarget(slPeqFreq_, QLatin1String("Fx.PeqFreq"));
        y += slPeqFreq_->height() + gap;

        slPeqGain_->setGeometry(margin, y, w, slPeqGain_->preferredHeight());
        scroll_->registerLintTarget(slPeqGain_, QLatin1String("Fx.PeqGain"));
        y += slPeqGain_->height() + gap;

        slPeqQ_->setGeometry(margin, y, w, slPeqQ_->preferredHeight());
        scroll_->registerLintTarget(slPeqQ_, QLatin1String("Fx.PeqQ"));
        y += slPeqQ_->height() + gap;
    }

    swCalib_->setGeometry(margin, y, w, swCalib_->preferredHeight());
    scroll_->registerLintTarget(swCalib_, QLatin1String("Fx.Calib"));
    y += swCalib_->height() + gap;

    int halfW = (w - gap) / 2;
    btnCalibImport_->setGeometry(margin, y, halfW, btnCalibImport_->preferredHeight());
    scroll_->registerLintTarget(btnCalibImport_, QLatin1String("Fx.CalibImp"));
    btnCalibClear_->setGeometry(margin + halfW + gap, y, w - halfW - gap, btnCalibClear_->preferredHeight());
    scroll_->registerLintTarget(btnCalibClear_, QLatin1String("Fx.CalibClr"));
    y += btnCalibImport_->height() + gap * 2;

    scroll_->setContentHeight(y);

    QVector<HitTarget> h;
    QVector<TextItem> t;
    scroll_->collectLintItems(h, t);
    for (int i = 0; i < h.size(); ++i) addHitTarget(h[i].name, h[i].rect, h[i].allowEdge);
    for (int i = 0; i < t.size(); ++i) addTextItem(t[i].name, t[i].text, t[i].rect, t[i].fontPx, t[i].singleLine);
}

void EffectsDrawer::applyDspChange() {
    Settings::instance().saveSoon(800);
    if (engine_) engine_->notifyDspChanged();
    curve_->invalidate();
    curve_->update();
}

void EffectsDrawer::onMasterToggled(bool on) {
    Settings::instance().dspMaster = on;
    applyDspChange();
}

void EffectsDrawer::onModeSelected(int idx) {
    if (engine_) engine_->setPlaybackMode((AudioEngine::PlaybackMode)idx);
    else { Settings::instance().playbackMode = idx; Settings::instance().save(); }
}

void EffectsDrawer::onDreSelected(int idx) {
    Settings::instance().dreLevel = idx;
    applyDspChange();
}

void EffectsDrawer::onSpatialSelected(int idx) {
    Settings::instance().hrtfPreset = idx;
    swSpatialAb_->setChecked(idx > 0);
    applyDspChange();
    relayout();
}

void EffectsDrawer::onSpatialAbToggled(bool ab) {
    if (!ab) {
        Settings::instance().hrtfPreset = 0;
        chSpatial_->setSelectedIndex(0);
    } else if (Settings::instance().hrtfPreset == 0) {
        Settings::instance().hrtfPreset = 2; // Room
        chSpatial_->setSelectedIndex(2);
    }
    applyDspChange();
    relayout();
}

void EffectsDrawer::onWidthChanged(int v) {
    Settings::instance().hrtfWidth = v;
    slWidth_->setValueText(QString::number(v) + QLatin1String("%"));
    applyDspChange();
}

void EffectsDrawer::onAzimuthChanged(int v) {
    Settings::instance().hrtfAzimuth = v;
    slAzimuth_->setValueText(QString::number(v) + QString::fromUtf8("\xc2\xb0"));
    applyDspChange();
}

void EffectsDrawer::onReverbChanged(int v) {
    Settings::instance().hrtfReverb = v;
    slReverb_->setValueText(QString::number(v) + QLatin1String("%"));
    applyDspChange();
}

void EffectsDrawer::onEqTabChanged(int idx) {
    Settings &st = Settings::instance();
    idx = qBound(0, idx, 2);
    if (idx == 2) {
        st.setAutoEqEnabled(true);
    } else {
        st.analysisAutoEq = false;
        st.eqMode = idx;
        st.prevManualEqMode = idx;
    }
    applyDspChange();
    syncFromSettings();
    relayout();
}

void EffectsDrawer::onPresetSelected(int idx) {
    if (idx < 0 || idx >= DspPresets::Count) return;
    Settings &st = Settings::instance();
    DspPresets::applyGeqPreset(idx, st.geqBands);
    for (int i = 0; i < 7; ++i) {
        geqSliders_[i]->setValue(st.geqBands[i]);
        geqSliders_[i]->setValueText(QString::fromLatin1("%1 dB").arg(st.geqBands[i]));
    }
    applyDspChange();
}

void EffectsDrawer::onGeqChanged(int val) {
    if (Settings::instance().eqMode == 2) return;
    QObject *s = sender();
    if (!s) return;
    int band = s->property("geqBand").toInt();
    if (band < 0 || band >= 7) return;
    Settings::instance().geqBands[band] = val;
    geqSliders_[band]->setValueText(QString::fromLatin1("%1 dB").arg(val));
    applyDspChange();
}

void EffectsDrawer::onPeqBandSelected(int idx) {
    curPeqBand_ = qBound(0, idx, 9);
    syncFromSettings();
}

void EffectsDrawer::onPeqFreqChanged(int val) {
    int hz = sliderToFreq(val);
    Settings::instance().peqFreq[curPeqBand_] = hz;
    slPeqFreq_->setValueText(QString::fromLatin1("%1 Hz").arg(hz));
    applyDspChange();
}

void EffectsDrawer::onPeqGainChanged(int val) {
    Settings::instance().peqGain[curPeqBand_] = val;
    slPeqGain_->setValueText(QString::number((double)val / 10.0, 'f', 1) + QLatin1String(" dB"));
    applyDspChange();
}

void EffectsDrawer::onPeqQChanged(int val) {
    Settings::instance().peqQ[curPeqBand_] = val;
    slPeqQ_->setValueText(QString::number((double)val / 10.0, 'f', 1));
    applyDspChange();
}

void EffectsDrawer::onCalibToggled(bool on) {
    Settings::instance().calibrationEnabled = on;
    applyDspChange();
}

void EffectsDrawer::onCalibOffClicked() {
    Settings::instance().calibrationEnabled = false;
    Settings::instance().calibrationPath.clear();
    applyDspChange();
    syncFromSettings();
}

void EffectsDrawer::onSavePresetClicked() {
    Settings::instance().save();
    emit saveCustomPresetRequested();
}

} // namespace cr
