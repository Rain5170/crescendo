#ifndef CRESCENDO_UI_WIDGETS_PAGE_H
#define CRESCENDO_UI_WIDGETS_PAGE_H

#include <QRect>
#include <QString>
#include <QVector>
#include <QWidget>

namespace cr {

struct HitTarget {
    QString name;
    QRect rect;
    bool allowEdge;
    HitTarget() : allowEdge(false) {}
    HitTarget(const QString &n, const QRect &r, bool edge = false)
        : name(n), rect(r), allowEdge(edge) {}
};

struct TextItem {
    QString name;
    QString text;
    QRect rect;
    int fontPx;
    bool singleLine;
    TextItem() : fontPx(16), singleLine(true) {}
    TextItem(const QString &n, const QString &t, const QRect &r, int fpx, bool single = true)
        : name(n), text(t), rect(r), fontPx(fpx), singleLine(single) {}
};

class Page : public QWidget {
    Q_OBJECT
public:
    explicit Page(QWidget *parent = 0);
    virtual ~Page();

    virtual QString pageId() const = 0;
    virtual QString breadcrumb() const = 0;
    virtual bool showsMiniPlayer() const { return true; }
    virtual bool showsTopBar() const { return true; }
    virtual bool isHomePage() const { return false; }

    virtual void onShown() {}
    virtual void onThemeChanged() { update(); }
    virtual void relayout() { update(); }

    const QVector<HitTarget> &hitTargets() const { return hitTargets_; }
    const QVector<TextItem> &textItems() const { return textItems_; }

    static void setLintEnabled(bool on);
    static bool isLintEnabled();

protected:
    void clearLintItems();
    void addHitTarget(const QString &name, const QRect &rect, bool allowEdge = false);
    void addTextItem(const QString &name, const QString &text, const QRect &rect, int fontPx, bool singleLine = true);
    void resizeEvent(QResizeEvent *e);

private:
    QVector<HitTarget> hitTargets_;
    QVector<TextItem> textItems_;
};

} // namespace cr

#endif // CRESCENDO_UI_WIDGETS_PAGE_H
