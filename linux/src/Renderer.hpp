#pragma once

#include "Math.hpp"
#include "Powers.hpp"
#include "Rig.hpp"
#include <QImage>
#include <QOpenGLContext>
#include <QOpenGLFunctions>
#include <QOpenGLFunctions_3_3_Core>
#include <QOpenGLShaderProgram>
#include <QRectF>
#include <memory>

class QOffscreenSurface;

namespace cat {

// Holds compiled OpenGL programs and buffers for one active OpenGL context.
class GLRenderer {
public:
    GLRenderer() = default;
    ~GLRenderer();

    bool init(QOpenGLContext* ctx);
    void destroy();
    bool isReady() const { return ready; }

    // Draws the cat inside viewport [vpX, vpY, vpW, vpH] (bottom-left pixel coords).
    // `scalePxPerUnit` maps rig units (240x220) to framebuffer pixels.
    // `unitOffset` shifts the rig origin in rig units (for cropped stills).
    void drawCat(const RigFrame& frame, int vpX, int vpY, int vpW, int vpH,
                 float scalePxPerUnit, V2 unitOffset = {0.f, 0.f}, float alpha = 1.f);

    // Draws superhero power sparks across viewport [0, 0, fbW, fbH] covering `worldView` (Y-up).
    void drawSparks(const QVector<Spark>& sparks, const QRectF& worldView,
                    int fbW, int fbH, float alpha = 1.f);

    // Blits a premultiplied RGBA8888 QImage into [x, y, w, h] (bottom-left pixel coords, Y-up).
    void drawImage(const QImage& img, float x, float y, float w, float h,
                   int fbW, int fbH, float alpha = 1.f);

private:
    bool ready = false;
    bool isES = false;
    std::unique_ptr<QOpenGLShaderProgram> catProg;
    std::unique_ptr<QOpenGLShaderProgram> sparkProg;
    std::unique_ptr<QOpenGLShaderProgram> blitProg;

    GLuint dummyVao = 0;
    GLuint sparkVao = 0;
    GLuint sparkVbo = 0;
    GLuint uboUniforms = 0;
    GLuint uboPrims = 0;
    GLuint blitTex = 0;
    int blitTexW = 0, blitTexH = 0;
};

// Dedicated offscreen GL context for rendering thumbnails, icons, badges, and test sheets.
class OffscreenRenderer {
public:
    static OffscreenRenderer& instance();
    void shutdown();

    QImage renderCat(const RigFrame& frame, const QRectF& crop, double scale);
    QImage renderSparks(const QVector<Spark>& sparks, const QRectF& view, double scale);

private:
    OffscreenRenderer() = default;
    ~OffscreenRenderer();
    bool ensureInit();

    bool tried = false;
    bool ok = false;
    std::unique_ptr<QOpenGLContext> ctx;
    std::unique_ptr<QOffscreenSurface> surface;
    GLRenderer renderer;
    GLuint fbo = 0;
    GLuint colorTex = 0;
    int fboW = 0, fboH = 0;
};

} // namespace cat
