#pragma once

#include <QStringList>

// Headless / command-line mode for FSM Studio. Entered when the process is launched
// with --headless; drives the QtCore-only core libraries (fsmdef / fsmanalyze /
// fsmcodecs / fsmstore) with no window, no QML and no QtGui, so experiments are
// scriptable and reproducible. Pure text in, text/files out.
namespace fsmheadless {

// Run the headless command described by `args` (the full argument list, incl. the
// program name). Returns a process exit code: 0 on success, 2 on a usage / load /
// parse error. See --help for the supported options.
int run(const QStringList& args);

}  // namespace fsmheadless
