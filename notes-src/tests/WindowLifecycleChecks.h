#pragma once
#include "app/WindowController.h"
#include <QGuiApplication>
#include <QQuickItem>
#include <QQuickWindow>
#include <QScreen>
#include <QtTest>
#ifdef Q_OS_WIN
#include <windows.h>
#endif

namespace WindowLifecycleChecks
{
inline QQuickItem *find(QQuickItem *root, const QString &name)
{
    if (root->objectName() == name)
        return root;
    for (auto *child : root->childItems())
        if (auto *found = find(child, name))
            return found;
    return nullptr;
}
inline void verify(QQuickWindow *window, WindowController &controller)
{
    window->setProperty("resident", true);
    controller.restore();
    if (controller.maximized())
        controller.toggleMaximized();
    QTRY_COMPARE(window->visibility(), QWindow::Windowed);
    QTRY_VERIFY(!controller.maximized());
    QTest::qWait(40);
    auto *button = find(window->contentItem(), "toggleMaximizedButton");
    QVERIFY(button);
    const auto area = window->screen()->availableGeometry();
    auto toggle = [&]
    {
        QTest::qWait(30);
        window->grabWindow();
        const auto point =
            button->mapToScene(QPointF(button->width() / 2, button->height() / 2)).toPoint();
        QVERIFY(QRect(QPoint(0, 0), window->size()).contains(point));
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, point);
    };
    auto nativeFrameMatches = [&]
    {
#ifdef Q_OS_WIN
        RECT rect{};
        if (!GetWindowRect(reinterpret_cast<HWND>(window->winId()), &rect))
            return false;
        const auto expected = window->frameGeometry().size() * window->devicePixelRatio();
        return qAbs(rect.right - rect.left - expected.width()) <= 1 &&
               qAbs(rect.bottom - rect.top - expected.height()) <= 1;
#else
        return true;
#endif
    };
    for (int variant = 0; variant < 2; ++variant)
    {
        const QSize size(qMax(720, qMin(936 + variant * 100, area.width() - 64)),
                         qMax(520, qMin(632 + variant * 60, area.height() - 64)));
        const auto position =
            area.topLeft() + QPoint(qMin(32 + variant * 12, area.width() - size.width()),
                                    qMin(28 + variant * 10, area.height() - size.height()));
        const QRect original(position, size);
        QTest::qWait(40);
        window->setGeometry(original);
        QTRY_COMPARE(window->geometry(), original);
        QTRY_COMPARE(controller.normalGeometry(), original);
        for (int cycle = 0; cycle < 3; ++cycle)
        {
            toggle();
            QTRY_VERIFY(controller.maximized());
            QTRY_COMPARE(window->visibility(), QWindow::Maximized);
            QTRY_COMPARE(button->property("text").toString(), QString::fromUtf8("❐"));
            QCOMPARE(controller.normalGeometry(), original);
            QVERIFY(QMetaObject::invokeMethod(window, "minimizeWindow"));
            QTRY_COMPARE(window->visibility(), QWindow::Minimized);
            QCOMPARE(controller.normalGeometry(), original);
            // Alternate the application/tray path and a native-style restore path.
            if (cycle == 1)
                window->show();
            else
                QVERIFY(QMetaObject::invokeMethod(window, "restoreWindow"));
            QTRY_COMPARE(window->visibility(), QWindow::Maximized);
            QTRY_VERIFY(controller.maximized());
            QTRY_COMPARE(button->property("text").toString(), QString::fromUtf8("❐"));
            QVERIFY(!window->close());
            QTRY_VERIFY(!window->isVisible());
            // Simulate late geometry notifications from a hidden maximized window.
            window->setGeometry(area);
            QTest::qWait(30);
            QCOMPARE(controller.normalGeometry(), original);
            QVERIFY(QMetaObject::invokeMethod(window, "restoreWindow"));
            QTRY_COMPARE(window->visibility(), QWindow::Maximized);
            QTRY_VERIFY(controller.maximized());
            QTRY_COMPARE(button->property("text").toString(), QString::fromUtf8("❐"));
            toggle();
            QTRY_VERIFY(!controller.maximized());
            QTRY_COMPARE(window->visibility(), QWindow::Windowed);
            QTRY_COMPARE(window->geometry(), original);
            QTRY_VERIFY(nativeFrameMatches());
            QTRY_COMPARE(button->property("text").toString(), QString::fromUtf8("□"));
            QCOMPARE(controller.normalGeometry(), original);
        }
        // Normal windows must also keep their rectangle when hidden/minimized.
        QVERIFY(QMetaObject::invokeMethod(window, "minimizeWindow"));
        QTRY_COMPARE(window->visibility(), QWindow::Minimized);
        QVERIFY(QMetaObject::invokeMethod(window, "restoreWindow"));
        QTRY_COMPARE(window->visibility(), QWindow::Windowed);
        QTRY_COMPARE(window->geometry(), original);
        QTRY_VERIFY(nativeFrameMatches());
        QVERIFY(!window->close());
        QTRY_VERIFY(!window->isVisible());
        QVERIFY(QMetaObject::invokeMethod(window, "restoreWindow"));
        QTRY_COMPARE(window->geometry(), original);
        QTRY_VERIFY(!controller.maximized());
    }
    const auto moved = controller.normalGeometry().translated(12, 8);
    window->showMaximized();
    QTRY_VERIFY(controller.maximized());
    window->showNormal();
    window->setGeometry(moved);
    QTRY_VERIFY(!controller.maximized());
    QTRY_COMPARE(window->geometry(), moved);
    QTRY_COMPARE(controller.normalGeometry(), moved);
}
} // namespace WindowLifecycleChecks
