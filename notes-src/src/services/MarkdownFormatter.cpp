#include "MarkdownFormatter.h"
#include <QClipboard>
#include <QGuiApplication>
#include <QRegularExpression>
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
namespace
{
QString highlight(const QString &source, const QString &lang, bool dark)
{
    const bool cpp = lang == "cpp" || lang == "c++" || lang == "c";
    const bool shell = lang == "bash" || lang == "shell" || lang == "sh" || lang == "git";
    const bool ps = lang == "powershell" || lang == "ps1" || lang == "pwsh";
    if (!cpp && !shell && !ps)
        return source.toHtmlEscaped();
    const QString comment = cpp ? R"(//[^\n]*|/\*[\s\S]*?\*/|#[^\n]*)" : R"(#[^\n]*)";
    const QString keywords =
        cpp ? R"(\b(?:auto|bool|break|case|char|class|const|constexpr|continue|double|else|enum|false|float|for|if|int|long|namespace|new|nullptr|private|protected|public|return|sizeof|static|struct|switch|template|true|typename|using|void|while|std)\b)"
        : ps
            ? R"(\b(?:if|else|foreach|for|while|return|function|param|try|catch|throw|[a-z]+-[a-z]+)\b)"
            : R"(\b(?:git|cd|echo|export|if|then|else|fi|for|do|done|sudo|ls|mkdir|grep|curl|status|commit|log|add|push|pull|diff|branch|checkout|clone|fetch|merge)\b)";
    const QRegularExpression tokens(
        comment + R"(|"(?:\\.|[^"\\\n])*"|'(?:\\.|[^'\\\n])*'|\$[\w:]+|\b\d+(?:\.\d+)?\b|)" +
            keywords,
        QRegularExpression::CaseInsensitiveOption);
    QString html;
    qsizetype pos = 0;
    auto matches = tokens.globalMatch(source);
    while (matches.hasNext())
    {
        const auto match = matches.next();
        const auto word = match.captured();
        html += source.mid(pos, match.capturedStart() - pos).toHtmlEscaped();
        const auto first = word.front();
        const char *color = dark ? "#9dc5ff" : "#2056ac";
        if (first == '#' || first == '/')
            color = dark ? "#9eb5aa" : "#506e61";
        else if (first == '"' || first == '\'')
            color = dark ? "#a8dfa7" : "#267045";
        else if (first.isDigit() || first == '$')
            color = dark ? "#dfb5ff" : "#7d3bb2";
        html +=
            QStringLiteral("<span style=\"color:%1\">%2</span>").arg(color, word.toHtmlEscaped());
        pos = match.capturedEnd();
    }
    return html + source.mid(pos).toHtmlEscaped();
}
} // namespace
QVariantList MarkdownFormatter::blocks(const QString &source, bool dark) const
{
    static const QRegularExpression fence(R"(^ {0,3}(`{3,}|~{3,})\s*([^\s`]*)[^\n]*$)");
    static const QRegularExpression media(
        R"(^!?\[[^\]]*\]\(media/([a-f0-9]{64}\.(?:png|jpg|jpeg|gif|bmp|mp4|wmv))\)$)");
    QVariantList rows;
    QStringList prose, code;
    QString marker, language;
    auto flush = [&]
    {
        if (!prose.isEmpty())
        {
            rows.append(QVariantMap{{"type", "text"}, {"html", render(prose.join('\n'), dark)}});
            prose.clear();
        }
    };
    const auto lines = source.split('\n');
    for (const auto &line : lines)
    {
        if (!marker.isEmpty())
        {
            const auto trimmed = line.trimmed();
            if (trimmed.startsWith(marker) && trimmed.count(marker.front()) == trimmed.size())
            {
                const auto text = code.join('\n');
                rows.append(QVariantMap{{"type", "code"},
                                        {"language", language},
                                        {"code", text},
                                        {"html", "<pre style=\"font-family:Consolas\">" +
                                                     highlight(text, language, dark) + "</pre>"}});
                marker.clear();
                code.clear();
            }
            else
                code.append(line);
            continue;
        }
        const auto start = fence.match(line);
        const auto asset = media.match(line.trimmed());
        if (start.hasMatch())
        {
            flush();
            marker = start.captured(1);
            language = start.captured(2).toLower();
        }
        else if (asset.hasMatch())
        {
            flush();
            const auto key = asset.captured(1);
            rows.append(QVariantMap{
                {"type", key.endsWith(".mp4") || key.endsWith(".wmv") ? "video" : "image"},
                {"key", key}});
        }
        else
            prose.append(line);
    }
    if (!marker.isEmpty())
    {
        prose.append(marker + language);
        prose.append(code);
    }
    flush();
    return rows;
}
void MarkdownFormatter::copyCode(const QString &code) const
{
    QGuiApplication::clipboard()->setText(code);
}
QVariantList MarkdownFormatter::matches(const QString &text, const QString &needle) const
{
    QVariantList result;
    if (needle.isEmpty())
        return result;
    qsizetype offset = 0;
    while ((offset = text.indexOf(needle, offset, Qt::CaseInsensitive)) >= 0)
    {
        result.append(int(offset));
        offset += needle.size();
    }
    return result;
}
