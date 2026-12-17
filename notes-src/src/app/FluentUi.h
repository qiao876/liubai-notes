#pragma once

#include <QCoreApplication>
#include <QQmlEngine>

inline void configureFluentUi(QQmlEngine &engine)
{
    engine.addImportPath(QCoreApplication::applicationDirPath() + "/qml");
    // Upstream factories return process-wide singletons. Keep each engine from
    // deleting them; the next engine must receive the same live instance.
    for (const auto *name : {"FluApp", "FluTheme", "FluTextStyle", "FluColors", "FluTools"})
    {
        if (auto *object = engine.singletonInstance<QObject *>("FluentUI", name))
            QQmlEngine::setObjectOwnership(object, QQmlEngine::CppOwnership);
    }
}
