#pragma once
#include <QObject>
#include <QVariantList>
class MarkdownFormatter final : public QObject
{
    Q_OBJECT
  public:
    using QObject::QObject;
    Q_INVOKABLE QString render(const QString &source, bool dark = false) const;
    Q_INVOKABLE QVariantList blocks(const QString &source, bool dark) const;
    Q_INVOKABLE void copyCode(const QString &code) const;
    Q_INVOKABLE QVariantList matches(const QString &text, const QString &needle) const;
};
