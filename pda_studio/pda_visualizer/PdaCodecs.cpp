#include "PdaCodecs.h"

#include <QHash>
#include <QRegularExpression>
#include <QRegularExpressionMatchIterator>
#include <QSet>

namespace pdacodecs {

namespace {

// Quote a label as a C++ std::string literal.
QString cppStr(const QString& s) { return QStringLiteral("\"%1\"").arg(s); }

QString acceptModeEnum(pdadef::AcceptMode m) {
  switch(m) {
    case pdadef::AcceptMode::EmptyStack: return QStringLiteral("pda::accept_mode::empty_stack");
    case pdadef::AcceptMode::Either: return QStringLiteral("pda::accept_mode::either");
    default: return QStringLiteral("pda::accept_mode::final_state");
  }
}

// Sanitise a display label into a valid, unique C++ identifier within `used`.
QString sanitiseIdent(const QString& label, QSet<QString>& used) {
  QString id;
  for(const QChar& c : label) {
    if(c.isLetterOrNumber() || c == QLatin1Char('_'))
      id += c;
    else
      id += QLatin1Char('_');
  }
  if(id.isEmpty()) id = QStringLiteral("_");
  if(id[0].isDigit()) id.prepend(QLatin1Char('_'));
  QString candidate = id;
  int n = 1;
  while(used.contains(candidate)) candidate = id + QString::number(++n);
  used.insert(candidate);
  return candidate;
}

// Build a display-label -> identifier map for one enum type, plus the enum + name()
// text. `typeName` is the C++ enum class name; `fnName` the name() helper.
struct EnumType {
  QHash<QString, QString> ident;  // label -> C++ identifier
  QString decl;                   // "enum class X { ... };\n" + name() table
};

EnumType buildEnum(const QString& typeName, const QString& fnName, const QStringList& labels) {
  EnumType e;
  QSet<QString> used;
  QStringList members, cases;
  for(const QString& label : labels) {
    const QString id = sanitiseIdent(label, used);
    e.ident.insert(label, id);
    members << id;
    cases << QStringLiteral("    case %1::%2: return %3;").arg(typeName, id, cppStr(label));
  }
  e.decl = QStringLiteral("enum class %1 { %2 };\n").arg(typeName, members.join(QStringLiteral(", ")));
  e.decl += QStringLiteral("inline const char* %1(%2 v) {\n  switch (v) {\n").arg(fnName, typeName);
  e.decl += cases.join(QLatin1Char('\n'));
  e.decl += QStringLiteral("\n  }\n  return \"\";\n}\n");
  return e;
}

}  // namespace

QString exportCpp(const pdadef::PdaDefinition& def, CppIdentity identity) {
  if(def.transitions.isEmpty()) return QString();

  if(identity == CppIdentity::Enum) {
    const EnumType st = buildEnum(QStringLiteral("State"), QStringLiteral("stateName"), def.states);
    const EnumType in = buildEnum(QStringLiteral("Input"), QStringLiteral("inputName"), def.inputAlphabet);
    const EnumType sk = buildEnum(QStringLiteral("Stack"), QStringLiteral("stackName"), def.stackAlphabet);

    auto stId = [&](const QString& s) { return QStringLiteral("State::%1").arg(st.ident.value(s, s)); };
    auto inId = [&](const QString& s) { return QStringLiteral("Input::%1").arg(in.ident.value(s, s)); };
    auto skId = [&](const QString& s) { return QStringLiteral("Stack::%1").arg(sk.ident.value(s, s)); };

    QString out;
    out += st.decl + in.decl + sk.decl + QLatin1Char('\n');
    out += QStringLiteral("pda::npda<State, Input, Stack> m;\n");
    out += QStringLiteral("m.start(%1).startStack(%2).acceptingBy(%3);\n")
               .arg(stId(def.initial), skId(def.initialStack), acceptModeEnum(def.acceptMode));
    for(const QString& a : def.accept) out += QStringLiteral("m.accept(%1);\n").arg(stId(a));
    for(const pdadef::Transition& t : def.transitions) {
      QStringList push;
      for(const QString& p : t.push) push << skId(p);
      const QString pushList = QStringLiteral("{%1}").arg(push.join(QStringLiteral(", ")));
      if(t.input.isEmpty())
        out += QStringLiteral("m.onEps(%1, %2, %3, %4);\n")
                   .arg(stId(t.from), skId(t.pop), stId(t.to), pushList);
      else
        out += QStringLiteral("m.on(%1, %2, %3, %4, %5);\n")
                   .arg(stId(t.from), inId(t.input), skId(t.pop), stId(t.to), pushList);
    }
    return out;
  }

  // String identity (default).
  QString out;
  out += QStringLiteral("pda::npda<std::string, std::string, std::string> m;\n");
  out += QStringLiteral("m.start(%1).startStack(%2).acceptingBy(%3);\n")
             .arg(cppStr(def.initial), cppStr(def.initialStack), acceptModeEnum(def.acceptMode));
  for(const QString& a : def.accept) out += QStringLiteral("m.accept(%1);\n").arg(cppStr(a));
  for(const pdadef::Transition& t : def.transitions) {
    QStringList push;
    for(const QString& p : t.push) push << cppStr(p);
    const QString pushList = QStringLiteral("{%1}").arg(push.join(QStringLiteral(", ")));
    if(t.input.isEmpty())
      out += QStringLiteral("m.onEps(%1, %2, %3, %4);\n")
                 .arg(cppStr(t.from), cppStr(t.pop), cppStr(t.to), pushList);
    else
      out += QStringLiteral("m.on(%1, %2, %3, %4, %5);\n")
                 .arg(cppStr(t.from), cppStr(t.input), cppStr(t.pop), cppStr(t.to), pushList);
  }
  return out;
}

QString exportDot(const pdadef::PdaDefinition& def) {
  QString out = QStringLiteral("digraph PDA {\n  rankdir=LR;\n  node [shape=circle];\n");
  // Accepting states first (shape override), then the initial marker.
  for(const QString& a : def.accept)
    out += QStringLiteral("  %1 [shape=doublecircle];\n").arg(cppStr(a));
  if(!def.initial.isEmpty()) {
    out += QStringLiteral("  __start [shape=point];\n");
    out += QStringLiteral("  __start -> %1;\n").arg(cppStr(def.initial));
  }
  // Group parallel transitions between the same (from, to) onto one labelled edge.
  QHash<QString, QStringList> grouped;
  QStringList order;
  for(const pdadef::Transition& t : def.transitions) {
    const QString key = t.from + QLatin1Char('\x1f') + t.to;
    if(!grouped.contains(key)) order << key;
    grouped[key] << pdadef::PdaDefinition::label(t);
  }
  for(const QString& key : order) {
    const int sep = key.indexOf(QLatin1Char('\x1f'));
    const QString from = key.left(sep);
    const QString to = key.mid(sep + 1);
    const QString label = grouped.value(key).join(QStringLiteral("\\n"));
    out += QStringLiteral("  %1 -> %2 [label=%3];\n").arg(cppStr(from), cppStr(to), cppStr(label));
  }
  out += QStringLiteral("}\n");
  return out;
}

QVariantMap importCpp(const QString& code) {
  QVariantMap result;
  QString initial, initialStack, acceptMode = QStringLiteral("0");
  QStringList accept, transitionLines;
  QSet<QString> states, inputs, stacks;

  // m.start("q0")
  static const QRegularExpression reStart(QStringLiteral("\\.start\\s*\\(\\s*\"([^\"]*)\"\\s*\\)"));
  // m.startStack("Z")
  static const QRegularExpression reStartStack(
      QStringLiteral("\\.startStack\\s*\\(\\s*\"([^\"]*)\"\\s*\\)"));
  // m.acceptingBy(pda::accept_mode::empty_stack)
  static const QRegularExpression reAcceptBy(
      QStringLiteral("\\.acceptingBy\\s*\\(\\s*pda::accept_mode::(\\w+)\\s*\\)"));
  // m.accept("qf")
  static const QRegularExpression reAccept(QStringLiteral("\\.accept\\s*\\(\\s*\"([^\"]*)\"\\s*\\)"));
  // m.on("from","input","pop","to",{...})
  static const QRegularExpression reOn(QStringLiteral(
      "\\.on\\s*\\(\\s*\"([^\"]*)\"\\s*,\\s*\"([^\"]*)\"\\s*,\\s*\"([^\"]*)\"\\s*,\\s*\"([^\"]*)\"\\s*,\\s*\\{([^}]*)\\}"));
  // m.onEps("from","pop","to",{...})
  static const QRegularExpression reOnEps(QStringLiteral(
      "\\.onEps\\s*\\(\\s*\"([^\"]*)\"\\s*,\\s*\"([^\"]*)\"\\s*,\\s*\"([^\"]*)\"\\s*,\\s*\\{([^}]*)\\}"));
  // "a", "b"  (push-list items)
  static const QRegularExpression rePushItem(QStringLiteral("\"([^\"]*)\""));

  auto m = reStart.match(code);
  if(m.hasMatch()) { initial = m.captured(1); states.insert(initial); }
  m = reStartStack.match(code);
  if(m.hasMatch()) { initialStack = m.captured(1); stacks.insert(initialStack); }
  m = reAcceptBy.match(code);
  if(m.hasMatch()) {
    const QString mode = m.captured(1);
    if(mode == QStringLiteral("empty_stack")) acceptMode = QStringLiteral("1");
    else if(mode == QStringLiteral("either")) acceptMode = QStringLiteral("2");
    else acceptMode = QStringLiteral("0");
  }
  auto accIt = reAccept.globalMatch(code);
  while(accIt.hasNext()) {
    const QString a = accIt.next().captured(1);
    // Skip acceptingBy / startStack false positives: reAccept won't match those
    // (they aren't ".accept("), so this is just the accept-state list.
    if(!accept.contains(a)) { accept << a; states.insert(a); }
  }

  auto pushList = [&](const QString& body) {
    QStringList items;
    auto it = rePushItem.globalMatch(body);
    while(it.hasNext()) { const QString s = it.next().captured(1); items << s; stacks.insert(s); }
    return items;
  };

  auto onIt = reOn.globalMatch(code);
  while(onIt.hasNext()) {
    const auto mm = onIt.next();
    const QString from = mm.captured(1), input = mm.captured(2), pop = mm.captured(3),
                  to = mm.captured(4);
    states.insert(from); states.insert(to); inputs.insert(input); stacks.insert(pop);
    const QStringList push = pushList(mm.captured(5));
    transitionLines << QStringLiteral("%1, %2, %3 -> %4, %5")
                           .arg(from, input, pop, to, push.join(QLatin1Char(' ')));
  }
  auto epsIt = reOnEps.globalMatch(code);
  while(epsIt.hasNext()) {
    const auto mm = epsIt.next();
    const QString from = mm.captured(1), pop = mm.captured(2), to = mm.captured(3);
    states.insert(from); states.insert(to); stacks.insert(pop);
    const QStringList push = pushList(mm.captured(4));
    transitionLines << QStringLiteral("%1, -, %2 -> %3, %4")
                           .arg(from, pop, to, push.join(QLatin1Char(' ')));
  }

  if(transitionLines.isEmpty()) return result;  // nothing recognisable

  result[QStringLiteral("states")] = QStringList(states.begin(), states.end()).join(QStringLiteral(", "));
  result[QStringLiteral("input")] = QStringList(inputs.begin(), inputs.end()).join(QStringLiteral(", "));
  result[QStringLiteral("stack")] = QStringList(stacks.begin(), stacks.end()).join(QStringLiteral(", "));
  result[QStringLiteral("transitions")] = transitionLines.join(QLatin1Char('\n'));
  result[QStringLiteral("initial")] = initial;
  result[QStringLiteral("initialStack")] = initialStack;
  result[QStringLiteral("accept")] = accept.join(QStringLiteral(", "));
  result[QStringLiteral("acceptMode")] = acceptMode;
  return result;
}

}  // namespace pdacodecs
