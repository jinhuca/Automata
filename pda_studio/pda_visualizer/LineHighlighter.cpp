#include "LineHighlighter.h"

#include <QQuickTextDocument>
#include <QTextCharFormat>

LineHighlighter::LineHighlighter(QObject* parent) : QSyntaxHighlighter(parent) {}

void LineHighlighter::setTextDocument(QQuickTextDocument* doc)
{
    if (m_quickDoc == doc)
        return;
    m_quickDoc = doc;
    // Re-parent the underlying QTextDocument onto this highlighter; passing
    // nullptr detaches cleanly when the TextArea goes away.
    setDocument(doc ? doc->textDocument() : nullptr);
    emit textDocumentChanged();
}

QSet<int> LineHighlighter::toSet(const QVariantList& lines)
{
    QSet<int> out;
    out.reserve(lines.size());
    for (const QVariant& v : lines) {
        bool ok = false;
        const int n = v.toInt(&ok);
        if (ok && n >= 0)
            out.insert(n);
    }
    return out;
}

void LineHighlighter::setErrorLines(const QVariantList& lines)
{
    m_errorList = lines;
    m_errorLines = toSet(lines);
    emit linesChanged();
    rehighlight();
}

void LineHighlighter::setWarningLines(const QVariantList& lines)
{
    m_warningList = lines;
    m_warningLines = toSet(lines);
    emit linesChanged();
    rehighlight();
}

void LineHighlighter::highlightBlock(const QString& text)
{
    const int line = currentBlock().blockNumber();
    QColor colour;
    if (m_errorLines.contains(line))
        colour = QColor(QStringLiteral("#b91c1c"));  // matches the Build error accent
    else if (m_warningLines.contains(line))
        colour = QColor(QStringLiteral("#f59e0b"));  // matches the Build warning accent
    else
        return;

    QTextCharFormat fmt;
    fmt.setUnderlineStyle(QTextCharFormat::WaveUnderline);
    fmt.setUnderlineColor(colour);
    setFormat(0, text.length(), fmt);
}
