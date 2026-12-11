#include "FsmViewModel.h"
#include "FsmViewModelInternal.h"

#include <QClipboard>
#include <QDateTime>
#include <QDir>
#include <QGuiApplication>
#include <QRandomGenerator>
#include <QRegularExpression>
#include <QSettings>
#include <QTimer>
#include <QUuid>

#include <algorithm>

#include "CoreBridge.h"
#include "Derivation.h"
#include "FsmCodecs.h"
#include "FsmClosure.h"
#include "FsmHandout.h"
#include "FsmHandoutPdf.h"
#include "FsmConvert.h"
#include "FsmEquiv.h"
#include "FsmExercise.h"
#include "FsmFileStore.h"
#include "FsmGrammar.h"
#include "FsmLearn.h"
#include "FsmAnalyze.h"
#include "FsmMinimize.h"
#include "FsmNerode.h"
#include "FsmPump.h"
#include "FsmRegex.h"
#include "FsmTransduce.h"
#include "FsmToRegex.h"

// Persistence & codecs: save/load JSON, export (C++/DOT/JFLAP/TikZ/handout PDF), temp files, import (C++/DOT/JFLAP).

bool FsmViewModel::saveToFile(const QUrl &fileUrl, const QVariantMap &data)
{
    const bool ok = fsmstore::saveJson(fileUrl, data);
    appendLog(ok ? QStringLiteral("[save] wrote %1").arg(fsmstore::localPath(fileUrl))
                 : QStringLiteral("[save] cannot open %1").arg(fsmstore::localPath(fileUrl)));
    return ok;
}

QVariantMap FsmViewModel::loadFromFile(const QUrl &fileUrl)
{
    QString error;
    const QVariantMap map = fsmstore::loadJson(fileUrl, &error);
    if (!error.isEmpty()) {
        appendLog(QStringLiteral("[load] %1").arg(error));
        return {};
    }
    appendLog(QStringLiteral("[load] read %1").arg(fsmstore::localPath(fileUrl)));
    return map;
}

QString FsmViewModel::exportCpp(bool asEnum) const
{
    return fsmbridge::toQ(fsmcodecs::exportCpp(
        m_def, asEnum ? fsmcodecs::CppIdentity::Enum : fsmcodecs::CppIdentity::String));
}

QString FsmViewModel::exportDot() const
{
    return fsmbridge::toQ(fsmcodecs::exportDot(m_def));
}

QString FsmViewModel::exportJflap() const
{
    return fsmbridge::toQ(fsmcodecs::exportJflap(m_def));
}

QString FsmViewModel::exportTikz() const
{
    return fsmbridge::toQ(fsmcodecs::exportTikz(m_def));
}

bool FsmViewModel::exportHandoutPdf(const QUrl &fileUrl, const QString &title,
                                    const QString &diagramPngPath, bool includeAnalysis)
{
    const QString out = fsmstore::localPath(fileUrl);
    const QString html =
        fsmbridge::toQ(fsmhandout::buildHtml(m_def, fsmbridge::toStd(title), includeAnalysis));
    const bool ok = fsmhandout::writePdf(html, diagramPngPath, out);
    appendLog(ok ? QStringLiteral("[export] wrote handout %1").arg(out)
                 : QStringLiteral("[export] handout PDF failed: %1").arg(out));
    return ok;
}

QString FsmViewModel::tempFilePath(const QString &suffix) const
{
    const QString name = QStringLiteral("fsmstudio_%1.%2")
                             .arg(QUuid::createUuid().toString(QUuid::Id128), suffix);
    return QDir(QDir::tempPath()).filePath(name);
}

bool FsmViewModel::saveTextToFile(const QUrl &fileUrl, const QString &text)
{
    const bool ok = fsmstore::saveText(fileUrl, text);
    appendLog(ok ? QStringLiteral("[export] wrote %1").arg(fsmstore::localPath(fileUrl))
                 : QStringLiteral("[export] cannot open %1").arg(fsmstore::localPath(fileUrl)));
    return ok;
}

QString FsmViewModel::readTextFromFile(const QUrl &fileUrl)
{
    bool ok = false;
    const QString text = fsmstore::loadText(fileUrl, &ok);
    if (!ok)
        appendLog(QStringLiteral("[import] cannot open %1").arg(fsmstore::localPath(fileUrl)));
    return text;
}

QVariantMap FsmViewModel::importCpp(const QString &code) const
{
    return fsmbridge::actionsVar(fsmcodecs::importCpp(fsmbridge::toStd(code)));
}

QVariantMap FsmViewModel::importDot(const QString &code) const
{
    return fsmbridge::actionsVar(fsmcodecs::importDot(fsmbridge::toStd(code)));
}

QVariantMap FsmViewModel::importJflap(const QString &xml) const
{
    return fsmbridge::actionsVar(fsmcodecs::importJflap(fsmbridge::toStd(xml)));
}
