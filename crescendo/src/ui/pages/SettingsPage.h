#ifndef CRESCENDO_UI_PAGES_SETTINGSPAGE_H
#define CRESCENDO_UI_PAGES_SETTINGSPAGE_H

#include "ui/widgets/Page.h"
#include "ui/widgets/TouchList.h"
#include "ui/widgets/ScrollBox.h"
#include "ui/widgets/Switch.h"
#include "ui/widgets/Chips.h"
#include "ui/pages/EffectsDrawer.h"

namespace cr {

class SettingsPage : public Page {
    Q_OBJECT
public:
    enum GroupId {
        GroupAppearance = 0,
        GroupPlayback,
        GroupSound,
        GroupLibrary,
        GroupScreen,
        GroupAbout
    };

    explicit SettingsPage(QWidget *parent = 0);

    QString pageId() const { return QLatin1String("settings"); }
    QString breadcrumb() const;
    void relayout();
    void onShown();

signals:
    void groupSelected(int groupId);

private slots:
    void onItemActivated(int idx);

private:
    void populate();
    TouchList *list_;
};

class SettingsSubPage : public Page {
    Q_OBJECT
public:
    explicit SettingsSubPage(SettingsPage::GroupId group, QWidget *parent = 0);

    QString pageId() const;
    QString breadcrumb() const;
    void relayout();
    void onShown();

signals:
    void themeOrLayoutChanged();
    void orientationChanged();
    void rescanRequested();
    void clearCoverCacheRequested();
    void sleepTimerChanged(int minutes);
    void showLicensesRequested();
    void exportLogsRequested();
    void runBenchmarkRequested();
    void moodMapRequested();
    void analyzeRequested();
    void scanDirsRequested();
    void clearAnalysisRequested();
    void dspChangedRequested();

private slots:
    void onChipsChanged(int idx);
    void onSwitchToggled(bool on);
    void onActionClicked();

private:
    void buildGroup();

    SettingsPage::GroupId group_;
    ScrollBox *scroll_;
    QVector<QWidget*> items_;
    QVector<QString> itemNames_;
};

} // namespace cr

#endif // CRESCENDO_UI_PAGES_SETTINGSPAGE_H
