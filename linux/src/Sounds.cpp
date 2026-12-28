#include "Sounds.hpp"
#include "Lang.hpp"

#include <QFile>
#include <QUrl>

namespace cat {

Sounds& Sounds::instance() {
    static Sounds inst;
    return inst;
}

QString Sounds::soundName(Act a, Animal animal) {
    switch (a) {
    case Act::LeftPaw:
    case Act::BothPaws: return "tap";
    case Act::RightPaw: return "tap2";
    case Act::Roll: return "roll";
    case Act::Purr: return "purr";
    case Act::Fall: return "fall";
    case Act::Meow: return "voice-" + animalId(animal);
    default: return {};
    }
}

QStringList Sounds::allNames() {
    QStringList list = {"tap", "tap2", "roll", "purr", "fall"};
    for (int i = 0; i < ANIMAL_COUNT; ++i) list << ("voice-" + animalId(Animal(i)));
    return list;
}

void Sounds::play(Act a, Animal animal, double volume) {
    QString n = soundName(a, animal);
    if (n.isEmpty()) return;
    start(n, float(volume));
}

QStringList Sounds::broken() {
    QStringList bad;
    QString dir = Lang::resourceDir("Sounds");
    for (const QString& n : allNames()) {
        QString path = dir + "/" + n + ".wav";
        QFile f(path);
        if (!f.exists() || f.size() < 44) {
            bad << n;
            continue;
        }
        // Verify RIFF/WAVE header so it works cleanly even in headless/CI tests without audio sink
        if (!f.open(QIODevice::ReadOnly)) { bad << n; continue; }
        QByteArray hdr = f.read(12);
        if (hdr.size() < 12 || hdr.left(4) != "RIFF" || hdr.mid(8, 4) != "WAVE") bad << n;
    }
    return bad;
}

bool Sounds::start(const QString& name, float volume) {
    auto it = pools.find(name);
    if (it == pools.end()) {
        QString path = Lang::resourceDir("Sounds") + "/" + name + ".wav";
        if (!QFile::exists(path)) return false;
        QUrl url = QUrl::fromLocalFile(path);
        int count = name.startsWith("tap") ? 4 : 1;
        Pool pool;
        pool.voices.reserve(count);
        for (int i = 0; i < count; ++i) {
            auto fx = std::make_unique<QSoundEffect>();
            fx->setSource(url);
            fx->setLoopCount(1);
            pool.voices.push_back(std::move(fx));
        }
        auto [insIt, _] = pools.emplace(name, std::move(pool));
        it = insIt;
    }

    Pool& pool = it->second;
    if (pool.voices.empty()) return false;

    QSoundEffect* chosen = nullptr;
    for (auto& fx : pool.voices) {
        if (!fx->isPlaying()) { chosen = fx.get(); break; }
    }
    if (!chosen) chosen = pool.voices[0].get();

    if (chosen->isPlaying()) {
        if (pool.voices.size() == 1 && pool.hasStarted && pool.lastStart.elapsed() < 450) {
            return true;
        }
        chosen->stop();
    }
    chosen->setVolume(std::clamp(double(volume), 0.0, 1.0));
    chosen->play();
    pool.lastStart.start();
    pool.hasStarted = true;
    return true;
}

} // namespace cat
