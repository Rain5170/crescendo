#ifndef CRESCENDO_UI_WIDGETS_MODALDIALOG_H
#define CRESCENDO_UI_WIDGETS_MODALDIALOG_H

#include <QLineEdit>
#include <QRect>
#include <QString>
#include <QStringList>
#include <QVector>
#include <QWidget>
#include "ui/widgets/Page.h"

namespace cr {

class ModalDialog : public QWidget {
    Q_OBJECT
public:
    enum Mode {
        ModeChoices = 0,
        ModeInput,
        ModeInfo
    };

    explicit ModalDialog(QWidget *parent = 0);

    void showChoices(int tag, const QString &title, const QString &message, const QStringList &buttons);
    void showInput(int tag, const QString &title, const QString &prompt, const QString &initial);
    void showInfo(const QString &title, const QStringList &lines);
    void dismiss();

    int currentTag() const { return tag_; }
    QString inputText() const;

    void collectLintItems(QVector<HitTarget> &hits, QVector<TextItem> &texts) const;

signals:
    void buttonClicked(int tag, int buttonIndex);
    void inputConfirmed(int tag, const QString &text);
    void closed();

protected:
    void paintEvent(QPaintEvent *e);
    void mousePressEvent(QMouseEvent *e);
    void mouseReleaseEvent(QMouseEvent *e);
    void resizeEvent(QResizeEvent *e);

private:
    void relayout();

    Mode mode_;
    int tag_;
    QString title_;
    QString body_;
    QStringList buttons_;
    QLineEdit *edit_;
    QRect cardRect_;
    QRect titleRect_;
    QRect bodyRect_;
    QVector<QRect> btnRects_;
    int pressedBtn_;
};

} // namespace cr

#endif // CRESCENDO_UI_WIDGETS_MODALDIALOG_H
