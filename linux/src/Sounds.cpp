#include "Sounds.hpp"
#include "Lang.hpp"

#include <QFile>
#include <algorithm>
#include <cmath>
#include <cstring>
#include <thread>

#ifdef HAVE_LIBPULSE_SIMPLE
#include <pulse/error.h>
#include <pulse/simple.h>
#else
#include <QAudioFormat>
#include <QAudioSink>
#include <QBuffer>
#include <QCoreApplication>
#include <QMediaDevices>
#include <QMetaObject>
#endif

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

void Sounds::stopAll() {
    stopGen.fetch_add(1, std::memory_order_relaxed);
}

const Sounds::Wave* Sounds::load(const QString& name) {
    std::lock_guard<std::mutex> lk(cacheMtx);
    if (auto it = cache.find(name); it != cache.end()) return &it->second;

    QString path = Lang::resourceDir("Sounds") + "/" + name + ".wav";
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) return nullptr;
    QByteArray raw = f.readAll();
    if (raw.size() < 44) return nullptr;
    const auto* d = reinterpret_cast<const uint8_t*>(raw.constData());
    const size_t sz = size_t(raw.size());
    if (std::memcmp(d, "RIFF", 4) != 0 || std::memcmp(d + 8, "WAVE", 4) != 0) return nullptr;

    auto readU16 = [&](size_t off) -> uint16_t {
        return uint16_t(d[off]) | (uint16_t(d[off + 1]) << 8);
    };
    auto readU32 = [&](size_t off) -> uint32_t {
        return uint32_t(d[off]) | (uint32_t(d[off + 1]) << 8) |
               (uint32_t(d[off + 2]) << 16) | (uint32_t(d[off + 3]) << 24);
    };

    Wave w;
    bool haveFmt = false, haveData = false;
    size_t pos = 12;
    while (pos + 8 <= sz) {
        uint32_t chunkSize = readU32(pos + 4);
        size_t body = pos + 8;
        if (body + chunkSize > sz) break;
        if (std::memcmp(d + pos, "fmt ", 4) == 0 && chunkSize >= 16) {
            uint16_t audioFmt = readU16(body);
            w.channels = readU16(body + 2);
            w.sampleRate = readU32(body + 4);
            w.bits = readU16(body + 14);
            haveFmt = (audioFmt == 1 && w.bits == 16 && w.channels >= 1 && w.channels <= 2 && w.sampleRate >= 8000);
        } else if (std::memcmp(d + pos, "data", 4) == 0) {
            size_t count = chunkSize / sizeof(int16_t);
            w.samples.resize(count);
            if (count > 0) std::memcpy(w.samples.data(), d + body, count * sizeof(int16_t));
            haveData = true;
        }
        pos = body + chunkSize + (chunkSize & 1u);
    }
    if (!haveFmt || !haveData || w.samples.empty()) return nullptr;
    auto [it, _] = cache.emplace(name, std::move(w));
    return &it->second;
}

void Sounds::play(Act a, Animal animal, double volume) {
    QString n = soundName(a, animal);
    if (n.isEmpty()) return;
    start(n, volume);
}

QStringList Sounds::broken() {
    QStringList bad;
    for (const QString& n : allNames()) {
        const Wave* w = load(n);
        if (!w || w->samples.size() < 1000 || w->bits != 16) bad << n;
    }
    return bad;
}

bool Sounds::start(const QString& name, double volume) {
    double v = std::clamp(volume, 0.0, 1.0);
    if (v <= 0.001) return true;

    const Wave* w = load(name);
    if (!w) return false;

    const auto now = std::chrono::steady_clock::now();
    {
        std::lock_guard<std::mutex> lk(playMtx);
        if (!name.startsWith("tap")) {
            auto it = lastPlayed.find(name);
            if (it != lastPlayed.end() &&
                std::chrono::duration_cast<std::chrono::milliseconds>(now - it->second).count() < 450) {
                return true; // holding a volume key must not stutter
            }
        }
        if (activeVoices.load(std::memory_order_relaxed) >= 6) return true;
        lastPlayed[name] = now;
        activeVoices.fetch_add(1, std::memory_order_relaxed);
    }

    // Perceptual gain curve applied directly in PCM so PipeWire/WirePlumber stream-restore
    // can never lock or override the app's volume slider.
    const double gain = std::pow(v, 1.5);
    std::vector<int16_t> scaled(w->samples.size());
    for (size_t i = 0; i < w->samples.size(); ++i) {
        double s = std::round(double(w->samples[i]) * gain);
        scaled[i] = int16_t(std::clamp(s, -32768.0, 32767.0));
    }

    const uint32_t rate = w->sampleRate;
    const uint8_t ch = uint8_t(w->channels);
    const uint64_t myGen = stopGen.load(std::memory_order_relaxed);
    const std::string streamName = name.toStdString();

#ifdef HAVE_LIBPULSE_SIMPLE
    std::thread([this, pcm = std::move(scaled), rate, ch, myGen, streamName]() {
        struct Guard {
            std::atomic<int>& counter;
            ~Guard() { counter.fetch_sub(1, std::memory_order_relaxed); }
        } guard{activeVoices};

        pa_sample_spec ss{};
        ss.format = PA_SAMPLE_S16LE;
        ss.rate = rate;
        ss.channels = ch;

        int err = 0;
        pa_simple* s = pa_simple_new(nullptr, "Cat Cursor", PA_STREAM_PLAYBACK, nullptr,
                                     streamName.c_str(), &ss, nullptr, nullptr, &err);
        if (!s) return;

        // Write in ~20ms slices so toggling sound off stops playback almost immediately.
        const size_t chunkSamples = std::max<size_t>(256, size_t(rate) * ch / 50);
        size_t offset = 0;
        bool aborted = false;
        while (offset < pcm.size()) {
            if (stopGen.load(std::memory_order_relaxed) != myGen) {
                aborted = true;
                break;
            }
            size_t n = std::min(chunkSamples, pcm.size() - offset);
            if (pa_simple_write(s, pcm.data() + offset, n * sizeof(int16_t), &err) < 0) {
                aborted = true;
                break;
            }
            offset += n;
        }
        if (aborted) pa_simple_flush(s, &err);
        else pa_simple_drain(s, &err);
        pa_simple_free(s);
    }).detach();
#else
    if (!QCoreApplication::instance()) {
        activeVoices.fetch_sub(1, std::memory_order_relaxed);
        return false;
    }
    QByteArray bytes(reinterpret_cast<const char*>(scaled.data()), qsizetype(scaled.size() * sizeof(int16_t)));
    QMetaObject::invokeMethod(QCoreApplication::instance(), [this, bytes = std::move(bytes), rate, ch]() mutable {
        QAudioFormat fmt;
        fmt.setSampleRate(int(rate));
        fmt.setChannelCount(int(ch));
        fmt.setSampleFormat(QAudioFormat::Int16);
        auto* sink = new QAudioSink(QMediaDevices::defaultAudioOutput(), fmt);
        auto* buf = new QBuffer(sink);
        buf->setData(bytes);
        buf->open(QIODevice::ReadOnly);
        QObject::connect(sink, &QAudioSink::stateChanged, sink, [this, sink](QAudio::State st) {
            if (st == QAudio::IdleState || st == QAudio::StoppedState) {
                activeVoices.fetch_sub(1, std::memory_order_relaxed);
                sink->deleteLater();
            }
        });
        sink->start(buf);
    }, Qt::QueuedConnection);
#endif
    return true;
}

} // namespace cat
