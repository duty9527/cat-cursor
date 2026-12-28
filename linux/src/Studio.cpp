#include "Studio.hpp"
#include "Effects.hpp"
#include "Lang.hpp"
#include "Rig.hpp"
#include "Still.hpp"
#include "Toys.hpp"

#include <QCloseEvent>
#include <QFileDialog>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLayout>
#include <QLineEdit>
#include <QMessageBox>
#include <QMouseEvent>
#include <QOpenGLExtraFunctions>
#include <QPainter>
#include <QScrollArea>
#include <QScrollBar>
#include <QVBoxLayout>

namespace cat {

// Centered wrapping flow layout matching SwiftUI's `Flow`
class FlowLayout : public QLayout {
public:
    explicit FlowLayout(QWidget* parent = nullptr, int hGap = 6, int vGap = 6)
        : QLayout(parent), hg(hGap), vg(vGap) { setContentsMargins(0, 0, 0, 0); }
    ~FlowLayout() override {
        while (auto* it = takeAt(0)) delete it;
    }
    void addItem(QLayoutItem* item) override { items.push_back(item); }
    int count() const override { return int(items.size()); }
    QLayoutItem* itemAt(int i) const override { return (i >= 0 && i < items.size()) ? items[i] : nullptr; }
    QLayoutItem* takeAt(int i) override { return (i >= 0 && i < items.size()) ? items.takeAt(i) : nullptr; }
    bool hasHeightForWidth() const override { return true; }
    int heightForWidth(int width) const override { return doLayout(QRect(0, 0, width, 0), true); }
    QSize sizeHint() const override { return minimumSize(); }
    QSize minimumSize() const override {
        QSize s;
        for (auto* it : items) s = s.expandedTo(it->minimumSize());
        return s;
    }
    void setGeometry(const QRect& rect) override {
        QLayout::setGeometry(rect);
        doLayout(rect, false);
    }

private:
    int doLayout(const QRect& rect, bool testOnly) const {
        struct Row { QVector<QLayoutItem*> list; int width = 0; int height = 0; };
        QVector<Row> rows(1);
        int maxW = std::max(100, rect.width());
        for (auto* it : items) {
            QSize sz = it->sizeHint();
            Row& cur = rows.last();
            int addW = cur.list.isEmpty() ? sz.width() : (hg + sz.width());
            if (!cur.list.isEmpty() && cur.width + addW > maxW) {
                rows.push_back({});
                rows.last().list.push_back(it);
                rows.last().width = sz.width();
                rows.last().height = sz.height();
            } else {
                cur.list.push_back(it);
                cur.width += addW;
                cur.height = std::max(cur.height, sz.height());
            }
        }
        int y = rect.y();
        for (const auto& r : rows) {
            int x = rect.x() + std::max(0, (rect.width() - r.width) / 2);
            for (auto* it : r.list) {
                QSize sz = it->sizeHint();
                if (!testOnly) it->setGeometry(QRect(QPoint(x, y), sz));
                x += sz.width() + hg;
            }
            if (!r.list.isEmpty()) y += r.height + vg;
        }
        return std::max(0, y - rect.y() - vg);
    }

    QVector<QLayoutItem*> items;
    int hg = 6, vg = 6;
};

// ---------------- StageWidget ----------------

StageWidget::StageWidget(Model* model_, QWidget* parent)
    : QOpenGLWidget(parent), model(model_) {
    setFixedSize(430, 326);
    setCursor(Qt::OpenHandCursor);
    setAttribute(Qt::WA_TranslucentBackground);
    setUpdateBehavior(QOpenGLWidget::NoPartialUpdate);

    connect(&timer, &QTimer::timeout, this, &StageWidget::tick);
    clock.start();
    lastNs = clock.nsecsElapsed();
    timer.start(16);
}

StageWidget::~StageWidget() {
    makeCurrent();
    gl.destroy();
    doneCurrent();
}

void StageWidget::playAct(Act a) {
    act = a;
    cue = a;
    if (a == Act::Play) anim.toys = model->toy;
    anim.play(a, true);
}

void StageWidget::initializeGL() {
    gl.init(context());
}

void StageWidget::tick() {
    if (!isVisible()) return;
    qint64 now = clock.nsecsElapsed();
    double dt = std::clamp(double(now - lastNs) / 1e9, 0.001, 0.05);
    lastNs = now;

    anim.gait = (act == Act::Run) ? 2.7f : 1.5f;
    if (anim.finished()) anim.play(act, true);
    anim.step(float(dt));

    Style s = model->current();
    double k = double(width()) / double(CANVAS_W);
    double h = anim.heading;
    double v = (anim.act == Act::Run) ? 420.0 : 0.0;
    QPointF feet(120.0 * k, 58.0 * k);
    QPointF paw(feet.x() + std::cos(h) * 33.0 * k, feet.y() + std::sin(h) * 14.0 * k);
    QPointF drift(-std::cos(h) * v * k, -std::sin(h) * v * 0.42 * k);
    powers.step(dt, s.animal == Animal::Picture ? Power::None : s.power, s, feet, k,
                anim.act, cue, paw, drift, false);
    cue.reset();
    update();
}

void StageWidget::paintGL() {
    auto* f = context()->extraFunctions();
    qreal dpr = devicePixelRatioF();
    int fbW = std::max(1, int(std::lround(width() * dpr)));
    int fbH = std::max(1, int(std::lround(height() * dpr)));

    auto pal = lookPalette(model->look);
    QColor bgCol = pal.page();
    f->glViewport(0, 0, fbW, fbH);
    f->glClearColor(float(bgCol.redF()), float(bgCol.greenF()), float(bgCol.blueF()), 1.f);
    f->glClear(GL_COLOR_BUFFER_BIT);
    if (!gl.isReady()) return;

    Style s = model->current();
    double k = double(width()) / double(CANVAS_W);
    QRectF stageWorld(0, 0, width(), height());

    // Subtle ground ellipse behind cat
    QImage bg(fbW, fbH, QImage::Format_RGBA8888_Premultiplied);
    bg.fill(Qt::transparent);
    {
        QPainter p(&bg);
        p.setRenderHint(QPainter::Antialiasing, true);
        p.scale(dpr, dpr);
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(0, 0, 0, 14));
        p.drawEllipse(QRectF(width() * 0.5 - 150, height() * 0.5 + 15, 300, 118));
    }
    gl.drawImage(bg, 0, 0, float(fbW), float(fbH), fbW, fbH, 1.f);

    if (!powers.empty()) {
        gl.drawSparks(powers.sparks(s, k), stageWorld, fbW, fbH, 1.f);
    }

    RigFrame rf = buildRig(anim.pose, s, anim.heading + anim.spin(), anim.eyes(),
                           anim.act == Act::Loading ? frac(anim.time * 1.1f) : -1.f,
                           anim.time, 1.f, anim.wind);

    int catW = fbW;
    int catH = int(std::lround(double(fbW) * CANVAS_H / CANVAS_W));
    int catY = int(std::lround((fbH - catH) * 0.5 + 18 * dpr));
    bool pic = (s.animal == Animal::Picture);
    bool needFx = pic || Effects::active(anim) || (bones && !pic);
    bool fxBehind = (!pic && anim.act == Act::Play && std::sin(anim.heading) > 0.1f);

    auto drawFx = [&]() {
        if (!needFx) return;
        if (fxBuf.width() != catW || fxBuf.height() != catH) {
            fxBuf = QImage(catW, catH, QImage::Format_RGBA8888_Premultiplied);
        }
        fxBuf.fill(Qt::transparent);
        QPainter p(&fxBuf);
        p.setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform | QPainter::TextAntialiasing);
        p.translate(0, catH);
        p.scale(double(catW) / CANVAS_W, -double(catH) / CANVAS_H);
        if (pic) Effects::drawSticker(p, anim, s);
        if (Effects::active(anim) || (bones && !pic)) Effects::draw(p, anim, rf, s, bones && !pic);
        p.end();
        gl.drawImage(fxBuf, 0, float(catY), float(catW), float(catH), fbW, fbH, 1.f);
    };

    if (fxBehind) drawFx();
    if (!pic) gl.drawCat(rf, 0, catY, catW, catH, float(double(catW) / CANVAS_W), {0.f, 0.f}, 1.f);
    if (!fxBehind) drawFx();
}

void StageWidget::mousePressEvent(QMouseEvent* e) {
    if (e->button() == Qt::LeftButton) {
        lastDrag = e->position();
        setCursor(Qt::ClosedHandCursor);
    }
}

void StageWidget::mouseMoveEvent(QMouseEvent* e) {
    if (e->buttons() & Qt::LeftButton) {
        double dx = e->position().x() - lastDrag.x();
        lastDrag = e->position();
        anim.heading = wrapAngle(anim.heading + float(dx) * 0.014f);
    }
}

// ---------------- StudioWindow ----------------

struct TabDef { const char* key; Bit bit; };
static const TabDef TABS[6] = {
    {"edit.coat", Bit::Coat},
    {"edit.face", Bit::PupilSize},
    {"edit.shape", Bit::Ears},
    {"edit.extras", Bit::Extras},
    {"edit.sticker", Bit::Edge},
    {"tab.cursor", Bit::Size}
};

StudioWindow::StudioWindow(Model* model_, Overlay* overlay_, QWidget* parent)
    : QWidget(parent), model(model_), overlay(overlay_) {
    setObjectName("studioRoot");
    setAttribute(Qt::WA_StyledBackground, true);
    setWindowTitle("Cat Cursor");
    resize(940, 730);
    setMinimumSize(880, 690);

    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(20, 14, 20, 14);
    root->setSpacing(12);

    // Top bar
    auto* topRow = new QHBoxLayout();
    topRow->setSpacing(10);
    badgeLbl = new QLabel(this);
    badgeLbl->setFixedSize(36, 36);
    topRow->addWidget(badgeLbl);
    auto* appTitle = new QLabel("Cat Cursor", this);
    appTitle->setStyleSheet("font-size: 17px; font-weight: 700; color: black;");
    topRow->addWidget(appTitle);
    topRow->addStretch();

    // Look switcher capsule
    auto* lookBox = new QWidget(this);
    lookBox->setStyleSheet("background: rgba(0,0,0,20); border-radius: 16px;");
    auto* lookLay = new QHBoxLayout(lookBox);
    lookLay->setContentsMargins(2, 2, 2, 2);
    lookLay->setSpacing(2);
    yarnLookBtn = new QPushButton(lookBox);
    partsLookBtn = new QPushButton(lookBox);
    yarnLookBtn->setFixedSize(36, 28);
    partsLookBtn->setFixedSize(36, 28);
    yarnLookBtn->setCursor(Qt::PointingHandCursor);
    partsLookBtn->setCursor(Qt::PointingHandCursor);
    connect(yarnLookBtn, &QPushButton::clicked, this, [this]() { model->setLook(Look::Yarn); });
    connect(partsLookBtn, &QPushButton::clicked, this, [this]() { model->setLook(Look::Parts); });
    lookLay->addWidget(yarnLookBtn);
    lookLay->addWidget(partsLookBtn);
    topRow->addWidget(lookBox);

    // Language button
    langBtn = new QPushButton(this);
    langBtn->setCursor(Qt::PointingHandCursor);
    langBtn->setFixedHeight(30);
    connect(langBtn, &QPushButton::clicked, this, [this]() {
        LanguageDialog dlg(model, this);
        dlg.exec();
    });
    topRow->addWidget(langBtn);

    // Master On/Off toggle
    masterToggle = new PlayToggle(L(model->enabled ? "state.on" : "state.off"), model->enabled, true, this);
    connect(masterToggle, &PlayToggle::toggled, this, [this](bool on) { model->setEnabled(on); });
    topRow->addWidget(masterToggle);
    root->addLayout(topRow);

    // Center row: Stage + Settings Tabs
    auto* centerRow = new QHBoxLayout();
    centerRow->setSpacing(18);

    // Left: Stage + act buttons
    auto* leftCol = new QVBoxLayout();
    leftCol->setSpacing(10);
    stage = new StageWidget(model, this);
    auto* stageWrap = new QHBoxLayout();
    stageWrap->addStretch();
    stageWrap->addWidget(stage);
    stageWrap->addStretch();
    leftCol->addLayout(stageWrap);

    auto* stageFoot = new QHBoxLayout();
    stageFoot->addStretch();
    turnHintLbl = new QLabel(this);
    turnHintLbl->setStyleSheet("font-size: 11px;");
    stageFoot->addWidget(turnHintLbl);
    bonesBtn = new PillButton(L("stage.bones"), this);
    connect(bonesBtn, &QPushButton::clicked, this, [this]() {
        stage->setBones(!stage->showBones());
        bonesBtn->setLookStyle(model->look, stage->showBones());
    });
    stageFoot->addWidget(bonesBtn);
    leftCol->addLayout(stageFoot);

    actBarWidget = new QWidget(this);
    leftCol->addWidget(actBarWidget);
    leftCol->addStretch();
    centerRow->addLayout(leftCol, 1);

    // Right: Settings panel (340px wide)
    auto* rightCol = new QVBoxLayout();
    rightCol->setSpacing(8);
    tabBtnRow = new QWidget(this);
    tabBtnRow->setFixedWidth(340);
    rightCol->addWidget(tabBtnRow);

    tabCard = new QWidget(this);
    tabCard->setObjectName("tabCard");
    tabCard->setAttribute(Qt::WA_StyledBackground, true);
    tabCard->setFixedWidth(346);
    auto* cardLay = new QVBoxLayout(tabCard);
    cardLay->setContentsMargins(14, 12, 10, 12);
    cardLay->setSpacing(6);
    tabTitleLbl = new QLabel(tabCard);
    tabTitleLbl->setStyleSheet("font-size: 15px; font-weight: 700; color: black; background: transparent;");
    cardLay->addWidget(tabTitleLbl);

    tabScroll = new QScrollArea(tabCard);
    tabScroll->setWidgetResizable(true);
    tabScroll->setFrameShape(QFrame::NoFrame);
    tabScroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    tabScroll->viewport()->setAutoFillBackground(false);
    tabScroll->setStyleSheet(
        "QScrollArea { background: transparent; border: none; }"
        "QScrollBar:vertical { background: transparent; width: 6px; margin: 2px; }"
        "QScrollBar::handle:vertical { background: rgba(0,0,0,50); border-radius: 3px; min-height: 24px; }"
        "QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical { height: 0px; }");
    cardLay->addWidget(tabScroll, 1);
    rightCol->addWidget(tabCard, 1);
    centerRow->addLayout(rightCol);
    root->addLayout(centerRow, 1);

    // Bottom: Gallery
    auto* galHdr = new QHBoxLayout();
    galHdr->setSpacing(8);
    galleryTitleLbl = new QLabel(this);
    galleryTitleLbl->setStyleSheet("font-size: 13px; font-weight: 700; color: black;");
    galHdr->addWidget(galleryTitleLbl);
    galHdr->addStretch();
    surpriseBtn = new PillButton(L("gallery.surprise"), this);
    copyBtn = new PillButton(L("gallery.copy"), this);
    deleteBtn = new PillButton(L("gallery.delete"), this);
    connect(surpriseBtn, &QPushButton::clicked, this, [this]() { model->add(Style::randomStyle()); });
    connect(copyBtn, &QPushButton::clicked, this, [this]() { model->duplicate(); });
    connect(deleteBtn, &QPushButton::clicked, this, [this]() {
        Style cur = model->current();
        if (cur.isBuiltin()) return;
        auto r = QMessageBox::question(this, L("delete.title"),
                                       L("delete.ask", {{"name", cur.name}}) + "\n\n" + L("delete.warning"));
        if (r == QMessageBox::Yes) model->remove(cur);
    });
    galHdr->addWidget(surpriseBtn);
    galHdr->addWidget(copyBtn);
    galHdr->addWidget(deleteBtn);
    root->addLayout(galHdr);

    galleryScroll = new QScrollArea(this);
    galleryScroll->setWidgetResizable(true);
    galleryScroll->setFixedHeight(114);
    galleryScroll->setFrameShape(QFrame::NoFrame);
    galleryScroll->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    galleryScroll->viewport()->setAutoFillBackground(false);
    galleryScroll->setStyleSheet(
        "QScrollArea { background: transparent; border: none; }"
        "QScrollBar:horizontal { background: transparent; height: 6px; margin: 2px; }"
        "QScrollBar::handle:horizontal { background: rgba(0,0,0,50); border-radius: 3px; min-width: 24px; }"
        "QScrollBar::add-line:horizontal, QScrollBar::sub-line:horizontal { width: 0px; }");
    galleryStrip = new QWidget(galleryScroll);
    galleryScroll->setWidget(galleryStrip);
    root->addWidget(galleryScroll);

    connect(model, &Model::styleChanged, this, &StudioWindow::refreshAll);
    connect(model, &Model::lookChanged, this, &StudioWindow::refreshAll);
    connect(model, &Model::languageChanged, this, &StudioWindow::refreshAll);
    connect(model, &Model::settingsChanged, this, &StudioWindow::syncCursorControls);
    connect(model, &Model::toggled, this, [this](bool) { buildTopBar(); });
    connect(model, &Model::toyChanged, this, [this](Plaything t) {
        if (t != Plaything::None) stage->playAct(Act::Play);
        buildTabContent();
    });

    refreshAll();
}

void StudioWindow::closeEvent(QCloseEvent* e) {
    model->save();
    hide();
    e->ignore(); // keep background daemon & tray running
}

void StudioWindow::applyThemePalette() {
    auto pal = lookPalette(model->look);
    QPalette p = palette();
    p.setColor(QPalette::Window, pal.page());
    p.setColor(QPalette::WindowText, Qt::black);
    p.setColor(QPalette::Text, Qt::black);
    p.setColor(QPalette::ButtonText, Qt::black);
    setPalette(p);
    setStyleSheet(QString("#studioRoot { background: #%1; } QLabel { color: black; background: transparent; }").arg(pal.pageHex));
    tabCard->setStyleSheet(QString("#tabCard { background: #%1; border-radius: 16px; }").arg(pal.cardHex));
    turnHintLbl->setStyleSheet(QString("font-size: 11px; color: #%1; background: transparent;").arg(pal.softHex));
}

void StudioWindow::refreshAll() {
    applyThemePalette();
    buildTopBar();
    buildStageArea();
    buildTabBar();
    buildTabContent();
    buildGallery();
}

void StudioWindow::buildTopBar() {
    Style s = model->current();
    QImage b = Still::badge(s, 72, model->look);
    QPixmap pm = QPixmap::fromImage(b);
    pm.setDevicePixelRatio(2.0);
    badgeLbl->setPixmap(pm);

    auto pillBtnCss = [](bool on) {
        return QString("QPushButton { background: %1; border: none; border-radius: 14px; }")
            .arg(on ? "#FFFFFF" : "transparent");
    };
    yarnLookBtn->setStyleSheet(pillBtnCss(model->look == Look::Yarn));
    partsLookBtn->setStyleSheet(pillBtnCss(model->look == Look::Parts));
    yarnLookBtn->setIcon(QIcon(renderYarnPixmap(22, lookPalette(Look::Yarn).accent())));
    yarnLookBtn->setIconSize(QSize(22, 22));
    yarnLookBtn->setToolTip(L("look.title") + ": " + L("look.yarn"));
    partsLookBtn->setIcon(QIcon(renderBitPixmap(Bit::Ears, 22, 0.8, s)));
    partsLookBtn->setIconSize(QSize(22, 22));
    partsLookBtn->setToolTip(L("look.title") + ": " + L("look.parts"));

    QString langName = Lang::now() ? Lang::now()->name : "English";
    langBtn->setText(QString("💬 %1  %2").arg(L("word.meow"), langName));
    langBtn->setStyleSheet("QPushButton { background: white; color: black; border: 1px solid rgba(0,0,0,36);"
                           " border-radius: 15px; padding: 0 12px; font-size: 12px; font-weight: 700; }"
                           "QPushButton:hover { background: #F5F5F5; }");

    masterToggle->setLabel(L(model->enabled ? "state.on" : "state.off"));
    masterToggle->setChecked(model->enabled);
    masterToggle->setVisuals(model->look, s);
}

void StudioWindow::buildStageArea() {
    Style s = model->current();
    turnHintLbl->setText(L("stage.turn"));
    bonesBtn->setText(L("stage.bones"));
    bonesBtn->setEnabled(s.animal != Animal::Picture);
    bonesBtn->setLookStyle(model->look, stage->showBones());

    if (auto* old = actBarWidget->layout()) {
        while (auto* it = old->takeAt(0)) { if (auto* w = it->widget()) w->deleteLater(); delete it; }
        delete old;
    }
    auto* flow = new FlowLayout(actBarWidget, 6, 6);
    for (int i = 0; i < ACT_COUNT; ++i) {
        Act a = Act(i);
        auto* btn = new PillButton(actLabel(a), actBarWidget);
        btn->setLookStyle(model->look, stage->currentAct() == a);
        btn->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
        connect(btn, &QPushButton::clicked, this, [this, a]() {
            stage->playAct(a);
            model->playSound(a);
            buildStageArea();
        });
        flow->addWidget(btn);
    }
}

void StudioWindow::buildTabBar() {
    Style s = model->current();
    bool pic = (s.animal == Animal::Picture);
    if (pic && currentTab >= 1 && currentTab <= 3) currentTab = 0;

    if (auto* old = tabBtnRow->layout()) {
        while (auto* it = old->takeAt(0)) { if (auto* w = it->widget()) w->deleteLater(); delete it; }
        delete old;
    }
    auto* lay = new QHBoxLayout(tabBtnRow);
    lay->setContentsMargins(0, 0, 0, 0);
    lay->setSpacing(6);
    auto pal = lookPalette(model->look);
    for (int i = 0; i < 6; ++i) {
        if (pic && i >= 1 && i <= 3) continue;
        auto* b = new QPushButton(tabBtnRow);
        b->setCursor(Qt::PointingHandCursor);
        b->setFixedHeight(44);
        b->setToolTip(L(TABS[i].key));
        b->setIcon(QIcon(renderBitPixmap(TABS[i].bit, 32, 0.62, s)));
        b->setIconSize(QSize(32, 32));
        QColor bg = (currentTab == i) ? pal.accent() : pal.card();
        b->setStyleSheet(QString("QPushButton { background: %1; border: none; border-radius: 14px; }"
                                 "QPushButton:hover { background: %2; }")
                             .arg(bg.name(), bg.darker(105).name()));
        connect(b, &QPushButton::clicked, this, [this, i]() {
            currentTab = i;
            buildTabBar();
            buildTabContent();
        });
        lay->addWidget(b, 1);
    }
    tabTitleLbl->setText(L(TABS[currentTab].key));
}

void StudioWindow::syncCursorControls() {
    if (tabHideArrowToggle) tabHideArrowToggle->setChecked(model->hidePointer);
    if (tabDotToggle) {
        tabDotToggle->setChecked(model->showDot);
        tabDotToggle->setEnabled(model->hidePointer);
    }
    if (tabSoundsToggle) tabSoundsToggle->setChecked(model->sounds);
    if (tabVolumeSlider) {
        tabVolumeSlider->setValue(model->soundVolume);
        tabVolumeSlider->setEnabled(model->sounds);
    }
    if (tabLoginToggle) tabLoginToggle->setChecked(model->atLogin());
    if (tabLoginErrorLbl) {
        tabLoginErrorLbl->setText(model->loginError);
        tabLoginErrorLbl->setVisible(!model->loginError.isEmpty());
    }
}

void StudioWindow::buildTabContent() {
    const int savedScroll = (lastBuiltTab == currentTab && tabScroll->verticalScrollBar())
                                ? tabScroll->verticalScrollBar()->value()
                                : 0;
    lastBuiltTab = currentTab;
    tabHideArrowToggle = nullptr;
    tabDotToggle = nullptr;
    tabSoundsToggle = nullptr;
    tabVolumeSlider = nullptr;
    tabLoginToggle = nullptr;
    tabLoginErrorLbl = nullptr;

    Style s = model->current();
    bool pic = (s.animal == Animal::Picture);
    auto* content = new QWidget();
    content->setStyleSheet("background: transparent;");
    auto* v = new QVBoxLayout(content);
    v->setContentsMargins(0, 4, 6, 12);
    v->setSpacing(12);

    auto addLineField = [&](const QString& label, const QString& val, const QString& placeholder,
                            std::function<void(const QString&)> onEdit) {
        auto* box = new QWidget(content);
        auto* bl = new QVBoxLayout(box);
        bl->setContentsMargins(0, 0, 0, 0); bl->setSpacing(4);
        auto* lbl = new QLabel(label, box);
        lbl->setStyleSheet("font-size: 12px; font-weight: 600; color: black;");
        auto* ed = new QLineEdit(val, box);
        ed->setPlaceholderText(placeholder);
        ed->setFixedHeight(32);
        ed->setStyleSheet("QLineEdit { background: white; color: black; border: 1px solid rgba(0,0,0,42);"
                          " border-radius: 10px; padding: 0 10px; font-size: 13px; }");
        connect(ed, &QLineEdit::editingFinished, this, [ed, onEdit]() { onEdit(ed->text()); });
        bl->addWidget(lbl);
        bl->addWidget(ed);
        v->addWidget(box);
    };

    auto addSwatches = [&](const QString& label, const QString& currentHex, std::function<void(const QString&)> onPick) {
        auto* sw = new Swatches(label, currentHex, content);
        sw->setVisuals(model->look, currentHex);
        connect(sw, &Swatches::colorPicked, this, [onPick](const QString& h) { onPick(h); });
        v->addWidget(sw);
    };

    auto addSlider = [&](const QString& label, Bit bit, double lo, double hi, double val,
                         std::function<void(double)> onChange, std::function<void()> onDone = nullptr) {
        auto* sl = new PlaySlider(label, bit, lo, hi, val, content);
        sl->setVisuals(model->look, s);
        connect(sl, &PlaySlider::valueChanged, this, [onChange](double x) { onChange(x); });
        if (onDone) connect(sl, &PlaySlider::editingFinished, this, [onDone]() { onDone(); });
        v->addWidget(sl);
        return sl;
    };

    auto addToggle = [&](const QString& label, bool on, std::function<void(bool)> onToggle, bool enabled = true) {
        auto* tg = new PlayToggle(label, on, false, content);
        tg->setVisuals(model->look, s);
        tg->setEnabled(enabled);
        connect(tg, &PlayToggle::toggled, this, [onToggle](bool x) { onToggle(x); });
        v->addWidget(tg);
        return tg;
    };

    if (currentTab == 0) {
        addLineField(L("edit.name"), s.title(), L("edit.name"), [this](const QString& t) {
            if (!t.isEmpty() && t != model->current().title()) model->edit([&](Style& x) { x.name = t; });
        });
        if (s.isBuiltin()) {
            auto* note = new QLabel(L("edit.copyNote"), content);
            note->setWordWrap(true);
            note->setStyleSheet("font-size: 11px; color: rgba(0,0,0,150);");
            v->addWidget(note);
        }

        // Character tiles
        auto* animTiles = new TilesGrid(L("edit.character"), 3, content);
        QVector<TileItem> aItems;
        for (int i = 0; i < ANIMAL_COUNT; ++i) {
            Animal a = Animal(i);
            Style preview = s;
            preview.animal = a;
            if (a == Animal::Picture && preview.imageFile.isEmpty() && preview.emoji.isEmpty()) preview.emoji = QString::fromUtf8("🐸");
            aItems.push_back({animalId(a), animalLabel(a), Thumbs::pixmap(preview, 46), s.animal == a, [this, a]() {
                model->edit([a](Style& x) {
                    Animal old = x.animal;
                    if (x.word == animalDefaultWord(old)) x.word = animalDefaultWord(a);
                    x.animal = a;
                    if (a == Animal::Fox) x.fluff = 2.4f;
                    else if (old == Animal::Fox) x.fluff = 1.f;
                });
            }});
        }
        animTiles->setItems(model->look, aItems);
        v->addWidget(animTiles);

        if (pic) {
            addLineField(L("edit.emoji"), s.emoji, QString::fromUtf8("🐸"), [this](const QString& t) {
                QString e = t.trimmed();
                model->edit([e](Style& x) { x.emoji = e; x.imageFile.clear(); });
            });
            auto* picBtn = new PillButton(L("edit.ownPicture"), content);
            picBtn->setLookStyle(model->look, false, QColor(0, 0, 0, 22));
            connect(picBtn, &QPushButton::clicked, this, [this]() {
                QString path = QFileDialog::getOpenFileName(this, L("picture.pick"), QString(),
                                                            "Images (*.png *.jpg *.jpeg *.webp *.gif)");
                if (!path.isEmpty()) {
                    QString err;
                    if (!model->setPictureFromFile(path, &err)) QMessageBox::warning(this, "Cat Cursor", err);
                }
            });
            v->addWidget(picBtn);
        } else {
            auto* patTiles = new TilesGrid(L("edit.pattern"), 4, content);
            QVector<TileItem> pItems;
            for (int i = 0; i < PATTERN_COUNT; ++i) {
                Pattern pt = Pattern(i);
                Style preview = s; preview.pattern = pt;
                pItems.push_back({patternId(pt), patternLabel(pt), Thumbs::pixmap(preview, 44), s.pattern == pt, [this, pt]() {
                    model->edit([pt](Style& x) { x.pattern = pt; });
                }});
            }
            patTiles->setItems(model->look, pItems);
            v->addWidget(patTiles);

            addSwatches(L("edit.mainColour"), s.fur, [this](const QString& h) { model->edit([h](Style& x) { x.fur = h; }); });
            if (s.pattern != Pattern::Solid || s.animal == Animal::Bear || s.animal == Animal::Sprout) {
                addSwatches(L("edit.secondColour"), s.fur2, [this](const QString& h) { model->edit([h](Style& x) { x.fur2 = h; }); });
            }
            addSwatches(L("edit.insideEars"), s.inner, [this](const QString& h) { model->edit([h](Style& x) { x.inner = h; }); });
        }
    } else if (currentTab == 1) {
        addSlider(L("edit.eyeSize"), Bit::EyeSize, 0.6, 1.4, s.eyeSize, [this](double x) { model->edit([x](Style& st) { st.eyeSize = float(x); }); });
        addSlider(L("edit.pupilSize"), Bit::PupilSize, 0.3, 0.95, s.pupilSize, [this](double x) { model->edit([x](Style& st) { st.pupilSize = float(x); }); });
        addSwatches(L("edit.eyes"), s.eye, [this](const QString& h) { model->edit([h](Style& st) { st.eye = h; }); });
        addSwatches(L("edit.pupils"), s.pupil, [this](const QString& h) { model->edit([h](Style& st) { st.pupil = h; }); });
        if (s.animal == Animal::Cat || s.animal == Animal::Bunny || s.animal == Animal::Bear) {
            addToggle(L("edit.nose"), s.nose, [this](bool on) { model->edit([on](Style& st) { st.nose = on; }); });
        }
    } else if (currentTab == 2) {
        addSlider(L("edit.body"), Bit::Body, 0.8, 1.35, s.chub, [this](double x) { model->edit([x](Style& st) { st.chub = float(x); }); });
        addSlider(L("edit.head"), Bit::Head, 0.8, 1.25, s.head, [this](double x) { model->edit([x](Style& st) { st.head = float(x); }); });
        addSlider(L("edit.ears"), Bit::Ears, 0.5, 1.5, s.ears, [this](double x) { model->edit([x](Style& st) { st.ears = float(x); }); });
        addSlider(L("edit.tail"), Bit::Tail, 0.4, 1.3, s.tail, [this](double x) { model->edit([x](Style& st) { st.tail = float(x); }); });
        if (s.animal != Animal::Bunny && s.animal != Animal::Bear) {
            addSlider(L("edit.fluff"), Bit::Fluff, 0.8, 3.0, s.fluff, [this](double x) { model->edit([x](Style& st) { st.fluff = float(x); }); });
        }
    } else if (currentTab == 3) {
        auto* accTiles = new TilesGrid(L("edit.wearing"), 3, content);
        QVector<TileItem> acItems;
        for (int i = 0; i < ACCESSORY_COUNT; ++i) {
            Accessory ac = Accessory(i);
            Style preview = s; preview.accessory = ac;
            acItems.push_back({accessoryId(ac), accessoryLabel(ac), Thumbs::pixmap(preview, 44), s.accessory == ac, [this, ac]() {
                model->edit([ac](Style& x) { x.accessory = ac; });
            }});
        }
        accTiles->setItems(model->look, acItems);
        v->addWidget(accTiles);

        if (s.accessory != Accessory::None || int(s.pattern) >= 6) {
            addSwatches(L("edit.itsColour"), s.accessoryColor, [this](const QString& h) { model->edit([h](Style& x) { x.accessoryColor = h; }); });
        }

        auto* pwTiles = new TilesGrid(L("edit.power"), 4, content);
        QVector<TileItem> pwItems;
        QColor tint = hexColor(s.accent);
        for (int i = 0; i < POWER_COUNT; ++i) {
            Power pw = Power(i);
            pwItems.push_back({powerId(pw), powerLabel(pw), renderPowerSymbol(pw, 34, tint), s.power == pw, [this, pw]() {
                model->edit([pw](Style& x) { x.power = pw; });
            }});
        }
        pwTiles->setItems(model->look, pwItems);
        v->addWidget(pwTiles);

        if (s.power != Power::None) {
            addSwatches(L("edit.powerColour"), s.accent, [this](const QString& h) { model->edit([h](Style& x) { x.accent = h; }); });
        }
    } else if (currentTab == 4) {
        addSlider(L("edit.edgeWidth"), Bit::Edge, 0.0, 2.0, s.outlineWidth, [this](double x) { model->edit([x](Style& st) { st.outlineWidth = float(x); }); });
        addSwatches(L("edit.edgeColour"), s.outline, [this](const QString& h) { model->edit([h](Style& st) { st.outline = h; }); });
        addLineField(L("edit.says"), s.says(), L("word.meow"), [this](const QString& t) {
            if (t != model->current().says()) model->edit([t](Style& st) { st.word = t.left(10); });
        });
        if (s.power == Power::None) {
            addSwatches(L("edit.hearts"), s.accent, [this](const QString& h) { model->edit([h](Style& st) { st.accent = h; }); });
        }
    } else {
        // Tab 5: Cursor Settings
        addSlider(L("cursor.size"), Bit::Size, 36.0, 150.0, model->size, [this](double x) { model->setSize(x); });
        addSlider(L("cursor.opacity"), Bit::Opacity, 0.3, 1.0, model->opacity, [this](double x) { model->setOpacity(x); });

        auto* toyTiles = new TilesGrid(L("toy.title"), 3, content);
        QVector<TileItem> tItems;
        for (int i = 0; i < PLAYTHING_COUNT; ++i) {
            Plaything pt = Plaything(i);
            QPixmap pm = QPixmap::fromImage(renderPlaythingTile(pt, 92));
            pm.setDevicePixelRatio(2.0);
            tItems.push_back({playthingId(pt), playthingLabel(pt), pm, model->toy == pt, [this, pt]() { model->setToy(pt); }});
        }
        toyTiles->setItems(model->look, tItems);
        v->addWidget(toyTiles);

        auto* toyNote = new QLabel(L("toy.note"), content);
        toyNote->setWordWrap(true);
        toyNote->setStyleSheet("font-size: 11px; color: rgba(0,0,0,165);");
        v->addWidget(toyNote);

        tabHideArrowToggle = addToggle(L("cursor.hideArrow"), model->hidePointer, [this](bool on) {
            model->setHidePointer(on);
            if (tabDotToggle) tabDotToggle->setEnabled(on);
        });
        tabDotToggle = addToggle(L("cursor.dot"), model->showDot, [this](bool on) { model->setShowDot(on); }, model->hidePointer);
        addToggle(L("cursor.typing"), model->hideTyping, [this](bool on) { model->setHideTyping(on); });
        addToggle(L("cursor.naps"), model->naps, [this](bool on) { model->setNaps(on); });

        tabSoundsToggle = addToggle(L("cursor.sounds"), model->sounds, [this](bool on) {
            model->setSounds(on);
            if (tabVolumeSlider) tabVolumeSlider->setEnabled(on);
            if (on) model->playSound(Act::Meow);
        });
        tabVolumeSlider = addSlider(L("cursor.volume"), Bit::Volume, 0.05, 1.0, model->soundVolume,
                                    [this](double x) { model->setSoundVolume(x); },
                                    [this]() { model->playSound(Act::Meow); });
        tabVolumeSlider->setEnabled(model->sounds);

        tabLoginToggle = addToggle(L("cursor.login"), model->atLogin(), [this](bool on) {
            model->setAtLogin(on);
            syncCursorControls();
        });
        tabLoginErrorLbl = new QLabel(model->loginError, content);
        tabLoginErrorLbl->setWordWrap(true);
        tabLoginErrorLbl->setStyleSheet("font-size: 11px; color: #C02020;");
        tabLoginErrorLbl->setVisible(!model->loginError.isEmpty());
        v->addWidget(tabLoginErrorLbl);

        if (overlay && overlay->isRunning() && !overlay->hasEvdevAccess()) {
            auto* hint = new QLabel(
                "Tip: Add your user to the `input` group for global click, scroll & typing reactions:\n"
                "sudo usermod -aG input $USER (then re-login)", content);
            hint->setWordWrap(true);
            hint->setStyleSheet("font-size: 11px; color: #7A4B00; background: rgba(240,180,50,50);"
                                " padding: 8px; border-radius: 8px;");
            v->addWidget(hint);
        }

        auto* rTitle = new QLabel(L("cursor.reactsTitle"), content);
        rTitle->setStyleSheet("font-size: 12px; font-weight: 700; color: black;");
        v->addWidget(rTitle);

        QStringList reacts;
        for (const char* k : {"click", "drag", "scroll", "volume", "gentle", "hard", "opening", "alone"}) {
            reacts << L(QString("reacts.") + k);
        }
        auto* rBody = new QLabel(reacts.join("\n"), content);
        rBody->setWordWrap(true);
        rBody->setStyleSheet("font-size: 11.5px; color: rgba(0,0,0,165);");
        v->addWidget(rBody);

        auto* scLbl = new QLabel(L("cursor.shortcut", {{"keys", "Ctrl+Alt+Shift+C (cat-cursor --toggle)"}}), content);
        scLbl->setWordWrap(true);
        scLbl->setStyleSheet("font-size: 11.5px; color: rgba(0,0,0,165);");
        v->addWidget(scLbl);
    }

    v->addStretch();
    tabScroll->setWidget(content);
    if (savedScroll > 0 && tabScroll->verticalScrollBar()) {
        tabScroll->verticalScrollBar()->setValue(savedScroll);
    }
}

void StudioWindow::buildGallery() {
    Style cur = model->current();
    galleryTitleLbl->setText(L("gallery.title"));
    surpriseBtn->setText(L("gallery.surprise"));
    surpriseBtn->setLookStyle(model->look, false);
    copyBtn->setText(L("gallery.copy"));
    copyBtn->setLookStyle(model->look, false);
    deleteBtn->setText(L("gallery.delete"));
    deleteBtn->setVisible(!cur.isBuiltin());
    deleteBtn->setLookStyle(model->look, false);

    auto* strip = new QWidget();
    strip->setStyleSheet("background: transparent;");
    auto* lay = new QHBoxLayout(strip);
    lay->setContentsMargins(0, 2, 0, 6);
    lay->setSpacing(8);

    QVector<Style> order;
    for (int i = model->custom.size() - 1; i >= 0; --i) order.push_back(model->custom[i]);
    for (const auto& b : Style::builtins()) order.push_back(b);

    auto pal = lookPalette(model->look);
    for (const auto& st : order) {
        bool on = (st.id == model->selected);
        auto* btn = new QPushButton(strip);
        btn->setCursor(Qt::PointingHandCursor);
        btn->setFlat(true);
        btn->setFixedSize(88, 96);
        QColor bg = on ? pal.accent() : pal.card();
        QColor fg = on ? pal.ink : QColor(Qt::black);
        btn->setStyleSheet(QString("QPushButton { background: %1; border: none; border-radius: 12px; }"
                                   "QPushButton:hover { background: %2; }")
                               .arg(bg.name(), bg.darker(104).name()));
        auto* vl = new QVBoxLayout(btn);
        vl->setContentsMargins(4, 4, 4, 4);
        vl->setSpacing(2);
        auto* img = new QLabel(btn);
        img->setAlignment(Qt::AlignCenter);
        img->setPixmap(Thumbs::pixmap(st, 66));
        img->setAttribute(Qt::WA_TransparentForMouseEvents);
        vl->addWidget(img);

        auto* nm = new QLabel(st.title(), btn);
        nm->setAlignment(Qt::AlignCenter);
        nm->setAttribute(Qt::WA_TransparentForMouseEvents);
        nm->setStyleSheet(QString("font-size: 11px; font-weight: %1; color: %2; background: transparent;")
                              .arg(on ? "700" : "400", fg.name()));
        vl->addWidget(nm);

        QString id = st.id;
        connect(btn, &QPushButton::clicked, this, [this, id]() { model->setSelected(id); });
        lay->addWidget(btn);
    }
    lay->addStretch();
    galleryScroll->setWidget(strip);
}

} // namespace cat
