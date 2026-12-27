#include "WindowLifecycleChecks.h"
#include "app/FluentUi.h"
#include "app/WindowController.h"
#include "services/MarkdownFormatter.h"
#include "services/MaterialSettings.h"
#include "services/NoteService.h"
#include <QApplication>
#include <QClipboard>
#include <QInputMethodEvent>
#include <QJSValue>
#include <QMimeData>
#include <QQmlApplicationEngine>
#include <QQuickItem>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QTemporaryDir>
#include <QTextDocument>
#include <QtTest>
namespace
{
struct TestWindow
{
    QTemporaryDir dir;
    NoteService service{dir.filePath("notes.json")};
    MarkdownFormatter formatter;
    MaterialSettings materials;
    WindowController controller;
    QQmlApplicationEngine engine;

    QQuickWindow *open()
    {
        configureFluentUi(engine);
        engine.setInitialProperties({{"formatter", QVariant::fromValue(&formatter)},
                                     {"materials", QVariant::fromValue(&materials)},
                                     {"windowController", QVariant::fromValue(&controller)},
                                     {"service", QVariant::fromValue(&service)},
                                     {"demo", false},
                                     {"resident", false}});
        engine.load(QUrl("qrc:/qml/Main.qml"));
        auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().value(0));
        if (!window)
            return nullptr;
        controller.attach(window);
        window->resize(1060, 680);
        return QTest::qWaitForWindowExposed(window) ? window : nullptr;
    }
};
} // namespace
class SelectionTests : public QObject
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
    void clipboardAndTheme()
    {
        TestWindow ui;
        const auto other = ui.service.create();
        const auto id = ui.service.create();
        auto *window = ui.open();
        QVERIFY(window);
        auto *root = window->contentItem();
        auto *body = find(root, "noteBody");
        auto *editor = find(root, "noteEditor");
        QVERIFY(body && editor);
        auto *clipboard = QApplication::clipboard();
        auto paste = [&]
        {
            if (!editor->property("preview").toBool())
                body->forceActiveFocus();
            QTest::keyClick(window, Qt::Key_V, Qt::ControlModifier);
            window->grabWindow();
        };
        clipboard->setText("git status -sb\n git log --oneline");
        paste();
        QCOMPARE(ui.service.get(id)["body"].toString(), "git status -sb\n git log --oneline");
        QImage image(56, 30, QImage::Format_RGB32);
        image.fill(Qt::red);
        clipboard->setImage(image);
        paste();
        QTRY_VERIFY(find(root, "mediaImage"));
        const auto first = ui.service.get(id)["body"].toString();
        QVERIFY(first.contains("media/"));
        auto *copy = find(root, "copyMedia_1");
        QVERIFY(copy);
        QVERIFY(QMetaObject::invokeMethod(copy, "clicked"));
        QVERIFY(clipboard->mimeData()->hasImage());
        QCOMPARE(clipboard->image().size(), image.size());
        QVERIFY(QMetaObject::invokeMethod(window, "select", Q_ARG(QVariant, QVariant(other))));
        paste();
        QTRY_VERIFY(find(root, "mediaImage"));
        QVERIFY(ui.service.get(other)["body"].toString().contains("media/"));
        const auto gif = ui.dir.filePath("asset.gif");
        QFile file(gif);
        QVERIFY(file.open(QIODevice::WriteOnly));
        const auto bytes = QByteArray::fromHex("47494638396101000100800000ff000000ff00"
                                               "21f904000a0000002c00000000010001000002024401003b");
        file.write(bytes);
        file.close();
        auto *files = new QMimeData;
        files->setUrls({QUrl::fromLocalFile(gif)});
        clipboard->setMimeData(files);
        paste();
        QTRY_VERIFY(find(root, "mediaGif"));
        auto *copyGif = find(root, "copyMedia_1");
        QVERIFY(copyGif);
        QVERIFY(QMetaObject::invokeMethod(copyGif, "clicked"));
        QCOMPARE(clipboard->mimeData()->data("image/gif"), bytes);
        QVERIFY(clipboard->mimeData()->hasUrls());
        QVERIFY(QMetaObject::invokeMethod(window, "select", Q_ARG(QVariant, QVariant(id))));
        paste();
        QTRY_VERIFY(find(root, "mediaGif"));
        QCOMPARE(ui.service.get(id)["body"].toString().count("media/"), 2);
        QVERIFY(ui.materials.setTheme("dark"));
        QTRY_VERIFY(window->property("darkBackdrop").toBool());
        QVERIFY(ui.materials.setTheme("light"));
        QTRY_VERIFY(!window->property("darkBackdrop").toBool());
        editor->setProperty("preview", false);
        body->forceActiveFocus();
        QTest::keyClick(window, Qt::Key_A, Qt::ControlModifier);
        QTest::keyClick(window, Qt::Key_C, Qt::ControlModifier);
        QCOMPARE(clipboard->mimeData()->urls().size(), 2);
        QVERIFY(QMetaObject::invokeMethod(window, "quickNote"));
        const auto created = window->property("selectedId").toString();
        QVERIFY(created != id && created != other);
        paste();
        QCOMPARE(ui.service.get(created)["body"].toString(), ui.service.get(id)["body"].toString());
        QVERIFY(ui.service.start(created, 15, 2));
        auto *pause = find(root, "pauseTimerButton");
        QVERIFY(pause);
        QVERIFY(QMetaObject::invokeMethod(pause, "clicked"));
        QCOMPARE(pause->property("text").toString(), QStringLiteral("继续"));
        QVERIFY(ui.service.get(created)["pausedMs"].toLongLong() > 0);
        QVERIFY(QMetaObject::invokeMethod(pause, "clicked"));
        QCOMPARE(pause->property("text").toString(), QStringLiteral("暂停"));
        const auto video = qApp->applicationDirPath() + "/testdata/colors.mp4";
        if (QFileInfo::exists(video))
        {
            auto *videoFiles = new QMimeData;
            videoFiles->setUrls({QUrl::fromLocalFile(video)});
            clipboard->setMimeData(videoFiles);
            paste();
            QTRY_VERIFY(find(root, "playVideo"));
            const auto key =
                ui.service.get(created)["body"].toString().section("media/", -1).section(')', 0, 0);
            QVERIFY(ui.service.copyMedia(created, key));
            QVERIFY(clipboard->mimeData()->hasFormat("video/mp4"));
            QVERIFY(clipboard->mimeData()->hasUrls());
            QFile original(video);
            QVERIFY(original.open(QIODevice::ReadOnly));
            QCOMPARE(clipboard->mimeData()->data("video/mp4"), original.readAll());
            QVERIFY(QMetaObject::invokeMethod(window, "select", Q_ARG(QVariant, QVariant(other))));
            paste();
            QTRY_VERIFY(find(root, "playVideo"));
            QVERIFY(ui.service.get(other)["body"].toString().contains(key));
        }
        editor->setProperty("preview", false);
        QTest::qWait(150);
    }
    void hoverOptionColors()
    {
        TestWindow ui;
        ui.service.create();
        auto *window = ui.open();
        QVERIFY(window);
        auto *root = window->contentItem();
        auto *duration = find(root, "timerDuration");
        QVERIFY(duration);
        auto *popup = duration->property("popup").value<QObject *>();
        QVERIFY(popup);
        QVERIFY(QMetaObject::invokeMethod(popup, "open"));
        QTRY_VERIFY(popup->property("visible").toBool());
        QTRY_VERIFY(find(root, "glassComboOption_0"));
        window->grabWindow();
        auto *option = find(root, "glassComboOption_0");
        const auto background = option->property("background").value<QQuickItem *>();
        QVERIFY(background);
        QVERIFY(!background->property("animateColor").toBool());
        const auto pos = option->mapToScene(option->boundingRect().center()).toPoint();
        QTest::mouseMove(window, pos);
        QTRY_VERIFY(option->property("hovered").toBool());
        QCOMPARE(background->property("color").value<QColor>(), QColor("#e4eefc"));
        QTest::mouseMove(window, QPoint(10, 10));
        QTRY_VERIFY(!option->property("hovered").toBool());
        QVERIFY(background->property("color").value<QColor>().alpha() == 255);
        QVERIFY(QMetaObject::invokeMethod(popup, "close"));
        auto *editor = find(root, "noteEditor");
        QVERIFY(editor);
        QVERIFY(QMetaObject::invokeMethod(editor, "openCodeMenu"));
        QTRY_VERIFY(find(root, "insertCode_cpp"));
        window->grabWindow();
        auto *item = find(root, "insertCode_cpp");
        const auto surface = item->property("background").value<QQuickItem *>();
        QVERIFY(surface);
        QVERIFY(!surface->property("animateColor").toBool());
        QTest::mouseMove(window, item->mapToScene(item->boundingRect().center()).toPoint());
        QTRY_VERIFY(item->property("hovered").toBool());
        QCOMPARE(surface->property("color").value<QColor>(), QColor("#e4eefc"));
        QTest::mouseMove(window, QPoint(10, 10));
        QTRY_VERIFY(!item->property("hovered").toBool());
        QCOMPARE(surface->property("color").value<QColor>().alpha(), 255);
    }
    void searchAndCopyCode()
    {
        TestWindow ui;
        const auto id = ui.service.create();
        const QString command = "  git status -sb\n  git log --oneline <tag>";
        const QString text = "Git\n\n```bash\n" + command + "\n```";
        QVERIFY(ui.service.edit(id, "test", text));
        const auto rows = ui.formatter.blocks(text, false);
        QCOMPARE(rows.size(), 2);
        QVERIFY(rows.last().toMap()["html"].toString().contains("#2056ac"));
        QVERIFY(rows.last().toMap()["html"].toString().contains("&lt;tag&gt;"));
        auto *window = ui.open();
        QVERIFY(window);
        auto *root = window->contentItem();
        auto *body = find(root, "noteBody");
        QVERIFY(body);
        body->forceActiveFocus();
        QTest::keyClick(window, Qt::Key_F, Qt::ControlModifier | Qt::ShiftModifier);
        auto *field = find(root, "findInput");
        QVERIFY(field);
        QTRY_VERIFY(field->isVisible());
        field->setProperty("text", "git");
        auto *count = find(root, "findCount");
        QVERIFY(count);
        QTRY_COMPARE(count->property("text").toString(), "1 / 3");
        QCOMPARE(body->property("selectedText").toString(), "Git");
        QTRY_VERIFY(field->hasActiveFocus());
        QTest::qWait(100);
        QTest::keyClick(window, Qt::Key_Return);
        QCOMPARE(count->property("text").toString(), "2 / 3");
        QCOMPARE(body->property("selectedText").toString(), "git");
        QTest::keyClick(window, Qt::Key_Return, Qt::ShiftModifier);
        QCOMPARE(count->property("text").toString(), "1 / 3");
        QTest::keyClick(window, Qt::Key_Escape);
        QTRY_VERIFY(!field->isVisible());
        auto *editor = find(root, "noteEditor");
        QVERIFY(editor);
        editor->setProperty("preview", true);
        QTRY_VERIFY(find(root, "copyCode_1"));
        auto *copy = find(root, "copyCode_1");
        window->grabWindow();
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier,
                          copy->mapToScene(copy->boundingRect().center()).toPoint());
        QCOMPARE(QApplication::clipboard()->text(), command);
        QTest::keyClick(window, Qt::Key_F, Qt::ControlModifier | Qt::ShiftModifier);
        field->setProperty("text", "git");
        QTRY_COMPARE(count->property("text").toString(), "1 / 3");
        QTest::keyClick(window, Qt::Key_Return);
        QCOMPARE(count->property("text").toString(), "2 / 3");
        QCOMPARE(ui.service.get(id)["body"].toString(), text);
    }
    void mediaPreview()
    {
        TestWindow ui;
        const auto id = ui.service.create();
        const auto path = ui.dir.filePath("image.png");
        QImage image(50, 30, QImage::Format_RGB32);
        image.fill(Qt::red);
        QVERIFY(image.save(path));
        auto *window = ui.open();
        QVERIFY(window);
        auto *root = window->contentItem();
        auto *editor = find(root, "noteEditor");
        QVERIFY(editor);
        QVERIFY(QMetaObject::invokeMethod(editor, "addMedia",
                                          Q_ARG(QVariant, QVariant(QUrl::fromLocalFile(path)))));
        QTRY_VERIFY(find(root, "mediaImage"));
        auto *preview = find(root, "mediaImage");
        QTRY_COMPARE(preview->property("status").toInt(), 1);
        QTRY_VERIFY(preview->height() > 0);
        QVERIFY(ui.service.get(id)["body"].toString().contains("media/"));
        QCOMPARE(find(root, "noteBody")->property("text"), ui.service.get(id)["body"]);
        QFile gif(ui.dir.filePath("two-frames.gif"));
        QVERIFY(gif.open(QIODevice::WriteOnly));
        gif.write(QByteArray::fromHex("47494638396101000100800000ff000000ff00"
                                      "21ff0b4e45545343415045322e300301000000"
                                      "21f904000a0000002c0000000001000100000202440100"
                                      "21f904000a0000002c00000000010001000002024c01003b"));
        gif.close();
        QVERIFY(QMetaObject::invokeMethod(
            editor, "addMedia", Q_ARG(QVariant, QVariant(QUrl::fromLocalFile(gif.fileName())))));
        QTRY_VERIFY(find(root, "mediaGif"));
        auto *animation = find(root, "mediaGif");
        QTRY_COMPARE(animation->property("frameCount").toInt(), 2);
        QTRY_COMPARE(animation->property("currentFrame").toInt(), 1);
        const auto video = qApp->applicationDirPath() + "/testdata/colors.mp4";
        if (QFileInfo::exists(video))
        {
            QVERIFY(QMetaObject::invokeMethod(
                editor, "addMedia", Q_ARG(QVariant, QVariant(QUrl::fromLocalFile(video)))));
            QTRY_VERIFY(find(root, "playVideo"));
            auto *button = find(root, "playVideo");
            QVERIFY(QMetaObject::invokeMethod(button, "clicked"));
            QTRY_VERIFY(button->property("position").toLongLong() > 0);
            editor->setProperty("preview", false);
            QTest::qWait(150);
        }
    }
    void managementControls()
    {
        TestWindow ui;
        const auto a = ui.service.create(), b = ui.service.create();
        QVERIFY(ui.service.edit(a, "Alpha", "git"));
        QVERIFY(ui.service.edit(b, "Beta", "git"));
        auto *window = ui.open();
        QVERIFY(window);
        window->resize(900, 520);
        auto *root = window->contentItem();
        auto *list = find(root, "notesList");
        QVERIFY(list);
        QTRY_VERIFY(list->height() < 400);
        auto click = [&](const QString &name)
        {
            window->grabWindow();
            auto *item = find(root, name);
            QVERIFY2(item && item->isVisible(), qPrintable(name));
            const auto point = item->mapToScene(item->boundingRect().center()).toPoint();
            QVERIFY(QRect(QPoint(), window->size()).contains(point));
            QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, point);
            QTest::qWait(120);
        };
        click("managementButton");
        click("sort_title");
        QCOMPARE(ui.service.sortMode(), "title");
        QCOMPARE(ui.service.notes().first().toMap()["id"].toString(), a);
        QCOMPARE(window->property("selectedId").toString(), b);
        click("pinNoteButton");
        QVERIFY(ui.service.get(b)["pinned"].toBool());
        QCOMPARE(ui.service.notes().first().toMap()["id"].toString(), b);
        click("editTagsButton");
        auto *field = find(root, "tagField");
        QVERIFY(field);
        field->setProperty("text", QStringLiteral("工作，Git"));
        click("saveTagsButton");
        QCOMPARE(ui.service.get(b)["tags"].toStringList().size(), 2);
        click("tagFilterButton");
        click("tagOption_Git");
        QCOMPARE(window->property("tagFilter").toString(), "Git");
        QCOMPARE(list->property("count").toInt(), 1);
        window->setProperty("query", "git");
        QCOMPARE(list->property("count").toInt(), 1);
        const auto file = QUrl::fromLocalFile(ui.dir.filePath("export.json"));
        QVERIFY(ui.service.exportBackup(file));
        QVERIFY(ui.service.edit(b, "new", "changed"));
        auto *management = find(root, "managementButton");
        QVERIFY(management);
        QVERIFY(QMetaObject::invokeMethod(management, "prepare", Q_ARG(QVariant, QVariant(file))));
        QTRY_VERIFY(find(root, "confirmRestoreButton"));
        click("confirmRestoreButton");
        QCOMPARE(ui.service.get(b)["body"].toString(), "git");
        QCOMPARE(window->property("tagFilter").toString(), "");
        QCOMPARE(window->property("query").toString(), "");
        QCOMPARE(list->property("count").toInt(), 2);
        QCOMPARE(find(root, "noteBody")->property("text").toString(), "git");
    }
    void editSearchResultAndTransfer()
    {
        TestWindow ui;
        auto &s = ui.service;
        const auto a = s.create(), b = s.create(), other = s.create();
        QVERIFY(s.edit(a, "A", "git"));
        QVERIFY(s.edit(b, "B", "git"));
        QVERIFY(s.edit(other, "other", "unrelated"));
        auto *window = ui.open();
        QVERIFY(window);
        auto *root = window->contentItem();
        auto *list = find(root, "notesList");
        auto *body = find(root, "noteBody");
        auto *empty = find(root, "emptyListMessage");
        QVERIFY(list && body && empty);
        window->setProperty("query", "git");
        QTRY_COMPARE(list->property("count").toInt(), 2);
        QCOMPARE(window->property("selectedId").toString(), b);
        auto click = [&](const QString &name, Qt::KeyboardModifiers modifiers)
        {
            window->grabWindow();
            auto *item = find(root, name);
            QVERIFY(item && item->isVisible());
            QTest::mouseClick(window, Qt::LeftButton, modifiers,
                              item->mapToScene(item->boundingRect().center()).toPoint());
        };
        click("noteRow_" + a, Qt::ControlModifier);
        QCOMPARE(window->property("selectedId").toString(), a);
        body->forceActiveFocus();
        QTest::keyClick(window, Qt::Key_A, Qt::ControlModifier);
        QTest::keyClick(window, Qt::Key_X);
        QTest::keyClick(window, Qt::Key_Y);
        QTRY_VERIFY(!s.dirty());
        QCOMPARE(s.get(a)["body"].toString(), "xy");
        QCOMPARE(list->property("count").toInt(), 2);
        QVERIFY(find(root, "noteRow_" + a));
        QCOMPARE(window->property("selectedId").toString(), a);
        click("transferNoteButton", Qt::NoModifier);
        QVERIFY(s.get(a)["deleted"].toBool());
        QVERIFY(s.get(b)["deleted"].toBool());
        QVERIFY(!s.get(other)["deleted"].toBool());
        QCOMPARE(list->property("count").toInt(), 0);
        QCOMPARE(empty->property("text").toString(), QStringLiteral("没有匹配的笔记"));
        window->setProperty("trash", true);
        QCOMPARE(list->property("count").toInt(), 1);
        QCOMPARE(window->property("selectedId").toString(), b);
        click("transferNoteButton", Qt::NoModifier);
        window->setProperty("trash", false);
        body->setProperty("text", "no match");
        QCOMPARE(list->property("count").toInt(), 1);
        window->setProperty("query", "unrelated");
        QCOMPARE(list->property("count").toInt(), 1);
        QCOMPARE(window->property("selectedId").toString(), other);
    }
    void scrollSurvivesTypingAndAutosave()
    {
        TestWindow ui;
        for (int i = 0; i < 25; ++i)
            ui.service.create();
        auto *window = ui.open();
        QVERIFY(window);
        auto *list = find(window->contentItem(), "notesList");
        auto *body = find(window->contentItem(), "noteBody");
        QVERIFY(list && body);
        QVERIFY(QMetaObject::invokeMethod(list, "positionViewAtEnd"));
        window->grabWindow();
        const auto y = list->property("contentY").toReal();
        QVERIFY(y > 1000);
        const auto id = ui.service.notes().last().toMap()["id"].toString();
        auto *row = find(window->contentItem(), "noteRow_" + id);
        QVERIFY(row);
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier,
                          row->mapToScene(row->boundingRect().center()).toPoint());
        QCOMPARE(window->property("selectedId").toString(), id);
        body->forceActiveFocus();
        QTest::keyClick(window, Qt::Key_Z);
        QTRY_VERIFY(!ui.service.dirty());
        QCOMPARE(ui.service.get(id)["body"].toString(), "z");
        QCOMPARE(list->property("contentY").toReal(), y);
        QVERIFY(QMetaObject::invokeMethod(window, "add"));
        QTRY_COMPARE(list->property("contentY").toReal(), 0.0);
    }
    void rejectOversizedEditsWithoutTruncation()
    {
        TestWindow ui;
        const auto id = ui.service.create();
        const QString initial =
            QString("0123456789abcdefghi\n").repeated(9999) + QString("0123456789abcdFINAL");
        QCOMPARE(initial.size(), 199999);
        QVERIFY(ui.service.edit(id, "long", initial));
        auto *window = ui.open();
        QVERIFY(window);
        auto *body = find(window->contentItem(), "noteBody");
        auto *editor = find(window->contentItem(), "noteEditor");
        QVERIFY(body && editor);
        body->forceActiveFocus();
        body->setProperty("cursorPosition", 0);
        QTest::keyClick(window, Qt::Key_Z);
        const auto accepted = QString("z") + initial;
        QCOMPARE(ui.service.get(id)["body"].toString(), accepted);
        QTest::keyClick(window, Qt::Key_X);
        QCOMPARE(body->property("text").toString(), accepted);
        QVERIFY(!editor->property("feedback").toString().isEmpty());
        QVERIFY(QMetaObject::invokeMethod(body, "insert", Q_ARG(int, 20),
                                          Q_ARG(QString, QStringLiteral("插入长段文字"))));
        QCOMPARE(body->property("text").toString(), accepted);
        QVERIFY(QMetaObject::invokeMethod(body, "select", Q_ARG(int, 11), Q_ARG(int, 13)));
        QInputMethodEvent input;
        input.setCommitString(QStringLiteral("测试输入法"));
        QCoreApplication::sendEvent(body, &input);
        QVERIFY(input.isAccepted());
        QCOMPARE(body->property("text").toString(), accepted);
        QVariant result;
        QVERIFY(QMetaObject::invokeMethod(editor, "insertCode", Q_RETURN_ARG(QVariant, result),
                                          Q_ARG(QVariant, QVariant("cpp"))));
        QVERIFY(!result.toBool());
        QVERIFY(ui.service.flush());
        const auto path = ui.dir.filePath("notes.json");
        QCOMPARE(NoteService(path).get(id)["body"].toString(), accepted);
        body->setProperty("cursorPosition", 1);
        QTest::keyClick(window, Qt::Key_Backspace);
        QCOMPARE(ui.service.get(id)["body"].toString(), initial);
    }
    void failedSaveBlocksExitUntilRetry()
    {
        TestWindow ui;
        const auto id = ui.service.create();
        QVERIFY(ui.service.flush());
        const auto blocked = ui.dir.filePath("notes.json.bak");
        QVERIFY(QDir().mkdir(blocked));
        auto *window = ui.open();
        QVERIFY(window);
        auto *root = window->contentItem();
        auto *editor = find(root, "noteEditor");
        auto *status = find(root, "saveStatus");
        auto *body = find(root, "noteBody");
        QVERIFY(editor && status && body);
        QVERIFY(QMetaObject::invokeMethod(editor, "startTimer"));
        QVERIFY(!editor->property("feedback").toString().isEmpty());
        QCOMPARE(ui.service.get(id)["deadline"].toLongLong(), 0);
        body->setProperty("text", "draft");
        QVERIFY(!window->close());
        QVERIFY(ui.service.dirty());
        QVERIFY(status->property("text").toString().contains("Ctrl+S"));
        auto *message = find(root, "errorMessage");
        QVERIFY(message && message->isVisible());
        QVERIFY(message->property("text").toString().contains("Ctrl+S"));
        QVERIFY(QDir().rmdir(blocked));
        QTest::keyClick(window, Qt::Key_S, Qt::ControlModifier);
        QTRY_VERIFY(!ui.service.dirty());
        QVERIFY(!message->isVisible());
        QCOMPARE(NoteService(ui.dir.filePath("notes.json")).get(id)["body"].toString(), "draft");
        QVERIFY(window->close());
    }
    void openReminderById()
    {
        TestWindow ui;
        const auto a = ui.service.create(), b = ui.service.create();
        QVERIFY(ui.service.start(a, 1));
        ui.service.check(QDateTime::currentDateTimeUtc().addSecs(61));
        auto *window = ui.open();
        QVERIFY(window);
        window->resize(720, 520);
        window->setProperty("trash", true);
        window->setProperty("query", "unmatched");
        const QVariant ids = QStringList{"missing", a};
        QVERIFY(QMetaObject::invokeMethod(window, "openReminder", Q_ARG(QVariant, ids)));
        QCOMPARE(window->property("selectedId").toString(), a);
        QVERIFY(window->property("mobileEditor").toBool());
        QVERIFY(!window->property("trash").toBool());
        QVERIFY(window->property("query").toString().isEmpty());
        QVERIFY(ui.service.stop(a));
        QVERIFY(QMetaObject::invokeMethod(window, "select", Q_ARG(QVariant, QVariant(b))));
        QVERIFY(QMetaObject::invokeMethod(window, "openReminder", Q_ARG(QVariant, ids)));
        QCOMPARE(window->property("selectedId").toString(), b);
    }
    void compactTimerLayout_data()
    {
        QTest::addColumn<QSize>("viewport");
        QTest::newRow("full") << QSize(1180, 820);
        QTest::newRow("short-split") << QSize(900, 520);
        QTest::newRow("narrow-editor") << QSize(720, 520);
    }
    void compactTimerLayout()
    {
        QFETCH(QSize, viewport);
        TestWindow ui;
        const auto id = ui.service.create();
        auto *window = ui.open();
        QVERIFY(window);
        window->resize(viewport);
        QVERIFY(QMetaObject::invokeMethod(window, "select", Q_ARG(QVariant, QVariant(id))));
        QTRY_COMPARE(window->size(), viewport);
        auto *root = window->contentItem();
        auto *list = find(root, "notesList");
        auto *body = find(root, "editorBodyScroll");
        auto *panel = find(root, "timerPanel");
        auto *summary = find(root, "timerSummary");
        auto *duration = find(root, "timerDuration");
        auto *minutes = find(root, "timerMinutes");
        auto *repeats = find(root, "timerRepeats");
        auto *start = find(root, "startTimerButton");
        auto *stop = find(root, "stopTimerButton");
        QVERIFY(list && body && panel && summary && duration && minutes && repeats && start &&
                stop);
        QTRY_COMPARE(list->isVisible(), viewport.width() >= 900);
        QTRY_VERIFY(panel->mapToScene(panel->boundingRect().bottomRight()).y() <=
                    viewport.height());
        window->grabWindow();

        const auto rect = [](QQuickItem *item)
        { return item->mapRectToScene(item->boundingRect()); };
        const auto click = [&](QQuickItem *item)
        {
            QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier,
                              rect(item).center().toPoint());
        };
        const auto checkLayout = [&](bool custom, bool active)
        {
            window->grabWindow();
            QVERIFY(body->isVisible() && panel->isVisible());
            QVERIFY(rect(root).contains(rect(body)));
            QVERIFY(rect(root).contains(rect(panel)));
            QVERIFY(rect(body).bottom() <= rect(panel).top());
            if (!custom && !active)
            {
                QVERIFY(qAbs(panel->height() - 56) <= 4);
                QVERIFY(body->height() >= 200);
            }
            QCOMPARE(minutes->isVisible(), custom);
            QCOMPARE(stop->isVisible(), active);
            if (active)
            {
                QVERIFY(summary->isVisible());
                QVERIFY(rect(summary).bottom() <= rect(duration).top());
                QVERIFY(rect(stop).bottom() <= rect(start).top());
            }
            QList<QQuickItem *> controls{duration, repeats, start};
            if (custom)
                controls.append(minutes);
            if (active)
                controls.append(stop);
            if (summary->isVisible())
                controls.append(summary);
            for (auto *item : controls)
            {
                QVERIFY2(item->isVisible() && rect(panel).contains(rect(item)),
                         qPrintable(item->objectName()));
                for (auto *other : controls)
                    if (item != other)
                        QVERIFY2(
                            !rect(item).intersects(rect(other)),
                            qPrintable(item->objectName() + " overlaps " + other->objectName()));
            }
        };
        checkLayout(false, false);
        if (viewport == QSize(900, 520))
            QVERIFY(window->grabWindow().save(qApp->applicationDirPath() +
                                              "/../previews/notes-900.png"));
        auto *popup = duration->property("popup").value<QObject *>();
        QVERIFY(popup);
        duration->forceActiveFocus();
        click(duration);
        QTRY_VERIFY(popup->property("visible").toBool());
        QTest::keyClick(window, Qt::Key_End);
        QTest::keyClick(window, Qt::Key_Return);
        QTRY_VERIFY(!popup->property("visible").toBool());
        checkLayout(true, false);
        const auto typeNumber = [&](QQuickItem *spin, const QString &number)
        {
            auto *field = find(spin, "glassNumberText");
            QVERIFY(field);
            field->forceActiveFocus();
            QTest::keyClick(window, Qt::Key_A, Qt::ControlModifier);
            for (const auto ch : number)
                QTest::keyClick(window, static_cast<Qt::Key>(Qt::Key_0 + ch.digitValue()));
        };
        typeNumber(minutes, "37");
        typeNumber(repeats, "4");
        click(start);
        QCOMPARE(ui.service.get(id)["timerMinutes"].toInt(), 37);
        QCOMPARE(ui.service.get(id)["totalCycles"].toInt(), 4);
        checkLayout(true, true);
        click(stop);
        QCOMPARE(ui.service.get(id)["deadline"].toLongLong(), 0);
        checkLayout(true, false);
        click(start);
        ui.service.check(QDateTime::currentDateTimeUtc().addSecs(4 * 37 * 60 + 1));
        QVERIFY(ui.service.get(id)["notified"].toBool());
        checkLayout(true, true);
        click(stop);
        QVERIFY(!ui.service.get(id)["notified"].toBool());
        QCOMPARE(ui.service.get(id)["deadline"].toLongLong(), 0);
        checkLayout(true, false);
    }
    void markdownCodePreservesCommands()
    {
        MarkdownFormatter formatter;
        const QString commands =
            QStringLiteral("# 命令\n\n") + QString(3, QChar(96)) +
            "cpp\nstd::vector<int> xs; // 中文\n" + QString(3, QChar(96)) + "\n\n" +
            QString(3, QChar(96)) +
            "powershell\n$env:PATH; Get-Process | Where-Object { $_.CPU -gt 1 }\n" +
            QString(3, QChar(96));
        const auto html = formatter.render(commands);
        QTextDocument rendered;
        rendered.setHtml(html);
        QVERIFY(rendered.toPlainText().contains("std::vector<int> xs; // 中文"));
        QVERIFY(rendered.toPlainText().contains(
            "$env:PATH; Get-Process | Where-Object { $_.CPU -gt 1 }"));
        QVERIFY(html.contains("font-family"));
        const auto image = formatter.render("![remote](https://example.com/test.png)");
        const QString link = "[Qt](https://www.qt.io/)";
        QVERIFY(formatter.render(link, true).contains("#a9d3ff"));
        QVERIFY(formatter.render(link).contains("#2056ac"));
        QVERIFY(!image.contains("<img"));
    }
    void modifiersAndTextSelection()
    {
        NoteService service("", true);
        const auto a = service.create(), b = service.create(), c = service.create();
        service.edit(a, "alpha", "");
        service.edit(b, "beta", "");
        service.edit(c, "gamma", "");
        MarkdownFormatter formatter;
        MaterialSettings materials;
        WindowController windowController;
        QQmlApplicationEngine engine;
        QStringList warnings;
        connect(&engine, &QQmlEngine::warnings, this,
                [&](const QList<QQmlError> &items)
                {
                    for (const auto &item : items)
                        warnings.append(item.toString());
                });
        configureFluentUi(engine);
        engine.setInitialProperties({{"formatter", QVariant::fromValue(&formatter)},
                                     {"materials", QVariant::fromValue(&materials)},
                                     {"windowController", QVariant::fromValue(&windowController)},
                                     {"service", QVariant::fromValue(&service)},
                                     {"demo", true},
                                     {"resident", false}});
        engine.load(QUrl("qrc:/qml/Main.qml"));
        QVERIFY(!engine.rootObjects().isEmpty());
        auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
        QVERIFY(window);
        windowController.attach(window);
        QVERIFY(QTest::qWaitForWindowExposed(window));
        auto count = [&]
        { return window->property("selectedIds").value<QJSValue>().toVariant().toList().size(); };
        auto click = [&](const QString &id, Qt::KeyboardModifiers modifiers)
        {
            auto *row = find(window->contentItem(), "noteRow_" + id);
            QVERIFY(row);
            window->grabWindow();
            QTest::mouseClick(
                window, Qt::LeftButton, modifiers,
                row->mapToScene(QPointF(row->width() / 2, row->height() / 2)).toPoint());
            window->grabWindow();
        };
        QTRY_VERIFY(find(window->contentItem(), "noteRow_" + a));
        click(c, Qt::NoModifier);
        QCOMPARE(count(), 1);
        click(a, Qt::ControlModifier);
        QCOMPARE(count(), 2);
        click(c, Qt::ShiftModifier);
        QCOMPARE(count(), 3);
        click(b, Qt::ControlModifier);
        QCOMPARE(count(), 2);
        click(c, Qt::NoModifier);
        QCOMPARE(count(), 1);
        QTest::keyClick(window, Qt::Key_A, Qt::ControlModifier);
        QCOMPARE(count(), 4);
        QVERIFY(find(window->contentItem(), "noteTitle")->isVisible());
        QVERIFY(find(window->contentItem(), "transferNoteButton")->isVisible());
        window->resize(720, 520);
        window->grabWindow();
        QTRY_VERIFY(find(window->contentItem(), "notesList")->width() > 600);
        QTest::keyClick(window, Qt::Key_Return);
        window->grabWindow();
        QTRY_VERIFY(find(window->contentItem(), "transferNoteButton")->isVisible());
        window->resize(1180, 820);
        QTRY_VERIFY(find(window->contentItem(), "notesList")->isVisible());
        window->grabWindow();
        click(c, Qt::NoModifier);
        QCOMPARE(count(), 1);
        auto *title = find(window->contentItem(), "noteTitle");
        QVERIFY(title);
        title->forceActiveFocus();
        QTest::keyClick(window, Qt::Key_A, Qt::ControlModifier);
        QCOMPARE(title->property("selectedText").toString(), QString("gamma"));
        QCOMPARE(count(), 1);
        auto *body = find(window->contentItem(), "noteBody");
        QVERIFY(body);
        const QString command = "$env:PATH; Get-Process | Where-Object { $_.CPU -gt 1 }";
        body->setProperty("text", command);
        QVERIFY(
            QMetaObject::invokeMethod(body, "select", Q_ARG(int, 0), Q_ARG(int, command.size())));
        auto *editor = find(window->contentItem(), "noteEditor");
        QVERIFY(editor);
        auto clickControl = [&](QQuickItem *item)
        {
            QVERIFY(item);
            window->grabWindow();
            QTest::mouseClick(
                window, Qt::LeftButton, Qt::NoModifier,
                item->mapToScene(QPointF(item->width() / 2, item->height() / 2)).toPoint());
            window->grabWindow();
        };
        auto *codeButton = find(window->contentItem(), "insertCodeButton");
        QVERIFY(codeButton);
        clickControl(codeButton);
        auto *codeMenu = editor->findChild<QObject *>("codeLanguageMenu");
        QVERIFY(codeMenu);
        QTRY_VERIFY(codeMenu->property("visible").toBool());
        auto *powershell = find(window->contentItem(), "insertCode_powershell");
        QVERIFY(powershell && powershell->isVisible());
        clickControl(powershell);
        QTRY_VERIFY(!codeMenu->property("visible").toBool());
        const auto saved = service.get(c)["body"].toString();
        QVERIFY(saved.startsWith("```powershell\n"));
        QVERIFY(saved.contains(command));
        auto *previewButton = find(window->contentItem(), "togglePreview");
        QVERIFY(previewButton);
        for (int i = 0; i < 2; ++i)
        {
            QTest::mouseClick(
                window, Qt::LeftButton, Qt::NoModifier,
                previewButton
                    ->mapToScene(QPointF(previewButton->width() / 2, previewButton->height() / 2))
                    .toPoint());
            window->grabWindow();
            QCOMPARE(service.get(c)["body"].toString(), saved);
        }
        clickControl(previewButton);
        QVERIFY(editor->property("preview").toBool());
        click(a, Qt::NoModifier);
        QVERIFY(!editor->property("preview").toBool());
        click(c, Qt::NoModifier);
        QVERIFY(editor->property("preview").toBool());
        QVERIFY(service.get(c)["preview"].toBool());
        for (const auto &language : QStringList{"cpp", "bash", "text"})
        {
            QVERIFY(codeButton->isEnabled());
            clickControl(codeButton);
            QTRY_VERIFY(codeMenu->property("visible").toBool());
            auto *option = find(window->contentItem(), "insertCode_" + language);
            QVERIFY(option && option->isVisible());
            clickControl(option);
            QTRY_VERIFY(!codeMenu->property("visible").toBool());
            QVERIFY(!editor->property("preview").toBool());
            QVERIFY(service.get(c)["body"].toString().contains(QString(3, QChar(96)) + language +
                                                               "\n"));
        }
        window->setProperty("query", "alpha");
        QCOMPARE(count(), 1);
        QCOMPARE(window->property("selectedId").toString(), a);
        QMetaObject::invokeMethod(window, "selectAll");
        QCOMPARE(count(), 1);
        window->setProperty("trash", true);
        QCOMPARE(count(), 0);
        window->setProperty("query", "");
        window->setProperty("trash", false);
        click(c, Qt::NoModifier);
        click(a, Qt::ControlModifier);
        QCOMPARE(count(), 2);
        auto transfer = [&]
        {
            auto *button = find(window->contentItem(), "transferNoteButton");
            QVERIFY(button && button->isVisible());
            QTest::mouseClick(
                window, Qt::LeftButton, Qt::NoModifier,
                button->mapToScene(QPointF(button->width() / 2, button->height() / 2)).toPoint());
            window->grabWindow();
        };
        transfer();
        QVERIFY(service.get(a)["deleted"].toBool());
        QVERIFY(service.get(c)["deleted"].toBool());
        window->setProperty("trash", true);
        QMetaObject::invokeMethod(window, "selectAll");
        QCOMPARE(count(), 2);
        transfer();
        QVERIFY(!service.get(a)["deleted"].toBool());
        QVERIFY(!service.get(c)["deleted"].toBool());
        window->setProperty("trash", false);
        QMetaObject::invokeMethod(window, "select", Q_ARG(QVariant, QVariant(a)));
        auto *duration = find(window->contentItem(), "timerDuration");
        QVERIFY(duration);
        auto clickItem = [&](QQuickItem *item)
        {
            QVERIFY(item);
            window->grabWindow();
            QTest::mouseClick(
                window, Qt::LeftButton, Qt::NoModifier,
                item->mapToScene(QPointF(item->width() / 2, item->height() / 2)).toPoint());
            window->grabWindow();
        };
        auto *popup = duration->property("popup").value<QObject *>();
        QVERIFY(popup);
        duration->forceActiveFocus();
        clickItem(duration);
        QTRY_VERIFY(popup->property("visible").toBool());
        QTest::keyClick(window, Qt::Key_End);
        QTest::keyClick(window, Qt::Key_Return);
        QTRY_COMPARE(duration->property("currentIndex").toInt(), 4);
        QTRY_VERIFY(!popup->property("visible").toBool());
        auto *minutes = find(window->contentItem(), "timerMinutes");
        auto *repeats = find(window->contentItem(), "timerRepeats");
        QVERIFY(minutes && minutes->isVisible() && repeats);
        const int before = minutes->property("value").toInt();
        clickItem(find(minutes, "glassNumberIncrease"));
        QCOMPARE(minutes->property("value").toInt(), before + 1);
        clickItem(find(minutes, "glassNumberDecrease"));
        QCOMPARE(minutes->property("value").toInt(), before);
        repeats->setProperty("value", 1);
        clickItem(find(repeats, "glassNumberDecrease"));
        QCOMPARE(repeats->property("value").toInt(), 1);
        clickItem(find(repeats, "glassNumberIncrease"));
        QCOMPARE(repeats->property("value").toInt(), 2);
        auto *numberText = find(minutes, "glassNumberText");
        QVERIFY(numberText);
        numberText->forceActiveFocus();
        QTest::keyClick(window, Qt::Key_A, Qt::ControlModifier);
        QTest::keyClick(window, Qt::Key_6);
        QTest::keyClick(window, Qt::Key_0);
        QTRY_COMPARE(minutes->property("value").toInt(), 60);
        QTest::keyClick(window, Qt::Key_Return);
        QTRY_COMPARE(minutes->property("value").toInt(), 60);
        auto typeNumber = [&](QQuickItem *spin, const QString &number)
        {
            auto *field = find(spin, "glassNumberText");
            QVERIFY(field);
            field->forceActiveFocus();
            QTest::keyClick(window, Qt::Key_A, Qt::ControlModifier);
            for (const auto ch : number)
                QTest::keyClick(window, static_cast<Qt::Key>(Qt::Key_0 + ch.digitValue()));
        };
        typeNumber(minutes, "37");
        QTRY_COMPARE(minutes->property("value").toInt(), 37);
        typeNumber(repeats, "4");
        QTRY_COMPARE(repeats->property("value").toInt(), 4);
        QVERIFY(find(repeats, "glassNumberText")->hasActiveFocus());
        auto *startTimer = find(window->contentItem(), "startTimerButton");
        QVERIFY(startTimer);
        clickItem(startTimer);
        const auto timerId = window->property("selectedId").toString();
        QCOMPARE(service.get(timerId)["timerMinutes"].toInt(), 37);
        QCOMPARE(service.get(timerId)["totalCycles"].toInt(), 4);
        QVERIFY(service.stop(timerId));
        typeNumber(repeats, "3");
        QTest::keyClick(window, Qt::Key_Return);
        QCOMPARE(repeats->property("value").toInt(), 3);
        QVERIFY(find(repeats, "glassNumberText")->hasActiveFocus());
        typeNumber(repeats, "0");
        clickItem(startTimer);
        QCOMPARE(service.get(timerId)["deadline"].toLongLong(), qint64(0));
        typeNumber(repeats, "2");
        clickItem(startTimer);
        QCOMPARE(service.get(timerId)["totalCycles"].toInt(), 2);
        QVERIFY(service.stop(timerId));
        window->resize(720, 520);
        window->setProperty("mobileEditor", true);
        QTest::qWait(80);
        window->grabWindow();
        clickItem(duration);
        QTRY_VERIFY(popup->property("visible").toBool());
        QTest::keyClick(window, Qt::Key_Escape);
        QTRY_VERIFY(!popup->property("visible").toBool());
        window->resize(1180, 820);
        QTest::qWait(80);
        auto *materialButton = find(window->contentItem(), "materialButton");
        auto *addButton = find(window->contentItem(), "addNoteButton");
        QVERIFY(materialButton && addButton);
        QVERIFY(materialButton->mapToScene(QPointF()).x() < addButton->mapToScene(QPointF()).x());
        auto *materialMenu = materialButton->findChild<QObject *>("materialMenu");
        QVERIFY(materialMenu);
        const auto originalBody = service.get(window->property("selectedId").toString())["body"];
        const auto originalId = window->property("selectedId");
        for (const auto &mode : QStringList{"frost", "liquid", "fluorescent", "porcelain", "porcelain"})
        {
            clickItem(materialButton);
            QTRY_VERIFY(materialMenu->property("visible").toBool());
            auto *option = find(window->contentItem(), "material_" + mode);
            QVERIFY(option);
            clickItem(option);
            QTRY_VERIFY(!materialMenu->property("visible").toBool());
            QCOMPARE(materials.mode(), mode);
            QCOMPARE(window->property("selectedId"), originalId);
            QCOMPARE(service.get(originalId.toString())["body"], originalBody);
            clickItem(materialButton);
            QTRY_VERIFY(materialMenu->property("visible").toBool());
            option = find(window->contentItem(), "material_" + mode);
            QVERIFY(option->property("checked").toBool());
            auto *theme = find(window->contentItem(), "theme_" + materials.theme());
            QVERIFY(theme && theme->property("checked").toBool());
            QTest::keyClick(window, Qt::Key_Escape);
            QTRY_VERIFY(!materialMenu->property("visible").toBool());
        }
        for (const auto &theme : QStringList{"light", "dark", "system"})
        {
            clickItem(materialButton);
            QTRY_VERIFY(materialMenu->property("visible").toBool());
            auto *option = find(window->contentItem(), "theme_" + theme);
            QVERIFY(option);
            clickItem(option);
            QTRY_VERIFY(!materialMenu->property("visible").toBool());
            QCOMPARE(materials.theme(), theme);
            clickItem(materialButton);
            QTRY_VERIFY(materialMenu->property("visible").toBool());
            QVERIFY(option->property("checked").toBool());
            auto *material = find(window->contentItem(), "material_porcelain");
            QVERIFY(material && material->property("checked").toBool());
            QTest::keyClick(window, Qt::Key_Escape);
            QTRY_VERIFY(!materialMenu->property("visible").toBool());
        }
        window->resize(900, 620);
        QTest::qWait(80);
        QVERIFY(materialButton->mapToScene(QPointF(materialButton->width(), 0)).x() <=
                addButton->mapToScene(QPointF()).x());
        WindowLifecycleChecks::verify(window, windowController);
        QVERIFY2(warnings.isEmpty(), qPrintable(warnings.join('\n')));
    }
};
int main(int argc, char **argv)
{
    qputenv("QT_MEDIA_BACKEND", "windows");
    QApplication app(argc, argv);
    QQuickWindow::setSceneGraphBackend("software");
    QQuickStyle::setStyle("Basic");
    SelectionTests tests;
    return QTest::qExec(&tests, argc, argv);
}
#include "tst_selection.moc"
