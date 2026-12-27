#include "MarkdownFormatter.h"
#include <QTextBlock>
#include <QTextCursor>
#include <QTextDocument>
QString MarkdownFormatter::render(const QString &source, bool dark) const
{
    QTextDocument doc;
    QFont bodyFont(QStringLiteral("Microsoft YaHei UI"));
    bodyFont.setPixelSize(15);
    doc.setDefaultFont(bodyFont);
    doc.setDefaultStyleSheet("pre {background-color:#f4f4f4;} code {font-family:Consolas;}");
    doc.setMarkdown(source, QTextDocument::MarkdownFeatures(QTextDocument::MarkdownDialectGitHub) |
                                QTextDocument::MarkdownNoHTML);
    for (auto block = doc.begin(); block.isValid(); block = block.next())
    {
        if (!block.blockFormat().hasProperty(QTextFormat::BlockCodeFence))
            continue;
        QTextCursor cursor(block);
        auto format = block.blockFormat();
        format.setBackground(QColor("#f4f4f4"));
        cursor.setBlockFormat(format);
        cursor.movePosition(QTextCursor::EndOfBlock, QTextCursor::KeepAnchor);
        QTextCharFormat code;
        code.setFontFamilies({QStringLiteral("Consolas")});
        code.setFontFixedPitch(true);
        code.setForeground(QColor("#30343b"));
        cursor.mergeCharFormat(code);
    }
    QList<int> images;
    QList<QTextCursor> links;
    for (auto block = doc.begin(); block.isValid(); block = block.next())
        for (auto it = block.begin(); !it.atEnd(); ++it)
        {
            const auto fragment = it.fragment();
            if (fragment.charFormat().isImageFormat())
                images.prepend(fragment.position());
            else if (fragment.charFormat().isAnchor() &&
                     !block.blockFormat().hasProperty(QTextFormat::BlockCodeFence))
            {
                QTextCursor link(&doc);
                link.setPosition(fragment.position());
                link.setPosition(fragment.position() + fragment.length(), QTextCursor::KeepAnchor);
                links.append(link);
            }
        }
    QTextCharFormat linkStyle;
    linkStyle.setForeground(QColor(dark ? "#a9d3ff" : "#2056ac"));
    for (auto &link : links)
        link.mergeCharFormat(linkStyle);
    for (int position : images)
    {
        QTextCursor cursor(&doc);
        cursor.setPosition(position);
        cursor.movePosition(QTextCursor::NextCharacter, QTextCursor::KeepAnchor);
        cursor.insertText(QStringLiteral("[图片]"));
    }
    return doc.toHtml();
}

