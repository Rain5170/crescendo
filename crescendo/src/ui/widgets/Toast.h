#ifndef CRESCENDO_UI_WIDGETS_TOAST_H
#define CRESCENDO_UI_WIDGETS_TOAST_H

#include <QString>
#include <QTimer>
#include <QWidget>

namespace cr {

class Toast : public QWidget {
    Q_OBJECT
public:
    explicit Toast(QWidget *parent = 0);

    void showMessage(const QString &msg, int durationMs = 2000);

protected:
    void paintEvent(QPaintEvent *e);

private slots:
    void onTimeout();

private:
    QString message_;
    QTimer *timer_;
};

} // namespace cr

#endif // CRESCENDO_UI_WIDGETS_TOAST_H
