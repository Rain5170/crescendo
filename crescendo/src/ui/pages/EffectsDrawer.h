#ifndef CRESCENDO_UI_PAGES_EFFECTSDRAWER_H
#define CRESCENDO_UI_PAGES_EFFECTSDRAWER_H

#include "ui/widgets/Page.h"
#include "ui/widgets/ScrollBox.h"
#include "ui/widgets/Switch.h"
#include "ui/widgets/Chips.h"
#include "ui/widgets/TabStrip.h"
#include "ui/widgets/Slider.h"
#include "audio/AudioEngine.h"

class QHideEvent;

namespace cr {

class ActionButton : public QWidget {
    Q_OBJECT
public:
    explicit ActionButton(QWidget *parent = 0);
    void setText(const QString &text, bool primary = false, bool destructive = false);
    void setSubtitle(const QString &sub);
    QString text() const { return text_; }
    int preferredHeight() const;

signals:
    void clicked();

protected:
    void paintEvent(QPaintEvent *e);
    void mousePressEvent(QMouseEvent *e);
    void mouseReleaseEvent(QMouseEvent *e);

private:
    QString text_;
    QString sub_;
    bool primary_;
    bool destructive_;
    bool pressed_;
};

class CurvePreviewWidget : public QWidget {
    Q_OBJECT
public:
    explicit CurvePreviewWidget(QWidget *parent = 0);
    void setEngine(AudioEngine *engine);
    void invalidate();

protected:
    void paintEvent(QPaintEvent *e);
    void resizeEvent(QResizeEvent *e);

private:
    void rebuildCache();

    AudioEngine *engine_;
    QPixmap cache_;
    bool cacheDirty_;
    QSize cachedSize_;
    bool cachedDark_;
    QRgb cachedAccent_;
};

class EffectsDrawer : public Page {
    Q_OBJECT
public:
    explicit EffectsDrawer(AudioEngine *engine, QWidget *parent = 0);
    ~EffectsDrawer();

    QString pageId() const { return QLatin1String("effects"); }
    QString breadcrumb() const;
    bool showsMiniPlayer() const { return false; }
    void relayout();
    void onShown();

    void applyCalibrationPath(const QString &path);

public slots:
    void onTrackChangedForSmartEq();

protected:
    void hideEvent(QHideEvent *e);

signals:
    void importCalibrationRequested();
    void saveCustomPresetRequested();

private slots:
    void onMasterToggled(bool on);
    void onModeSelected(int idx);
    void onDreSelected(int idx);
    void onSpatialSelected(int idx);
    void onSpatialAbToggled(bool ab);
    void onWidthChanged(int v);
    void onAzimuthChanged(int v);
    void onReverbChanged(int v);
    void onEqTabChanged(int idx);
    void onPresetSelected(int idx);
    void onGeqChanged(int val);
    void onPeqBandSelected(int idx);
    void onPeqFreqChanged(int val);
    void onPeqGainChanged(int val);
    void onPeqQChanged(int val);
    void onCalibToggled(bool on);
    void onCalibOffClicked();
    void onSavePresetClicked();

private:
    void syncFromSettings();
    void applyDspChange();

    AudioEngine *engine_;
    ScrollBox *scroll_;

    Switch *swMaster_;
    Chips *chMode_;
    Chips *chDre_;
    Chips *chSpatial_;
    Switch *swSpatialAb_;
    Slider *slWidth_;
    Slider *slAzimuth_;
    Slider *slReverb_;

    TabStrip *eqTabs_;
    Chips *chPresets_;
    ActionButton *btnSavePreset_;
    ActionButton *smartInfo_;

    Slider *geqSliders_[7];
    Chips *chPeqBand_;
    Slider *slPeqFreq_;
    Slider *slPeqGain_;
    Slider *slPeqQ_;
    int curPeqBand_;

    Switch *swCalib_;
    ActionButton *btnCalibImport_;
    ActionButton *btnCalibClear_;
    CurvePreviewWidget *curve_;
};

} // namespace cr

#endif // CRESCENDO_UI_PAGES_EFFECTSDRAWER_H
