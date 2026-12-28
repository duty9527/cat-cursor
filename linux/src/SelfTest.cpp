#include "SelfTest.hpp"
#include "Follower.hpp"
#include "Lang.hpp"
#include "Model.hpp"
#include "Powers.hpp"
#include "Rig.hpp"
#include "Sounds.hpp"
#include "Style.hpp"
#include "Toys.hpp"

#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QJsonDocument>
#include <QSet>
#include <cstdio>
#include <functional>

namespace cat {

bool SelfTest::runLogic() {
    bool ok = true;
    auto check = [&](const QString& name, bool cond, const QString& note = {}) {
        std::printf("%s %s %s\n", cond ? "PASS" : "FAIL", name.toUtf8().constData(), note.toUtf8().constData());
        ok = ok && cond;
    };
    auto run = [](double secs, Follower& f, std::function<MouseSample(double, int)> g) {
        QSet<int> s;
        int steps = int(secs * 60.0);
        for (int i = 0; i < steps; ++i) {
            f.step(1.0 / 60.0, g(double(i) / 60.0, i));
            s.insert(int(f.anim.act));
        }
        return s;
    };
    auto at = [](double x, double y) {
        MouseSample m; m.p = {x, y}; return m;
    };
    auto fresh = [&]() {
        Follower f; f.size = 0.72; f.jump({500, 500});
        run(1.5, f, [&](double, int) { return at(500, 500); });
        return f;
    };

    Follower f = fresh();
    check("settles to idle", f.anim.act == Act::Idle, actId(f.anim.act));
    V2 paw = projectGround(std::cos(f.anim.heading) * 33.f, std::sin(f.anim.heading) * 33.f);
    check("paws rest on the pointer",
          std::hypot(f.pos.x() + paw.x * 0.72 - 500.0, f.pos.y() + paw.y * 0.72 - 501.0) < 2.0);

    const std::tuple<const char*, double, double> dirs[4] = {
        {"right", 900.0, 500.0}, {"left", 100.0, 500.0}, {"up", 500.0, 900.0}, {"down", 500.0, 100.0}
    };
    for (auto [n, x, y] : dirs) {
        f = fresh();
        auto s = run(0.6, f, [&](double, int) { return at(x, y); });
        check(QString("runs ") + n, s.contains(int(Act::Run)));
        check(QString("catches up ") + n, std::hypot(f.pos.x() - x, f.pos.y() - y) < 45.0, QString("gap %1").arg(int(f.gap)));
    }

    const std::pair<const char*, float> angles[4] = {
        {"right", 0.f}, {"left", PI}, {"up", PI * 0.5f}, {"down", -PI * 0.5f}
    };
    for (auto [n, a] : angles) {
        for (double v : {60.0, 150.0, 400.0}) {
            f = fresh();
            run(1.0, f, [&](double t, int) { return at(500.0 + std::cos(a) * v * t, 500.0 + std::sin(a) * v * t); });
            check(QString("faces %1 when going %1 at %2").arg(n).arg(int(v)),
                  std::abs(wrapAngle(f.anim.heading - a)) < 0.3f, QString::number(f.anim.heading));
        }
    }

    f = fresh();
    float worst = 0.f;
    run(20.0, f, [&](double t, int i) {
        MouseSample m = at(500.0 + 380.0 * std::sin(t * 3.1) * std::cos(t * 1.7),
                           500.0 + 300.0 * std::sin(t * 2.3));
        m.leftClicks = (i % 47 == 0) ? 1 : 0;
        m.scroll = (i % 200 < 30) ? 6.0 : 0.0;
        const Pose& p = f.anim.pose;
        worst = std::max({worst, len(p.head), len(p.hip), len(p.chest), len(p.fl)});
        if (std::isnan(worst)) worst = 999.f;
        return m;
    });
    check("body holds together", worst < 95.f, QString::number(worst));

    f = fresh();
    for (int i = 0; i < 40; ++i) { MouseSample m = at(900, 500); m.leftClicks = 1; f.step(0.5, m); }
    check("survives a slow computer", len(f.anim.pose.head) < 95.f);

    f = fresh(); check("slow move walks", run(1.0, f, [&](double t, int) { return at(500 + 90 * t, 500); }).contains(int(Act::Walk)));
    f = fresh(); check("left click", run(0.1, f, [&](double, int i) { auto m = at(500, 500); m.leftClicks = (i == 2) ? 1 : 0; return m; }).contains(int(Act::LeftPaw)));
    f = fresh(); check("right click", run(0.1, f, [&](double, int i) { auto m = at(500, 500); m.rightClicks = (i == 2) ? 1 : 0; return m; }).contains(int(Act::RightPaw)));
    f = fresh(); check("middle click", run(0.1, f, [&](double, int i) { auto m = at(500, 500); m.otherClicks = (i == 2) ? 1 : 0; return m; }).contains(int(Act::BothPaws)));
    f = fresh(); check("drag", run(0.5, f, [&](double t, int i) { auto m = at(500 + 100 * t, 500); m.left = true; m.leftClicks = (i == 0) ? 1 : 0; return m; }).contains(int(Act::Drag)));
    run(1.0, f, [&](double, int) { return at(550, 500); }); check("drag ends", f.anim.act == Act::Idle, actId(f.anim.act));
    f = fresh(); check("scroll rolls", run(0.4, f, [&](double, int) { auto m = at(500, 500); m.scroll = 4; return m; }).contains(int(Act::Roll)));
    run(1.0, f, [&](double, int) { return at(500, 500); }); check("roll ends", f.anim.act == Act::Idle, actId(f.anim.act));
    f = fresh(); check("volume talks", run(0.1, f, [&](double, int i) { auto m = at(500, 500); if (i == 1) m.volume = 0.5f; return m; }).contains(int(Act::Meow)));
    f = fresh(); check("busy waits", run(0.2, f, [&](double, int) { auto m = at(500, 500); m.busy = true; return m; }).contains(int(Act::Loading)));

    f = fresh();
    auto s = run(1.6, f, [&](double t, int) { return at(500 + 35 * std::sin(t * TWO_PI * 3), 500); });
    check("gentle shake purrs", s.contains(int(Act::Purr)) && !s.contains(int(Act::Fall)));
    f = fresh();
    s = run(1.6, f, [&](double t, int) { return at(500 + 150 * std::sin(t * TWO_PI * 4), 500); });
    check("hard shake falls", s.contains(int(Act::Fall)) && !s.contains(int(Act::Purr)));

    const std::tuple<const char*, double, double, Act> spins[2] = {
        {"spinning", 150.0, 4.0, Act::Fall}, {"purring", 35.0, 3.0, Act::Purr}
    };
    for (auto [n, wide, fast, a] : spins) {
        f = fresh();
        for (int i = 0; i < 200 && f.anim.act != a; ++i)
            f.step(1.0 / 60.0, at(500 + wide * std::sin(double(i) / 60.0 * TWO_PI * fast), 500));
        int stalls = 0, busy = 0; double far = 0;
        for (int i = 0; i < 100; ++i) {
            double q = double(i) / 60.0 * 2.2; QPointF p = f.pos;
            f.step(1.0 / 60.0, at(500 + 400 * std::sin(q), 900 - 400 * std::cos(q)));
            if (f.anim.act == a) busy++;
            if (i > 30) { far = std::max(far, f.gap); if (std::hypot(f.pos.x() - p.x(), f.pos.y() - p.y()) < 2.0) stalls++; }
        }
        check(QString("glides along while ") + n, stalls == 0 && busy == 100 && far < 260.0);
    }

    f = fresh(); s = run(60.0, f, [&](double, int) { return at(500, 500); });
    check("sits, then sleeps", s.contains(int(Act::Sit)) && f.anim.act == Act::Sleep);
    check("wakes", run(0.3, f, [&](double, int) { return at(530, 500); }).contains(int(Act::Wake)));
    f = fresh(); f.allowSleep = false;
    check("no nap when off", !run(60.0, f, [&](double, int) { return at(500, 500); }).contains(int(Act::Sleep)));

    auto left = [&](Plaything toy) { Follower x = fresh(); x.toy = toy; return x; };
    f = left(Plaything::Yarn);
    check("does not play too soon", !run(8.0, f, [&](double, int) { return at(500, 500); }).contains(int(Act::Play)));
    s = run(40.0, f, [&](double, int) { return at(500, 500); });
    check("plays when left alone, with breaks", s.contains(int(Act::Play)) && s.contains(int(Act::Sit)) && !s.contains(int(Act::Sleep)));
    run(40.0, f, [&](double, int) { return at(500, 500); });
    check("sleeps after playing", f.anim.act == Act::Sleep);
    f = left(Plaything::Fish);
    check("plays nothing while you type", !run(60.0, f, [&](double, int i) { auto m = at(500, 500); m.typed = (i % 60 == 0); return m; }).contains(int(Act::Play)));

    for (Plaything toy : REAL_PLAYTHINGS) {
        f = left(toy);
        run(18.0, f, [&](double, int) { return at(500, 500); });
        check("plays with " + playthingId(toy), f.anim.act == Act::Play && f.anim.toy == toy && f.anim.toyShow > 0.95f);
        float jump = 0.f, body = 0.f;
        V3 was = playthingSpot(toy, 0.f).p;
        for (int i = 1; i < 3000; ++i) {
            V3 p = playthingSpot(toy, float(i) / 120.f).p;
            jump = std::max(jump, len(p - was));
            was = p;
        }
        Animator a; a.toys = toy; a.play(Act::Play);
        for (int i = 0; i < 1500; ++i) {
            a.step(1.f / 60.f);
            body = std::max({body, len(a.pose.head), len(a.pose.fl), len(a.pose.hl)});
        }
        check(playthingId(toy) + " moves smoothly", jump < 5.f && body < 95.f, QString("%1 %2").arg(jump).arg(body));
        run(0.1, f, [&](double, int) { return at(560, 500); });
        check("drops the " + playthingId(toy) + " when the mouse moves", f.anim.act != Act::Play);
        run(0.4, f, [&](double, int) { return at(560, 500); });
        check("and it is gone", f.anim.toyShow < 0.02f);
    }
    f = left(Plaything::None); check("no toy, no play", !run(39.0, f, [&](double, int) { return at(500, 500); }).contains(int(Act::Play)));
    f = left(Plaything::Any); run(18.0, f, [&](double, int) { return at(500, 500); });
    check("surprise picks a real toy", playthingIsReal(f.anim.toy) && f.anim.act == Act::Play);

    auto cues = [&](double secs, std::function<MouseSample(double, int)> g) {
        Follower x = fresh(); QVector<Act> out;
        for (int i = 0; i < int(secs * 60.0); ++i) {
            x.step(1.0 / 60.0, g(double(i) / 60.0, i));
            if (x.cue) out.push_back(*x.cue);
        }
        return out;
    };
    check("one sound per click", cues(1.0, [&](double, int i) { auto m = at(500, 500); m.leftClicks = (i == 2) ? 1 : 0; return m; }) == QVector<Act>{Act::LeftPaw});
    check("one sound per scroll", cues(1.0, [&](double, int) { auto m = at(500, 500); m.scroll = 4; return m; }) == QVector<Act>{Act::Roll});
    check("one sound per volume change", cues(1.0, [&](double, int i) { auto m = at(500, 500); if (i == 1) m.volume = 0.5f; return m; }) == QVector<Act>{Act::Meow});
    check("hard shake sounds once", cues(1.6, [&](double t, int) { return at(500 + 150 * std::sin(t * TWO_PI * 4), 500); }) == QVector<Act>{Act::Fall});
    check("moving and resting are silent", cues(60.0, [&](double t, int) { return at(500 + std::min(400.0, 300.0 * t), 500); }).isEmpty());

    QStringList badSounds = Sounds::instance().broken();
    check("every sound file valid", badSounds.isEmpty(), badSounds.join(" "));

    bool roundTripOk = true;
    for (int i = 0; i < 200; ++i) {
        Style r = Style::randomStyle();
        auto decoded = Style::fromJson(r.toJson());
        if (!decoded || *decoded != r) { roundTripOk = false; break; }
    }
    check("style JSON round trip (200 random styles)", roundTripOk);

    f = fresh();
    run(0.6, f, [&](double, int) { return at(900, 500); });
    run(1.5, f, [&](double, int) { return at(900, 500); });
    check("turns back to face you", std::abs(wrapAngle(f.anim.heading + 0.8f)) < 0.1f, QString::number(f.anim.heading));

    // Persistence & Languages tests (when CATCURSOR_DIR is set)
    if (!qgetenv("CATCURSOR_DIR").isEmpty()) {
        Model q;
        q.setSounds(false); q.setSoundVolume(0.3); q.save();
        { Model r; check("sound settings are remembered", !r.sounds && std::abs(r.soundVolume - 0.3) < 1e-4); }
        q.setSounds(true); q.setSoundVolume(0.5); q.save();

        Model a;
        a.setSelected("marmalade");
        a.edit([](Style& st) { st.fur = "3366FF"; });
        a.edit([](Style& st) { st.name = "Blue"; });
        check("editing a built-in makes one copy", a.custom.size() == 1 && a.current().name == "Blue" && Style::builtins()[1].fur == "F08C2E");
        a.save();
        Model b;
        check("custom style survives a restart", b.custom == a.custom && b.current() == a.current());
        b.remove(b.current());
        check("delete falls back to Midnight", b.custom.isEmpty() && b.current().id == "midnight");
    }

    if (const Language* en = Lang::english()) {
        QSet<QString> ids;
        for (const auto& l : Lang::all()) if (l.file.isEmpty()) ids.insert(l.id);
        check("ships five languages", ids.contains("en") && ids.contains("zh-Hans") && ids.contains("fr") && ids.contains("ja") && ids.contains("es"));
        for (const auto& l : Lang::all()) {
            if (!l.file.isEmpty() || l.id == "en") continue;
            QStringList gone;
            for (auto it = en->texts.begin(); it != en->texts.end(); ++it) {
                if (Language::baseKey(it.key()) == it.key() && !l.texts.contains(it.key())) gone << it.key();
            }
            check(l.name + " is complete", gone.isEmpty(), gone.join(" "));
        }
        Lang::use("en");
        auto finds = [](const QStringList& w) -> QString { const auto* m = Lang::match(w); return m ? m->id : QString(); };
        check("follows the computer",
              finds({"fr-CA"}) == "fr" && finds({"zh-CN"}) == "zh-Hans" && finds({"zh-Hans-SG"}) == "zh-Hans" &&
              finds({"es_MX"}) == "es" && finds({"ja"}) == "ja" && finds({"xx", "ja-JP"}) == "ja" && finds({"en-GB", "fr"}) == "en");
        check("Traditional Chinese readers don't get Simplified", finds({"zh-Hant-TW"}).isEmpty() && finds({"zh-HK"}).isEmpty());

        Lang::use("fr");
        Style mine = Style::builtins()[8];
        QString shown = mine.title();
        mine.id = "X"; mine.name = "Bear"; mine.word = "Hello";
        check("built-in styles are translated, own names and words are not",
              shown == "Ours" && mine.title() == "Bear" && mine.says() == "Hello" && Style::builtins()[8].says() == "GROAR !");
        check("a copy of a copy keeps its name", Model::copyName("Ours") == "Ours à moi" && Model::copyName("Ours à moi") == "Ours à moi");
        check("fills in words", L("delete.ask", {{"name", "{name} $1"}}) == "Supprimer « {name} $1 » ?");
        Lang::use("en");
    }

    // Heroes
    int heroCount = 0;
    for (const auto& st : Style::builtins()) if (st.power != Power::None) heroCount++;
    check("six heroes", heroCount == 6);

    QByteArray oldJson = R"({"pattern":1,"name":"Old","accent":"E5B437","accessory":"collar","fluff":1,"outline":"FAFAF7","ears":1,"word":"MEOW!","head":1,"emoji":"🐸","pupil":"15181C","eye":"F2D24B","accessoryColor":"D8392F","animal":"cat","eyeSize":1,"outlineWidth":1,"fur2":"59626F","pupilSize":0.8,"inner":"C8A3A6","nose":true,"chub":1,"tail":1,"id":"OLD","fur":"8E97A3"})";
    auto oldDecoded = Style::fromJson(QJsonDocument::fromJson(oldJson).object());
    check("styles saved before heroes still open", oldDecoded.has_value() && oldDecoded->power == Power::None);

    for (const auto& st : Style::builtins()) {
        Powers p;
        bool hero = (st.power != Power::None);
        f = fresh();
        int most = 0;
        auto go = [&](double secs, std::function<MouseSample(double, int)> g) {
            for (int i = 0; i < int(secs * 60.0); ++i) {
                f.step(1.0 / 60.0, g(double(i) / 60.0, i));
                p.step(1.0 / 60.0, st.power, st, f.pos, 0.72, f.anim.act, f.cue, f.pos);
                most = std::max(most, int(p.sparks(st, 0.72).size()));
            }
        };
        go(3.0, [&](double t, int) { return at(500 + 700 * std::sin(t * 4), 500 + 300 * std::cos(t * 5)); });
        int trail = most;
        most = 0;
        go(3.0, [&](double, int) { return at(500, 500); });
        most = 0;
        go(0.4, [&](double, int i) { auto m = at(500, 500); m.leftClicks = (i == 2) ? 1 : 0; return m; });
        check(st.name + ": trail and tap", hero ? (trail > 15 && most > 3) : (trail == 0 && most == 0),
              QString("trail %1, tap %2").arg(trail).arg(most));
        go(45.0, [&](double, int) { return at(500, 500); });
        check(st.name + ": nothing left while asleep", p.empty());
    }

    return ok;
}

} // namespace cat
