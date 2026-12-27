#pragma once
#include <QObject>
class MarkdownFormatter final : public QObject
{
    Q_OBJECT
  public:
    using QObject::QObject;
    Q_INVOKABLE QString render(const QString &source, bool dark = false) const;
};
