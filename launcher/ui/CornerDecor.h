#pragma once
#include <QAbstractItemView>
#include <QAction>
#include <QEvent>
#include <QGraphicsOpacityEffect>
#include <QIcon>
#include <QLabel>
#include <QMainWindow>
#include <QObject>
#include <QParallelAnimationGroup>
#include <QPixmap>
#include <QPropertyAnimation>
#include <QRect>
#include <QSequentialAnimationGroup>
#include <QToolBar>
#include <QToolButton>
#include <QWidget>

#include "CatImage.h"
#include "FaceImage.h"
#include "FiendImage.h"
#include "ZxcImage.h"

// Украшения главного окна:
//  - белое "лицо" (статичное) в правом нижнем углу списка экземпляров
//  - надпись ZXC (PNG, белая, прозрачный фон) внизу правой панели
//  - кнопка с котиком в верхней панели: иконка заменена на Shadow Fiend,
//    родной котик Prism отключён, а по нажатию плавно появляется фиолетовое лицо
// Без Q_OBJECT, поэтому CMake менять не нужно.
class CornerDecor : public QObject {
   public:
    explicit CornerDecor(QWidget* win) : QObject(win), m_win(win)
    {
        setObjectName(QStringLiteral("cornerDecor"));

        // список экземпляров и правая панель
        const auto views = win->findChildren<QAbstractItemView*>();
        for (auto* v : views) {
            if (v->inherits("InstanceView")) {
                m_view = v;
                break;
            }
        }
        const auto bars = win->findChildren<QToolBar*>();
        for (auto* b : bars) {
            if (b->objectName() == QLatin1String("instanceToolBar")) {
                m_bar = b;
                break;
            }
        }

        // белое "лицо" и надпись ZXC
        QPixmap facePm;
        facePm.loadFromData(kCatPng, kCatPngSize, "PNG");
        m_scribble = makeLabel(facePm, 130);

        QPixmap zxcPm;
        zxcPm.loadFromData(kZxcPng, kZxcPngSize, "PNG");
        m_text = makeLabel(zxcPm, 130);

        // фиолетовое лицо (появляется по нажатию на кнопку с котиком)
        m_facePm.loadFromData(kFacePng, kFacePngSize, "PNG");
        m_face = new QLabel(win);
        m_face->setPixmap(m_facePm);
        m_face->setScaledContents(true);
        m_face->setAttribute(Qt::WA_TransparentForMouseEvents);
        m_face->setStyleSheet(QStringLiteral("background: transparent;"));
        m_faceFx = new QGraphicsOpacityEffect(m_face);
        m_faceFx->setOpacity(0.0);
        m_face->setGraphicsEffect(m_faceFx);
        m_face->hide();

        // кнопка с котиком: иконка -> Shadow Fiend, клик перехватываем
        QPixmap fiendPm;
        fiendPm.loadFromData(kFiendPng, kFiendPngSize, "PNG");
        const auto buttons = win->findChildren<QToolButton*>();
        for (auto* b : buttons) {
            QAction* act = b->defaultAction();
            if (act && act->objectName() == QLatin1String("actionCAT")) {
                if (!fiendPm.isNull())
                    act->setIcon(QIcon(fiendPm));
                b->setIconSize(QSize(32, 32));
                b->setCursor(Qt::PointingHandCursor);
                b->setProperty("zxcCat", true);
                b->installEventFilter(this);
            }
        }

        win->installEventFilter(this);
        if (m_view)
            m_view->installEventFilter(this);
        if (m_bar)
            m_bar->installEventFilter(this);

        auto* scribbleFx = new QGraphicsOpacityEffect(m_scribble);
        scribbleFx->setOpacity(0.0);
        m_scribble->setGraphicsEffect(scribbleFx);
        auto* textFx = new QGraphicsOpacityEffect(m_text);
        textFx->setOpacity(0.0);
        m_text->setGraphicsEffect(textFx);

        place();
        m_scribble->show();
        m_text->show();

        // плавное появление
        auto* group = new QSequentialAnimationGroup(this);
        group->addPause(500);
        auto* par = new QParallelAnimationGroup(group);
        auto* a1 = new QPropertyAnimation(textFx, "opacity", par);
        a1->setDuration(1100);
        a1->setStartValue(0.0);
        a1->setEndValue(1.0);
        a1->setEasingCurve(QEasingCurve::InOutCubic);
        auto* a2 = new QPropertyAnimation(scribbleFx, "opacity", par);
        a2->setDuration(1100);
        a2->setStartValue(0.0);
        a2->setEndValue(0.9);
        a2->setEasingCurve(QEasingCurve::InOutCubic);
        par->addAnimation(a1);
        par->addAnimation(a2);
        group->addAnimation(par);
        group->start(QAbstractAnimation::DeleteWhenStopped);
    }

   protected:
    bool eventFilter(QObject* obj, QEvent* e) override
    {
        if (obj->property("zxcCat").toBool()) {
            switch (e->type()) {
                case QEvent::MouseButtonPress:
                    reveal();
                    return true;  // родной котик Prism не включается
                case QEvent::MouseButtonRelease:
                case QEvent::MouseButtonDblClick:
                    return true;
                default:
                    break;
            }
            return false;
        }

        const QEvent::Type t = e->type();
        if (t == QEvent::Resize || t == QEvent::Move || t == QEvent::Show || t == QEvent::LayoutRequest)
            place();
        return false;
    }

   private:
    QLabel* makeLabel(const QPixmap& pm, int width)
    {
        auto* l = new QLabel(m_win);
        l->setPixmap(pm);
        l->setScaledContents(true);
        const int h = (pm.width() > 0) ? width * pm.height() / pm.width() : width;
        l->setFixedSize(width, h);
        l->setAttribute(Qt::WA_TransparentForMouseEvents);
        l->setStyleSheet(QStringLiteral("background: transparent;"));
        return l;
    }

    QRect rectInWin(QWidget* w, const QRect& fallback) const
    {
        if (!w || !w->isVisible())
            return fallback;
        return QRect(w->mapTo(m_win, QPoint(0, 0)), w->size());
    }

    void place()
    {
        const QRect viewRect = rectInWin(m_view, QRect(0, 0, qMax(0, m_win->width() - 230), qMax(0, m_win->height() - 60)));
        const QRect barRect = rectInWin(m_bar, QRect(m_win->width() - 230, 0, 230, qMax(0, m_win->height() - 60)));

        // красная область: правый нижний угол списка экземпляров
        int fx = viewRect.right() - 135 - m_scribble->width() / 2;
        int fy = viewRect.bottom() - 125 - m_scribble->height() / 2;
        fx = qMax(viewRect.left() + 8, fx);
        fy = qMax(viewRect.top() + 8, fy);
        m_scribble->move(fx, fy);

        // голубая область: низ правой панели
        m_text->move(barRect.right() - 14 - m_text->width(), barRect.bottom() - 14 - m_text->height());

        m_scribble->raise();
        m_text->raise();
    }

    void reveal()
    {
        if (m_playing || m_facePm.isNull())
            return;
        m_playing = true;

        const QRect area = rectInWin(m_view, QRect(0, 0, m_win->width(), m_win->height()));
        const int w = qBound(260, qMin(area.width(), area.height()) * 3 / 4, 640);
        const int h = w * m_facePm.height() / m_facePm.width();
        const QRect full(area.center().x() - w / 2, area.center().y() - h / 2, w, h);
        const int sw = w * 7 / 10, sh = h * 7 / 10;
        const QRect small(full.center().x() - sw / 2, full.center().y() - sh / 2, sw, sh);

        m_face->setGeometry(small);
        m_faceFx->setOpacity(0.0);
        m_face->show();
        m_face->raise();

        auto* seq = new QSequentialAnimationGroup(m_face);
        auto* in = new QParallelAnimationGroup(seq);

        auto* grow = new QPropertyAnimation(m_face, "geometry", in);
        grow->setDuration(450);
        grow->setStartValue(small);
        grow->setEndValue(full);
        grow->setEasingCurve(QEasingCurve::OutBack);

        auto* fadeIn = new QPropertyAnimation(m_faceFx, "opacity", in);
        fadeIn->setDuration(350);
        fadeIn->setStartValue(0.0);
        fadeIn->setEndValue(1.0);
        fadeIn->setEasingCurve(QEasingCurve::OutCubic);

        in->addAnimation(grow);
        in->addAnimation(fadeIn);
        seq->addAnimation(in);
        seq->addPause(1600);

        auto* fadeOut = new QPropertyAnimation(m_faceFx, "opacity", seq);
        fadeOut->setDuration(700);
        fadeOut->setStartValue(1.0);
        fadeOut->setEndValue(0.0);
        fadeOut->setEasingCurve(QEasingCurve::InOutCubic);
        seq->addAnimation(fadeOut);

        QObject::connect(seq, &QAbstractAnimation::finished, m_face, [this]() {
            m_face->hide();
            m_playing = false;
        });
        seq->start(QAbstractAnimation::DeleteWhenStopped);
    }

    QWidget* m_win = nullptr;
    QAbstractItemView* m_view = nullptr;
    QToolBar* m_bar = nullptr;
    QLabel* m_text = nullptr;
    QLabel* m_scribble = nullptr;
    QLabel* m_face = nullptr;
    QGraphicsOpacityEffect* m_faceFx = nullptr;
    QPixmap m_facePm;
    bool m_playing = false;
};

inline void installCornerDecor(QWidget* win)
{
    if (!win || win->findChild<QObject*>(QStringLiteral("cornerDecor")))
        return;
    new CornerDecor(win);
}
