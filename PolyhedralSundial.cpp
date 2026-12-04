#include "PolyhedralSundial.h"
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

// golden boxwood-like color for t in 0..1 (pale = lighter, gilded look)
inline glm::vec3 paleColor(float t) {
    const glm::vec3 dark(0.66f, 0.52f, 0.26f), light(0.95f, 0.85f, 0.56f);
    return dark + (light - dark) * clamp01(t);
}

} // namespace

// ---------- create / destroy ----------
PolyhedralSundial::~PolyhedralSundial() {
    for (Part& p : parts_) destroy(p);
    if (woodTex_) glDeleteTextures(1, &woodTex_);
    if (pickFbo_) glDeleteFramebuffers(1, &pickFbo_);
    if (pickTex_) glDeleteTextures(1, &pickTex_);
    if (pickDepth_) glDeleteRenderbuffers(1, &pickDepth_);
    if (paleTex_) glDeleteTextures(1, &paleTex_);
    for (GLuint t : dialTex_) if (t) glDeleteTextures(1, &t);
}

void PolyhedralSundial::destroy(Part& p) {
    if (p.vao) glDeleteVertexArrays(1, &p.vao);
    if (p.vbo) glDeleteBuffers(1, &p.vbo);
    if (p.ebo) glDeleteBuffers(1, &p.ebo);
    p.vao = p.vbo = p.ebo = 0;
    p.indexCount = 0;
}

void PolyhedralSundial::addPart(const std::vector<Vertex>& v, const std::vector<unsigned>& idx,
                                const glm::mat4& local, const glm::vec3& color,
                                float specular, float shininess, GLuint texture) {
    Part p;
    upload(p, v, idx);
    p.local = local;
    p.color = color;
    p.specular = specular;
    p.shininess = shininess;
    p.texture = texture;
    parts_.push_back(p);
}

void PolyhedralSundial::init() {
    if (initialized_) return;

    const float PI = glm::pi<float>();
    const glm::vec3 GNOMON(0.64f, 0.52f, 0.26f);
    const glm::vec3 WHITE(1.0f);
    const glm::mat4 I(1.0f);

    // ---- dimensions ----
    const float HB = 0.135f;                        // half width of the bottom square
    const float TOP_RATIO = 0.70f;                  // top square / bottom square (make it > 1 to flip the block)
    const float HT = HB * TOP_RATIO;                // half width of the top square
    const float HH = 0.220f;                        // height of the block

    woodTex_ = createTexture(generateWoodPixels(512, 512, false), 512, 512);
    paleTex_ = createTexture(generateWoodPixels(512, 512, true), 512, 512);
    for (int k = 0; k < 4; ++k) dialTex_[k] = createTexture(generateDialPixels(512, 512, 10.0f, k), 512, 512);

    std::vector<Vertex> v;
    std::vector<unsigned> idx;
    auto clear = [&]() { v.clear(); idx.clear(); };

    // flat quad P[0..3] (bottom-left, bottom-right, top-right, top-left) cut into a grid with bilinear UV,
    // so a texture does not get skewed on a trapezoid face
    auto addGridFace = [&](const glm::vec3 P[4], const glm::vec3& n) {
        const int G = 16;
        const unsigned b0 = (unsigned)v.size();
        for (int j = 0; j <= G; ++j)
            for (int i = 0; i <= G; ++i) {
                const float s = (float)i / G, t = (float)j / G;
                const glm::vec3 p = glm::mix(glm::mix(P[0], P[1], s), glm::mix(P[3], P[2], s), t);
                v.push_back({ p, n, glm::vec2(s, t) });
            }
        for (int j = 0; j < G; ++j)
            for (int i = 0; i < G; ++i) {
                const unsigned q = b0 + (unsigned)(j * (G + 1) + i);
                addQuad(v, idx, q, q + 1, q + (unsigned)(G + 2), q + (unsigned)(G + 1));
            }
    };

    // 2) the block: bottom square (y = 0), top square (y = HH); tilted around Z and X, then lowered
    //    until its lowest corner touches the table (y = 0)
    const glm::mat4 tilt = glm::rotate(I, glm::radians(14.0f), glm::vec3(0, 0, 1))
                         * glm::rotate(I, glm::radians(-8.0f), glm::vec3(1, 0, 0));
    glm::vec3 corner[8] = {
        { -HB, 0, -HB }, {  HB, 0, -HB }, {  HB, 0,  HB }, { -HB, 0,  HB },
        { -HT, HH, -HT }, {  HT, HH, -HT }, {  HT, HH,  HT }, { -HT, HH,  HT } };
    float minY = 1e9f;
    for (const glm::vec3& p : corner) minY = std::min(minY, (tilt * glm::vec4(p, 1.0f)).y);
    const glm::mat4 block = glm::translate(I, glm::vec3(0.0f, -minY, 0.0f)) * tilt;

    // side faces: bottom-left, bottom-right, top-right, top-left as seen from outside
    struct Side { int a, b, c, d; int variant; };
    const Side sides[4] = { { 3, 2, 6, 7, 0 },      // +Z
                            { 2, 1, 5, 6, 2 },      // +X
                            { 1, 0, 4, 5, 3 },      // -Z
                            { 0, 3, 7, 4, 0 } };    // -X
    for (const Side& s : sides) {
        clear();
        const glm::vec3 P[4] = { corner[s.a], corner[s.b], corner[s.c], corner[s.d] };
        const glm::vec3 n = glm::normalize(glm::cross(P[1] - P[0], P[3] - P[0]));
        addGridFace(P, n);
        addPart(v, idx, block, WHITE, 0.15f, 14.0f, dialTex_[s.variant]);

        // low gnomon plate standing on the middle of the face
        const glm::vec3 mid = (P[0] + P[1] + P[2] + P[3]) * 0.25f;
        const glm::vec3 up = glm::normalize((P[3] + P[2]) * 0.5f - (P[0] + P[1]) * 0.5f);
        const glm::vec3 r = glm::cross(up, n);
        const glm::mat4 basis(glm::vec4(r, 0.0f), glm::vec4(up, 0.0f), glm::vec4(n, 0.0f), glm::vec4(0, 0, 0, 1));
        const glm::vec2 prof[3] = { glm::vec2(0.040f, 0.0f), glm::vec2(-0.030f, 0.0f), glm::vec2(-0.030f, 0.045f) };
        clear(); makeTriPlate(prof, 0.005f, v, idx);
        addPart(v, idx, block * glm::translate(I, mid) * basis, GNOMON, 0.35f, 30.0f);
    }

    // top face (horizontal dial) and bottom face
    {
        clear();
        const glm::vec3 n(0, 1, 0);
        const glm::vec3 P[4] = { corner[7], corner[6], corner[5], corner[4] };       // viewed from above, up = -Z
        addGridFace(P, n);
        addPart(v, idx, block, WHITE, 0.15f, 14.0f, dialTex_[1]);

        const glm::vec3 mid(0.0f, HH, 0.0f);
        const glm::vec3 up(0, 0, -1), r = glm::cross(up, n);
        const glm::mat4 basis(glm::vec4(r, 0.0f), glm::vec4(up, 0.0f), glm::vec4(n, 0.0f), glm::vec4(0, 0, 0, 1));
        const glm::vec2 prof[3] = { glm::vec2(0.040f, 0.0f), glm::vec2(-0.030f, 0.0f), glm::vec2(-0.030f, 0.045f) };
        clear(); makeTriPlate(prof, 0.005f, v, idx);
        addPart(v, idx, block * glm::translate(I, mid) * basis, GNOMON, 0.35f, 30.0f);

        clear();
        const glm::vec3 nb(0, -1, 0);
        const glm::vec3 Q[4] = { corner[0], corner[1], corner[2], corner[3] };
        for (int k = 0; k < 4; ++k) v.push_back({ Q[k], nb, glm::vec2(Q[k].x, Q[k].z) * 3.0f });
        addQuad(v, idx, 0, 1, 2, 3);
        addPart(v, idx, block, WHITE, 0.1f, 10.0f, paleTex_);
    }
    (void)PI;

    initialized_ = true;
}

void PolyhedralSundial::setTransform(const glm::vec3& pos, float scale, float yawDegrees) {
    model_ = glm::translate(glm::mat4(1.0f), pos);
    model_ = glm::rotate(model_, glm::radians(yawDegrees), glm::vec3(0, 1, 0));
    model_ = glm::scale(model_, glm::vec3(scale));
}

// ---------- drawing ----------
void PolyhedralSundial::draw(GLuint program) const {
    updateInteraction(program);                    // turning animation + mouse click, so main needs no extra calls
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

void PolyhedralSundial::drawPart(const Part& p, GLuint program) const {
    if (!p.vao) return;                            // do nothing before init()

    // the whole block turns around the vertical axis through the object origin
    const glm::mat4 m = model_ * glm::rotate(glm::mat4(1.0f), glm::radians(yaw_), glm::vec3(0, 1, 0)) * p.local;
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
void PolyhedralSundial::drawPartPick(const Part& p, GLuint program) const {
    if (!p.vao) return;
    // the whole block turns around the vertical axis through the object origin
    const glm::mat4 m = model_ * glm::rotate(glm::mat4(1.0f), glm::radians(yaw_), glm::vec3(0, 1, 0)) * p.local;
    setPartUniforms(program, m, glm::vec3(1.0f), 0.0f, 1.0f, false);
    glBindVertexArray(p.vao);
    glDrawElements(GL_TRIANGLES, p.indexCount, GL_UNSIGNED_INT, nullptr);
    glBindVertexArray(0);
}

// ---------- interaction ----------
// Click test without knowing the camera: draw the quadrant into a hidden buffer with the program that draw()
// received (the camera is already set in it) and look at the pixels around the cursor.
// Drawn twice (black and white background) so that a dark or a bright pixel is never mistaken for background.
bool PolyhedralSundial::hitTest(GLuint program, double cursorX, double cursorY) const {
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
void PolyhedralSundial::updateInteraction(GLuint program) const {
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
        else if (hitTest(program, clickX_, clickY_)) { targetYaw_ += turnStep_; clickPending_ = false; }
    }

    // --- smooth turn toward the target angle ---
    yaw_ += (targetYaw_ - yaw_) * (1.0f - std::exp(-7.0f * dt));
    if (std::fabs(targetYaw_ - yaw_) < 0.02f) yaw_ = targetYaw_;
    if (targetYaw_ > 720.0f) { targetYaw_ -= 360.0f; yaw_ -= 360.0f; }   // keep the numbers small
}

// ---------- GPU upload ----------
void PolyhedralSundial::upload(Part& p, const std::vector<Vertex>& v, const std::vector<unsigned>& idx) {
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

GLuint PolyhedralSundial::createTexture(const std::vector<unsigned char>& rgb, int w, int h) {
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
void PolyhedralSundial::makeBox(float w, float h, float d, std::vector<Vertex>& v, std::vector<unsigned>& idx) {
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
void PolyhedralSundial::makeCylinder(float r, float h, int sectors, std::vector<Vertex>& v, std::vector<unsigned>& idx) {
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

// Triangular plate (gnomon). The triangle lies in the (y, z) plane and is extruded along X.
void PolyhedralSundial::makeTriPlate(const glm::vec2 p[3], float t,
                                     std::vector<Vertex>& v, std::vector<unsigned>& idx) {
    const float hx = t * 0.5f;
    const glm::vec2 cen = (p[0] + p[1] + p[2]) / 3.0f;

    // two flat caps (+X and -X)
    for (int side = 0; side < 2; ++side) {
        const float x = side == 0 ? hx : -hx;
        const glm::vec3 n(side == 0 ? 1.0f : -1.0f, 0.0f, 0.0f);
        const unsigned b0 = (unsigned)v.size();
        for (int k = 0; k < 3; ++k) v.push_back({ glm::vec3(x, p[k].x, p[k].y), n, glm::vec2(0.0f) });
        addTri(v, idx, b0, b0 + 1, b0 + 2);
    }
    // three side walls
    for (int k = 0; k < 3; ++k) {
        const glm::vec2 a = p[k], b = p[(k + 1) % 3];
        const glm::vec2 e = b - a;
        glm::vec2 n2(e.y, -e.x);                         // perpendicular in the (y, z) plane
        n2 = glm::normalize(n2);
        if (glm::dot(n2, (a + b) * 0.5f - cen) < 0.0f) n2 = -n2;   // make it point away from the center
        const glm::vec3 n(0.0f, n2.x, n2.y);
        const unsigned b0 = (unsigned)v.size();
        v.push_back({ glm::vec3( hx, a.x, a.y), n, glm::vec2(0.0f) });
        v.push_back({ glm::vec3( hx, b.x, b.y), n, glm::vec2(0.0f) });
        v.push_back({ glm::vec3(-hx, b.x, b.y), n, glm::vec2(0.0f) });
        v.push_back({ glm::vec3(-hx, a.x, a.y), n, glm::vec2(0.0f) });
        addQuad(v, idx, b0, b0 + 1, b0 + 2, b0 + 3);
    }
}

// ---------- procedural textures ----------
// Golden boxwood-like grain (tileable).
std::vector<unsigned char> PolyhedralSundial::generateWoodPixels(int w, int h, bool pale) {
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
            glm::vec3 c = pale ? paleColor(0.35f + 0.5f * t) : woodColor(t);
            unsigned char* p = &img[((size_t)y * w + x) * 3];
            p[0] = toByte(c.r); p[1] = toByte(c.g); p[2] = toByte(c.b);
        }
    }
    return img;
}

// Dial plate for one octagon face. u, v in 0..1 cover the square around the octagon (v = up).
// Pale yellow ground with ink lines. variant picks the layout:
//   0 = numbered ring (1..12), 1 = horizontal dial (hour lines from one point), 2 = small circles, 3 = rings
// cutB = the cut ratio of the polyhedron (octagon corner at |x| = 1, |y| = cutB).
std::vector<unsigned char> PolyhedralSundial::generateDialPixels(int w, int h, float cutB, int variant) {
    std::vector<unsigned char> img((size_t)w * h * 3);
    const float PI = glm::pi<float>();
    const glm::vec3 ink(0.20f, 0.11f, 0.04f);
    const glm::vec3 ground(1.00f, 0.82f, 0.40f);
    const glm::vec3 wood(0.58f, 0.40f, 0.18f);

    // soft line: 1 inside the line, fades to 0 over one pixel-ish width
    auto line = [](float dist, float halfWidth, float aa) {
        return clamp01((halfWidth - dist) / aa + 0.5f);
    };

    const float aa = 2.0f / (float)w;
    const glm::vec2 P(0.0f, -0.30f);                    // root of the hour lines of the horizontal dial

    for (int y = 0; y < h; ++y) {
        const float Y = ((float)y + 0.5f) / h * 2.0f - 1.0f;
        for (int x = 0; x < w; ++x) {
            const float X = ((float)x + 0.5f) / w * 2.0f - 1.0f;
            const float ax = std::fabs(X), ay = std::fabs(Y);
            const float r = std::sqrt(X * X + Y * Y);
            const float theta = std::atan2(Y, X);

            const float edge = std::min(std::min(1.0f - ax, 1.0f - ay), (1.0f + cutB - ax - ay) * 0.70710678f);

            const float n1 = noisePeriodic(((float)x / w) * 6.0f, ((float)y / h) * 6.0f, 6, 6, 31 + variant);
            const float n2 = noisePeriodic(((float)x / w) * 40.0f, ((float)y / h) * 40.0f, 40, 40, 33);
            glm::vec3 c = ground * (0.92f + 0.08f * n1 + 0.05f * n2);

            float k = 0.0f;                                         // ink coverage
            k = std::max(k, line(std::fabs(edge - 0.045f), 0.014f, aa));        // border
            k = std::max(k, line(std::fabs(edge - 0.080f), 0.006f, aa));        // second thin border

            if (variant == 0) {
                // numbered ring: ticks outside, numbers inside, thin hour lines in the middle
                k = std::max(k, line(std::fabs(r - 0.92f), 0.007f, aa));
                k = std::max(k, line(std::fabs(r - 0.84f), 0.009f, aa));
                k = std::max(k, line(std::fabs(r - 0.60f), 0.007f, aa));
                k = std::max(k, line(std::fabs(r - 0.12f), 0.008f, aa));
                const float u7 = PI / 24.0f;                        // 7.5 degrees
                const float kk7 = std::round(theta / u7);
                const float d7 = std::fabs(theta - kk7 * u7) * r;
                const int k7 = (int)std::lround(std::fabs(kk7));
                const float tickOut = (k7 % 4 == 0) ? 0.92f : ((k7 % 2 == 0) ? 0.89f : 0.87f);
                if (r > 0.84f && r < tickOut) k = std::max(k, line(d7, 0.0045f, aa));
                const float u30 = PI / 6.0f;
                const float kk30 = std::round(theta / u30);
                const float d30 = std::fabs(theta - kk30 * u30) * r;
                if (r > 0.12f && r < 0.60f) k = std::max(k, line(d30, 0.0035f, aa));
            } else if (variant == 1) {
                // horizontal dial: hour lines fan out from P, outer ring, half-hour arcs
                k = std::max(k, line(std::fabs(r - 0.84f), 0.008f, aa));
                k = std::max(k, line(std::fabs(r - 0.92f), 0.006f, aa));
                const glm::vec2 q(X, Y);
                for (int hk = -6; hk <= 6; ++hk) {
                    const float ang = std::atan(std::tan(glm::radians(15.0f * (float)hk * 0.999f)) * 0.78f);
                    const glm::vec2 dvec(std::sin(ang), std::cos(ang));
                    const float along = glm::dot(q - P, dvec);
                    const float dist = std::fabs((q - P).x * dvec.y - (q - P).y * dvec.x);
                    if (along > 0.14f && r < 0.62f) k = std::max(k, line(dist, (hk % 2 == 0) ? 0.007f : 0.004f, aa));
                }
                if (std::fabs(Y - P.y) < 0.0f) k = 0.0f;            // (kept for clarity: nothing special)
            } else if (variant == 2) {
                // four small circles with ticks around a central one, as in the painting
                k = std::max(k, line(std::fabs(r - 0.92f), 0.006f, aa));
                k = std::max(k, line(std::fabs(r - 0.15f), 0.010f, aa));
                k = std::max(k, line(std::fabs(r - 0.07f), 0.006f, aa));
                for (int qx = -1; qx <= 1; qx += 2)
                    for (int qy = -1; qy <= 1; qy += 2) {
                        const float dx = X - 0.50f * qx, dy = Y - 0.50f * qy;
                        const float rr = std::sqrt(dx * dx + dy * dy);
                        k = std::max(k, line(std::fabs(rr - 0.27f), 0.009f, aa));
                        k = std::max(k, line(std::fabs(rr - 0.20f), 0.005f, aa));
                        const float ut = PI / 6.0f;
                        const float ta = std::atan2(dy, dx);
                        const float kt = std::round(ta / ut);
                        if (rr > 0.20f && rr < 0.27f) k = std::max(k, line(std::fabs(ta - kt * ut) * rr, 0.004f, aa));
                        k = std::max(k, line(rr, 0.012f, aa));
                    }
            } else {
                // concentric rings with fine ticks and a star in the middle
                const float rings[6] = { 0.90f, 0.82f, 0.74f, 0.55f, 0.35f, 0.15f };
                for (float rg : rings) k = std::max(k, line(std::fabs(r - rg), 0.006f, aa));
                const float u5 = PI / 36.0f;                        // 5 degrees
                const float kk5 = std::round(theta / u5);
                const float d5 = std::fabs(theta - kk5 * u5) * r;
                const bool longTick = ((int)std::lround(std::fabs(kk5)) % 6) == 0;
                if (r > 0.82f && r < (longTick ? 0.90f : 0.86f)) k = std::max(k, line(d5, 0.0035f, aa));
                const float u45 = PI / 4.0f;
                const float kk45 = std::round(theta / u45);
                const float d45 = std::fabs(theta - kk45 * u45) * r;
                if (r > 0.15f && r < 0.55f) k = std::max(k, line(d45, 0.005f, aa));
            }

            c = c * (1.0f - 0.88f * k) + ink * (0.88f * k);
            if (edge < 0.0f) c = wood;

            unsigned char* p = &img[((size_t)y * w + x) * 3];
            p[0] = toByte(c.r); p[1] = toByte(c.g); p[2] = toByte(c.b);
        }
    }

    // numbers drawn with the 3x5 font (upright: top of the digits points to +v)
    auto drawNumber = [&](float cxN, float cyN, int value, int s) {
        const std::string txt = std::to_string(value);
        const int tw = (int)txt.size() * 3 * s + ((int)txt.size() - 1) * s;
        int x0 = (int)std::lround((cxN * 0.5f + 0.5f) * w) - tw / 2;
        const int yTop = (int)std::lround((cyN * 0.5f + 0.5f) * h) + (5 * s) / 2;
        for (char ch : txt) {
            const char* const* g = GLYPH[ch - '0'];
            for (int r = 0; r < 5; ++r)
                for (int cc = 0; cc < 3; ++cc) {
                    if (g[r][cc] != '1') continue;
                    for (int py = yTop - (r + 1) * s; py < yTop - r * s; ++py)
                        for (int px = x0 + cc * s; px < x0 + cc * s + s; ++px) {
                            if (px < 0 || px >= w || py < 0 || py >= h) continue;
                            unsigned char* p = &img[((size_t)py * w + px) * 3];
                            p[0] = toByte(p[0] / 255.0f * 0.12f + ink.r * 0.88f);
                            p[1] = toByte(p[1] / 255.0f * 0.12f + ink.g * 0.88f);
                            p[2] = toByte(p[2] / 255.0f * 0.12f + ink.b * 0.88f);
                        }
                }
            x0 += 4 * s;
        }
    };

    if (variant == 0) {
        for (int hr = 1; hr <= 12; ++hr) {
            const float a = glm::radians(30.0f * (float)hr);
            drawNumber(std::sin(a) * 0.72f, std::cos(a) * 0.72f, hr, 4);
        }
    } else if (variant == 1) {
        for (int hk = -6; hk <= 6; ++hk) {
            const float ang = std::atan(std::tan(glm::radians(15.0f * (float)hk * 0.999f)) * 0.78f);
            const glm::vec2 dvec(std::sin(ang), std::cos(ang));
            const float pd = glm::dot(P, dvec);
            const float t = -pd + std::sqrt(pd * pd - (glm::dot(P, P) - 0.74f * 0.74f));
            const glm::vec2 pos = P + dvec * t;
            const int label = hk == 0 ? 12 : (hk > 0 ? hk : 12 + hk);
            drawNumber(pos.x, pos.y, label, 4);
        }
    }
    return img;
}
