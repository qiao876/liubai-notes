#include "MarkdownFormatter.h"
#include <QTextBlock>
#include <QTextCursor>
#include <QTextDocument>
QString MarkdownFormatter::render(const QString &source) const
{
    QTextDocument doc;
    QFont bodyFont(QStringLiteral("Microsoft YaHei UI"));
    bodyFont.setPixelSize(15);
    doc.setDefaultFont(bodyFont);
    doc.setDefaultStyleSheet(
        "pre {background-color:#f4f4f4;} code {font-family:Consolas;} a {color:#66768a;}");
    doc.setMarkdown(source, QTextDocument::MarkdownFeatures(QTextDocument::MarkdownDialectGitHub) | QTextDocument::MarkdownNoHTML);
    for (auto block = doc.begin(); block.isValid(); block = block.next()) {
        if (!block.blockFormat().hasProperty(QTextFormat::BlockCodeFence)) continue;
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
    for (auto block = doc.begin(); block.isValid(); block = block.next())
        for (auto it = block.begin(); !it.atEnd(); ++it)
        {
            const auto fragment = it.fragment();
            if (fragment.charFormat().isImageFormat())
                images.prepend(fragment.position());
        }
    for (int position : images)
    {
        QTextCursor cursor(&doc);
        cursor.setPosition(position);
        cursor.movePosition(QTextCursor::NextCharacter, QTextCursor::KeepAnchor);
        cursor.insertText(QStringLiteral("[图片]"));
    }
    return doc.toHtml();
}

