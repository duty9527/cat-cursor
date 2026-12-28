#include "Model.hpp"
#include "Sounds.hpp"
#include "System.hpp"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QUuid>

namespace cat {

Model::Model(QObject* parent) : QObject(parent) {
    saveTimer.setSingleShot(true);
    saveTimer.setInterval(300);
    connect(&saveTimer, &QTimer::timeout, this, &Model::save);
    load();
}

QString Model::settingsPath() const { return Lang::storeFolder() + "/settings.json"; }
QString Model::stylesPath() const { return Lang::storeFolder() + "/styles.json"; }

void Model::load() {
    QFile sf(settingsPath());
    if (sf.open(QIODevice::ReadOnly)) {
        QJsonObject o = QJsonDocument::fromJson(sf.readAll()).object();
        selected = o.value("selected").toString("midnight");
        enabled = o.value("enabled").toBool(true);
        size = o.value("size").toDouble(72.0);
        opacity = o.value("opacity").toDouble(1.0);
        hidePointer = o.value("hidePointer").toBool(true);
        showDot = o.value("showDot").toBool(true);
        hideTyping = o.value("hideTyping").toBool(true);
        naps = o.value("naps").toBool(true);
        sounds = o.value("sounds").toBool(true);
        soundVolume = o.value("soundVolume").toDouble(0.5);
        language = o.value("language").toString();
        look = lookFromId(o.value("look").toString("yarn"));
        toy = playthingFromId(o.value("toy").toString("yarn"));
    }
    g_lookNow = look;
    Lang::use(language);

    custom.clear();
    QFile f(stylesPath());
    if (f.open(QIODevice::ReadOnly)) {
        QByteArray raw = f.readAll();
        QJsonParseError err;
        QJsonDocument doc = QJsonDocument::fromJson(raw, &err);
        if (err.error == QJsonParseError::NoError && doc.isArray()) {
            for (const auto& v : doc.array()) {
                if (auto st = Style::fromJson(v.toObject())) custom.push_back(*st);
            }
        } else if (!raw.isEmpty()) {
            QFile::copy(stylesPath(),
                        Lang::storeFolder() + QString("/styles-unreadable-%1.json").arg(QDateTime::currentSecsSinceEpoch()));
        }
    }
}

void Model::save() {
    saveTimer.stop();
    QDir().mkpath(Lang::storeFolder());

    QJsonObject o;
    o["selected"] = selected;
    o["enabled"] = enabled;
    o["size"] = size;
    o["opacity"] = opacity;
    o["hidePointer"] = hidePointer;
    o["showDot"] = showDot;
    o["hideTyping"] = hideTyping;
    o["naps"] = naps;
    o["sounds"] = sounds;
    o["soundVolume"] = soundVolume;
    o["language"] = language;
    o["look"] = lookId(look);
    o["toy"] = playthingId(toy);
    {
        QString tmp = settingsPath() + ".tmp";
        QFile f(tmp);
        if (f.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
            f.write(QJsonDocument(o).toJson(QJsonDocument::Indented));
            f.close();
            QFile::remove(settingsPath());
            QFile::rename(tmp, settingsPath());
        }
    }

    QJsonArray arr;
    for (const auto& s : custom) arr.append(s.toJson());
    {
        QString tmp = stylesPath() + ".tmp";
        QFile f(tmp);
        if (f.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
            f.write(QJsonDocument(arr).toJson(QJsonDocument::Indented));
            f.close();
            QFile::remove(stylesPath());
            QFile::rename(tmp, stylesPath());
        }
    }
}

void Model::scheduleSave() { saveTimer.start(); }

QVector<Style> Model::all() const {
    QVector<Style> res = Style::builtins();
    res.append(custom);
    return res;
}

Style Model::current() const {
    for (const auto& s : custom) if (s.id == selected) return s;
    for (const auto& s : Style::builtins()) if (s.id == selected) return s;
    return Style::builtins().first();
}

void Model::setSelected(const QString& id) {
    if (selected == id) return;
    selected = id;
    save();
    Q_EMIT styleChanged();
}

void Model::setEnabled(bool v) {
    if (enabled == v) return;
    enabled = v;
    save();
    Q_EMIT toggled(enabled);
    Q_EMIT settingsChanged();
}

void Model::setSize(double v) {
    v = std::clamp(v, 36.0, 150.0);
    if (std::abs(size - v) < 1e-4) return;
    size = v;
    scheduleSave();
    Q_EMIT settingsChanged();
}

void Model::setOpacity(double v) {
    v = std::clamp(v, 0.3, 1.0);
    if (std::abs(opacity - v) < 1e-4) return;
    opacity = v;
    scheduleSave();
    Q_EMIT settingsChanged();
}

void Model::setHidePointer(bool v) {
    if (hidePointer == v) return;
    hidePointer = v;
    save();
    Q_EMIT settingsChanged();
}

void Model::setShowDot(bool v) {
    if (showDot == v) return;
    showDot = v;
    save();
    Q_EMIT settingsChanged();
}

void Model::setHideTyping(bool v) {
    if (hideTyping == v) return;
    hideTyping = v;
    save();
    Q_EMIT settingsChanged();
}

void Model::setNaps(bool v) {
    if (naps == v) return;
    naps = v;
    save();
    Q_EMIT settingsChanged();
}

void Model::setSounds(bool v) {
    if (sounds == v) return;
    sounds = v;
    if (!sounds) Sounds::instance().stopAll();
    save();
    Q_EMIT settingsChanged();
}

void Model::setSoundVolume(double v) {
    v = std::clamp(v, 0.05, 1.0);
    if (std::abs(soundVolume - v) < 1e-4) return;
    soundVolume = v;
    scheduleSave();
    Q_EMIT settingsChanged();
}

void Model::setLanguage(const QString& id) {
    if (language == id) return;
    language = id;
    Lang::use(language);
    save();
    Q_EMIT languageChanged();
}

void Model::setLook(Look l) {
    if (look == l) return;
    look = l;
    g_lookNow = look;
    save();
    Q_EMIT lookChanged();
}

void Model::setToy(Plaything t) {
    if (toy == t) return;
    toy = t;
    save();
    Q_EMIT toyChanged(toy);
    Q_EMIT settingsChanged();
}

void Model::edit(const std::function<void(Style&)>& change) {
    Style s = current(), old = s;
    change(s);
    if (s == old) return;
    if (s.isBuiltin()) {
        s.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
        if (s.name == old.name) s.name = L("edit.copyName", {{"name", old.title()}});
        custom.push_back(s);
        selected = s.id;
        save();
        Q_EMIT styleChanged();
    } else {
        for (int i = 0; i < custom.size(); ++i) {
            if (custom[i].id == s.id) {
                custom[i] = s;
                scheduleSave();
                Q_EMIT styleChanged();
                return;
            }
        }
    }
}

void Model::add(const Style& s) {
    custom.push_back(s);
    selected = s.id;
    save();
    Q_EMIT styleChanged();
}

QString Model::copyName(const QString& n) {
    QStringList around = L("edit.copyName").split("{name}");
    QString a = around.size() > 0 ? around[0] : QString();
    QString b = around.size() > 1 ? around[1] : QString();
    if (!(a + b).isEmpty() && n.startsWith(a) && n.endsWith(b) && n.size() > a.size() + b.size()) {
        return n;
    }
    return L("edit.copyName", {{"name", n}});
}

void Model::duplicate() {
    Style cur = current();
    Style s = cur;
    s.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
    s.name = copyName(cur.title());
    add(s);
}

void Model::remove(const Style& s) {
    custom.erase(std::remove_if(custom.begin(), custom.end(),
                                [&](const Style& x) { return x.id == s.id; }),
                 custom.end());
    if (selected == s.id) selected = "midnight";
    save();
    Q_EMIT styleChanged();
}

bool Model::setPictureFromFile(const QString& srcPath, QString* errOut) {
    QFileInfo fi(srcPath);
    if (!fi.exists()) {
        if (errOut) *errOut = "File not found";
        return false;
    }
    QString name = QUuid::createUuid().toString(QUuid::WithoutBraces) + "." + fi.suffix();
    QString dst = Lang::storeFolder() + "/" + name;
    if (!QFile::copy(srcPath, dst)) {
        if (errOut) *errOut = "Could not copy image to " + dst;
        return false;
    }
    edit([&](Style& s) { s.animal = Animal::Picture; s.imageFile = name; });
    return true;
}

bool Model::atLogin() const { return Autostart::isEnabled(); }

void Model::setAtLogin(bool on) {
    loginError.clear();
    QString err;
    if (!Autostart::setEnabled(on, &err)) loginError = err;
    Q_EMIT settingsChanged();
}

void Model::playSound(Act a) const {
    if (sounds) Sounds::instance().play(a, current().animal, soundVolume);
}

} // namespace cat
