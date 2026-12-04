#include "Quadrant.h"
#include <GLFW/glfw3.h>

#include <algorithm>
#include <string>
#include <cmath>
#include <utility>
#include <vector>
#include <glm/gtc/constants.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>

// ------------------------------------------------------------
// NOTE: if the team shader uses different names, change only these strings
// ------------------------------------------------------------
static const char* U_MODEL     = "model";              // mat4
static const char* U_COLOR     = "material.color";     // vec3
static const char* U_SPECULAR  = "material.specular";  // float
static const char* U_SHININESS = "material.shininess"; // float
static const char* U_USE_TEX   = "useTexture";         // int(bool)
static const char* U_SAMPLER   = "tex";                // sampler2D (texture unit 0)
// vertex attribute locations: must match layout(location=...) in the shader
static const GLuint LOC_POS = 0, LOC_NORMAL = 1, LOC_UV = 2;

// ------------------------------------------------------------
// helpers
// ------------------------------------------------------------
namespace {

// Adds a triangle and flips it if needed so that it faces the same way as its vertex normals.
template <class V>
void addTri(const std::vector<V>& v, std::vector<unsigned>& idx, unsigned a, unsigned b, unsigned c) {
    glm::vec3 fn = glm::cross(v[b].pos - v[a].pos, v[c].pos - v[a].pos);
    glm::vec3 vn = v[a].normal + v[b].normal + v[c].normal;
    if (glm::dot(fn, vn) < 0.0f) std::swap(b, c);
    idx.push_back(a); idx.push_back(b); idx.push_back(c);
}

template <class V>
void addQuad(const std::vector<V>& v, std::vector<unsigned>& idx,
             unsigned a, unsigned b, unsigned c, unsigned d) {
    addTri(v, idx, a, b, c);
    addTri(v, idx, a, c, d);
}

float hash2(int x, int y, int seed) {
    unsigned h = (unsigned)x * 374761393u + (unsigned)y * 668265263u + (unsigned)seed * 2147483647u;
    h = (h ^ (h >> 13)) * 1274126177u;
    h ^= h >> 16;
    return (float)(h & 0xFFFFFF) / 16777216.0f;
}

// value noise that repeats every px (x) and py (y) cells
float noisePeriodic(float x, float y, int px, int py, int seed) {
    int ix = (int)std::floor(x), iy = (int)std::floor(y);
    float fx = x - ix, fy = y - iy;
    fx = fx * fx * (3.0f - 2.0f * fx);
    fy = fy * fy * (3.0f - 2.0f * fy);
    auto wrap = [](int v, int p) { v %= p; return v < 0 ? v + p : v; };
    int x0 = wrap(ix, px), x1 = wrap(ix + 1, px), y0 = wrap(iy, py), y1 = wrap(iy + 1, py);
    float a = hash2(x0, y0, seed), b = hash2(x1, y0, seed);
    float c = hash2(x0, y1, seed), d = hash2(x1, y1, seed);
    float top = a + (b - a) * fx, bot = c + (d - c) * fx;
    return top + (bot - top) * fy;
}

inline float clamp01(float x) { return x < 0.0f ? 0.0f : (x > 1.0f ? 1.0f : x); }

inline unsigned char toByte(float x) { return (unsigned char)(clamp01(x) * 255.0f); }

// golden boxwood-like color for t in 0..1
inline glm::vec3 woodColor(float t) {
    const glm::vec3 dark(0.40f, 0.24f, 0.09f), light(0.80f, 0.58f, 0.26f);
    return dark + (light - dark) * clamp01(t);
}

// 3x5 pixel digits for engraved numbers
const char* const GLYPH[10][5] = {
    {"111","101","101","101","111"}, {"010","110","010","010","111"},
    {"111","001","111","100","111"}, {"111","001","111","001","111"},
    {"101","101","111","001","001"}, {"111","100","111","001","111"},
    {"111","100","111","101","111"}, {"111","001","001","001","001"},
    {"111","101","111","101","111"}, {"111","101","111","001","111"} };

} // namespace

// ---------- create / destroy ----------
Quadrant::~Quadrant() {
    for (Part& p : parts_) destroy(p);
    if (woodTex_) glDeleteTextures(1, &woodTex_);
    if (scaleTex_) glDeleteTextures(1, &scaleTex_);
    if (pickFbo_) glDeleteFramebuffers(1, &pickFbo_);
    if (pickTex_) glDeleteTextures(1, &pickTex_);
    if (pickDepth_) glDeleteRenderbuffers(1, &pickDepth_);
}

void Quadrant::destroy(Part& p) {
    if (p.vao) glDeleteVertexArrays(1, &p.vao);
    if (p.vbo) glDeleteBuffers(1, &p.vbo);
    if (p.ebo) glDeleteBuffers(1, &p.ebo);
    p.vao = p.vbo = p.ebo = 0;
    p.indexCount = 0;
}

void Quadrant::addPart(const std::vector<Vertex>& v, const std::vector<unsigned>& idx,
                       const glm::mat4& local, const glm::vec3& color,
                       float specular, float shininess, GLuint texture, bool swings) {
    Part p;
    upload(p, v, idx);
    p.local = local;
    p.color = color;
    p.specular = specular;
    p.shininess = shininess;
    p.texture = texture;
    p.swings = swings;
    parts_.push_back(p);
}

void Quadrant::init() {
    if (initialized_) return;

    const float PI = glm::pi<float>();
    const glm::vec3 BRASS(0.80f, 0.64f, 0.30f);
    const glm::vec3 WHITE(1.0f);
    const glm::mat4 I(1.0f);

    // ---- dimensions (board space: x = 0 at the left edge, y = 0 at the middle height) ----
    const float Hb = 0.62f;                 // board height
    const float Wb = 0.44f;                 // board width
    const float T = 0.050f;                 // board thickness
    const float Rh = 0.225f;                // radius of the round hole
    const float cx = 0.075f + Rh;           // hole center (the hole nearly touches the left edge)
    const float BAND = 0.070f;              // width of the graduated band around the hole
    const float yRuler = 0.012f;            // thin brass ruler under the board
    const float phi0 = std::acos((Wb - cx) / Rh);
    const int spanDeg = (int)std::lround(360.0f - 2.0f * glm::degrees(phi0));

    // whole object: origin = bottom center of the board, standing on the ruler
    const glm::mat4 root = glm::translate(I, glm::vec3(-Wb * 0.5f, yRuler + Hb * 0.5f, 0.0f));

    woodTex_  = createTexture(generateWoodPixels(512, 512), 512, 512);
    scaleTex_ = createTexture(generateScalePixels(4096, 256, spanDeg), 4096, 256);

    std::vector<Vertex> v;
    std::vector<unsigned> idx;
    auto clear = [&]() { v.clear(); idx.clear(); };

    // 1) the board with the round hole
    clear(); makeBoardWithHole(Wb, Hb, T, cx, Rh, v, idx);
    addPart(v, idx, root, WHITE, 0.20f, 20.0f, woodTex_);

    // 2) graduated band around the hole (wood with ticks and numbers) and a thin brass lip on its inner edge
    {
        const glm::mat4 atHole = root * glm::translate(I, glm::vec3(cx, 0.0f, 0.0f));
        clear();
        makeSectorFace(Rh, Rh + BAND, phi0, 2.0f * PI - phi0, T * 0.5f + 0.0015f, true, 160, true, v, idx);
        addPart(v, idx, atHole, WHITE, 0.25f, 24.0f, scaleTex_);
        clear();
        makeSectorFace(Rh - 0.004f, Rh + 0.003f, phi0, 2.0f * PI - phi0, T * 0.5f + 0.0025f, true, 160, false, v, idx);
        makeSectorFace(Rh - 0.004f, Rh + 0.003f, phi0, 2.0f * PI - phi0, -T * 0.5f - 0.0025f, false, 160, false, v, idx);
        addPart(v, idx, atHole, BRASS, 0.9f, 80.0f);
    }

    // 3) two thick brass pins sticking out of the left edge (as in the painting)
    {
        clear(); makeCylinder(0.011f, 0.075f, 16, v, idx);
        const float py[2] = { Hb * 0.5f - 0.055f, -Hb * 0.5f + 0.055f };
        for (float y : py)
            addPart(v, idx, root * glm::translate(I, glm::vec3(-0.012f, y, 0.0f))
                                 * glm::rotate(I, PI * 0.5f, glm::vec3(0, 0, 1)),
                    BRASS, 0.9f, 80.0f);
    }

    // 4) domed brass rivets on the top and bottom bars and next to the pins
    {
        const float rr = 0.010f, rh = 0.009f;
        const std::vector<glm::vec2> dome = {
            { 0.0f, 0.0f }, { rr, 0.0f }, { rr, rh * 0.35f }, { rr * 0.85f, rh * 0.70f },
            { rr * 0.50f, rh * 0.93f }, { 0.0f, rh } };
        clear(); makeLathe(dome, 16, v, idx);
        const float yTop = Hb * 0.5f - 0.030f;
        const glm::vec2 pts[] = { { 0.040f, yTop }, { Wb - 0.040f, yTop }, { 0.040f, -yTop }, { Wb - 0.040f, -yTop } };
        for (const glm::vec2& p : pts)
            addPart(v, idx, root * glm::translate(I, glm::vec3(p.x, p.y, T * 0.5f))
                                 * glm::rotate(I, PI * 0.5f, glm::vec3(1, 0, 0)),
                    BRASS, 0.9f, 80.0f);
    }

    // 5) thin brass ruler lying under the board
    clear(); makeBox(0.56f, yRuler, 0.075f, v, idx);
    addPart(v, idx, glm::translate(I, glm::vec3(0.0f, yRuler * 0.5f, 0.0f)), BRASS, 0.9f, 80.0f);

    // 6) plumb bob on a thread, hanging from a pin at the top of the round hole and swinging in the board plane
    {
        const float pivotY = Rh - 0.012f, L = 0.300f;
        const glm::mat4 atPivot = root * glm::translate(I, glm::vec3(cx, pivotY, 0.0f));
        // brass pin through the board at the top of the hole, and a small round head
        clear(); makeCylinder(0.0065f, T + 0.016f, 16, v, idx);
        addPart(v, idx, atPivot * glm::rotate(I, PI * 0.5f, glm::vec3(1, 0, 0)), BRASS, 0.9f, 80.0f);
        clear(); makeLathe({ { 0.0f, 0.0f }, { 0.012f, 0.0f }, { 0.012f, 0.0035f }, { 0.007f, 0.007f }, { 0.0f, 0.0075f } }, 20, v, idx);
        addPart(v, idx, atPivot * glm::translate(I, glm::vec3(0.0f, 0.0f, T * 0.5f + 0.008f)) * glm::rotate(I, PI * 0.5f, glm::vec3(1, 0, 0)),
                BRASS, 0.9f, 80.0f);
        // thread (dark) and bob: they move with the swing angle (swings = true, drawn around the pivot)
        clear(); makeCylinder(0.0030f, L, 8, v, idx);
        addPart(v, idx, glm::translate(I, glm::vec3(0.0f, -L * 0.5f, 0.0f)), glm::vec3(0.30f, 0.20f, 0.10f), 0.1f, 8.0f, 0, true);
        parts_.back().pivot = atPivot;
        const std::vector<glm::vec2> bob = {
            { 0.000f, 0.000f }, { 0.008f, 0.003f }, { 0.017f, 0.012f }, { 0.022f, 0.026f }, { 0.021f, 0.038f },
            { 0.015f, 0.050f }, { 0.008f, 0.060f }, { 0.004f, 0.066f }, { 0.000f, 0.068f } };
        clear(); makeLathe(bob, 28, v, idx);
        addPart(v, idx, glm::translate(I, glm::vec3(0.0f, -L - 0.068f, 0.0f)), BRASS, 1.0f, 96.0f, 0, true);
        parts_.back().pivot = atPivot;
    }

    initialized_ = true;
}

void Quadrant::setTransform(const glm::vec3& pos, float scale, float yawDegrees) {
    model_ = glm::translate(glm::mat4(1.0f), pos);
    model_ = glm::rotate(model_, glm::radians(yawDegrees), glm::vec3(0, 1, 0));
    model_ = glm::scale(model_, glm::vec3(scale));
}

// ---------- drawing ----------
void Quadrant::draw(GLuint program) const {
    updateInteraction(program);                    // pendulum + mouse click, so main needs no extra calls
    for (const Part& p : parts_) drawPart(p, program);
}

static void setPartUniforms(GLuint program, const glm::mat4& m, const glm::vec3& color,
                            float specular, float shininess, bool useTex) {
    glUniformMatrix4fv(glGetUniformLocation(program, U_MODEL), 1, GL_FALSE, glm::value_ptr(m));
    glUniform3fv(glGetUniformLocation(program, U_COLOR), 1, glm::value_ptr(color));
    glUniform1f(glGetUniformLocation(program, U_SPECULAR), specular);
    glUniform1f(glGetUniformLocation(program, U_SHININESS), shininess);
    glUniform1i(glGetUniformLocation(program, U_USE_TEX), useTex ? 1 : 0);
}

void Quadrant::drawPart(const Part& p, GLuint program) const {
    if (!p.vao) return;                            // do nothing before init()

    // a swinging part turns around its pivot: pivot * rotation * local
    const glm::mat4 m = p.swings
        ? model_ * p.pivot * glm::rotate(glm::mat4(1.0f), glm::radians(angle_), glm::vec3(0, 0, 1)) * p.local
        : model_ * p.local;
    setPartUniforms(program, m, p.color, p.specular, p.shininess, p.texture != 0);
    if (p.texture) {
        glUniform1i(glGetUniformLocation(program, U_SAMPLER), 0);
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, p.texture);
    }

    glBindVertexArray(p.vao);
    glDrawElements(GL_TRIANGLES, p.indexCount, GL_UNSIGNED_INT, nullptr);
    glBindVertexArray(0);
}

// flat white version of drawPart (no texture, no highlight): used only by the click test
void Quadrant::drawPartPick(const Part& p, GLuint program) const {
    if (!p.vao) return;
    // a swinging part turns around its pivot: pivot * rotation * local
    const glm::mat4 m = p.swings
        ? model_ * p.pivot * glm::rotate(glm::mat4(1.0f), glm::radians(angle_), glm::vec3(0, 0, 1)) * p.local
        : model_ * p.local;
    setPartUniforms(program, m, glm::vec3(1.0f), 0.0f, 1.0f, false);
    glBindVertexArray(p.vao);
    glDrawElements(GL_TRIANGLES, p.indexCount, GL_UNSIGNED_INT, nullptr);
    glBindVertexArray(0);
}

// ---------- interaction ----------
// Click test without knowing the camera: draw the quadrant into a hidden buffer with the program that draw()
// received (the camera is already set in it) and look at the pixels around the cursor.
// Drawn twice (black and white background) so that a dark or a bright pixel is never mistaken for background.
bool Quadrant::hitTest(GLuint program, double cursorX, double cursorY) const {
    GLFWwindow* win = glfwGetCurrentContext();
    if (!win) return false;
    int fbW = 0, fbH = 0, winW = 0, winH = 0;
    glfwGetFramebufferSize(win, &fbW, &fbH);
    glfwGetWindowSize(win, &winW, &winH);
    if (fbW < 8 || fbH < 8 || winW <= 0 || winH <= 0) return false;

    GLint vp[4];
    glGetIntegerv(GL_VIEWPORT, vp);
    if (vp[2] != fbW || vp[3] != fbH) return false;            // not the main scene pass (e.g. a shadow map pass)

    int px = (int)(cursorX * fbW / winW), py = fbH - 1 - (int)(cursorY * fbH / winH);
    px = std::max(3, std::min(fbW - 4, px));
    py = std::max(3, std::min(fbH - 4, py));

    // hidden buffer (re-created when the window size changes)
    if (!pickFbo_ || pickW_ != fbW || pickH_ != fbH) {
        if (pickFbo_) glDeleteFramebuffers(1, &pickFbo_);
        if (pickTex_) glDeleteTextures(1, &pickTex_);
        if (pickDepth_) glDeleteRenderbuffers(1, &pickDepth_);
        glGenFramebuffers(1, &pickFbo_);
        glGenTextures(1, &pickTex_);
        glGenRenderbuffers(1, &pickDepth_);
        glBindTexture(GL_TEXTURE_2D, pickTex_);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, fbW, fbH, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
        glBindTexture(GL_TEXTURE_2D, 0);
        glBindRenderbuffer(GL_RENDERBUFFER, pickDepth_);
        glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT24, fbW, fbH);
        glBindRenderbuffer(GL_RENDERBUFFER, 0);
        glBindFramebuffer(GL_FRAMEBUFFER, pickFbo_);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, pickTex_, 0);
        glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, pickDepth_);
        pickW_ = fbW; pickH_ = fbH;
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
    }

    // remember the state that is changed here
    GLint oldDraw = 0, oldRead = 0, oldPack = 4;
    glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &oldDraw);
    glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING, &oldRead);
    glGetIntegerv(GL_PACK_ALIGNMENT, &oldPack);
    GLfloat oldClear[4];
    glGetFloatv(GL_COLOR_CLEAR_VALUE, oldClear);
    GLboolean oldCM[4], oldDM = GL_TRUE;
    glGetBooleanv(GL_COLOR_WRITEMASK, oldCM);
    glGetBooleanv(GL_DEPTH_WRITEMASK, &oldDM);
    const GLboolean oldDepthTest = glIsEnabled(GL_DEPTH_TEST), oldScissor = glIsEnabled(GL_SCISSOR_TEST),
                    oldBlend = glIsEnabled(GL_BLEND);

    glBindFramebuffer(GL_FRAMEBUFFER, pickFbo_);
    glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    glDepthMask(GL_TRUE);
    glEnable(GL_DEPTH_TEST);
    glDisable(GL_SCISSOR_TEST);
    glDisable(GL_BLEND);
    glPixelStorei(GL_PACK_ALIGNMENT, 1);

    bool hit = false;
    unsigned char buf[7 * 7 * 3];
    for (int pass = 0; pass < 2 && !hit; ++pass) {
        const float bg = pass == 0 ? 0.0f : 1.0f;
        glClearColor(bg, bg, bg, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        for (const Part& p : parts_) drawPartPick(p, program);
        glReadPixels(px - 3, py - 3, 7, 7, GL_RGB, GL_UNSIGNED_BYTE, buf);
        const int bgByte = pass == 0 ? 0 : 255;
        for (int i = 0; i < 7 * 7 * 3; ++i)
            if (std::abs((int)buf[i] - bgByte) > 2) { hit = true; break; }
    }

    // put everything back
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, (GLuint)oldDraw);
    glBindFramebuffer(GL_READ_FRAMEBUFFER, (GLuint)oldRead);
    glPixelStorei(GL_PACK_ALIGNMENT, oldPack);
    glClearColor(oldClear[0], oldClear[1], oldClear[2], oldClear[3]);
    glColorMask(oldCM[0], oldCM[1], oldCM[2], oldCM[3]);
    glDepthMask(oldDM);
    if (oldDepthTest) glEnable(GL_DEPTH_TEST); else glDisable(GL_DEPTH_TEST);
    if (oldScissor) glEnable(GL_SCISSOR_TEST); else glDisable(GL_SCISSOR_TEST);
    if (oldBlend) glEnable(GL_BLEND); else glDisable(GL_BLEND);
    return hit;
}

// Called at the start of every draw(). Safe to call several times per frame (e.g. a shadow pass and a normal pass):
// the animation uses real time, and a click is handled by the first call that is a normal scene pass.
void Quadrant::updateInteraction(GLuint program) const {
    const double now = glfwGetTime();
    float dt = lastTime_ < 0.0 ? 0.0f : (float)(now - lastTime_);
    lastTime_ = now;
    if (dt > 0.1f) dt = 0.1f;                                  // no big jump after a pause

    // --- detect a click (press + release without moving) ---
    GLFWwindow* win = inputEnabled_ ? glfwGetCurrentContext() : nullptr;
    if (win) {
        const bool captured = glfwGetInputMode(win, GLFW_CURSOR) == GLFW_CURSOR_DISABLED;   // FPS-style camera
        const bool down = glfwGetMouseButton(win, GLFW_MOUSE_BUTTON_LEFT) == GLFW_PRESS;
        double cx = 0.0, cy = 0.0;
        glfwGetCursorPos(win, &cx, &cy);
        if (down && !mouseWasDown_) { pressX_ = cx; pressY_ = cy; pressTime_ = now; }
        if (!down && mouseWasDown_) {
            const double moved = std::sqrt((cx - pressX_) * (cx - pressX_) + (cy - pressY_) * (cy - pressY_));
            if ((captured || moved < 6.0) && now - pressTime_ < 0.6) {
                int w = 0, h = 0;
                glfwGetWindowSize(win, &w, &h);
                clickX_ = captured ? w * 0.5 : cx;             // with a hidden cursor the crosshair (center) is used
                clickY_ = captured ? h * 0.5 : cy;
                clickTime_ = now;
                clickPending_ = true;
            }
        }
        mouseWasDown_ = down;
    }

    // --- resolve the click: a pass that is not the main scene pass just keeps it pending for a moment ---
    if (clickPending_) {
        if (now - clickTime_ > 0.30) clickPending_ = false;
        else if (hitTest(program, clickX_, clickY_)) { swinging_ = !swinging_; clickPending_ = false; }
    }

    // --- pendulum motion: constant swing, eases to rest when stopped ---
    const float PI2 = 2.0f * glm::pi<float>();
    phase_ = std::fmod(phase_ + PI2 * dt / std::max(0.2f, swingPeriod_), PI2);
    amp_ += ((swinging_ ? 1.0f : 0.0f) - amp_) * (1.0f - std::exp(-3.0f * dt));
    angle_ = amp_ * swingMaxDeg_ * std::sin(phase_);
}

// ---------- GPU upload ----------
void Quadrant::upload(Part& p, const std::vector<Vertex>& v, const std::vector<unsigned>& idx) {
    destroy(p);
    glGenVertexArrays(1, &p.vao);
    glGenBuffers(1, &p.vbo);
    glGenBuffers(1, &p.ebo);
    glBindVertexArray(p.vao);

    glBindBuffer(GL_ARRAY_BUFFER, p.vbo);
    glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)(v.size() * sizeof(Vertex)), v.data(), GL_STATIC_DRAW);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, p.ebo);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, (GLsizeiptr)(idx.size() * sizeof(unsigned)), idx.data(), GL_STATIC_DRAW);

    glEnableVertexAttribArray(LOC_POS);
    glVertexAttribPointer(LOC_POS, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), (const void*)offsetof(Vertex, pos));
    glEnableVertexAttribArray(LOC_NORMAL);
    glVertexAttribPointer(LOC_NORMAL, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), (const void*)offsetof(Vertex, normal));
    glEnableVertexAttribArray(LOC_UV);
    glVertexAttribPointer(LOC_UV, 2, GL_FLOAT, GL_FALSE, sizeof(Vertex), (const void*)offsetof(Vertex, uv));

    glBindVertexArray(0);
    p.indexCount = (GLsizei)idx.size();
}

GLuint Quadrant::createTexture(const std::vector<unsigned char>& rgb, int w, int h) {
    GLuint tex = 0;
    glGenTextures(1, &tex);
    glBindTexture(GL_TEXTURE_2D, tex);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB8, w, h, 0, GL_RGB, GL_UNSIGNED_BYTE, rgb.data());
    glGenerateMipmap(GL_TEXTURE_2D);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glBindTexture(GL_TEXTURE_2D, 0);
    return tex;
}

// ---------- mesh generation ----------
// Box centered at the origin with flat faces. UV is based on real size, so the wood grain keeps its scale.
void Quadrant::makeBox(float w, float h, float d, std::vector<Vertex>& v, std::vector<unsigned>& idx) {
    struct Face { glm::vec3 n, u, t; };
    const Face faces[6] = {
        { {  1, 0, 0 }, { 0, 0, -1 }, { 0, 1, 0 } },
        { { -1, 0, 0 }, { 0, 0,  1 }, { 0, 1, 0 } },
        { {  0, 1, 0 }, { 1, 0,  0 }, { 0, 0, -1 } },
        { {  0,-1, 0 }, { 1, 0,  0 }, { 0, 0,  1 } },
        { {  0, 0, 1 }, { 1, 0,  0 }, { 0, 1, 0 } },
        { {  0, 0,-1 }, {-1, 0,  0 }, { 0, 1, 0 } },
    };
    const glm::vec3 half(w * 0.5f, h * 0.5f, d * 0.5f);
    for (const Face& f : faces) {
        const glm::vec3 c = f.n * half;
        const glm::vec3 uu = f.u * half, tt = f.t * half;
        const glm::vec3 p[4] = { c - uu - tt, c + uu - tt, c + uu + tt, c - uu + tt };
        const unsigned b0 = (unsigned)v.size();
        for (int k = 0; k < 4; ++k)
            v.push_back({ p[k], f.n, glm::vec2(glm::dot(p[k], f.u), glm::dot(p[k], f.t)) * 2.0f });
        addQuad(v, idx, b0, b0 + 1, b0 + 2, b0 + 3);
    }
}

// Cylinder around the Y axis, centered at the origin: side + top/bottom caps
void Quadrant::makeCylinder(float r, float h, int sectors, std::vector<Vertex>& v, std::vector<unsigned>& idx) {
    const float PI = glm::pi<float>();
    const float hy = h * 0.5f;

    const unsigned side0 = (unsigned)v.size();
    for (int j = 0; j <= sectors; ++j) {
        float u = (float)j / sectors, t = 2.0f * PI * u;
        glm::vec3 n(std::cos(t), 0.0f, std::sin(t));
        v.push_back({ glm::vec3(r * std::cos(t),  hy, r * std::sin(t)), n, glm::vec2(u * 2.0f * PI * r * 2.0f, hy * 2.0f) });
        v.push_back({ glm::vec3(r * std::cos(t), -hy, r * std::sin(t)), n, glm::vec2(u * 2.0f * PI * r * 2.0f, -hy * 2.0f) });
    }
    for (int j = 0; j < sectors; ++j) {
        unsigned a = side0 + (unsigned)(j * 2);
        addQuad(v, idx, a, a + 1, a + 3, a + 2);
    }

    for (int cap = 0; cap < 2; ++cap) {
        float y = (cap == 0) ? hy : -hy;
        glm::vec3 n(0.0f, (cap == 0) ? 1.0f : -1.0f, 0.0f);
        const unsigned center = (unsigned)v.size();
        v.push_back({ glm::vec3(0.0f, y, 0.0f), n, glm::vec2(0.0f) });
        for (int j = 0; j <= sectors; ++j) {
            float t = 2.0f * PI * j / sectors;
            v.push_back({ glm::vec3(r * std::cos(t), y, r * std::sin(t)), n,
                          glm::vec2(r * std::cos(t), r * std::sin(t)) * 2.0f });
        }
        for (int j = 0; j < sectors; ++j)
            addTri(v, idx, center, center + 1 + (unsigned)j, center + 2 + (unsigned)j);
    }
}

// Surface of revolution around the Y axis. profile = (radius, y) points, listed so that the
// outside is on the right-hand side (bottom -> outer side -> top).
void Quadrant::makeLathe(const std::vector<glm::vec2>& prof, int sectors,
                         std::vector<Vertex>& verts, std::vector<unsigned>& idx) {
    const float PI = glm::pi<float>();
    const int n = (int)prof.size();
    if (n < 2) return;
    std::vector<glm::vec2> segN(n - 1);
    std::vector<float> cum(n, 0.0f);
    for (int i = 0; i < n - 1; ++i) {
        glm::vec2 d = prof[i + 1] - prof[i];
        float len = std::sqrt(d.x * d.x + d.y * d.y);
        segN[i] = len > 1e-8f ? glm::vec2(d.y, -d.x) / len : glm::vec2(1.0f, 0.0f);
        cum[i + 1] = cum[i] + len;
    }
    const float total = cum[n - 1] > 1e-8f ? cum[n - 1] : 1.0f;
    for (int s = 0; s < n - 1; ++s) {
        glm::vec2 nA = segN[s], nB = segN[s];
        if (s > 0 && glm::dot(segN[s - 1], segN[s]) > 0.5f) nA = glm::normalize(segN[s - 1] + segN[s]);
        if (s < n - 2 && glm::dot(segN[s + 1], segN[s]) > 0.5f) nB = glm::normalize(segN[s + 1] + segN[s]);
        const unsigned base0 = (unsigned)verts.size();
        for (int j = 0; j <= sectors; ++j) {
            float u = (float)j / sectors;
            float t = 2.0f * PI * u;
            float cs = std::cos(t), sn = std::sin(t);
            verts.push_back({ glm::vec3(prof[s].x * cs, prof[s].y, prof[s].x * sn),
                              glm::vec3(nA.x * cs, nA.y, nA.x * sn), glm::vec2(u * 2.0f, cum[s] / total) });
            verts.push_back({ glm::vec3(prof[s + 1].x * cs, prof[s + 1].y, prof[s + 1].x * sn),
                              glm::vec3(nB.x * cs, nB.y, nB.x * sn), glm::vec2(u * 2.0f, cum[s + 1] / total) });
        }
        for (int j = 0; j < sectors; ++j) {
            unsigned a = base0 + (unsigned)(j * 2);
            idx.insert(idx.end(), { a, a + 1, a + 2,  a + 2, a + 1, a + 3 });
        }
    }
}

void Quadrant::makeBoardWithHole(float Wb, float Hb, float T, float cx, float Rh,
                                 std::vector<Vertex>& v, std::vector<unsigned>& idx) {
    const float PI = glm::pi<float>(), hz = T * 0.5f, hy = Hb * 0.5f;
    const float phi0 = std::acos((Wb - cx) / Rh);                 // where the hole meets the right edge

    // distance from the hole center to the board outline along direction phi
    auto rho = [&](float phi) {
        const float dx = std::cos(phi), dy = std::sin(phi);
        float tx = 1e9f, ty = 1e9f;
        if (dx > 1e-6f) tx = (Wb - cx) / dx; else if (dx < -1e-6f) tx = -cx / dx;
        if (dy > 1e-6f) ty = hy / dy; else if (dy < -1e-6f) ty = -hy / dy;
        return std::min(tx, ty);
    };

    // sample angles: a regular sweep plus the four corners of the board
    std::vector<float> ang;
    const int N = 180;
    for (int i = 0; i <= N; ++i) ang.push_back(phi0 + (2.0f * PI - 2.0f * phi0) * (float)i / N);
    float cor[4] = { std::atan2(hy, Wb - cx), std::atan2(hy, -cx), std::atan2(-hy, -cx) + 2.0f * PI,
                     std::atan2(-hy, Wb - cx) + 2.0f * PI };
    for (float a : cor) if (a > phi0 && a < 2.0f * PI - phi0) ang.push_back(a);
    std::sort(ang.begin(), ang.end());
    const int n = (int)ang.size();

    auto inner = [&](float a) { return glm::vec2(cx + Rh * std::cos(a), Rh * std::sin(a)); };
    auto outer = [&](float a) { const float r = rho(a); return glm::vec2(cx + r * std::cos(a), r * std::sin(a)); };

    // front and back faces
    for (int side = 0; side < 2; ++side) {
        const float z = side == 0 ? hz : -hz;
        const glm::vec3 nrm(0.0f, 0.0f, side == 0 ? 1.0f : -1.0f);
        const unsigned b0 = (unsigned)v.size();
        for (int i = 0; i < n; ++i) {
            const glm::vec2 a = inner(ang[i]), b = outer(ang[i]);
            v.push_back({ glm::vec3(a, z), nrm, a * 2.0f });
            v.push_back({ glm::vec3(b, z), nrm, b * 2.0f });
        }
        for (int i = 0; i + 1 < n; ++i) {
            const unsigned q = b0 + (unsigned)(i * 2);
            addTri(v, idx, q, q + 1, q + 2);
            addTri(v, idx, q + 2, q + 1, q + 3);
        }
    }
    // wall of the hole (faces the hole center)
    {
        const unsigned b0 = (unsigned)v.size();
        for (int i = 0; i < n; ++i) {
            const glm::vec2 a = inner(ang[i]);
            const glm::vec3 nrm(-std::cos(ang[i]), -std::sin(ang[i]), 0.0f);
            v.push_back({ glm::vec3(a,  hz), nrm, glm::vec2(ang[i] * Rh * 2.0f,  hz * 2.0f) });
            v.push_back({ glm::vec3(a, -hz), nrm, glm::vec2(ang[i] * Rh * 2.0f, -hz * 2.0f) });
        }
        for (int i = 0; i + 1 < n; ++i) {
            const unsigned q = b0 + (unsigned)(i * 2);
            addTri(v, idx, q, q + 1, q + 2);
            addTri(v, idx, q + 2, q + 1, q + 3);
        }
    }
    // outer walls, flat shaded: one quad per segment
    for (int i = 0; i + 1 < n; ++i) {
        const glm::vec2 a = outer(ang[i]), b = outer(ang[i + 1]);
        const glm::vec2 m = (a + b) * 0.5f;
        glm::vec3 nrm(0.0f, m.y > 0.0f ? 1.0f : -1.0f, 0.0f);
        if (std::fabs(m.x - Wb) < 1e-4f) nrm = glm::vec3(1.0f, 0.0f, 0.0f);
        else if (std::fabs(m.x) < 1e-4f) nrm = glm::vec3(-1.0f, 0.0f, 0.0f);
        const unsigned q = (unsigned)v.size();
        v.push_back({ glm::vec3(a,  hz), nrm, glm::vec2(a.x + a.y,  hz) * 2.0f });
        v.push_back({ glm::vec3(a, -hz), nrm, glm::vec2(a.x + a.y, -hz) * 2.0f });
        v.push_back({ glm::vec3(b, -hz), nrm, glm::vec2(b.x + b.y, -hz) * 2.0f });
        v.push_back({ glm::vec3(b,  hz), nrm, glm::vec2(b.x + b.y,  hz) * 2.0f });
        addQuad(v, idx, q, q + 1, q + 2, q + 3);
    }
}

void Quadrant::makeSectorFace(float rIn, float rOut, float a0, float a1, float z, bool front,
                              int segs, bool scaleUV,
                              std::vector<Vertex>& v, std::vector<unsigned>& idx) {
    const glm::vec3 n(0.0f, 0.0f, front ? 1.0f : -1.0f);
    const unsigned b0 = (unsigned)v.size();
    for (int i = 0; i <= segs; ++i) {
        float t = (float)i / segs, a = a0 + (a1 - a0) * t;
        float c = std::cos(a), s = std::sin(a);
        glm::vec2 uvIn  = scaleUV ? glm::vec2(t, 0.0f) : glm::vec2(rIn * c, rIn * s) * 2.0f;
        glm::vec2 uvOut = scaleUV ? glm::vec2(t, 1.0f) : glm::vec2(rOut * c, rOut * s) * 2.0f;
        v.push_back({ glm::vec3(rIn * c, rIn * s, z), n, uvIn });
        v.push_back({ glm::vec3(rOut * c, rOut * s, z), n, uvOut });
    }
    for (int i = 0; i < segs; ++i) {
        unsigned a = b0 + (unsigned)(i * 2);        // in_i, out_i, in_i+1, out_i+1
        addTri(v, idx, a, a + 1, a + 2);
        addTri(v, idx, a + 2, a + 1, a + 3);
    }
}

void Quadrant::makeSectorSides(float rIn, float rOut, float a0, float a1, float thick, int segs,
                               std::vector<Vertex>& v, std::vector<unsigned>& idx) {
    const float hz = thick * 0.5f;

    // curved walls: outer (normal outward) and inner (normal toward the center)
    for (int wall = 0; wall < 2; ++wall) {
        const float r = (wall == 0) ? rOut : rIn;
        if (wall == 1 && rIn <= 1e-5f) continue;
        const float sign = (wall == 0) ? 1.0f : -1.0f;
        const unsigned b0 = (unsigned)v.size();
        for (int i = 0; i <= segs; ++i) {
            float t = (float)i / segs, a = a0 + (a1 - a0) * t;
            float c = std::cos(a), s = std::sin(a);
            glm::vec3 n(sign * c, sign * s, 0.0f);
            float u = t * (a1 - a0) * r * 2.0f;
            v.push_back({ glm::vec3(r * c, r * s,  hz), n, glm::vec2(u,  hz * 2.0f) });
            v.push_back({ glm::vec3(r * c, r * s, -hz), n, glm::vec2(u, -hz * 2.0f) });
        }
        for (int i = 0; i < segs; ++i) {
            unsigned a = b0 + (unsigned)(i * 2);
            addTri(v, idx, a, a + 1, a + 2);
            addTri(v, idx, a + 2, a + 1, a + 3);
        }
    }

    // the two straight ends (at a0 and a1)
    for (int end = 0; end < 2; ++end) {
        const float a = (end == 0) ? a0 : a1;
        const float c = std::cos(a), s = std::sin(a);
        const glm::vec3 n = (end == 0) ? glm::vec3(s, -c, 0.0f) : glm::vec3(-s, c, 0.0f);
        const unsigned b0 = (unsigned)v.size();
        v.push_back({ glm::vec3(rIn * c,  rIn * s,  hz), n, glm::vec2(rIn * 2.0f,  hz * 2.0f) });
        v.push_back({ glm::vec3(rOut * c, rOut * s,  hz), n, glm::vec2(rOut * 2.0f,  hz * 2.0f) });
        v.push_back({ glm::vec3(rOut * c, rOut * s, -hz), n, glm::vec2(rOut * 2.0f, -hz * 2.0f) });
        v.push_back({ glm::vec3(rIn * c,  rIn * s, -hz), n, glm::vec2(rIn * 2.0f, -hz * 2.0f) });
        addQuad(v, idx, b0, b0 + 1, b0 + 2, b0 + 3);
    }
}

// ---------- procedural textures ----------
// Golden boxwood-like grain (tileable).
std::vector<unsigned char> Quadrant::generateWoodPixels(int w, int h) {
    std::vector<unsigned char> img((size_t)w * h * 3);
    const float PI = glm::pi<float>();
    for (int y = 0; y < h; ++y) {
        float v = (float)y / h;
        for (int x = 0; x < w; ++x) {
            float u = (float)x / w;
            float warp = 1.6f * noisePeriodic(u * 6.0f, v * 3.0f, 6, 3, 11);
            float grain = 0.5f + 0.5f * std::sin(2.0f * PI * (7.0f * u + warp));
            float fine = noisePeriodic(u * 48.0f, v * 6.0f, 48, 6, 13);
            float blot = noisePeriodic(u * 5.0f, v * 5.0f, 5, 5, 17);
            float t = 0.25f + 0.35f * grain + 0.25f * fine + 0.15f * blot;
            glm::vec3 c = woodColor(t);
            unsigned char* p = &img[((size_t)y * w + x) * 3];
            p[0] = toByte(c.r); p[1] = toByte(c.g); p[2] = toByte(c.b);
        }
    }
    return img;
}

// Strip for the arc band: u = angle (0 at the vertical edge, 1 at the horizontal edge), v = radius (1 = outer edge).
// Wood background with ink tick marks every degree (longer every 5 and 10 degrees).
std::vector<unsigned char> Quadrant::generateScalePixels(int w, int h, int spanDeg) {
    std::vector<unsigned char> img((size_t)w * h * 3);
    for (int y = 0; y < h; ++y) {
        float v = (float)y / h;
        for (int x = 0; x < w; ++x) {
            float u = (float)x / w;
            float n1 = noisePeriodic(u * 40.0f, v * 4.0f, 40, 4, 21);
            float n2 = noisePeriodic(u * 160.0f, v * 8.0f, 160, 8, 23);
            float t = 0.40f + 0.30f * n1 + 0.20f * n2;
            glm::vec3 c = woodColor(t);
            unsigned char* p = &img[((size_t)y * w + x) * 3];
            p[0] = toByte(c.r); p[1] = toByte(c.g); p[2] = toByte(c.b);
        }
    }

    const glm::vec3 ink(0.10f, 0.06f, 0.02f);
    auto rect = [&](int x0, int x1, int y0, int y1, float a) {
        for (int y = std::max(0, y0); y <= std::min(h - 1, y1); ++y)
            for (int x = std::max(0, x0); x <= std::min(w - 1, x1); ++x) {
                unsigned char* p = &img[((size_t)y * w + x) * 3];
                p[0] = toByte((p[0] / 255.0f) * (1.0f - a) + ink.r * a);
                p[1] = toByte((p[1] / 255.0f) * (1.0f - a) + ink.g * a);
                p[2] = toByte((p[2] / 255.0f) * (1.0f - a) + ink.b * a);
            }
    };

    // engraved numbers every 10 degrees (top of the digits points toward the inner edge)
    {
        const int s = 5;                                        // texel size of one font pixel
        const int yBase = (int)(h * 0.115f);                    // lower edge of the number band
        for (int deg = 20; deg <= spanDeg; deg += 20) {
            const std::string txt = std::to_string(deg);
            const int tw = (int)txt.size() * 3 * s + ((int)txt.size() - 1) * s;
            const int cx = (int)std::lround((float)deg / (float)spanDeg * (w - 1));
            int x0 = cx - tw / 2;
            for (char ch : txt) {
                const char* const* g = GLYPH[ch - '0'];
                for (int r = 0; r < 5; ++r)
                    for (int cc = 0; cc < 3; ++cc)
                        if (g[r][cc] == '1')
                            rect(x0 + cc * s, x0 + cc * s + s - 1, yBase + r * s, yBase + r * s + s - 1, 0.88f);
                x0 += 4 * s;
            }
        }
    }

    const int yOuter = (int)(h * 0.92f);        // outer guide line
    const int yInner = (int)(h * 0.08f);        // inner guide line
    rect(0, w - 1, yOuter - 2, yOuter + 2, 0.85f);
    rect(0, w - 1, yInner - 1, yInner + 1, 0.70f);
    rect(0, w - 1, (int)(h * 0.965f) - 1, (int)(h * 0.965f), 0.80f);     // second outer line
    rect(0, w - 1, (int)(h * 0.285f), (int)(h * 0.285f) + 1, 0.55f);     // line above the numbers

    for (int deg = 0; deg <= spanDeg; ++deg) {
        const int cx = (int)std::lround((float)deg / (float)spanDeg * (w - 1));
        float len;
        int half;
        if (deg % 10 == 0)      { len = 0.62f; half = 3; }
        else if (deg % 5 == 0)  { len = 0.44f; half = 2; }
        else                    { len = 0.26f; half = 1; }
        const int yTop = yOuter;
        const int yBot = (int)(h * (0.92f - len));
        rect(cx - half, cx + half, yBot, yTop, 0.85f);
    }
    return img;
}
