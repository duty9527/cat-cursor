#include "System.hpp"
#include "Lang.hpp"

#include <QCoreApplication>
#include <QDataStream>
#include <QDateTime>
#include <QDebug>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QImage>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QPainter>
#include <QProcess>
#include <QStandardPaths>

#include <cerrno>
#include <cmath>
#include <cstring>
#include <fcntl.h>
#include <libevdev/libevdev.h>
#include <linux/input.h>
#include <poll.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>

#ifdef HAVE_LIBPULSE
#include <pulse/pulseaudio.h>
#endif

namespace cat {

// ---------------- HyprlandIPC ----------------

HyprlandIPC& HyprlandIPC::instance() {
    static HyprlandIPC inst;
    return inst;
}

HyprlandIPC::HyprlandIPC() = default;
HyprlandIPC::~HyprlandIPC() { stopEventWatcher(); }

QString HyprlandIPC::socketPath(bool events) const {
    QByteArray sig = qgetenv("HYPRLAND_INSTANCE_SIGNATURE");
    if (sig.isEmpty()) return {};
    QByteArray xdg = qgetenv("XDG_RUNTIME_DIR");
    QString base = xdg.isEmpty() ? QString("/tmp/hypr/") : (QString::fromLocal8Bit(xdg) + "/hypr/");
    return base + QString::fromLocal8Bit(sig) + (events ? "/.socket2.sock" : "/.socket.sock");
}

bool HyprlandIPC::available() const {
    QString p = socketPath(false);
    return !p.isEmpty() && QFile::exists(p);
}

QByteArray HyprlandIPC::request(const QByteArray& cmd) const {
    QString path = socketPath(false);
    if (path.isEmpty()) return {};
    int fd = ::socket(AF_UNIX, SOCK_STREAM, 0);
    if (fd < 0) return {};

    struct timeval tv{0, 150000};
    ::setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));
    ::setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof(tv));

    sockaddr_un addr{};
    addr.sun_family = AF_UNIX;
    QByteArray pBytes = path.toLocal8Bit();
    if (pBytes.size() >= int(sizeof(addr.sun_path))) { ::close(fd); return {}; }
    std::memcpy(addr.sun_path, pBytes.constData(), size_t(pBytes.size()) + 1);

    if (::connect(fd, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) < 0) {
        ::close(fd);
        return {};
    }

    const char* ptr = cmd.constData();
    ssize_t left = cmd.size();
    while (left > 0) {
        ssize_t n = ::write(fd, ptr, size_t(left));
        if (n <= 0) break;
        ptr += n; left -= n;
    }

    QByteArray out;
    char buf[4096];
    for (;;) {
        ssize_t n = ::read(fd, buf, sizeof(buf));
        if (n <= 0) break;
        out.append(buf, int(n));
    }
    ::close(fd);
    return out;
}

std::optional<QPointF> HyprlandIPC::cursorPos() const {
    QByteArray resp = request("cursorpos");
    if (resp.isEmpty()) return std::nullopt;
    int comma = resp.indexOf(',');
    if (comma < 0) return std::nullopt;
    bool ok1 = false, ok2 = false;
    double x = resp.left(comma).trimmed().toDouble(&ok1);
    double y = resp.mid(comma + 1).trimmed().toDouble(&ok2);
    if (!ok1 || !ok2) return std::nullopt;
    return QPointF(x, y);
}

QVector<MonitorInfo> HyprlandIPC::monitors() const {
    QVector<MonitorInfo> res;
    QByteArray resp = request("j/monitors");
    QJsonDocument doc = QJsonDocument::fromJson(resp);
    if (!doc.isArray()) return res;
    for (const auto& v : doc.array()) {
        QJsonObject o = v.toObject();
        MonitorInfo m;
        m.name = o.value("name").toString();
        m.x = o.value("x").toDouble();
        m.y = o.value("y").toDouble();
        m.scale = std::max(0.5, o.value("scale").toDouble(1.0));
        double w = o.value("width").toDouble(1920.0);
        double h = o.value("height").toDouble(1080.0);
        int tr = o.value("transform").toInt(0);
        if (tr % 2 == 1) std::swap(w, h);
        m.width = w / m.scale;
        m.height = h / m.scale;
        m.focused = o.value("focused").toBool();
        res.push_back(m);
    }
    return res;
}

bool HyprlandIPC::setCursor(const QString& theme, int size) const {
    QByteArray cmd = QString("setcursor %1 %2").arg(theme).arg(size).toUtf8();
    QByteArray resp = request(cmd);
    return resp.trimmed() == "ok";
}

bool HyprlandIPC::activeWindowFullscreen() const {
    QByteArray resp = request("j/activewindow");
    QJsonDocument doc = QJsonDocument::fromJson(resp);
    if (!doc.isObject()) return false;
    QJsonObject o = doc.object();
    // Hyprland fullscreen: 0 = none, 1 = maximize, 2 = true fullscreen
    int fs = o.value("fullscreen").toInt(0);
    return fs >= 2;
}

void HyprlandIPC::startEventWatcher() {
    if (running.exchange(true)) return;
    if (!available()) { running = false; return; }
    fullscreen.store(activeWindowFullscreen());
    watcher = std::thread([this]() {
        QString path = socketPath(true);
        while (running.load()) {
            int fd = ::socket(AF_UNIX, SOCK_STREAM, 0);
            if (fd < 0) { std::this_thread::sleep_for(std::chrono::milliseconds(500)); continue; }
            sockaddr_un addr{};
            addr.sun_family = AF_UNIX;
            QByteArray pb = path.toLocal8Bit();
            if (pb.size() >= int(sizeof(addr.sun_path))) { ::close(fd); break; }
            std::memcpy(addr.sun_path, pb.constData(), size_t(pb.size()) + 1);
            if (::connect(fd, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) < 0) {
                ::close(fd);
                std::this_thread::sleep_for(std::chrono::milliseconds(500));
                continue;
            }
            int fl = ::fcntl(fd, F_GETFL, 0);
            ::fcntl(fd, F_SETFL, fl | O_NONBLOCK);

            QByteArray buffer;
            char tmp[2048];
            while (running.load()) {
                pollfd pfd{fd, POLLIN, 0};
                int r = ::poll(&pfd, 1, 250);
                if (r < 0) { if (errno == EINTR) continue; break; }
                if (r == 0) continue;
                ssize_t n = ::read(fd, tmp, sizeof(tmp));
                if (n <= 0) break;
                buffer.append(tmp, int(n));
                int nl;
                while ((nl = buffer.indexOf('\n')) >= 0) {
                    QByteArray line = buffer.left(nl);
                    buffer.remove(0, nl + 1);
                    int sep = line.indexOf(">>");
                    if (sep < 0) continue;
                    QByteArray ev = line.left(sep);
                    QByteArray data = line.mid(sep + 2);
                    if (ev == "fullscreen") {
                        fullscreen.store(data.trimmed() == "1" ? activeWindowFullscreen() : false);
                    } else if (ev == "activewindow" || ev == "workspace" || ev == "workspacev2") {
                        fullscreen.store(activeWindowFullscreen());
                    } else if (ev == "openlayer") {
                        QString ns = QString::fromUtf8(data).trimmed();
                        if (ns != "cat-cursor-overlay" && !ns.isEmpty()) layerOpen.store(true);
                    } else if (ev == "closelayer") {
                        QString ns = QString::fromUtf8(data).trimmed();
                        if (ns != "cat-cursor-overlay") layerOpen.store(false);
                    } else if (ev == "openwindow") {
                        busyUntil.store(QDateTime::currentMSecsSinceEpoch() + 700);
                    }
                }
            }
            ::close(fd);
        }
    });
}

void HyprlandIPC::stopEventWatcher() {
    if (!running.exchange(false)) return;
    if (watcher.joinable()) watcher.join();
}

// ---------------- EvdevInput ----------------

EvdevInput::~EvdevInput() { stop(); }

void EvdevInput::start() {
    if (running.exchange(true)) return;
    worker = std::thread([this]() { runLoop(); });
}

void EvdevInput::stop() {
    if (!running.exchange(false)) return;
    if (worker.joinable()) worker.join();
}

EvdevSnapshot EvdevInput::drain() {
    std::lock_guard<std::mutex> lk(mtx);
    EvdevSnapshot s;
    s.leftHeld = leftHeld;
    s.rightHeld = rightHeld;
    s.otherHeld = otherHeld;
    s.leftClicks = leftClicks;
    s.rightClicks = rightClicks;
    s.otherClicks = otherClicks;
    s.scroll = scroll;
    s.typed = typed;
    leftClicks = rightClicks = otherClicks = 0;
    scroll = 0.0;
    typed = false;
    return s;
}

void EvdevInput::runLoop() {
    struct Dev {
        int fd = -1;
        libevdev* dev = nullptr;
        QString path;
    };
    QVector<Dev> devs;

    auto closeAll = [&]() {
        for (auto& d : devs) {
            if (d.dev) libevdev_free(d.dev);
            if (d.fd >= 0) ::close(d.fd);
        }
        devs.clear();
    };

    auto scan = [&]() {
        QDir dir("/dev/input");
        QStringList entries = dir.entryList({"event*"}, QDir::System | QDir::Readable);
        bool anyOpen = false;
        for (const QString& e : entries) {
            QString full = "/dev/input/" + e;
            bool exists = false;
            for (const auto& d : devs) if (d.path == full) { exists = true; break; }
            if (exists) { anyOpen = true; continue; }

            int fd = ::open(full.toLocal8Bit().constData(), O_RDONLY | O_NONBLOCK | O_CLOEXEC);
            if (fd < 0) continue;
            libevdev* ev = nullptr;
            if (libevdev_new_from_fd(fd, &ev) < 0) { ::close(fd); continue; }
            anyOpen = true;

            bool isMouse = libevdev_has_event_code(ev, EV_KEY, BTN_LEFT) ||
                           libevdev_has_event_code(ev, EV_REL, REL_WHEEL) ||
                           libevdev_has_event_code(ev, EV_KEY, BTN_TOOL_FINGER);
            bool isKbd = libevdev_has_event_code(ev, EV_KEY, KEY_A) &&
                         libevdev_has_event_code(ev, EV_KEY, KEY_SPACE);
            if (!isMouse && !isKbd) {
                libevdev_free(ev);
                ::close(fd);
                continue;
            }
            devs.push_back({fd, ev, full});
        }
        accessible.store(anyOpen);
    };

    scan();
    int rescanTicks = 0;

    while (running.load()) {
        if (++rescanTicks > 25) { rescanTicks = 0; scan(); }
        if (devs.isEmpty()) {
            std::this_thread::sleep_for(std::chrono::milliseconds(200));
            continue;
        }
        QVector<pollfd> pfds;
        pfds.reserve(devs.size());
        for (const auto& d : devs) pfds.push_back({d.fd, POLLIN, 0});

        int r = ::poll(pfds.data(), nfds_t(pfds.size()), 100);
        if (r <= 0) continue;

        bool needPrune = false;
        for (int i = 0; i < devs.size(); ++i) {
            if (pfds[i].revents & (POLLERR | POLLHUP | POLLNVAL)) {
                libevdev_free(devs[i].dev); devs[i].dev = nullptr;
                ::close(devs[i].fd); devs[i].fd = -1;
                needPrune = true;
                continue;
            }
            if (!(pfds[i].revents & POLLIN)) continue;
            input_event ev{};
            int rc;
            while ((rc = libevdev_next_event(devs[i].dev, LIBEVDEV_READ_FLAG_NORMAL, &ev)) == LIBEVDEV_READ_STATUS_SUCCESS ||
                   rc == LIBEVDEV_READ_STATUS_SYNC) {
                std::lock_guard<std::mutex> lk(mtx);
                if (ev.type == EV_KEY) {
                    if (ev.code == BTN_LEFT) {
                        leftHeld = (ev.value != 0);
                        if (ev.value == 1) leftClicks++;
                    } else if (ev.code == BTN_RIGHT) {
                        rightHeld = (ev.value != 0);
                        if (ev.value == 1) rightClicks++;
                    } else if (ev.code == BTN_MIDDLE) {
                        otherHeld = (ev.value != 0);
                        if (ev.value == 1) otherClicks++;
                    } else if (ev.value == 1 && ev.code < BTN_MISC) {
                        // Keyboard key pressed (never inspected or logged; only marks typing activity)
                        typed = true;
                    }
                } else if (ev.type == EV_REL) {
                    if (ev.code == REL_WHEEL_HI_RES) {
                        scroll += double(ev.value) / 120.0 * 6.0;
                    } else if (ev.code == REL_WHEEL && !libevdev_has_event_code(devs[i].dev, EV_REL, REL_WHEEL_HI_RES)) {
                        scroll += double(ev.value) * 6.0;
                    } else if (ev.code == REL_HWHEEL_HI_RES) {
                        scroll += double(ev.value) / 120.0 * 6.0;
                    } else if (ev.code == REL_HWHEEL && !libevdev_has_event_code(devs[i].dev, EV_REL, REL_HWHEEL_HI_RES)) {
                        scroll += double(ev.value) * 6.0;
                    }
                }
            }
            if (rc == -ENODEV) {
                libevdev_free(devs[i].dev); devs[i].dev = nullptr;
                ::close(devs[i].fd); devs[i].fd = -1;
                needPrune = true;
            }
        }
        if (needPrune) {
            devs.erase(std::remove_if(devs.begin(), devs.end(), [](const Dev& d) { return d.fd < 0; }), devs.end());
        }
    }
    closeAll();
}

// ---------------- SystemPointer ----------------

SystemPointer& SystemPointer::instance() {
    static SystemPointer inst;
    return inst;
}

SystemPointer::SystemPointer() {
    detectOriginal();
}

QString SystemPointer::restoreStatePath() {
    QString stateDir = QStandardPaths::writableLocation(QStandardPaths::GenericStateLocation);
    if (stateDir.isEmpty()) stateDir = QDir::homePath() + "/.local/state";
    QDir().mkpath(stateDir);
    return stateDir + "/cat-cursor-restore.txt";
}

void SystemPointer::detectOriginal() {
    // 1. Check saved crash-recovery file first (so restarting after SIGKILL recovers the true theme)
    QFile saved(restoreStatePath());
    if (saved.open(QIODevice::ReadOnly)) {
        QStringList lines = QString::fromUtf8(saved.readAll()).trimmed().split('\n');
        if (!lines.isEmpty() && !lines[0].isEmpty() && !lines[0].startsWith("cat-cursor-")) {
            origTheme = lines[0].trimmed();
            if (lines.size() > 1) {
                int sz = lines[1].trimmed().toInt();
                if (sz > 0) origSize = sz;
            }
            return;
        }
    }

    // 2. Check Omarchy cursor state
    QFile om(QDir::homePath() + "/.local/state/omarchy/current/cursors.theme");
    if (om.open(QIODevice::ReadOnly)) {
        QString t = QString::fromUtf8(om.readAll()).trimmed();
        if (!t.isEmpty() && !t.startsWith("cat-cursor-")) origTheme = t;
    }

    // 3. Environment variables
    QByteArray xt = qgetenv("XCURSOR_THEME");
    if (!xt.isEmpty() && !QString::fromLocal8Bit(xt).startsWith("cat-cursor-")) {
        origTheme = QString::fromLocal8Bit(xt);
    }
    QByteArray ht = qgetenv("HYPRCURSOR_THEME");
    if (!ht.isEmpty() && !QString::fromLocal8Bit(ht).startsWith("cat-cursor-")) {
        origTheme = QString::fromLocal8Bit(ht);
    }
    int sz = qEnvironmentVariableIntValue("HYPRCURSOR_SIZE");
    if (sz <= 0) sz = qEnvironmentVariableIntValue("XCURSOR_SIZE");
    if (sz > 0) origSize = sz;
}

bool SystemPointer::writeXcursorFile(const QString& path, bool withDot) {
    // Standard Xcursor file with multiple nominal sizes (24, 32, 48, 64)
    const int sizes[] = {24, 32, 48, 64};
    constexpr uint32_t MAGIC = 0x72756358;      // "Xcur"
    constexpr uint32_t HEADER_SIZE = 16;
    constexpr uint32_t VERSION = 0x00010000;
    constexpr uint32_t IMAGE_TYPE = 0xfffd0002;
    constexpr uint32_t CHUNK_HEADER = 36;
    constexpr uint32_t NTOC = 4;

    QVector<QImage> imgs;
    for (int s : sizes) {
        QImage img(s, s, QImage::Format_ARGB32_Premultiplied);
        img.fill(Qt::transparent);
        if (withDot) {
            QPainter p(&img);
            p.setRenderHint(QPainter::Antialiasing, true);
            double scale = double(s) / 24.0;
            double m = s * 0.5;
            double r = 4.5 * scale;
            // Subtle drop shadow
            p.setPen(Qt::NoPen);
            p.setBrush(QColor(0, 0, 0, 72));
            p.drawEllipse(QPointF(m, m), r + 1.0 * scale, r + 1.0 * scale);
            // Crisp white rim
            p.setBrush(Qt::white);
            p.drawEllipse(QPointF(m, m), r, r);
            // Dark grey center dot
            double q = r - 1.5 * scale;
            p.setBrush(QColor(64, 64, 64, 242));
            p.drawEllipse(QPointF(m, m), q, q);
        }
        imgs.push_back(img);
    }

    QFile f(path);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate)) return false;
    QDataStream out(&f);
    out.setByteOrder(QDataStream::LittleEndian);

    out << MAGIC << HEADER_SIZE << VERSION << NTOC;
    uint32_t pos = HEADER_SIZE + NTOC * 12;
    for (int i = 0; i < int(NTOC); ++i) {
        uint32_t s = uint32_t(sizes[i]);
        out << IMAGE_TYPE << s << pos;
        pos += CHUNK_HEADER + s * s * 4;
    }
    for (int i = 0; i < int(NTOC); ++i) {
        uint32_t s = uint32_t(sizes[i]);
        uint32_t hot = s / 2;
        out << CHUNK_HEADER << IMAGE_TYPE << s << uint32_t(1)
            << s << s << hot << hot << uint32_t(0);
        const QImage& img = imgs[i];
        for (int y = 0; y < int(s); ++y) {
            const auto* row = reinterpret_cast<const uint32_t*>(img.constScanLine(y));
            for (int x = 0; x < int(s); ++x) out << row[x];
        }
    }
    return true;
}

static QString findBaseCursorDir(const QString& theme) {
    QStringList roots = {
        QDir::homePath() + "/.local/share/icons/" + theme + "/cursors",
        QDir::homePath() + "/.icons/" + theme + "/cursors",
        "/usr/share/icons/" + theme + "/cursors",
        "/usr/share/icons/Adwaita/cursors",
        "/usr/share/icons/breeze/cursors"
    };
    for (const QString& r : roots) {
        if (QDir(r).exists()) return r;
    }
    return {};
}

void SystemPointer::buildThemeDir(const QString& themeName, bool withDot) {
    QString base = QDir::homePath() + "/.local/share/icons/" + themeName;
    QString cdir = base + "/cursors";
    QDir().mkpath(cdir);

    QFile idx(base + "/index.theme");
    if (idx.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        QString content = QString("[Icon Theme]\nName=%1\nComment=Generated by Cat Cursor\nInherits=%2\n")
                              .arg(themeName, origTheme);
        idx.write(content.toUtf8());
    }

    static const QSet<QString> arrowNames = {
        "default", "left_ptr", "arrow", "top_left_arrow"
    };

    // Symlink all non-arrow cursors from the base theme so I-beam, hand, resize, wait remain native
    QString srcDir = findBaseCursorDir(origTheme);
    if (!srcDir.isEmpty()) {
        QDir sd(srcDir);
        for (const QFileInfo& fi : sd.entryInfoList(QDir::Files | QDir::System | QDir::NoDotAndDotDot)) {
            QString name = fi.fileName();
            if (arrowNames.contains(name)) continue;
            QString dst = cdir + "/" + name;
            if (!QFileInfo::exists(dst) && !QFileInfo(dst).isSymLink()) {
                QFile::link(fi.absoluteFilePath(), dst);
            }
        }
    }

    QString defPath = cdir + "/default";
    QFile::remove(defPath);
    writeXcursorFile(defPath, withDot);
    for (const QString& alias : {"left_ptr", "arrow", "top_left_arrow"}) {
        QString dst = cdir + "/" + alias;
        QFile::remove(dst);
        QFile::link("default", dst);
    }
}

void SystemPointer::ensureThemesGenerated() {
    if (themesBuilt) return;
    buildThemeDir("cat-cursor-dot", true);
    buildThemeDir("cat-cursor-none", false);
    themesBuilt = true;
}

void SystemPointer::apply(bool hideArrow, bool showDot) {
    if (!HyprlandIPC::instance().available()) return;
    if (!hideArrow) {
        restore();
        return;
    }
    QString want = showDot ? "cat-cursor-dot" : "cat-cursor-none";
    if (currentMode == want) return;
    ensureThemesGenerated();

    // Record original theme on disk so even SIGKILL can be recovered
    QFile saved(restoreStatePath());
    if (saved.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        saved.write(QString("%1\n%2\n").arg(origTheme).arg(origSize).toUtf8());
    }
    if (HyprlandIPC::instance().setCursor(want, origSize)) {
        currentMode = want;
    }
}

void SystemPointer::restore(bool force) {
    if (!force && currentMode == "own") return;
    if (HyprlandIPC::instance().available()) {
        HyprlandIPC::instance().setCursor(origTheme, origSize);
    }
    currentMode = "own";
    QFile::remove(restoreStatePath());
}

void SystemPointer::restoreFromSavedState() {
    instance().restore(true);
}

// ---------------- SystemVolume ----------------

SystemVolume::~SystemVolume() { stop(); }

void SystemVolume::start() {
    if (running.exchange(true)) return;
    worker = std::thread([this]() { runLoop(); });
}

void SystemVolume::stop() {
    if (!running.exchange(false)) return;
    if (worker.joinable()) worker.join();
}

std::optional<float> SystemVolume::takeChangedEvent() {
    std::lock_guard<std::mutex> lk(mtx);
    auto v = pendingEvent;
    pendingEvent.reset();
    return v;
}

#ifdef HAVE_LIBPULSE
void SystemVolume::runLoop() {
    struct Ctx {
        SystemVolume* self = nullptr;
        pa_mainloop* ml = nullptr;
    } state{this, pa_mainloop_new()};
    if (!state.ml) return;

    pa_context* ctx = pa_context_new(pa_mainloop_get_api(state.ml), "cat-cursor-vol");
    if (!ctx) { pa_mainloop_free(state.ml); return; }

    auto onSinkInfo = [](pa_context*, const pa_sink_info* info, int eol, void* ud) {
        if (eol || !info) return;
        auto* st = static_cast<Ctx*>(ud);
        float vol = info->mute ? 0.f : float(pa_cvolume_avg(&info->volume)) / float(PA_VOLUME_NORM);
        vol = std::clamp(vol, 0.f, 1.5f);
        std::lock_guard<std::mutex> lk(st->self->mtx);
        if (st->self->lastVol.has_value() && std::abs(*st->self->lastVol - vol) > 0.004f) {
            st->self->pendingEvent = std::min(1.f, vol);
        }
        st->self->lastVol = vol;
    };

    auto queryDefault = [onSinkInfo](pa_context* c, void* ud) {
        pa_operation* op = pa_context_get_sink_info_by_name(c, "@DEFAULT_SINK@", onSinkInfo, ud);
        if (op) pa_operation_unref(op);
    };

    auto onSub = [](pa_context* c, pa_subscription_event_type_t t, uint32_t, void* ud) {
        auto fac = t & PA_SUBSCRIPTION_EVENT_FACILITY_MASK;
        if (fac == PA_SUBSCRIPTION_EVENT_SINK || fac == PA_SUBSCRIPTION_EVENT_SERVER) {
            pa_operation* op = pa_context_get_sink_info_by_name(
                c, "@DEFAULT_SINK@",
                [](pa_context*, const pa_sink_info* info, int eol, void* ud2) {
                    if (eol || !info) return;
                    auto* st = static_cast<Ctx*>(ud2);
                    float vol = info->mute ? 0.f : float(pa_cvolume_avg(&info->volume)) / float(PA_VOLUME_NORM);
                    vol = std::clamp(vol, 0.f, 1.5f);
                    std::lock_guard<std::mutex> lk(st->self->mtx);
                    if (st->self->lastVol.has_value() && std::abs(*st->self->lastVol - vol) > 0.004f) {
                        st->self->pendingEvent = std::min(1.f, vol);
                    }
                    st->self->lastVol = vol;
                },
                ud);
            if (op) pa_operation_unref(op);
        }
    };

    pa_context_set_state_callback(ctx, [](pa_context* c, void* ud) {
        auto s = pa_context_get_state(c);
        if (s == PA_CONTEXT_READY) {
            pa_context_set_subscribe_callback(c,
                [](pa_context* c2, pa_subscription_event_type_t t, uint32_t, void* ud2) {
                    auto fac = t & PA_SUBSCRIPTION_EVENT_FACILITY_MASK;
                    if (fac == PA_SUBSCRIPTION_EVENT_SINK || fac == PA_SUBSCRIPTION_EVENT_SERVER) {
                        pa_operation* op = pa_context_get_sink_info_by_name(
                            c2, "@DEFAULT_SINK@",
                            [](pa_context*, const pa_sink_info* info, int eol, void* ud3) {
                                if (eol || !info) return;
                                auto* st = static_cast<Ctx*>(ud3);
                                float vol = info->mute ? 0.f : float(pa_cvolume_avg(&info->volume)) / float(PA_VOLUME_NORM);
                                vol = std::clamp(vol, 0.f, 1.5f);
                                std::lock_guard<std::mutex> lk(st->self->mtx);
                                if (st->self->lastVol.has_value() && std::abs(*st->self->lastVol - vol) > 0.004f) {
                                    st->self->pendingEvent = std::min(1.f, vol);
                                }
                                st->self->lastVol = vol;
                            },
                            ud2);
                        if (op) pa_operation_unref(op);
                    }
                },
                ud);
            pa_operation* op1 = pa_context_subscribe(
                c, static_cast<pa_subscription_mask_t>(PA_SUBSCRIPTION_MASK_SINK | PA_SUBSCRIPTION_MASK_SERVER),
                nullptr, nullptr);
            if (op1) pa_operation_unref(op1);
            pa_operation* op2 = pa_context_get_sink_info_by_name(
                c, "@DEFAULT_SINK@",
                [](pa_context*, const pa_sink_info* info, int eol, void* ud3) {
                    if (eol || !info) return;
                    auto* st = static_cast<Ctx*>(ud3);
                    float vol = info->mute ? 0.f : float(pa_cvolume_avg(&info->volume)) / float(PA_VOLUME_NORM);
                    std::lock_guard<std::mutex> lk(st->self->mtx);
                    st->self->lastVol = std::clamp(vol, 0.f, 1.5f);
                },
                ud);
            if (op2) pa_operation_unref(op2);
        }
    }, &state);
    (void)queryDefault;
    (void)onSub;

    if (pa_context_connect(ctx, nullptr, PA_CONTEXT_NOAUTOSPAWN, nullptr) >= 0) {
        while (running.load()) {
            if (pa_mainloop_prepare(state.ml, 150000) < 0) break;
            if (pa_mainloop_poll(state.ml) < 0) break;
            if (pa_mainloop_dispatch(state.ml) < 0) break;
        }
    }

    pa_context_disconnect(ctx);
    pa_context_unref(ctx);
    pa_mainloop_free(state.ml);
}
#else
void SystemVolume::runLoop() {
    while (running.load()) {
        QProcess p;
        p.start("wpctl", {"get-volume", "@DEFAULT_AUDIO_SINK@"});
        if (p.waitForFinished(300)) {
            QString out = QString::fromUtf8(p.readAllStandardOutput()).trimmed();
            bool muted = out.contains("MUTED");
            QStringList parts = out.split(' ', Qt::SkipEmptyParts);
            if (parts.size() >= 2) {
                bool ok = false;
                float vol = muted ? 0.f : parts[1].toFloat(&ok);
                if (muted || ok) {
                    std::lock_guard<std::mutex> lk(mtx);
                    if (lastVol.has_value() && std::abs(*lastVol - vol) > 0.004f) pendingEvent = std::min(1.f, vol);
                    lastVol = vol;
                }
            }
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(250));
    }
}
#endif

// ---------------- Autostart ----------------

static QString systemdUnitPath() {
    QString cfg = QStandardPaths::writableLocation(QStandardPaths::ConfigLocation);
    if (cfg.isEmpty()) cfg = QDir::homePath() + "/.config";
    return cfg + "/systemd/user/cat-cursor.service";
}

QString Autostart::desktopFilePath() {
    QString cfg = QStandardPaths::writableLocation(QStandardPaths::ConfigLocation);
    if (cfg.isEmpty()) cfg = QDir::homePath() + "/.config";
    return cfg + "/autostart/cat-cursor.desktop";
}

bool Autostart::isEnabled() {
    if (QFile::exists(systemdUnitPath())) {
        QProcess p;
        p.start("systemctl", {"--user", "is-enabled", "cat-cursor.service"});
        if (p.waitForFinished(1000)) {
            return p.exitCode() == 0;
        }
    }
    return QFile::exists(desktopFilePath());
}

bool Autostart::setEnabled(bool on, QString* errorOut) {
    if (QFile::exists(systemdUnitPath())) {
        QProcess p;
        p.start("systemctl", {"--user", on ? "enable" : "disable", "cat-cursor.service"});
        if (p.waitForFinished(3000) && p.exitCode() == 0) return true;
        if (errorOut) *errorOut = QString::fromUtf8(p.readAllStandardError()).trimmed();
        return false;
    }
    QString path = desktopFilePath();
    if (!on) {
        if (!QFile::exists(path)) return true;
        if (!QFile::remove(path)) {
            if (errorOut) *errorOut = "Could not remove " + path;
            return false;
        }
        return true;
    }
    QDir().mkpath(QFileInfo(path).absolutePath());
    QString exe = QCoreApplication::applicationFilePath();
    QFile f(path);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        if (errorOut) *errorOut = "Could not write " + path;
        return false;
    }
    QString body = QString("[Desktop Entry]\n"
                           "Type=Application\n"
                           "Name=Cat Cursor\n"
                           "Comment=A little cat that runs after your mouse\n"
                           "Exec=\"%1\" --background\n"
                           "Terminal=false\n"
                           "X-GNOME-Autostart-enabled=true\n")
                       .arg(exe);
    f.write(body.toUtf8());
    return true;
}

} // namespace cat
