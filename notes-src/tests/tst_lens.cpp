#include "WindowLifecycleChecks.h"
#include "app/DesktopLens.h"
#include "app/FluentUi.h"
#include "app/LensVerification.h"
#include "app/MaterialRuntime.h"
#include "app/WindowController.h"
#include "services/MarkdownFormatter.h"
#include "services/MaterialSettings.h"
#include "services/NoteService.h"
#include <QApplication>
#include <QProcess>
#include <QQmlApplicationEngine>
#include <QQuickItem>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QScreen>
#include <QtTest>

class FixtureProcess : public QProcess
{
  public:
    ~FixtureProcess()
    {
        if (state() != NotRunning)
        {
            terminate();
            if (!waitForFinished(1000))
            {
                kill();
                waitForFinished(1000);
            }
        }
    }
};
class LensTests : public QObject
{
    Q_OBJECT
    static QQuickItem *find(QQuickItem *root, const QString &name)
    {
        if (root->objectName() == name)
            return root;
        for (auto *child : root->childItems())
            if (auto *found = find(child, name))
                return found;
        return nullptr;
    }
  private slots:
    void desktopMaterialAndInteraction()
    {
        const auto fixtureRect = qApp->primaryScreen()->availableGeometry();
        FixtureProcess fixture;
        fixture.start(qApp->applicationFilePath(), {"--background-fixture"});
        QVERIFY(fixture.waitForStarted(3000));
        QTest::qWait(500);
        DesktopLens lens;
        NoteService service("", true);
        MarkdownFormatter formatter;
        MaterialSettings materials;
        materials.setMode("liquid");
        WindowController windowController;
        QQmlApplicationEngine engine;
        MaterialRuntime materialRuntime(materials, lens);
        configureFluentUi(engine);
        QStringList warnings;
        connect(&engine, &QQmlEngine::warnings, this,
                [&](const QList<QQmlError> &items)
                {
                    for (const auto &item : items)
                        warnings.append(item.toString());
                });
        engine.addImageProvider("desktopLens", lens.provider());
        engine.setInitialProperties({{"formatter", QVariant::fromValue(&formatter)},
                                     {"materials", QVariant::fromValue(&materials)},
                                     {"materialRuntime", QVariant::fromValue(&materialRuntime)},
                                     {"windowController", QVariant::fromValue(&windowController)},
                                     {"service", QVariant::fromValue(&service)},
                                     {"desktopCapture", QVariant::fromValue(&lens)},
                                     {"demo", true},
                                     {"resident", false}});
        engine.load(QUrl("qrc:/qml/Main.qml"));
        QVERIFY(!engine.rootObjects().isEmpty());
        auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
        QVERIFY(window);
        windowController.attach(window);
        window->setPosition(fixtureRect.center() -
                            QPoint(window->width() / 2, window->height() / 2));
        window->raise();
        window->requestActivate();
        QVERIFY(QTest::qWaitForWindowExposed(window));
        materialRuntime.attach(window);
        QVERIFY(lens.active());
        QTRY_VERIFY_WITH_TIMEOUT(lens.revision() > 5, 3000);
        auto lightFixtureReady = [&]
        {
            const auto frame = lens.image();
            int base = 0, total = 0;
            for (int y = 0; y < frame.height(); y += 12)
                for (int x = 0; x < frame.width(); x += 12)
                {
                    ++total;
                    if (frame.pixelColor(x, y) == QColor("#f3f3f2"))
                        ++base;
                }
            return total > 0 && base > total * .65;
        };
        QTest::qWait(1000);
        QTRY_VERIFY_WITH_TIMEOUT(lightFixtureReady(), 5000);
        auto *editor = find(window->contentItem(), "noteEditor");
        auto *codeButton = find(window->contentItem(), "insertCodeButton");
        QVERIFY(editor && codeButton && codeButton->isEnabled());
        QVERIFY(!editor->property("preview").toBool());
        QVERIFY(materials.setMode("fluorescent"));
        QCOMPARE(materialRuntime.effectiveMode(), QString("fluorescent"));
        const auto stamp = window->property("phase").toDouble();
        QTRY_VERIFY(window->property("phase").toDouble() > stamp + .2);
        const auto frameA = window->grabWindow();
        QTest::qWait(380);
        const auto frameB = window->grabWindow();
        QVERIFY(frameA.copy(0, 0, 250, 200) != frameB.copy(0, 0, 250, 200));
        const QRect center(window->width() * .55, window->height() * .55, 120, 90);
        QVERIFY(frameA.copy(center) != frameB.copy(center));
        QVERIFY(materials.setMode("liquid"));
        QCOMPARE(materialRuntime.effectiveMode(), QString("liquid"));
        QTest::qWait(200);
        const auto beforeMenu = window->grabWindow();
        QTest::mouseClick(
            window, Qt::LeftButton, Qt::NoModifier,
            codeButton->mapToScene(QPointF(codeButton->width() / 2, codeButton->height() / 2))
                .toPoint());
        auto *codeMenu = editor->findChild<QObject *>("codeLanguageMenu");
        QVERIFY(codeMenu);
        QTRY_VERIFY(codeMenu->property("visible").toBool());
        auto *cppOption = find(window->contentItem(), "insertCode_cpp");
        QVERIFY(cppOption && cppOption->isVisible());
        QVERIFY(cppOption->width() > 50 && cppOption->height() > 15);
        const auto optionPoint =
            cppOption->mapToScene(QPointF(cppOption->width() / 2, cppOption->height() / 2))
                .toPoint();
        QVERIFY(QRect(QPoint(0, 0), window->size()).contains(optionPoint));
        QTest::qWait(120);
        const auto withMenu = window->grabWindow();
        QVERIFY(withMenu != beforeMenu);
        QVERIFY(
            withMenu.save(qApp->applicationDirPath() + "/../previews/notes-code-menu-edit.png"));
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, optionPoint);
        QTRY_VERIFY(!codeMenu->property("visible").toBool());
        QVERIFY(service.get(window->property("selectedId").toString())["body"].toString().contains(
            QString(3, QChar(96)) + "cpp\n"));
        QVERIFY(!editor->property("preview").toBool());
        QTest::qWait(100);
        QVERIFY(window->grabWindow().save(qApp->applicationDirPath() +
                                          "/../previews/notes-code-insert-edit.png"));
        QTest::mouseMove(window, QPoint(550, 400));
        QTRY_VERIFY(qAbs(window->property("lensPointer").toPointF().x() - 550) < 2);
        QTest::mousePress(window, Qt::LeftButton, Qt::NoModifier, QPoint(550, 400));
        QTRY_VERIFY(window->property("lensPressure").toReal() > .9);
        const auto pressed = window->grabWindow();
        QTest::mouseRelease(window, Qt::LeftButton, Qt::NoModifier, QPoint(550, 400));
        QTRY_VERIFY(window->property("lensPressure").toReal() < .05);
        const auto released = window->grabWindow();
        QVERIFY(!pressed.isNull());
        QVERIFY(pressed.copy(450, 0, 200, 24) != released.copy(450, 0, 200, 24));
        auto *duration = find(window->contentItem(), "timerDuration");
        QVERIFY(duration);
        duration->setProperty("currentIndex", 4);
        auto *popup = duration->property("popup").value<QObject *>();
        QVERIFY(popup);
        QVERIFY(QMetaObject::invokeMethod(popup, "open"));
        QTRY_VERIFY(popup->property("visible").toBool());
        QTest::qWait(120);
        QVERIFY(window->grabWindow().save(qApp->applicationDirPath() +
                                          "/../previews/notes-controls-popup-light.png"));
        QVERIFY(QMetaObject::invokeMethod(popup, "close"));
        QTest::qWait(100);
        QVERIFY(window->grabWindow().save(qApp->applicationDirPath() +
                                          "/../previews/notes-controls-light.png"));
        // UI remains responsive while moving the window, then adapts to a compact size.
        const auto start = window->position();
        const int before = lens.revision();
        for (int i = 0; i < 16; ++i)
        {
            window->setPosition(start + QPoint(i * 2, i));
            QTest::qWait(20);
        }
        QVERIFY(lens.revision() > before + 2);
        window->resize(720, 520);
        window->setProperty("mobileEditor", true);
        QTRY_COMPARE(lens.image().size(),
                     QSize(qRound((720 + 2 * lens.padding()) * window->devicePixelRatio()),
                           qRound((520 + 2 * lens.padding()) * window->devicePixelRatio())));
        fixture.terminate();
        QVERIFY(fixture.waitForFinished(1500));
        fixture.start(qApp->applicationFilePath(), {"--background-fixture", "--dark-fixture"});
        QVERIFY(fixture.waitForStarted(3000));
        window->raise();
        auto darkFixtureReady = [&]
        {
            const auto frame = lens.image();
            int base = 0, total = 0;
            for (int y = 0; y < frame.height(); y += 12)
                for (int x = 0; x < frame.width(); x += 12)
                {
                    ++total;
                    if (frame.pixelColor(x, y) == QColor("#242629"))
                        ++base;
                }
            return total > 0 && base > total * .65;
        };
        QTRY_VERIFY_WITH_TIMEOUT(darkFixtureReady(), 5000);
        QTRY_VERIFY(window->property("darkBackdrop").toBool());
        QTest::qWait(150);
        QVERIFY(QMetaObject::invokeMethod(popup, "open"));
        QTRY_VERIFY(popup->property("visible").toBool());
        QTest::qWait(120);
        QVERIFY(window->grabWindow().save(qApp->applicationDirPath() +
                                          "/../previews/notes-controls-popup-dark.png"));
        QVERIFY(QMetaObject::invokeMethod(popup, "close"));
        window->hide();
        QTest::qWait(100);
        const int hidden = lens.revision();
        QTest::qWait(150);
        QCOMPARE(lens.revision(), hidden);
        WindowLifecycleChecks::verify(window, windowController);
        const auto selected = window->property("selectedId").toString();
        const auto savedBody = service.get(selected)["body"];
        const auto savedGeometry = window->geometry();
        for (int repeat = 0; repeat < 2; ++repeat)
        {
            for (const auto &mode : QStringList{"porcelain", "frost", "liquid", "fluorescent"})
            {
                QVERIFY(materials.setMode(mode));
                QCOMPARE(materialRuntime.effectiveMode(), mode);
                QVERIFY(materials.setTheme("light"));
                QTRY_VERIFY(!window->property("darkBackdrop").toBool());
                const auto day = window->grabWindow();
                QVERIFY(materials.setTheme("dark"));
                QTRY_VERIFY(window->property("darkBackdrop").toBool());
                QVERIFY(day != window->grabWindow());
                const bool usesLens = mode == "liquid" || mode == "fluorescent";
#ifdef Q_OS_WIN
                DWORD affinity = 0;
                QVERIFY(
                    GetWindowDisplayAffinity(reinterpret_cast<HWND>(window->winId()), &affinity));
                QCOMPARE(affinity, usesLens ? DWORD(0x11) : DWORD(0));
#endif
                QCOMPARE(window->geometry(), savedGeometry);
                QCOMPARE(service.get(selected)["body"], savedBody);
                if (usesLens)
                {
                    QVERIFY(lens.active());
                    QTRY_VERIFY(lens.available());
                }
                else
                {
                    QVERIFY(!lens.active());
                    QVERIFY(!lens.available());
                    QVERIFY(lens.image().isNull());
                    const int stopped = lens.revision();
                    QTest::qWait(100);
                    QCOMPARE(lens.revision(), stopped);
                }
            }
        }
        QVERIFY(materials.setMode("porcelain"));
        QVERIFY(!lens.active());
        window->setProperty("resident", false);
        QVERIFY(window->close());
        QVERIFY(!window->isVisible());
        QTest::qWait(100);
        QVERIFY2(warnings.isEmpty(), qPrintable(warnings.join('\n')));
    }
};
int main(int argc, char **argv)
{
    QApplication app(argc, argv);
    QQuickStyle::setStyle("Basic");
    if (app.arguments().contains("--background-fixture"))
    {
        LensVerification fixture(app.arguments().contains("--dark-fixture"));
        fixture.setAttribute(Qt::WA_QuitOnClose, true);
        fixture.setGeometry(app.primaryScreen()->availableGeometry());
        fixture.show();
        QTimer::singleShot(30000, &app, &QApplication::quit);
        return app.exec();
    }
    LensTests tests;
    return QTest::qExec(&tests, argc, argv);
}
#include "tst_lens.moc"
