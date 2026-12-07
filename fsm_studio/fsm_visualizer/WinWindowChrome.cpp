#include "WinWindowChrome.h"

#include <QWindow>

#ifdef Q_OS_WIN
#include <QCoreApplication>
#include <QHash>
#include <QSet>

#include <windows.h>

namespace {
// HWNDs we manage -> their QWindow, so the native event filter only acts on our
// windows (dialogs/popups keep their default frame) and can map a message back to
// the QWindow for the maximizedChanged signal.
QHash<HWND, QWindow*> g_managed;
bool g_installed = false;

// Manual maximize state: windows we've sized to their monitor's work area, and the
// normal rect to restore to. We maximize by setting geometry directly (not the
// native maximized state) so it lands on the window's CURRENT monitor and Qt can't
// re-place it on a stale QScreen. g_suppressSize gates the WM_SIZE handler during
// our own SetWindowPos so it doesn't fight the maximizedChanged we emit explicitly.
QSet<HWND> g_maxed;
QHash<HWND, RECT> g_restoreRect;
bool g_suppressSize = false;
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
      // Ignore minimize (keeps the prior maximized state for when it restores), and
      // ignore our own manual-maximize resizes (toggleMaximize emits explicitly).
      if (!g_suppressSize) {
        if (msg->wParam == SIZE_MAXIMIZED)
          emit maximizedChanged(it.value(), true);
        else if (msg->wParam == SIZE_RESTORED)
          emit maximizedChanged(it.value(), false);
      }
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

bool WindowChrome::toggleMaximize(QObject* window) {
  auto* w = qobject_cast<QWindow*>(window);
  if (!w)
    return false;
  HWND hwnd = reinterpret_cast<HWND>(w->winId());
  if (!hwnd)
    return false;

  // Natively maximized (e.g. via Win+Up): let the OS restore it.
  if (IsZoomed(hwnd)) {
    ShowWindow(hwnd, SW_RESTORE);
    return true;
  }

  // Already maximized by us: put it back to the saved normal rect.
  if (g_maxed.contains(hwnd)) {
    const RECT r = g_restoreRect.value(hwnd);
    g_maxed.remove(hwnd);
    g_suppressSize = true;
    SetWindowPos(hwnd, nullptr, r.left, r.top, r.right - r.left, r.bottom - r.top,
                 SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED);
    g_suppressSize = false;
    emit maximizedChanged(window, false);
    return true;
  }

  // Maximize to the work area of the monitor the window is actually on (computed
  // from its real rect, so a dragged-to-another-screen window maximizes there).
  // We set geometry directly rather than entering the native maximized state, so
  // Qt doesn't re-place it on a stale QScreen.
  HMONITOR mon = MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST);
  MONITORINFO mi{};
  mi.cbSize = sizeof(mi);
  if (!GetMonitorInfo(mon, &mi))
    return false;
  GetWindowRect(hwnd, &g_restoreRect[hwnd]);
  const RECT wr = mi.rcWork;
  g_maxed.insert(hwnd);
  g_suppressSize = true;
  SetWindowPos(hwnd, nullptr, wr.left, wr.top, wr.right - wr.left, wr.bottom - wr.top,
               SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED);
  g_suppressSize = false;
  emit maximizedChanged(window, true);
  return true;
}

#else  // non-Windows: snapping is the window manager's job already.

bool WindowChrome::nativeEventFilter(const QByteArray&, void*, qintptr*) { return false; }
void WindowChrome::enableSnap(QObject*) {}
bool WindowChrome::toggleMaximize(QObject*) { return false; }  // let QML use showMaximized

#endif
