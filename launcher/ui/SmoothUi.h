#pragma once
#include <QAbstractItemView>
#include <QAbstractScrollArea>
#include <QApplication>
#include <QEasingCurve>
#include <QEvent>
#include <QGraphicsOpacityEffect>
#include <QListView>
#include <QObject>
#include <QParallelAnimationGroup>
#include <QPoint>
#include <QPropertyAnimation>
#include <QScrollBar>
#include <QStackedLayout>
#include <QStackedWidget>
#include <QTableView>
#include <QTreeView>
#include <QWheelEvent>
#include <QWidget>

// Общая плавность интерфейса:
//  1) плавная прокрутка колёсиком во всех списках, консоли, таблицах и т.д.
//  2) плавное открытие окон и диалогов (появление + лёгкий подъём)
//  3) плавная смена страниц/вкладок (настройки, вкладки консоли и т.п.)
//  4) встроенные анимации Qt для меню, выпадающих списков и подсказок
// Без Q_OBJECT, поэтому CMake менять не нужно.
class SmoothUi : public QObject {
   public:
    explicit SmoothUi(QObject* parent) : QObject(parent) { setObjectName(QStringLiteral("smoothUi")); }

   protected:
    bool eventFilter(QObject* obj, QEvent* e) override
    {
        switch (e->type()) {
            case QEvent::Wheel:
                if (obj->isWidgetType())
                    return smoothWheel(static_cast<QWidget*>(obj), static_cast<QWheelEvent*>(e));
                break;
            case QEvent::Show:
                if (obj->isWidgetType())
                    onShow(static_cast<QWidget*>(obj));
                break;
            default:
                break;
        }
        return false;
    }

   private:
    // ---------- 1) плавная прокрутка ----------
    static bool smoothWheel(QWidget* vp, QWheelEvent* we)
    {
        auto* area = qobject_cast<QAbstractScrollArea*>(vp->parentWidget());
        if (!area || area->viewport() != vp)
            return false;
        if (we->modifiers() != Qt::NoModifier || !we->pixelDelta().isNull())
            return false;  // Ctrl+колесо (масштаб) и тачпады оставляем как есть
        const int dy = we->angleDelta().y();
        if (dy == 0)
            return false;
        QScrollBar* bar = area->verticalScrollBar();
        if (!bar || !bar->isVisible() || bar->maximum() <= bar->minimum())
            return false;

        int step = bar->singleStep();
        if (step < 4 && bar->pageStep() > 200)
            step = 40;  // прокрутка по пикселям с крошечным шагом
        step = qMax(step, 1);
        int delta = qRound(-(dy / 120.0) * step * QApplication::wheelScrollLines());
        if (delta == 0)
            delta = dy > 0 ? -1 : 1;

        auto* anim = bar->findChild<QPropertyAnimation*>(QStringLiteral("smoothScroll"));
        if (!anim) {
            anim = new QPropertyAnimation(bar, "value", bar);
            anim->setObjectName(QStringLiteral("smoothScroll"));
            QObject::connect(bar, &QScrollBar::sliderPressed, anim, &QAbstractAnimation::stop);
            QObject::connect(bar, &QAbstractSlider::actionTriggered, anim, &QAbstractAnimation::stop);
        }

        int target = (anim->state() == QAbstractAnimation::Running) ? anim->endValue().toInt() : bar->value();
        target = qBound(bar->minimum(), target + delta, bar->maximum());
        if (target == bar->value() && anim->state() != QAbstractAnimation::Running)
            return true;

        anim->stop();
        anim->setStartValue(bar->value());
        anim->setEndValue(target);
        anim->setDuration(320);
        anim->setEasingCurve(QEasingCurve::OutCubic);
        anim->start();
        return true;
    }

    // ---------- 2) и 3) появление окон и страниц ----------
    void onShow(QWidget* w)
    {
        // списки: прокрутка по пикселям (иначе она шагает целыми строками и плавность не видна)
        if (auto* view = qobject_cast<QAbstractItemView*>(w)) {
            if ((qobject_cast<QListView*>(view) || qobject_cast<QTreeView*>(view) || qobject_cast<QTableView*>(view)) &&
                !view->inherits("InstanceView") && !view->property("zxcPx").toBool()) {
                view->setProperty("zxcPx", true);
                view->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
            }
        }

        if (w->isWindow()) {
            fadeWindow(w);
            return;
        }

        QWidget* parent = w->parentWidget();
        if (parent && (qobject_cast<QStackedWidget*>(parent) || qobject_cast<QStackedLayout*>(parent->layout())))
            fadePage(w);
    }

    static void fadeWindow(QWidget* w)
    {
        const Qt::WindowType type = w->windowType();
        if (type != Qt::Window && type != Qt::Dialog)
            return;
        if (w->windowFlags() & Qt::FramelessWindowHint)
            return;
        if (w->testAttribute(Qt::WA_TranslucentBackground))
            return;

        auto* old = w->findChild<QParallelAnimationGroup*>(QStringLiteral("zxcWinFade"));
        if (old) {
            old->stop();
            old->deleteLater();
        }

        auto* group = new QParallelAnimationGroup(w);
        group->setObjectName(QStringLiteral("zxcWinFade"));

        w->setWindowOpacity(0.0);
        auto* fade = new QPropertyAnimation(w, "windowOpacity", group);
        fade->setDuration(240);
        fade->setStartValue(0.0);
        fade->setEndValue(1.0);
        fade->setEasingCurve(QEasingCurve::OutCubic);
        group->addAnimation(fade);

        if (!w->isMaximized() && !w->isFullScreen()) {
            const QPoint end = w->pos();
            auto* slide = new QPropertyAnimation(w, "pos", group);
            slide->setDuration(300);
            slide->setStartValue(end + QPoint(0, 18));
            slide->setEndValue(end);
            slide->setEasingCurve(QEasingCurve::OutCubic);
            group->addAnimation(slide);
        }

        QObject::connect(group, &QAbstractAnimation::finished, w, [w]() { w->setWindowOpacity(1.0); });
        group->start();
    }

    static void fadePage(QWidget* page)
    {
        auto* fx = qobject_cast<QGraphicsOpacityEffect*>(page->graphicsEffect());
        if (!fx) {
            if (page->graphicsEffect())
                return;  // не трогаем чужие эффекты
            fx = new QGraphicsOpacityEffect(page);
            page->setGraphicsEffect(fx);
        }
        auto* a = fx->findChild<QPropertyAnimation*>(QStringLiteral("zxcPageFade"));
        if (!a) {
            a = new QPropertyAnimation(fx, "opacity", fx);
            a->setObjectName(QStringLiteral("zxcPageFade"));
            QObject::connect(a, &QAbstractAnimation::finished, fx, [fx]() { fx->setEnabled(false); });
        }
        a->stop();
        fx->setEnabled(true);
        fx->setOpacity(0.0);
        a->setDuration(280);
        a->setStartValue(0.0);
        a->setEndValue(1.0);
        a->setEasingCurve(QEasingCurve::OutCubic);
        a->start();
    }
};

inline void installSmoothUi()
{
    if (!qApp || qApp->findChild<QObject*>(QStringLiteral("smoothUi")))
        return;

    // встроенные анимации Qt: меню, выпадающие списки, подсказки
    QApplication::setEffectEnabled(Qt::UI_AnimateMenu, true);
    QApplication::setEffectEnabled(Qt::UI_FadeMenu, true);
    QApplication::setEffectEnabled(Qt::UI_AnimateCombo, true);
    QApplication::setEffectEnabled(Qt::UI_AnimateTooltip, true);
    QApplication::setEffectEnabled(Qt::UI_FadeTooltip, true);

    qApp->installEventFilter(new SmoothUi(qApp));
}
