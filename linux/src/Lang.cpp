#include "Lang.hpp"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocale>
#include <QRegularExpression>
#include <QSet>
#include <QStandardPaths>
#include <algorithm>

namespace cat {

static QVector<Language> g_all;
static const Language* g_english = nullptr;
static const Language* g_now = nullptr;
static bool g_loaded = false;

static QString cleanLine(const QString& s) {
    QString out;
    out.reserve(s.size());
    for (QChar ch : s) {
        if (!ch.isNull() && ch.category() != QChar::Other_Control) out.append(ch);
    }
    return out.trimmed().left(40);
}

QString Language::baseKey(const QString& k) {
    if (k.endsWith(".mac")) return k.left(k.size() - 4);
    if (k.endsWith(".windows")) return k.left(k.size() - 8);
    if (k.endsWith(".linux")) return k.left(k.size() - 6);
    return k;
}

QSet<QString> Language::slotsOf(const QString& s) {
    static const QRegularExpression re(R"(\{[a-z]+\})");
    QSet<QString> out;
    auto it = re.globalMatch(s);
    while (it.hasNext()) out.insert(it.next().captured(0));
    return out;
}

std::optional<Language> Language::parse(const QByteArray& data,
                                        const QString& id,
                                        const QString& file,
                                        const QMap<QString, QString>* english,
                                        Problem* outProblem) {
    if (outProblem) *outProblem = Problem::None;
    if (data.size() >= 1000000) {
        if (outProblem) *outProblem = Problem::Json;
        return std::nullopt;
    }
    QJsonParseError err;
    QJsonDocument doc = QJsonDocument::fromJson(data, &err);
    if (err.error != QJsonParseError::NoError || !doc.isObject()) {
        if (outProblem) *outProblem = Problem::Json;
        return std::nullopt;
    }
    QJsonObject obj = doc.object();
    Language l;
    l.id = id;
    l.file = file;
    l.name = cleanLine(obj.value("language").toString());
    l.code = cleanLine(obj.value("code").toString());
    l.author = cleanLine(obj.value("author").toString());

    QJsonObject tx = obj.value("texts").toObject();
    for (auto it = tx.begin(); it != tx.end(); ++it) {
        if (!it.value().isString()) continue;
        QString k = it.key();
        QString v = it.value().toString();
        if (english) {
            QString base = baseKey(k);
            auto eIt = english->find(k);
            if (eIt == english->end()) eIt = english->find(base);
            if (eIt == english->end()) continue;
            if (v.trimmed().isEmpty() || v.size() > 600) continue;
            auto need = slotsOf(eIt.value());
            auto have = slotsOf(v);
            bool ok = true;
            for (const auto& sl : need) {
                if (!have.contains(sl)) { ok = false; break; }
            }
            if (!ok) continue;
        }
        l.texts.insert(k, v);
    }
    if (l.name.isEmpty() || l.texts.isEmpty()) {
        if (outProblem) *outProblem = Problem::Empty;
        return std::nullopt;
    }
    return l;
}

QString Lang::storeFolder() {
    QByteArray env = qgetenv("CATCURSOR_DIR");
    QString path;
    if (!env.isEmpty()) {
        path = QString::fromLocal8Bit(env);
    } else {
        path = QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) + "/cat-cursor";
    }
    QDir().mkpath(path);
    return path;
}

QString Lang::langFolder() {
    return storeFolder() + "/Languages";
}

QString Lang::resourceDir(const QString& sub) {
    QStringList candidates;
    if (QCoreApplication::instance()) {
        QString appDir = QCoreApplication::applicationDirPath();
        QString realDir = QFileInfo(QCoreApplication::applicationFilePath()).canonicalPath();
        candidates << (appDir + "/" + sub)
                   << (realDir + "/" + sub)
                   << (appDir + "/../" + sub)
                   << (realDir + "/../" + sub)
                   << (appDir + "/../../" + sub);
    }
#ifdef CATCURSOR_REPO_DIR
    candidates << (QString(CATCURSOR_REPO_DIR) + "/" + sub);
#endif
    candidates << ("/usr/share/cat-cursor/" + sub);
    for (const auto& c : candidates) {
        if (QDir(c).exists()) return QDir(c).canonicalPath();
    }
    return candidates.isEmpty() ? sub : candidates.first();
}

static void ensureLoaded() {
    if (!g_loaded) Lang::reload();
}

void Lang::reload() {
    g_loaded = true;
    QString prevId = g_now ? g_now->id : QString();
    g_all.clear();
    g_english = nullptr;
    g_now = nullptr;

    QString shipped = resourceDir("Languages");
    QFile enFile(shipped + "/en.json");
    if (!enFile.open(QIODevice::ReadOnly)) return;
    auto enOpt = Language::parse(enFile.readAll(), "en");
    if (!enOpt) return;

    QVector<Language> others;
    QDir sDir(shipped);
    for (const QFileInfo& fi : sDir.entryInfoList({"*.json"}, QDir::Files, QDir::Name)) {
        if (fi.fileName() == "en.json") continue;
        QFile f(fi.absoluteFilePath());
        if (f.open(QIODevice::ReadOnly)) {
            if (auto l = Language::parse(f.readAll(), fi.completeBaseName(), {}, &enOpt->texts)) {
                others.push_back(*l);
            }
        }
    }

    QDir uDir(langFolder());
    if (uDir.exists()) {
        for (const QFileInfo& fi : uDir.entryInfoList({"*.json"}, QDir::Files, QDir::Name)) {
            QFile f(fi.absoluteFilePath());
            if (f.open(QIODevice::ReadOnly)) {
                if (auto l = Language::parse(f.readAll(), "added/" + fi.fileName(), fi.absoluteFilePath(), &enOpt->texts)) {
                    others.push_back(*l);
                }
            }
        }
    }

    std::sort(others.begin(), others.end(), [](const Language& a, const Language& b) {
        return QString::localeAwareCompare(a.name, b.name) < 0;
    });

    g_all.reserve(1 + others.size());
    g_all.push_back(*enOpt);
    for (auto& o : others) g_all.push_back(std::move(o));

    g_english = &g_all[0];
    g_now = g_english;
    if (!prevId.isEmpty()) use(prevId);
}

const Language* Lang::english() {
    ensureLoaded();
    return g_english;
}

const QVector<Language>& Lang::all() {
    ensureLoaded();
    return g_all;
}

const Language* Lang::now() {
    ensureLoaded();
    return g_now;
}

QStringList Lang::systemLanguages() {
    QStringList out = QLocale::system().uiLanguages();
    if (out.isEmpty()) out << QLocale::system().name();
    return out;
}

static QString plainLang(const QString& s) {
    QString l = s;
    l.replace('_', '-');
    l = l.toLower();
    if (l == "zh" || l.startsWith("zh-")) {
        bool hant = l.contains("hant") ||
                    (!l.contains("hans") && (l.endsWith("-tw") || l.endsWith("-hk") || l.endsWith("-mo")));
        return hant ? "zh-hant" : "zh-hans";
    }
    return l;
}

static QString rootLang(const QString& s) {
    if (s.startsWith("zh")) return s;
    int idx = s.indexOf('-');
    return idx >= 0 ? s.left(idx) : s;
}

const Language* Lang::match(const QStringList& wanted) {
    ensureLoaded();
    for (const QString& raw : wanted) {
        QString w = plainLang(raw);
        for (const auto& l : g_all) {
            if (plainLang(l.code) == w) return &l;
        }
        QString rw = rootLang(w);
        for (const auto& l : g_all) {
            if (!l.code.isEmpty() && rootLang(plainLang(l.code)) == rw) return &l;
        }
    }
    return nullptr;
}

void Lang::use(const QString& id) {
    ensureLoaded();
    if (!id.isEmpty()) {
        for (const auto& l : g_all) {
            if (l.id == id) { g_now = &l; return; }
        }
    }
    if (const Language* m = match(systemLanguages())) {
        g_now = m;
    } else {
        g_now = g_english;
    }
}

static QString safeSlug(const QString& s) {
    QString out;
    for (QChar ch : s) {
        if (ch.isLetterOrNumber() || ch == '-') out.append(ch);
    }
    return out;
}

std::optional<Language> Lang::add(const QString& path, Language::Problem* problem) {
    ensureLoaded();
    QFile in(path);
    if (!in.open(QIODevice::ReadOnly)) {
        if (problem) *problem = Language::Problem::Json;
        return std::nullopt;
    }
    QByteArray data = in.readAll();
    const auto* en = g_english ? &g_english->texts : nullptr;
    auto parsed = Language::parse(data, "", {}, en, problem);
    if (!parsed) return std::nullopt;

    QStringList parts;
    QString p1 = safeSlug(parsed->code.isEmpty() ? parsed->name : parsed->code);
    QString p2 = safeSlug(parsed->author);
    if (!p1.isEmpty()) parts << p1;
    if (!p2.isEmpty()) parts << p2;
    QString base = parts.isEmpty() ? "language" : parts.join('-');
    QString fileName = base + ".json";

    QDir().mkpath(langFolder());
    QString dest = langFolder() + "/" + fileName;
    QFile out(dest);
    if (!out.open(QIODevice::WriteOnly | QIODevice::Truncate)) return std::nullopt;
    out.write(data);
    out.close();

    reload();
    QString newId = "added/" + fileName;
    for (const auto& l : g_all) {
        if (l.id == newId) return l;
    }
    return parsed;
}

bool Lang::remove(const Language& lang) {
    if (lang.file.isEmpty()) return false;
    bool ok = QFile::remove(lang.file);
    reload();
    return ok;
}

QString Lang::templateJson() {
    QFile f(resourceDir("Languages") + "/en.json");
    if (!f.open(QIODevice::ReadOnly)) return {};
    QString s = QString::fromUtf8(f.readAll());
    s.replace("\"language\": \"English\"", "\"language\": \"My language\"");
    s.replace("\"code\": \"en\"", "\"code\": \"\"");
    s.replace("\"author\": \"brocketdesign\"", "\"author\": \"\"");
    return s;
}

QString L(const QString& key, const QMap<QString, QString>& fill) {
    const Language* n = Lang::now();
    const Language* e = Lang::english();
    QString s;
    auto lookup = [&](const Language* lang) -> bool {
        if (!lang) return false;
        if (auto it = lang->texts.find(key + ".linux"); it != lang->texts.end()) { s = it.value(); return true; }
        if (auto it = lang->texts.find(key + ".mac"); it != lang->texts.end()) { s = it.value(); return true; }
        if (auto it = lang->texts.find(key); it != lang->texts.end()) { s = it.value(); return true; }
        return false;
    };
    if (!lookup(n) && !lookup(e)) s = key;
    if (fill.isEmpty()) return s;

    static const QRegularExpression re(R"(\{([a-z]+)\})");
    QString result;
    int lastPos = 0;
    auto it = re.globalMatch(s);
    while (it.hasNext()) {
        auto m = it.next();
        result.append(s.mid(lastPos, m.capturedStart() - lastPos));
        QString name = m.captured(1);
        result.append(fill.contains(name) ? fill.value(name) : m.captured(0));
        lastPos = m.capturedEnd();
    }
    result.append(s.mid(lastPos));
    return result;
}

} // namespace cat
