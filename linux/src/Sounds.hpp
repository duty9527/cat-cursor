#pragma once

#include "Pose.hpp"
#include "Style.hpp"
#include <QElapsedTimer>
#include <QSoundEffect>
#include <QStringList>
#include <map>
#include <memory>
#include <vector>

namespace cat {

class Sounds {
public:
    static Sounds& instance();

    static QString soundName(Act a, Animal animal);
    static QStringList allNames();

    void play(Act a, Animal animal, double volume);
    QStringList broken();

private:
    Sounds() = default;
    struct Pool {
        std::vector<std::unique_ptr<QSoundEffect>> voices;
        QElapsedTimer lastStart;
        bool hasStarted = false;
    };
    bool start(const QString& name, float volume);
    std::map<QString, Pool> pools;
};

} // namespace cat
