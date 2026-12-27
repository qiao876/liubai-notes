#include "app/DesktopActions.h"
#include "app/DesktopLens.h"
#include "app/FluentUi.h"
#include "app/LensVerification.h"
#include "app/MaterialRuntime.h"
#include "app/SingleInstance.h"
#include "app/WindowController.h"
#include "services/MarkdownFormatter.h"
#include "services/NoteService.h"
#include "services/NoteStorage.h"
#include <QApplication>
#include <QDir>
#include <QImage>
#include <QLockFile>
#include <QMenu>
#include <QMessageBox>
#include <QPainter>
#include <QQmlApplicationEngine>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QScreen>
#include <QStandardPaths>
#include <QSystemTrayIcon>
int main(int argc, char **argv)
{
    qputenv("QT_MEDIA_BACKEND", "windows");
    QApplication app(argc, argv);
    app.setOrganizationName("NoteStudio");
    app.setApplicationName("FluentNotes");
    app.setApplicationVersion(QStringLiteral(NOTES_VERSION));
    QQuickStyle::setStyle("Basic");
    const auto args = app.arguments();
    if (args.contains("--software-rendering"))
        QQuickWindow::setSceneGraphBackend("software");
    bool demo = args.contains("--demo");
    const QString path = QCoreApplication::applicationDirPath() + "/data";
    SingleInstance instance(path);
    QLockFile lock(path + "/app.lock");
    if (!demo)
    {
        if (!QDir().mkpath(path))
        {
            QMessageBox::critical(
                nullptr, QStringLiteral("无法打开笔记"),
                QStringLiteral("无法创建安装目录下的 data 文件夹，请检查安装位置的写入权限。"));
            return 10;
        }
        if (!lock.tryLock(100))
            return instance.notifyExisting(false) ? 0 : 11;
        QString error;
        bool recovered = false;
        if (!NoteStorage::prepare(
                path, QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation), error,
                &recovered))
        {
            QMessageBox::critical(nullptr, QStringLiteral("无法打开笔记"), error);
            return 13;
        }
        if (recovered)
            QMessageBox::information(
                nullptr, QStringLiteral("已从备份恢复"),
                QStringLiteral("未找到 notes.json，已从安装目录下的 "
                               "data/notes.json.bak 恢复。请核对最近的修改。"));
        if (!instance.listen())
            return 12;
    }
    NoteService service(path + "/notes.json", demo);
    QPixmap pix(32, 32);
    pix.fill(Qt::transparent);
    {
        QPainter p(&pix);
        p.setRenderHint(QPainter::Antialiasing);
        p.setBrush(QColor("#f7f8fa"));
        p.setPen(QPen(QColor("#a9b0b9"), 1));
        p.drawRoundedRect(1, 1, 30, 30, 8, 8);
        p.setPen(QPen(QColor("#656c78"), 2));
        for (int y : {10, 16, 22})
            p.drawLine(9, y, 23, y);
    }
    QSystemTrayIcon tray(QIcon(pix), &app);
    QMenu menu;
    tray.setContextMenu(&menu);
    bool resident = !demo && QSystemTrayIcon::isSystemTrayAvailable();
    app.setQuitOnLastWindowClosed(!resident);
    MarkdownFormatter formatter;
    DesktopActions actions(demo ? QString() : path + "/preferences.ini");
    MaterialSettings materials(demo ? QString() : path + "/appearance.json");
    const int themeArg = args.indexOf("--theme");
    if (demo && themeArg >= 0 && themeArg + 1 < args.size())
        materials.setTheme(args[themeArg + 1]);
    const int materialArg = args.indexOf("--material");
    if (demo && materialArg >= 0 && materialArg + 1 < args.size())
        materials.setMode(args[materialArg + 1]);
    else if (demo && args.contains("--lens-test"))
        materials.setMode("liquid");
    DesktopLens desktopLens;
    if (args.contains("--flat-glass"))
        materials.setMode("frost");
    WindowController windowController;
    QQmlApplicationEngine engine;
    MaterialRuntime materialRuntime(materials, desktopLens,
                                    QQuickWindow::sceneGraphBackend() != "software" &&
                                        !args.contains("--flat-glass"));

    engine.addImageProvider("desktopLens", desktopLens.provider());
    configureFluentUi(engine);
    engine.setInitialProperties({{"formatter", QVariant::fromValue(&formatter)},
                                 {"materials", QVariant::fromValue(&materials)},
                                 {"desktopActions", QVariant::fromValue(&actions)},
                                 {"materialRuntime", QVariant::fromValue(&materialRuntime)},
                                 {"windowController", QVariant::fromValue(&windowController)},
                                 {"service", QVariant::fromValue(&service)},
                                 {"demo", demo},
                                 {"resident", resident},
                                 {"desktopCapture", QVariant::fromValue(&desktopLens)}});
    engine.load(QUrl("qrc:/qml/Main.qml"));
    if (engine.rootObjects().isEmpty())
        return 20;
    auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
    if (!window)
        return 21;
    windowController.attach(window);
    std::unique_ptr<LensVerification> backdrop;
    if (demo && args.contains("--lens-test"))
    {
        backdrop = std::make_unique<LensVerification>(args.contains("--lens-test-dark"));
        const auto area = app.primaryScreen()->availableGeometry();
        backdrop->setGeometry(area);
        backdrop->show();
        window->setPosition(area.center() - QPoint(window->width() / 2, window->height() / 2));
        window->raise();
        window->requestActivate();
    }
    materialRuntime.attach(window);
    auto show = [&] { QMetaObject::invokeMethod(window, "restoreWindow"); };
    QObject::connect(&actions, &DesktopActions::showRequested, window, show);
    QObject::connect(&actions, &DesktopActions::newNoteRequested, window,
                     [window] { QMetaObject::invokeMethod(window, "quickNote"); });
    menu.addAction(QStringLiteral("打开笔记"), &app, show);
    menu.addAction(QStringLiteral("完全退出"), &app,
                   [&]
                   {
                       if (service.flushForExit())
                           app.quit();
                       else
                           show();
                   });
    QObject::connect(&instance, &SingleInstance::showRequested, &app, show);
    QObject::connect(&tray, &QSystemTrayIcon::activated, &app,
                     [&](auto reason)
                     {
                         if (reason == QSystemTrayIcon::Trigger ||
                             reason == QSystemTrayIcon::DoubleClick)
                             show();
                     });
    QStringList lastReminder;
    QObject::connect(&tray, &QSystemTrayIcon::messageClicked, window,
                     [&]
                     {
                         show();
                         QMetaObject::invokeMethod(window, "openReminder",
                                                   Q_ARG(QVariant, QVariant(lastReminder)));
                     });
    QObject::connect(&service, &NoteService::due, &app,
                     [&](const QString &title, const QStringList &ids)
                     {
                         lastReminder = ids;
                         if (resident)
                             tray.showMessage(QStringLiteral("笔记倒计时结束"), title,
                                              QSystemTrayIcon::Information, 10000);
                         else
                             show();
                     });
    if (resident)
        tray.show();
    QTimer::singleShot(0, &app, [&] { service.check(QDateTime::currentDateTimeUtc()); });
    if (args.contains("--compact"))
        window->resize(720, 520);
    if (demo && args.contains("--smoke"))
        QTimer::singleShot(
            500, &app,
            [&]
            {
                QVariant result;
                if (!QMetaObject::invokeMethod(window, "smoke", Q_RETURN_ARG(QVariant, result)) ||
                    !result.toBool())
                    app.exit(23);
            });
    int capture = args.indexOf("--capture");
    if (capture >= 0 && capture + 1 < args.size())
        QTimer::singleShot(1400, &app,
                           [&]
                           {
                               if (backdrop && materialRuntime.effectiveMode() == "liquid" &&
                                   !desktopLens.available())
                               {
                                   app.exit(24);
                                   return;
                               }
                               if (backdrop && materialRuntime.effectiveMode() == "liquid")
                               {
                                   const auto frame = desktopLens.image();
                                   int base = 0, total = 0;
                                   for (int y = 0; y < frame.height(); y += 8)
                                       for (int x = 0; x < frame.width(); x += 8)
                                       {
                                           ++total;
                                           if (frame.pixelColor(x, y) == backdrop->baseColor())
                                               ++base;
                                       }
                                   if (base < total / 2)
                                   {
                                       app.exit(25);
                                       return;
                                   }
                                   frame.save(args[capture + 1] + ".background.png");
                               }
                               app.exit(window->grabWindow().save(args[capture + 1]) ? 0 : 22);
                           });
    QObject::connect(&app, &QCoreApplication::aboutToQuit, &service, &NoteService::flush);
    return app.exec();
}
