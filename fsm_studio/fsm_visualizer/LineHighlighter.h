#pragma once

#include <QColor>
#include <QObject>
#include <QQuickTextDocument>
#include <QSet>
#include <QSyntaxHighlighter>
#include <QVariantList>
#include <QtQmlIntegration>

// A QML-instantiable syntax highlighter that draws a wavy underline under chosen
// lines of a TextArea's document: red for `errorLines`, amber for `warningLines`
// (error wins when a line is in both). Used by the Build form to mark the exact
// transition/action lines a validation diagnostic refers to.
//
// Bind `textDocument` to the TextArea's `textDocument` and the line lists to the
// view-model's per-field diagnostic lines. Lines are 0-based and match the
// document's block numbers (one block per text line).
class LineHighlighter : public QSyntaxHighlighter {
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(QQuickTextDocument* textDocument READ textDocument WRITE setTextDocument NOTIFY
                   textDocumentChanged)
    Q_PROPERTY(QVariantList errorLines READ errorLines WRITE setErrorLines NOTIFY linesChanged)
    Q_PROPERTY(QVariantList warningLines READ warningLines WRITE setWarningLines NOTIFY linesChanged)

 public:
    explicit LineHighlighter(QObject* parent = nullptr);

    QQuickTextDocument* textDocument() const { return m_quickDoc; }
    void setTextDocument(QQuickTextDocument* doc);

    QVariantList errorLines() const { return m_errorList; }
    void setErrorLines(const QVariantList& lines);
    QVariantList warningLines() const { return m_warningList; }
    void setWarningLines(const QVariantList& lines);

 signals:
    void textDocumentChanged();
    void linesChanged();

 protected:
    void highlightBlock(const QString& text) override;

 private:
    static QSet<int> toSet(const QVariantList& lines);

    QQuickTextDocument* m_quickDoc = nullptr;
    QVariantList m_errorList, m_warningList;  // kept for the property getters
    QSet<int> m_errorLines, m_warningLines;   // fast lookup in highlightBlock
};
