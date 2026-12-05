#include "FsmFileStore.h"

#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMetaType>

namespace fsmstore {

QString localPath(const QUrl &fileUrl)
{
    return fileUrl.isLocalFile() ? fileUrl.toLocalFile() : fileUrl.toString();
}

bool saveJson(const QUrl &fileUrl, const QVariantMap &data)
{
    QFile f(localPath(fileUrl));
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate))
        return false;
    const QByteArray bytes = QJsonDocument::fromVariant(data).toJson(QJsonDocument::Indented);
    if (f.write(bytes) != bytes.size() || !f.flush()) {
        f.close();
        return false;
    }
    f.close();
    return f.error() == QFileDevice::NoError;
}

QVariantMap loadJson(const QUrl &fileUrl, QString *error)
{
    const QString path = localPath(fileUrl);
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) {
        if (error)
            *error = QStringLiteral("cannot open %1").arg(path);
        return {};
    }
    const QByteArray bytes = f.readAll();
    f.close();
    QJsonParseError err;
    const QJsonDocument doc = QJsonDocument::fromJson(bytes, &err);
    if (err.error != QJsonParseError::NoError || !doc.isObject()) {
        if (error)
            *error = QStringLiteral("invalid file: %1").arg(err.errorString());
        return {};
    }

    const QVariantMap map = doc.object().toVariantMap();
    if (!map.contains(QStringLiteral("definition"))) {
        if (error)
            *error = QStringLiteral("invalid file: missing definition object");
        return {};
    }
    const QVariant defValue = map.value(QStringLiteral("definition"));
    if (!defValue.isValid() || defValue.userType() != QMetaType::QVariantMap) {
        if (error)
            *error = QStringLiteral("invalid file: definition must be an object");
        return {};
    }

    const QVariantMap definition = defValue.toMap();
    static const QStringList textKeys{QStringLiteral("symbols"),
                                      QStringLiteral("states"),
                                      QStringLiteral("transitions"),
                                      QStringLiteral("initial"),
                                      QStringLiteral("accept"),
                                      QStringLiteral("actions")};
    for (const QString &key : textKeys) {
        if (definition.contains(key)) {
            const QVariant value = definition.value(key);
            if (value.userType() != QMetaType::QString) {
                if (error)
                    *error = QStringLiteral("invalid file: definition.%1 must be a string").arg(key);
                return {};
            }
        }
    }

    if (error)
        error->clear();
    return map;
}

bool saveText(const QUrl &fileUrl, const QString &text)
{
    QFile f(localPath(fileUrl));
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate))
        return false;
    const QByteArray bytes = text.toUtf8();
    if (f.write(bytes) != bytes.size() || !f.flush()) {
        f.close();
        return false;
    }
    f.close();
    return f.error() == QFileDevice::NoError;
}

QString loadText(const QUrl &fileUrl, bool *ok)
{
    QFile f(localPath(fileUrl));
    if (!f.open(QIODevice::ReadOnly | QIODevice::Text)) {
        if (ok)
            *ok = false;
        return QString();
    }
    const QString text = QString::fromUtf8(f.readAll());
    f.close();
    if (ok)
        *ok = true;
    return text;
}

} // namespace fsmstore
