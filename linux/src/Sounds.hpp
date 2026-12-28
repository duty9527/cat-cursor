#pragma once

#include "Pose.hpp"
#include "Style.hpp"
#include <QStringList>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <map>
#include <mutex>
#include <vector>

namespace cat {

class Sounds {
public:
    static Sounds& instance();

    static QString soundName(Act a, Animal animal);
    static QStringList allNames();

    void play(Act a, Animal animal, double volume);
    void stopAll();
    QStringList broken();

private:
    Sounds() = default;
    struct Wave {
        uint32_t sampleRate = 48000;
        uint16_t channels = 1;
        uint16_t bits = 16;
        std::vector<int16_t> samples;
    };

    const Wave* load(const QString& name);
    bool start(const QString& name, double volume);

    std::mutex cacheMtx;
    std::map<QString, Wave> cache;
    std::mutex playMtx;
    std::map<QString, std::chrono::steady_clock::time_point> lastPlayed;
    std::atomic<int> activeVoices{0};
    std::atomic<uint64_t> stopGen{0};
};

} // namespace cat
