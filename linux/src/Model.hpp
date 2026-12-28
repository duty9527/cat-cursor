#pragma once

#include "Lang.hpp"
#include "Pose.hpp"
#include "Style.hpp"
#include "Toys.hpp"
#include <QObject>
#include <QTimer>
#include <QVector>
#include <functional>

namespace cat {

class Model : public QObject {
    Q_OBJECT
public:
    explicit Model(QObject* parent = nullptr);

    QVector<Style> custom;
    QString selected = "midnight";
    bool enabled = true;
    double size = 72.0;
    double opacity = 1.0;
    bool hidePointer = true;
    bool showDot = true;
    bool hideTyping = true;
    bool naps = true;
    bool sounds = true;
    double soundVolume = 0.5;
    QString language; // "" = follow system
    Look look = Look::Yarn;
    Plaything toy = Plaything::Yarn;
    QString loginError;

    QVector<Style> all() const;
    Style current() const;

    void setSelected(const QString& id);
    void setEnabled(bool v);
    void setSize(double v);
    void setOpacity(double v);
    void setHidePointer(bool v);
    void setShowDot(bool v);
    void setHideTyping(bool v);
    void setNaps(bool v);
    void setSounds(bool v);
    void setSoundVolume(double v);
    void setLanguage(const QString& id);
    void setLook(Look l);
    void setToy(Plaything t);

    void edit(const std::function<void(Style&)>& change);
    void add(const Style& s);
    void duplicate();
    static QString copyName(const QString& n);
    void remove(const Style& s);

    bool setPictureFromFile(const QString& srcPath, QString* errOut = nullptr);
    bool atLogin() const;
    void setAtLogin(bool on);

    void playSound(Act a) const;
    void save();
    void load();

Q_SIGNALS:
    void toggled(bool on);
    void styleChanged();
    void lookChanged();
    void languageChanged();
    void settingsChanged();
    void toyChanged(Plaything toy);

private:
    void scheduleSave();
    QString settingsPath() const;
    QString stylesPath() const;

    QTimer saveTimer;
};

} // namespace cat
