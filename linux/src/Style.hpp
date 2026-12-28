#pragma once

#include "Math.hpp"
#include <QColor>
#include <QJsonObject>
#include <QString>
#include <QVector>
#include <optional>

namespace cat {

enum class Animal : int { Cat = 0, Fox, Bunny, Bear, Dog, Sprout, Picture };
constexpr int ANIMAL_COUNT = 7;
QString animalId(Animal a);
Animal animalFromId(const QString& s);
QString animalLabel(Animal a);
QString animalDefaultWord(Animal a);

enum class Pattern : int { Solid = 0, Tabby, Tuxedo, Patches, Points, Spots, Suit, Hood };
constexpr int PATTERN_COUNT = 8;
QString patternId(Pattern p);
QString patternLabel(Pattern p);

enum class Accessory : int { None = 0, Collar, Bow, Santa, Cape };
constexpr int ACCESSORY_COUNT = 5;
QString accessoryId(Accessory a);
Accessory accessoryFromId(const QString& s);
QString accessoryLabel(Accessory a);

enum class Power : int { None = 0, Lightning, Fire, Ice, Quake, Shadow, Stars };
constexpr int POWER_COUNT = 7;
QString powerId(Power p);
Power powerFromId(const QString& s);
QString powerLabel(Power p);

enum class Look : int { Yarn = 0, Parts };
QString lookId(Look l);
Look lookFromId(const QString& s);
struct LookPalette {
    QString accentHex;
    QString pageHex;
    QString cardHex;
    QString tileHex;
    QString softHex;
    QString badgeHex;
    QString iconTopHex;
    QString iconBotHex;
    QColor ink;
    QColor accent() const { return hexColor(accentHex); }
    QColor page() const { return hexColor(pageHex); }
    QColor card() const { return hexColor(cardHex); }
    QColor tile() const { return hexColor(tileHex); }
    QColor soft() const { return hexColor(softHex); }
};
LookPalette lookPalette(Look l);
extern Look g_lookNow;

struct Style {
    QString id;
    QString name = "Midnight";
    Animal animal = Animal::Cat;
    Pattern pattern = Pattern::Solid;
    QString fur = "050505";
    QString fur2 = "2A2A2A";
    QString eye = "E5B437";
    QString pupil = "050505";
    float pupilSize = 0.68f;
    float eyeSize = 1.f;
    QString outline = "FAFAF7";
    float outlineWidth = 1.f;
    QString inner = "161616";
    bool nose = false;
    QString accent = "E5B437";
    Accessory accessory = Accessory::None;
    QString accessoryColor = "D8392F";
    float chub = 1.f;
    float head = 1.f;
    float ears = 1.f;
    float tail = 1.f;
    float fluff = 1.f;
    QString word = "MEOW!";
    QString emoji = QString::fromUtf8("🐸");
    QString imageFile;
    Power power = Power::None;

    bool operator==(const Style& o) const;
    bool operator!=(const Style& o) const { return !(*this == o); }

    bool isBuiltin() const;
    QString title() const;
    QString says() const;

    QJsonObject toJson() const;
    static std::optional<Style> fromJson(const QJsonObject& obj);
    static const QVector<Style>& builtins();
    static Style randomStyle();
};

} // namespace cat
