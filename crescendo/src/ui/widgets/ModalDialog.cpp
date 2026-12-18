#include "ui/widgets/ModalDialog.h"
#include "ui/Scale.h"
#include "ui/Theme.h"
#include "core/AppStrings.h"
#include "platform/Vibra.h"
#include <QMouseEvent>
#include <QPainter>

namespace cr {

ModalDialog::ModalDialog(QWidget *parent)
    : QWidget(parent), mode_(ModeChoices), tag_(0), edit_(0), pressedBtn_(-1) {
    edit_ = new QLineEdit(this);
    edit_->hide();
    hide();
}

void ModalDialog::showChoices(int tag, const QString &title, const QString &message, const QStringList &buttons) {
    mode_ = ModeChoices;
    tag_ = tag;
    title_ = title;
    body_ = message;
    buttons_ = buttons;
    pressedBtn_ = -1;
    edit_->hide();
    if (parentWidget()) setGeometry(0, 0, parentWidget()->width(), parentWidget()->height());
    relayout();
    show();
    raise();
    update();
}

void ModalDialog::showInput(int tag, const QString &title, const QString &prompt, const QString &initial) {
    mode_ = ModeInput;
    tag_ = tag;
    title_ = title;
    body_ = prompt;
    buttons_.clear();
    buttons_ << trStr(Strings::Ok) << trStr(Strings::Cancel);
    pressedBtn_ = -1;
    edit_->setText(initial);
    edit_->show();
    if (parentWidget()) setGeometry(0, 0, parentWidget()->width(), parentWidget()->height());
    relayout();
    show();
    raise();
    edit_->setFocus();
    update();
}

void ModalDialog::showInfo(const QString &title, const QStringList &lines) {
    mode_ = ModeInfo;
    tag_ = 0;
    title_ = title;
    body_ = lines.join(QLatin1String("\n"));
    buttons_.clear();
    buttons_ << trStr(Strings::Ok);
    pressedBtn_ = -1;
    edit_->hide();
    if (parentWidget()) setGeometry(0, 0, parentWidget()->width(), parentWidget()->height());
    relayout();
    show();
    raise();
    update();
}

void ModalDialog::dismiss() {
    pressedBtn_ = -1;
    edit_->hide();
    hide();
}

QString ModalDialog::inputText() const {
    return edit_->text();
}

void ModalDialog::relayout() {
    btnRects_.clear();
    if (width() <= 0 || height() <= 0) return;

    Theme th = Theme::current();
    int margin = Scale::edgeMarginPx() + Scale::px(8);
    int gap = Scale::minGapPx();
    int pad = Scale::px(14);
    int btnH = Scale::minTouchPx();

    int cardW = qMin(width() - 2 * margin, Scale::isLandscape() ? Scale::px(500) : Scale::px(330));
    int innerW = cardW - 2 * pad;
    int titleH = Scale::px(34);
    int editH = (mode_ == ModeInput) ? Scale::minTouchPx() : 0;

    int bodyH = Scale::px(52);
    if (mode_ == ModeInfo) {
        bodyH = qMin(height() - 2 * margin - 2 * pad - titleH - btnH - 2 * gap, Scale::px(220));
        if (bodyH < Scale::px(60)) bodyH = Scale::px(60);
    } else if (body_.isEmpty()) {
        bodyH = 0;
    }

    bool stackBtns = (buttons_.size() > 2) || (buttons_.size() == 2 && innerW < Scale::px(220));
    int btnAreaH = stackBtns ? (buttons_.size() * btnH + qMax(0, buttons_.size() - 1) * gap) : btnH;

    int cardH = pad + titleH + (bodyH > 0 ? gap + bodyH : 0) + (editH > 0 ? gap + editH : 0) + gap + btnAreaH + pad;
    int cx = (width() - cardW) / 2;
    int cy = qMax(margin, (height() - cardH) / 2);
    cardRect_ = QRect(cx, cy, cardW, cardH);

    int y = cy + pad;
    titleRect_ = QRect(cx + pad, y, innerW, titleH);
    y = titleRect_.bottom() + 1;

    if (bodyH > 0) {
        y += gap;
        bodyRect_ = QRect(cx + pad, y, innerW, bodyH);
        y = bodyRect_.bottom() + 1;
    } else {
        bodyRect_ = QRect();
    }

    if (mode_ == ModeInput) {
        y += gap;
        edit_->setGeometry(cx + pad, y, innerW, editH);
        edit_->setFont(Scale::font(th.fontList, false));
        edit_->setStyleSheet(QString::fromLatin1(
            "QLineEdit { background: %1; color: %2; border: 1px solid %3; padding: 4px 8px; }")
            .arg(th.panelAlt.name(), th.text.name(), th.accent.name()));
        y += editH;
    }

    y += gap;
    if (stackBtns) {
        for (int i = 0; i < buttons_.size(); ++i) {
            btnRects_.append(QRect(cx + pad, y + i * (btnH + gap), innerW, btnH));
        }
    } else if (!buttons_.isEmpty()) {
        int n = buttons_.size();
        int bw = (innerW - (n - 1) * gap) / n;
        for (int i = 0; i < n; ++i) {
            int bx = cx + pad + i * (bw + gap);
            int w = (i == n - 1) ? (cx + pad + innerW - bx) : bw;
            btnRects_.append(QRect(bx, y, w, btnH));
        }
    }
}

void ModalDialog::resizeEvent(QResizeEvent *e) {
    QWidget::resizeEvent(e);
    relayout();
}

void ModalDialog::paintEvent(QPaintEvent *) {
    Theme th = Theme::current();
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, th.style == Settings::Walkman);

    p.fillRect(rect(), QColor(0, 0, 0, 175));

    int rad = Scale::px(th.cardRadiusBase);
    p.setPen(QPen(th.accent, qMax(1, Scale::px(2))));
    p.setBrush(th.panel);
    if (rad > 0) p.drawRoundedRect(cardRect_, rad, rad);
    else p.drawRect(cardRect_);

    p.setFont(Scale::font(th.fontTitle, true));
    p.setPen(th.text);
    p.drawText(titleRect_, Qt::AlignVCenter | Qt::AlignLeft, title_);

    if (!bodyRect_.isNull() && !body_.isEmpty()) {
        p.setFont(Scale::font(th.fontSub, false));
        p.setPen(th.textDim);
        p.drawText(bodyRect_, Qt::AlignTop | Qt::AlignLeft | Qt::TextWordWrap, body_);
    }

    QFont bf = Scale::font(th.fontList, true);
    for (int i = 0; i < btnRects_.size() && i < buttons_.size(); ++i) {
        const QRect &r = btnRects_[i];
        bool primary = (i == 0);
        p.setPen(primary ? th.accent : th.border);
        p.setBrush(i == pressedBtn_ ? th.panelPressed : (primary ? th.accent : th.panelAlt));
        if (rad > 0) p.drawRoundedRect(r, rad, rad);
        else p.drawRect(r);

        p.setFont(bf);
        p.setPen(primary ? th.accentText : th.text);
        p.drawText(r, Qt::AlignCenter, buttons_[i]);
    }
}

void ModalDialog::mousePressEvent(QMouseEvent *e) {
    pressedBtn_ = -1;
    for (int i = 0; i < btnRects_.size(); ++i) {
        if (btnRects_[i].contains(e->pos())) { pressedBtn_ = i; break; }
    }
    update();
}

void ModalDialog::mouseReleaseEvent(QMouseEvent *e) {
    int bIdx = pressedBtn_;
    pressedBtn_ = -1;
    update();
    if (bIdx >= 0 && bIdx < btnRects_.size() && btnRects_[bIdx].contains(e->pos())) {
        Vibra::instance().pulse(Vibra::Confirm);
        if (mode_ == ModeInput) {
            if (bIdx == 0) {
                QString txt = edit_->text();
                int t = tag_;
                dismiss();
                emit inputConfirmed(t, txt);
            } else {
                dismiss();
                emit closed();
            }
        } else {
            int t = tag_;
            dismiss();
            emit buttonClicked(t, bIdx);
            emit closed();
        }
    }
}

void ModalDialog::collectLintItems(QVector<HitTarget> &hits, QVector<TextItem> &texts) const {
    if (!isVisible()) return;
    Theme th = Theme::current();
    texts.append(TextItem(QLatin1String("Modal.Title"), title_, titleRect_, Scale::fontPx(th.fontTitle), true));
    if (mode_ == ModeInput && edit_->isVisible()) {
        hits.append(HitTarget(QLatin1String("Modal.Edit"), edit_->geometry(), false));
    }
    for (int i = 0; i < btnRects_.size() && i < buttons_.size(); ++i) {
        hits.append(HitTarget(QString::fromLatin1("Modal.Btn.%1").arg(i), btnRects_[i], false));
        texts.append(TextItem(QString::fromLatin1("Modal.Txt.%1").arg(i), buttons_[i],
                              btnRects_[i].adjusted(4, 2, -4, -2), Scale::fontPx(th.fontList), true));
    }
}

} // namespace cr
