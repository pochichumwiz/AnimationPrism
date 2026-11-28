#pragma once
#include <QApplication>
#include <QEvent>
#include <QIcon>
#include <QImage>
#include <QObject>
#include <QPixmap>
#include <QWidget>

// 1) Заменяет "Prism Launcher" на "ZXC Launcher" в заголовках окон (главное окно, консоль и т.д.)
// 2) Делает иконки окон чёрно-белыми (значок на панели задач, иконка окна консоли)
// Без Q_OBJECT, поэтому CMake менять не нужно.
class WindowTweaks : public QObject {
   public:
    explicit WindowTweaks(QObject* parent) : QObject(parent) { setObjectName(QStringLiteral("windowTweaks")); }

    static QIcon grayIcon(const QIcon& src)
    {
        if (src.isNull())
            return src;
        QIcon out;
        const int sizes[] = { 16, 20, 24, 32, 40, 48, 64, 96, 128, 256 };
        for (int s : sizes) {
            const QPixmap pm = src.pixmap(QSize(s, s));
            if (pm.isNull())
                continue;
            QImage img = pm.toImage().convertToFormat(QImage::Format_ARGB32);
            for (int y = 0; y < img.height(); ++y) {
                QRgb* line = reinterpret_cast<QRgb*>(img.scanLine(y));
                for (int x = 0; x < img.width(); ++x) {
                    const QRgb p = line[x];
                    int g = (qRed(p) * 30 + qGreen(p) * 59 + qBlue(p) * 11) / 100;
                    g = qBound(0, (g - 128) * 13 / 10 + 128, 255);  // чуть больше контраста
                    line[x] = qRgba(g, g, g, qAlpha(p));
                }
            }
            out.addPixmap(QPixmap::fromImage(img));
        }
        return out.isNull() ? src : out;
    }

    void apply(QWidget* w)
    {
        if (!w || m_busy || !w->isWindow())
            return;
        const Qt::WindowType type = w->windowType();
        if (type != Qt::Window && type != Qt::Dialog)
            return;
        m_busy = true;

        QString title = w->windowTitle();
        if (title.contains(QStringLiteral("Prism Launcher"))) {
            title.replace(QStringLiteral("Prism Launcher"), QStringLiteral("ZXC Launcher"));
            w->setWindowTitle(title);
        }

        const QIcon cur = w->windowIcon();
        const qint64 key = cur.cacheKey();
        if (!cur.isNull() && w->property("zxcIconKey").toLongLong() != key) {
            const QIcon g = grayIcon(cur);
            w->setWindowIcon(g);
            w->setProperty("zxcIconKey", static_cast<qint64>(w->windowIcon().cacheKey()));
        }
        m_busy = false;
    }

   protected:
    bool eventFilter(QObject* o, QEvent* e) override
    {
        const QEvent::Type t = e->type();
        if ((t == QEvent::Show || t == QEvent::WindowIconChange || t == QEvent::WindowTitleChange) && o->isWidgetType())
            apply(static_cast<QWidget*>(o));
        return false;
    }

   private:
    bool m_busy = false;
};

inline void installWindowTweaks()
{
    if (!qApp || qApp->findChild<QObject*>(QStringLiteral("windowTweaks")))
        return;
    auto* t = new WindowTweaks(qApp);
    qApp->installEventFilter(t);
    const auto tops = QApplication::topLevelWidgets();
    for (QWidget* w : tops)
        t->apply(w);
}
