#pragma once

#include <QMap>
#include <QString>
#include <QStringList>
#include <QVector>
#include <optional>

namespace cat {

struct Language {
    QString id;
    QString code;
    QString name;
    QString author;
    QMap<QString, QString> texts;
    QString file; // non-empty for user-added languages

    enum class Problem { None, Json, Empty };

    static std::optional<Language> parse(const QByteArray& data,
                                         const QString& id,
                                         const QString& file = {},
                                         const QMap<QString, QString>* english = nullptr,
                                         Problem* outProblem = nullptr);
    static QString baseKey(const QString& k);
    static QSet<QString> slotsOf(const QString& s);
};

class Lang {
public:
    static QString storeFolder();
    static QString langFolder();
    static QString resourceDir(const QString& sub);

    static void reload();
    static const Language* english();
    static const QVector<Language>& all();
    static const Language* now();

    static void use(const QString& id);
    static const Language* match(const QStringList& wanted);
    static QStringList systemLanguages();

    static std::optional<Language> add(const QString& path, Language::Problem* problem = nullptr);
    static bool remove(const Language& lang);
    static QString templateJson();
};

QString L(const QString& key, const QMap<QString, QString>& fill = {});

} // namespace cat
