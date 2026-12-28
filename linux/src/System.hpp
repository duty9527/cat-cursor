#pragma once

#include <QPointF>
#include <QRectF>
#include <QString>
#include <QVector>
#include <atomic>
#include <memory>
#include <mutex>
#include <optional>
#include <thread>

namespace cat {

struct MonitorInfo {
    QString name;
    double x = 0, y = 0; // logical top-left (Hyprland Y-down)
    double width = 1920, height = 1080; // logical size
    double scale = 1.0;
    bool focused = false;
};

// Direct Hyprland Unix socket IPC (.socket.sock and .socket2.sock)
class HyprlandIPC {
public:
    static HyprlandIPC& instance();

    bool available() const;
    QByteArray request(const QByteArray& cmd) const;
    std::optional<QPointF> cursorPos() const; // Hyprland logical Y-down coords
    QVector<MonitorInfo> monitors() const;
    bool setCursor(const QString& theme, int size) const;
    bool activeWindowFullscreen() const;

    void startEventWatcher();
    void stopEventWatcher();

    // Real-time flags updated by .socket2.sock watcher
    bool isFullscreen() const { return fullscreen.load(); }
    bool isMenuOrLayerOpen() const { return layerOpen.load(); }
    // Timestamp (ms) of recent window launch for brief "busy" indicator
    int64_t busyUntilMs() const { return busyUntil.load(); }

private:
    HyprlandIPC();
    ~HyprlandIPC();
    QString socketPath(bool events) const;

    std::atomic<bool> running{false};
    std::atomic<bool> fullscreen{false};
    std::atomic<bool> layerOpen{false};
    std::atomic<int64_t> busyUntil{0};
    std::thread watcher;
};

// Global mouse button / wheel / keyboard activity via libevdev (/dev/input/event*).
// Degrades gracefully if user is not yet in the `input` group.
struct EvdevSnapshot {
    bool leftHeld = false, rightHeld = false, otherHeld = false;
    int leftClicks = 0, rightClicks = 0, otherClicks = 0;
    double scroll = 0.0;
    bool typed = false;
};

class EvdevInput {
public:
    EvdevInput() = default;
    ~EvdevInput();

    void start();
    void stop();
    bool hasAccess() const { return accessible.load(); }
    EvdevSnapshot drain();

private:
    void runLoop();

    std::atomic<bool> running{false};
    std::atomic<bool> accessible{false};
    std::thread worker;

    mutable std::mutex mtx;
    bool leftHeld = false, rightHeld = false, otherHeld = false;
    int leftClicks = 0, rightClicks = 0, otherClicks = 0;
    double scroll = 0.0;
    bool typed = false;
};

// Replaces only the normal arrow cursor with a dot or blank cursor theme via Xcursor + hyprctl setcursor,
// keeping text (I-beam), hand pointer, resize, and wait cursors untouched.
class SystemPointer {
public:
    static SystemPointer& instance();

    void apply(bool hideArrow, bool showDot);
    void restore(bool force = false);
    static void restoreFromSavedState();

    QString originalTheme() const { return origTheme; }
    int originalSize() const { return origSize; }

private:
    SystemPointer();
    void detectOriginal();
    void ensureThemesGenerated();
    bool writeXcursorFile(const QString& path, bool withDot);
    void buildThemeDir(const QString& themeName, bool withDot);
    static QString restoreStatePath();

    QString origTheme = "Adwaita";
    int origSize = 24;
    QString currentMode = "own";
    bool themesBuilt = false;
};

// Monitors default output sink volume via PipeWire/PulseAudio (libpulse) or wpctl fallback.
class SystemVolume {
public:
    SystemVolume() = default;
    ~SystemVolume();

    void start();
    void stop();

    // Returns new volume [0..1] only when a user volume change just happened.
    std::optional<float> takeChangedEvent();

private:
    void runLoop();

    std::atomic<bool> running{false};
    std::thread worker;
    std::mutex mtx;
    std::optional<float> lastVol;
    std::optional<float> pendingEvent;
};

// XDG autostart (~/.config/autostart/cat-cursor.desktop)
class Autostart {
public:
    static QString desktopFilePath();
    static bool isEnabled();
    static bool setEnabled(bool on, QString* errorOut = nullptr);
};

} // namespace cat
