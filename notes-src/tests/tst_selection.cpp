#include "WindowLifecycleChecks.h"
#include "app/FluentUi.h"
#include "app/WindowController.h"
#include "services/MarkdownFormatter.h"
#include "services/MaterialSettings.h"
#include "services/NoteService.h"
#include <QApplication>
#include <QJSValue>
#include <QQmlApplicationEngine>
#include <QQuickItem>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QTextDocument>
#include <QtTest>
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
        for (const auto &mode : QStringList{"frost", "liquid", "porcelain", "porcelain"})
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
    QApplication app(argc, argv);
    QQuickWindow::setSceneGraphBackend("software");
    QQuickStyle::setStyle("Basic");
    SelectionTests tests;
    return QTest::qExec(&tests, argc, argv);
}
#include "tst_selection.moc"
