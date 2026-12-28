#pragma once

#include "Model.hpp"
#include "Overlay.hpp"
#include "PlayWidgets.hpp"
#include "Pose.hpp"
#include "Powers.hpp"
#include "Renderer.hpp"

#include <QElapsedTimer>
#include <QOpenGLWidget>
#include <QPointer>
#include <QTimer>
#include <QWidget>

class QLineEdit;
class QLabel;
class QScrollArea;
class QHBoxLayout;
class QVBoxLayout;

namespace cat {

class StageWidget : public QOpenGLWidget {
    Q_OBJECT
public:
    explicit StageWidget(Model* model, QWidget* parent = nullptr);
    ~StageWidget() override;

    void playAct(Act a);
    void setBones(bool on) { bones = on; update(); }
    bool showBones() const { return bones; }
    Act currentAct() const { return act; }

protected:
    void initializeGL() override;
    void paintGL() override;
    void mousePressEvent(QMouseEvent* e) override;
    void mouseMoveEvent(QMouseEvent* e) override;

private:
    void tick();

    Model* model = nullptr;
    GLRenderer gl;
    Animator anim;
    Powers powers;
    Act act = Act::Idle;
    std::optional<Act> cue;
    bool bones = false;
    QPointF lastDrag;
    QTimer timer;
    QElapsedTimer clock;
    qint64 lastNs = 0;
    QImage fxBuf;
};

class StudioWindow : public QWidget {
    Q_OBJECT
public:
    StudioWindow(Model* model, Overlay* overlay, QWidget* parent = nullptr);

    void refreshAll();

protected:
    void closeEvent(QCloseEvent* e) override;

private:
    void buildTopBar();
    void buildStageArea();
    void buildTabBar();
    void buildTabContent();
    void syncCursorControls();
    void buildGallery();
    void applyThemePalette();

    Model* model = nullptr;
    Overlay* overlay = nullptr;
    int currentTab = 0;
    int lastBuiltTab = -1;

    QPointer<PlayToggle> tabHideArrowToggle;
    QPointer<PlayToggle> tabDotToggle;
    QPointer<PlayToggle> tabSoundsToggle;
    QPointer<PlaySlider> tabVolumeSlider;
    QPointer<PlayToggle> tabLoginToggle;
    QPointer<QLabel> tabLoginErrorLbl;

    StageWidget* stage = nullptr;
    QLabel* badgeLbl = nullptr;
    QPushButton* yarnLookBtn = nullptr;
    QPushButton* partsLookBtn = nullptr;
    QPushButton* langBtn = nullptr;
    PlayToggle* masterToggle = nullptr;

    QLabel* turnHintLbl = nullptr;
    PillButton* bonesBtn = nullptr;
    QWidget* actBarWidget = nullptr;

    QWidget* tabBtnRow = nullptr;
    QLabel* tabTitleLbl = nullptr;
    QWidget* tabCard = nullptr;
    QScrollArea* tabScroll = nullptr;

    QLabel* galleryTitleLbl = nullptr;
    PillButton* surpriseBtn = nullptr;
    PillButton* copyBtn = nullptr;
    PillButton* deleteBtn = nullptr;
    QScrollArea* galleryScroll = nullptr;
    QWidget* galleryStrip = nullptr;
};

} // namespace cat
