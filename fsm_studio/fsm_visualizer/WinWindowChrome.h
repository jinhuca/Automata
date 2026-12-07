#pragma once

#include <QAbstractNativeEventFilter>
#include <QObject>
#include <QtQmlIntegration>

class QWindow;

// Windows-only helper that lets a frameless QML window still take part in native
// window management — Aero Snap, the Win+Arrow keyboard snaps, Windows 11 snap
// layouts, and maximizing to the monitor work area. A frameless window
// (Qt.FramelessWindowHint) drops the WS_THICKFRAME / WS_MAXIMIZEBOX styles the OS
// requires to offer those, so this re-adds them and strips the non-client frame
// again via a WM_NCCALCSIZE / WM_GETMINMAXINFO native event filter — keeping the
// custom title bar while restoring the native behaviour. It also reports the real
// maximized state (maximizedChanged) so a custom maximize button can stay in sync
// when the window is maximized/restored natively (Win+Up, drag-to-top, snap).
// A no-op off Windows.
//
// Exposed to QML as the `WindowChrome` singleton; StudioWindow calls
// enableSnap(window) once the window is shown and binds to maximizedChanged.
class WindowChrome : public QObject, public QAbstractNativeEventFilter {
  Q_OBJECT
  QML_ELEMENT
  QML_SINGLETON

 public:
  explicit WindowChrome(QObject* parent = nullptr) : QObject(parent) {}

  // Enable native snapping for `window` (a top-level QQuickWindow). Call after the
  // window first becomes visible so its native handle exists; safe to call again.
  Q_INVOKABLE void enableSnap(QObject* window);

  // Maximize/restore `window` through the native path so it lands on the monitor the
  // window is actually on (Qt's showMaximized() can target a stale QScreen after the
  // window is dragged across monitors). Returns true if it handled it (Windows); the
  // caller should fall back to Qt's showMaximized/showNormal when false (non-Windows).
  Q_INVOKABLE bool toggleMaximize(QObject* window);

  bool nativeEventFilter(const QByteArray& type, void* message, qintptr* result) override;

 signals:
  // Emitted when a managed window is maximized or restored (including natively, via
  // Win+Up / drag-to-top / snap), so the custom title bar's maximize button can
  // reflect the true state. `window` is the QWindow passed to enableSnap().
  void maximizedChanged(QObject* window, bool maximized);
};
