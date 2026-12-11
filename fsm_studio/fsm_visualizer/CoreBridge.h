#pragma once

// Qt<->std boundary for the pure-std FSM core (src/core, consumed via generated
// header twins). The core is Qt-free; the view-model is Qt. This header holds the
// small conversions the view-model applies at that seam: QString<->std::string,
// QStringList<->std::vector<std::string>, the QML-facing QVariant mirrors that
// used to live on the core value types (transition list, entry/exit action maps,
// fired edges), and the Derivation->QVariantList bridge that used to live in
// Derivation.h. All inline (header included by several TUs).

#include <QList>
#include <QString>
#include <QStringList>
#include <QVariantList>
#include <QVariantMap>

#include <map>
#include <string>
#include <vector>

#include "Derivation.h"
#include "FsmDefinition.h"

namespace fsmbridge {

inline QString toQ(const std::string& s) { return QString::fromStdString(s); }

inline QStringList toQ(const std::vector<std::string>& v) {
  QStringList out;
  out.reserve(static_cast<int>(v.size()));
  for (const std::string& s : v) out << QString::fromStdString(s);
  return out;
}

inline std::string toStd(const QString& s) { return s.toStdString(); }

inline std::vector<std::string> toStd(const QStringList& v) {
  std::vector<std::string> out;
  out.reserve(static_cast<std::size_t>(v.size()));
  for (const QString& s : v) out.push_back(s.toStdString());
  return out;
}

// [{from, symbol, to}, …] — the QML mirror the core no longer carries. Shared by
// the definition's transition list, derivation-step edges and fired edges.
inline QVariantList edgesVar(const std::vector<fsmdef::Transition>& tr) {
  QVariantList out;
  out.reserve(static_cast<int>(tr.size()));
  for (const fsmdef::Transition& t : tr) {
    QVariantMap m;
    m[QStringLiteral("from")] = toQ(t.from);
    m[QStringLiteral("symbol")] = toQ(t.sym);
    m[QStringLiteral("to")] = toQ(t.to);
    out.push_back(m);
  }
  return out;
}

inline QVariantList transitionsVar(const fsmdef::FsmDefinition& def) {
  return edgesVar(def.tr);
}

// { state: action } — mirror of the entry/exit action maps.
inline QVariantMap actionsVar(const std::map<std::string, std::string>& m) {
  QVariantMap out;
  for (const auto& [state, action] : m) out[toQ(state)] = toQ(action);
  return out;
}

// A list of state-sets (e.g. the active-set path), each as a QStringList.
inline QList<QStringList> toQLists(const std::vector<std::vector<std::string>>& v) {
  QList<QStringList> out;
  out.reserve(static_cast<int>(v.size()));
  for (const std::vector<std::string>& r : v) out.push_back(toQ(r));
  return out;
}

// std::map lookup with QString key and Qt's "empty on miss" semantics.
inline QString mapValue(const std::map<std::string, std::string>& m, const QString& key) {
  const auto it = m.find(key.toStdString());
  return it == m.end() ? QString() : toQ(it->second);
}

// Qt-friendly wrapper over fsmdef::parseDefinition (converts the form fields).
inline fsmdef::ParseResult parseDefinition(const QString& symbols, const QString& states,
                                           const QString& transitions, const QString& initial,
                                           const QString& accept, const QString& actions,
                                           bool strict = false) {
  return fsmdef::parseDefinition(toStd(symbols), toStd(states), toStd(transitions),
                                 toStd(initial), toStd(accept), toStd(actions), strict);
}

}  // namespace fsmbridge

// The Derivation -> QML model bridge. Lives here (Qt side) rather than in the
// pure-std derivation module; callers still spell it fsmderiv::toVariant(...).
namespace fsmderiv {

inline QVariantMap stepToVariant(const Step& s) {
  QVariantMap m;
  m[QStringLiteral("title")] = fsmbridge::toQ(s.title);
  m[QStringLiteral("detail")] = fsmbridge::toQ(s.detail);
  m[QStringLiteral("columns")] = fsmbridge::toQ(s.columns);
  QVariantList rows;
  rows.reserve(static_cast<int>(s.rows.size()));
  for (const std::vector<std::string>& r : s.rows)
    rows.push_back(fsmbridge::toQ(r));  // QStringList -> QVariant (a JS array in QML)
  m[QStringLiteral("rows")] = rows;
  QVariantList classes;
  classes.reserve(static_cast<int>(s.classes.size()));
  for (const std::vector<std::string>& c : s.classes)
    classes.push_back(fsmbridge::toQ(c));
  m[QStringLiteral("classes")] = classes;
  m[QStringLiteral("edges")] = fsmbridge::edgesVar(s.edges);
  return m;
}

inline QVariantList toVariant(const Derivation& d) {
  QVariantList out;
  out.reserve(static_cast<int>(d.size()));
  for (const Step& s : d) out.push_back(stepToVariant(s));
  return out;
}

}  // namespace fsmderiv
