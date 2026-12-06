#include "WinWindowChrome.h"

#include <QWindow>

#ifdef Q_OS_WIN
#include <QCoreApplication>
#include <QHash>

#include <windows.h>

namespace {
// HWNDs we manage -> their QWindow, so the native event filter only acts on our
// windows (dialogs/popups keep their default frame) and can map a message back to
// the QWindow for the maximizedChanged signal.
QHash<HWND, QWindow*> g_managed;
bool g_installed = false;
}  // namespace

bool WindowChrome::nativeEventFilter(const QByteArray& type, void* message, qintptr* result) {
  if (type != QByteArrayLiteral("windows_generic_MSG"))
    return false;
  MSG* msg = static_cast<MSG*>(message);
  auto it = g_managed.constFind(msg->hwnd);
  if (it == g_managed.constEnd())
    return false;

  switch (msg->message) {
    case WM_NCCALCSIZE:
      if (msg->wParam) {
        // Client area == window rect: no native non-client frame is reserved, so no
        // title bar/border is drawn (the window stays visually frameless).
        *result = 0;
        return true;
      }
      break;

    case WM_GETMINMAXINFO: {
      HMONITOR mon = MonitorFromWindow(msg->hwnd, MONITOR_DEFAULTTONEAREST);
      MONITORINFO mi{};
      mi.cbSize = sizeof(mi);
      if (GetMonitorInfo(mon, &mi)) {
        auto* mmi = reinterpret_cast<MINMAXINFO*>(msg->lParam);
        const RECT work = mi.rcWork;     // monitor minus the taskbar
        const RECT full = mi.rcMonitor;  // whole monitor
        mmi->ptMaxPosition.x = work.left - full.left;
        mmi->ptMaxPosition.y = work.top - full.top;
        mmi->ptMaxSize.x = work.right - work.left;
        mmi->ptMaxSize.y = work.bottom - work.top;
        *result = 0;
        return true;
      }
      break;
    }

    case WM_SIZE:
      // Report true maximize/restore so the custom maximize button stays in sync.
      // Ignore minimize (keeps the prior maximized state for when it restores).
      if (msg->wParam == SIZE_MAXIMIZED)
        emit maximizedChanged(it.value(), true);
      else if (msg->wParam == SIZE_RESTORED)
        emit maximizedChanged(it.value(), false);
      break;  // don't consume — Qt still needs WM_SIZE

    default:
      break;
  }
  return false;
}

void WindowChrome::enableSnap(QObject* window) {
  auto* w = qobject_cast<QWindow*>(window);
  if (!w)
    return;
  HWND hwnd = reinterpret_cast<HWND>(w->winId());  // forces native handle creation
  if (!hwnd)
    return;

  if (!g_installed) {
    QCoreApplication::instance()->installNativeEventFilter(this);
    g_installed = true;
  }
  g_managed.insert(hwnd, w);

  // Re-add the native styles Windows requires to offer snapping, on top of the
  // frameless window's styles. The non-client frame they would normally draw is
  // suppressed by the WM_NCCALCSIZE handler above.
  LONG_PTR style = GetWindowLongPtr(hwnd, GWL_STYLE);
  style |= WS_THICKFRAME | WS_CAPTION | WS_MAXIMIZEBOX | WS_MINIMIZEBOX | WS_SYSMENU;
  SetWindowLongPtr(hwnd, GWL_STYLE, style);

  // Recompute the frame now (fires WM_NCCALCSIZE) without moving/resizing/restacking.
  SetWindowPos(hwnd, nullptr, 0, 0, 0, 0,
               SWP_FRAMECHANGED | SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
}

#else  // non-Windows: snapping is the window manager's job already.

bool WindowChrome::nativeEventFilter(const QByteArray&, void*, qintptr*) { return false; }
void WindowChrome::enableSnap(QObject*) {}

#endif
