#include "Style.hpp"
#include "Lang.hpp"

#include <QMap>
#include <QUuid>

namespace cat {

Look g_lookNow = Look::Yarn;

QString animalId(Animal a) {
    static const char* k[] = {"cat", "fox", "bunny", "bear", "dog", "sprout", "picture"};
    return k[std::clamp(int(a), 0, ANIMAL_COUNT - 1)];
}
Animal animalFromId(const QString& s) {
    for (int i = 0; i < ANIMAL_COUNT; ++i)
        if (animalId(Animal(i)) == s) return Animal(i);
    return Animal::Cat;
}
QString animalLabel(Animal a) { return L("animal." + animalId(a)); }
QString animalDefaultWord(Animal a) {
    switch (a) {
    case Animal::Cat: return "MEOW!";
    case Animal::Fox: return "YIP!";
    case Animal::Bunny: return "SQUEAK!";
    case Animal::Bear: return "ROAR!";
    case Animal::Dog: return "WOOF!";
    case Animal::Sprout: return "HIYA!";
    case Animal::Picture: return "HEY!";
    }
    return "MEOW!";
}

QString patternId(Pattern p) {
    static const char* k[] = {"solid", "tabby", "tuxedo", "patches", "points", "spots", "suit", "hood"};
    return k[std::clamp(int(p), 0, PATTERN_COUNT - 1)];
}
QString patternLabel(Pattern p) { return L("pattern." + patternId(p)); }

QString accessoryId(Accessory a) {
    static const char* k[] = {"none", "collar", "bow", "santa", "cape"};
    return k[std::clamp(int(a), 0, ACCESSORY_COUNT - 1)];
}
Accessory accessoryFromId(const QString& s) {
    for (int i = 0; i < ACCESSORY_COUNT; ++i)
        if (accessoryId(Accessory(i)) == s) return Accessory(i);
    return Accessory::None;
}
QString accessoryLabel(Accessory a) { return L("wear." + accessoryId(a)); }

QString powerId(Power p) {
    static const char* k[] = {"none", "lightning", "fire", "ice", "quake", "shadow", "stars"};
    return k[std::clamp(int(p), 0, POWER_COUNT - 1)];
}
Power powerFromId(const QString& s) {
    for (int i = 0; i < POWER_COUNT; ++i)
        if (powerId(Power(i)) == s) return Power(i);
    return Power::None;
}
QString powerLabel(Power p) { return L("power." + powerId(p)); }

QString lookId(Look l) { return l == Look::Yarn ? "yarn" : "parts"; }
Look lookFromId(const QString& s) { return s == "parts" ? Look::Parts : Look::Yarn; }

LookPalette lookPalette(Look l) {
    if (l == Look::Yarn) {
        return {"C23A54", "EDC5C3", "FBF1E6", "FFFFFF", "7B4349", "D9566D", "DE5F76", "A92C46", Qt::white};
    }
    return {"E5B437", "F1E0B2", "FFFAEC", "F7EBC8", "6E5A2B", "F3CB57", "F3CB57", "DDA526", Qt::black};
}

bool Style::operator==(const Style& o) const {
    return id == o.id && name == o.name && animal == o.animal && pattern == o.pattern &&
           fur == o.fur && fur2 == o.fur2 && eye == o.eye && pupil == o.pupil &&
           std::abs(pupilSize - o.pupilSize) < 1e-4f && std::abs(eyeSize - o.eyeSize) < 1e-4f &&
           outline == o.outline && std::abs(outlineWidth - o.outlineWidth) < 1e-4f &&
           inner == o.inner && nose == o.nose && accent == o.accent &&
           accessory == o.accessory && accessoryColor == o.accessoryColor &&
           std::abs(chub - o.chub) < 1e-4f && std::abs(head - o.head) < 1e-4f &&
           std::abs(ears - o.ears) < 1e-4f && std::abs(tail - o.tail) < 1e-4f &&
           std::abs(fluff - o.fluff) < 1e-4f && word == o.word && emoji == o.emoji &&
           imageFile == o.imageFile && power == o.power;
}

const QVector<Style>& Style::builtins() {
    static const QVector<Style> list = [] {
        QVector<Style> v;
        auto add = [&](auto fn) { Style s; fn(s); v.push_back(s); };
        add([](Style& s) { s.id = "midnight"; });
        add([](Style& s) { s.id = "marmalade"; s.name = "Marmalade"; s.pattern = Pattern::Tabby; s.fur = "F08C2E"; s.fur2 = "B9531A"; s.eye = "FFFFFF"; s.pupil = "1A1210"; s.pupilSize = 0.84f; s.inner = "F6B07A"; s.nose = false; });
        add([](Style& s) { s.id = "tuxedo"; s.name = "Tuxedo"; s.pattern = Pattern::Tuxedo; s.fur = "17181C"; s.fur2 = "FBFAF6"; s.eye = "8CCB5E"; s.pupil = "0B0B0B"; s.pupilSize = 0.7f; s.outline = "D9DCE3"; s.inner = "E9A7A7"; s.nose = true; s.accessory = Accessory::Bow; });
        add([](Style& s) { s.id = "calico"; s.name = "Calico"; s.pattern = Pattern::Patches; s.fur = "FBF5EA"; s.fur2 = "E58A3A"; s.eye = "5B9E6B"; s.pupil = "171310"; s.pupilSize = 0.74f; s.outline = "C9BBA6"; s.inner = "F2B6AC"; s.nose = true; });
        add([](Style& s) { s.id = "siamese"; s.name = "Siamese"; s.pattern = Pattern::Points; s.fur = "EFE2CC"; s.fur2 = "4A382F"; s.eye = "6FB6E8"; s.pupil = "14202B"; s.pupilSize = 0.62f; s.inner = "6B5145"; s.nose = false; });
        add([](Style& s) { s.id = "smoke"; s.name = "Smoke"; s.pattern = Pattern::Tabby; s.fur = "8E97A3"; s.fur2 = "59626F"; s.eye = "F2D24B"; s.pupil = "15181C"; s.pupilSize = 0.66f; s.inner = "C8A3A6"; s.nose = true; s.accessory = Accessory::Collar; s.chub = 1.1f; });
        add([](Style& s) { s.id = "fox"; s.name = "Fox"; s.animal = Animal::Fox; s.pattern = Pattern::Tuxedo; s.fur = "E2642B"; s.fur2 = "FFF6EA"; s.eye = "2A1712"; s.pupil = "1A0E0A"; s.pupilSize = 0.9f; s.eyeSize = 0.85f; s.inner = "3A2019"; s.nose = true; s.ears = 1.05f; s.tail = 1.05f; s.fluff = 2.6f; s.word = "YIP!"; });
        add([](Style& s) { s.id = "bunny"; s.name = "Bunny"; s.animal = Animal::Bunny; s.pattern = Pattern::Solid; s.fur = "FFF9F3"; s.fur2 = "F3DCD3"; s.eye = "3A2B2B"; s.pupil = "241919"; s.pupilSize = 0.9f; s.outline = "D9C6BF"; s.inner = "F6B8BE"; s.nose = true; s.accent = "F08CA0"; s.word = "SQUEAK!"; });
        add([](Style& s) { s.id = "bear"; s.name = "Bear"; s.animal = Animal::Bear; s.pattern = Pattern::Solid; s.fur = "8A5A3A"; s.fur2 = "D9B48C"; s.eye = "20130C"; s.pupil = "160C07"; s.pupilSize = 0.9f; s.eyeSize = 0.8f; s.inner = "D9B48C"; s.nose = true; s.chub = 1.18f; s.word = "ROAR!"; });
        add([](Style& s) { s.id = "puppy"; s.name = "Puppy"; s.animal = Animal::Dog; s.pattern = Pattern::Patches; s.fur = "FFF4E2"; s.fur2 = "A86A3D"; s.eye = "2A1B12"; s.pupil = "1B110B"; s.pupilSize = 0.9f; s.outline = "CDB79C"; s.inner = "A86A3D"; s.nose = true; s.accessory = Accessory::Collar; s.accessoryColor = "3E8EDE"; s.word = "WOOF!"; });
        add([](Style& s) { s.id = "santa"; s.name = "Santa Paws"; s.fur = "050505"; s.accessory = Accessory::Santa; });
        add([](Style& s) { s.id = "frog"; s.name = "Emoji"; s.animal = Animal::Picture; s.word = "RIBBIT!"; s.emoji = QString::fromUtf8("🐸"); });
        // 6 Superheroes
        add([](Style& s) { s.id = "voltpaw"; s.name = "Voltpaw"; s.animal = Animal::Cat; s.pattern = Pattern::Hood; s.fur = "FFD9A0"; s.fur2 = "4B2A9B"; s.eye = "FFFFFF"; s.pupil = "1B1036"; s.pupilSize = 0.72f; s.inner = "FFC83D"; s.nose = true; s.accent = "27C4F5"; s.accessory = Accessory::Cape; s.accessoryColor = "FFC21F"; s.word = "ZAP!"; s.power = Power::Lightning; });
        add([](Style& s) { s.id = "emberfox"; s.name = "Emberfox"; s.animal = Animal::Fox; s.pattern = Pattern::Suit; s.fur = "E2642B"; s.fur2 = "2C2A33"; s.eye = "FFFFFF"; s.pupil = "1A0E0A"; s.pupilSize = 0.75f; s.eyeSize = 0.95f; s.inner = "3A2019"; s.nose = true; s.accent = "FF7A1A"; s.accessory = Accessory::Cape; s.accessoryColor = "E8352B"; s.ears = 1.05f; s.tail = 1.05f; s.fluff = 2.6f; s.word = "FWOOSH!"; s.power = Power::Fire; });
        add([](Style& s) { s.id = "frostbun"; s.name = "Frostbun"; s.animal = Animal::Bunny; s.pattern = Pattern::Suit; s.fur = "FFFFFF"; s.fur2 = "3D8FD1"; s.eye = "FFFFFF"; s.pupil = "123A5E"; s.pupilSize = 0.78f; s.outline = "D3E6F2"; s.inner = "A9DCF5"; s.nose = true; s.accent = "5BC4F0"; s.accessory = Accessory::Cape; s.accessoryColor = "BFEAFB"; s.word = "BRRR!"; s.power = Power::Ice; });
        add([](Style& s) { s.id = "bouldor"; s.name = "Bouldor"; s.animal = Animal::Bear; s.pattern = Pattern::Suit; s.fur = "A8704A"; s.fur2 = "1F8A63"; s.eye = "FFFFFF"; s.pupil = "160C07"; s.pupilSize = 0.75f; s.eyeSize = 0.9f; s.inner = "D9B48C"; s.nose = true; s.accent = "E0A03A"; s.accessory = Accessory::Cape; s.accessoryColor = "E8702A"; s.chub = 1.24f; s.word = "BOOM!"; s.power = Power::Quake; });
        add([](Style& s) { s.id = "duskclaw"; s.name = "Duskclaw"; s.animal = Animal::Cat; s.pattern = Pattern::Hood; s.fur = "8D8797"; s.fur2 = "1E1B2B"; s.eye = "7CF0B4"; s.pupil = "10131A"; s.pupilSize = 0.5f; s.inner = "4A3F6B"; s.accent = "7A4FE0"; s.accessory = Accessory::Cape; s.accessoryColor = "5038B0"; s.word = "POOF!"; s.power = Power::Shadow; });
        add([](Style& s) { s.id = "novahound"; s.name = "Novahound"; s.animal = Animal::Dog; s.pattern = Pattern::Suit; s.fur = "FFF4E2"; s.fur2 = "0F8B8D"; s.eye = "FFFFFF"; s.pupil = "1B110B"; s.pupilSize = 0.78f; s.outline = "CDB79C"; s.inner = "A86A3D"; s.nose = true; s.accent = "FFC933"; s.accessory = Accessory::Cape; s.accessoryColor = "F0569A"; s.word = "TA-DA!"; s.power = Power::Stars; });
        add([](Style& s) { s.id = "sprout"; s.name = "Sprout"; s.animal = Animal::Sprout; s.pattern = Pattern::Solid; s.fur = "74BA25"; s.fur2 = "FFFFFF"; s.eye = "141D0D"; s.pupil = "0B1107"; s.pupilSize = 0.88f; s.eyeSize = 0.92f; s.outline = "FAFAF7"; s.inner = "14240B"; s.nose = false; s.accent = "74BA25"; s.accessoryColor = "5A941E"; s.word = "HIYA!"; });
        return v;
    }();
    return list;
}

bool Style::isBuiltin() const {
    for (const auto& b : builtins())
        if (b.id == id) return true;
    return false;
}

QString Style::title() const {
    for (const auto& b : builtins()) {
        if (b.id == id && b.name == name) return L("style." + id);
    }
    return name;
}

QString Style::says() const {
    static const QMap<QString, QString> words = {
        {"MEOW!", "meow"}, {"YIP!", "yip"}, {"SQUEAK!", "squeak"}, {"ROAR!", "roar"},
        {"WOOF!", "woof"}, {"HEY!", "hey"}, {"RIBBIT!", "ribbit"}, {"ZAP!", "zap"},
        {"FWOOSH!", "fwoosh"}, {"BRRR!", "brrr"}, {"BOOM!", "boom"}, {"POOF!", "poof"},
        {"TA-DA!", "tada"}, {"HIYA!", "hiya"}
    };
    auto it = words.find(word);
    return it != words.end() ? L("word." + it.value()) : word;
}

QJsonObject Style::toJson() const {
    QJsonObject o;
    o["id"] = id;
    o["name"] = name;
    o["animal"] = animalId(animal);
    o["pattern"] = int(pattern);
    o["fur"] = fur;
    o["fur2"] = fur2;
    o["eye"] = eye;
    o["pupil"] = pupil;
    o["pupilSize"] = double(pupilSize);
    o["eyeSize"] = double(eyeSize);
    o["outline"] = outline;
    o["outlineWidth"] = double(outlineWidth);
    o["inner"] = inner;
    o["nose"] = nose;
    o["accent"] = accent;
    o["accessory"] = accessoryId(accessory);
    o["accessoryColor"] = accessoryColor;
    o["chub"] = double(chub);
    o["head"] = double(head);
    o["ears"] = double(ears);
    o["tail"] = double(tail);
    o["fluff"] = double(fluff);
    o["word"] = word;
    o["emoji"] = emoji;
    if (!imageFile.isEmpty()) o["imageFile"] = imageFile;
    if (power != Power::None) o["hero"] = powerId(power);
    return o;
}

std::optional<Style> Style::fromJson(const QJsonObject& o) {
    if (!o.contains("id") && !o.contains("name")) return std::nullopt;
    Style s;
    s.id = o.value("id").toString(QUuid::createUuid().toString(QUuid::WithoutBraces));
    s.name = o.value("name").toString("Midnight");
    s.animal = animalFromId(o.value("animal").toString("cat"));
    s.pattern = Pattern(std::clamp(o.value("pattern").toInt(0), 0, PATTERN_COUNT - 1));
    s.fur = o.value("fur").toString("050505");
    s.fur2 = o.value("fur2").toString("2A2A2A");
    s.eye = o.value("eye").toString("E5B437");
    s.pupil = o.value("pupil").toString("050505");
    s.pupilSize = float(o.value("pupilSize").toDouble(0.68));
    s.eyeSize = float(o.value("eyeSize").toDouble(1.0));
    s.outline = o.value("outline").toString("FAFAF7");
    s.outlineWidth = float(o.value("outlineWidth").toDouble(1.0));
    s.inner = o.value("inner").toString("161616");
    s.nose = o.value("nose").toBool(false);
    s.accent = o.value("accent").toString("E5B437");
    s.accessory = accessoryFromId(o.value("accessory").toString("none"));
    s.accessoryColor = o.value("accessoryColor").toString("D8392F");
    s.chub = float(o.value("chub").toDouble(1.0));
    s.head = float(o.value("head").toDouble(1.0));
    s.ears = float(o.value("ears").toDouble(1.0));
    s.tail = float(o.value("tail").toDouble(1.0));
    s.fluff = float(o.value("fluff").toDouble(1.0));
    s.word = o.value("word").toString("MEOW!");
    s.emoji = o.value("emoji").toString(QString::fromUtf8("🐸"));
    s.imageFile = o.value("imageFile").toString();
    s.power = powerFromId(o.value("hero").toString("none"));
    return s;
}

static QString hsvHex(float h, float sat, float val) {
    h = std::fmod(h, 1.f);
    if (h < 0.f) h += 1.f;
    QColor c = QColor::fromHsvF(h, std::clamp(sat, 0.f, 1.f), std::clamp(val, 0.f, 1.f));
    return toHex(c);
}

Style Style::randomStyle() {
    Style s;
    s.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
    QString rawNames = L("surprise.names");
    QStringList names;
    QString cur;
    for (QChar ch : rawNames) {
        if (ch == ',' || ch == QChar(0xFF0C) || ch == QChar(0x3001)) {
            QString t = cur.trimmed();
            if (!t.isEmpty()) names << t;
            cur.clear();
        } else {
            cur.append(ch);
        }
    }
    if (!cur.trimmed().isEmpty()) names << cur.trimmed();
    s.name = names.isEmpty() ? "Biscuit" : names[randInt(0, names.size() - 1)];

    static const Animal pool[] = {Animal::Cat, Animal::Cat, Animal::Cat, Animal::Fox, Animal::Bunny, Animal::Bear, Animal::Dog};
    s.animal = pool[randInt(0, 6)];
    s.word = animalDefaultWord(s.animal);
    s.pattern = Pattern(randInt(0, 5));
    float h = randFloat(0.f, 1.f);
    bool dark = randBool();
    s.fur = hsvHex(h, randFloat(0.15f, 0.7f), dark ? randFloat(0.1f, 0.35f) : randFloat(0.75f, 1.f));
    s.fur2 = hsvHex(h + randFloat(-0.08f, 0.08f), randFloat(0.2f, 0.7f), dark ? randFloat(0.6f, 1.f) : randFloat(0.3f, 0.6f));
    s.eye = hsvHex(h + 0.5f, 0.65f, 0.95f);
    s.pupil = "101010";
    s.pupilSize = randFloat(0.6f, 0.85f);
    s.inner = hsvHex(0.98f, 0.3f, 0.92f);
    s.nose = randBool();
    s.accent = s.eye;
    s.accessory = Accessory(randInt(0, ACCESSORY_COUNT - 1));
    s.accessoryColor = hsvHex(h + 0.35f, 0.75f, 0.85f);
    s.chub = randFloat(0.88f, 1.22f);
    s.head = randFloat(0.9f, 1.15f);
    s.ears = randFloat(0.8f, 1.25f);
    s.tail = randFloat(0.7f, 1.2f);
    s.fluff = s.animal == Animal::Fox ? 2.4f : randFloat(0.9f, 1.9f);
    return s;
}

} // namespace cat
