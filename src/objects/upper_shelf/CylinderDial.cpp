#include "CylinderDial.h"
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

// brass-like color for t in 0..1
inline glm::vec3 brassColor(float t) {
    const glm::vec3 dark(0.52f, 0.38f, 0.14f), light(0.92f, 0.78f, 0.42f);
    return dark + (light - dark) * clamp01(t);
}

} // namespace

// ---------- create / destroy ----------
CylinderDial::~CylinderDial() {
    for (Part& p : parts_) destroy(p);
    if (shaftTex_) glDeleteTextures(1, &shaftTex_);
}

void CylinderDial::destroy(Part& p) {
    if (p.vao) glDeleteVertexArrays(1, &p.vao);
    if (p.vbo) glDeleteBuffers(1, &p.vbo);
    if (p.ebo) glDeleteBuffers(1, &p.ebo);
    p.vao = p.vbo = p.ebo = 0;
    p.indexCount = 0;
}

void CylinderDial::addPart(const std::vector<Vertex>& v, const std::vector<unsigned>& idx,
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

void CylinderDial::init() {
    if (initialized_) return;

    const float PI = glm::pi<float>();
    const glm::vec3 BRASS(0.84f, 0.68f, 0.34f);
    const glm::vec3 WHITE(1.0f);
    const glm::mat4 I(1.0f);

    // ---- dimensions ----
    const float shaftR = 0.034f, shaftH = 0.300f;
    const float footH = 0.050f;                       // top of the turned foot = bottom of the shaft
    const float yTop = footH + shaftH;                // top of the shaft

    shaftTex_ = createTexture(generateShaftPixels(1024, 1024), 1024, 1024);

    std::vector<Vertex> v;
    std::vector<unsigned> idx;
    auto clear = [&]() { v.clear(); idx.clear(); };

    // 1) turned foot (surface of revolution: radius, height)
    {
        const std::vector<glm::vec2> foot = {
            { 0.000f, 0.000f }, { 0.064f, 0.000f }, { 0.066f, 0.006f }, { 0.060f, 0.012f }, { 0.052f, 0.016f },
            { 0.046f, 0.024f }, { 0.036f, 0.030f }, { 0.034f, 0.036f }, { 0.040f, 0.040f }, { 0.043f, 0.046f },
            { 0.040f, footH }, { 0.000f, footH } };
        clear(); makeLathe(foot, 40, v, idx);
        addPart(v, idx, I, BRASS, 1.0f, 96.0f);
    }

    // 2) the engraved shaft
    clear(); makeTube(shaftR, shaftH, 64, v, idx);
    addPart(v, idx, glm::translate(I, glm::vec3(0.0f, footH + shaftH * 0.5f, 0.0f)), WHITE, 0.9f, 80.0f, shaftTex_);

    // 3) turned cap with a ring and a small knob
    {
        const std::vector<glm::vec2> cap = {
            { 0.000f, 0.000f }, { 0.043f, 0.000f }, { 0.045f, 0.005f }, { 0.040f, 0.010f }, { 0.036f, 0.014f },
            { 0.030f, 0.018f }, { 0.036f, 0.022f }, { 0.036f, 0.028f }, { 0.026f, 0.032f }, { 0.020f, 0.038f },
            { 0.016f, 0.048f }, { 0.019f, 0.054f }, { 0.019f, 0.060f }, { 0.014f, 0.066f }, { 0.011f, 0.072f },
            { 0.014f, 0.078f }, { 0.012f, 0.086f }, { 0.007f, 0.092f }, { 0.000f, 0.094f } };
        clear(); makeLathe(cap, 32, v, idx);
        addPart(v, idx, glm::translate(I, glm::vec3(0.0f, yTop, 0.0f)), BRASS, 1.0f, 96.0f);
    }

    // 4) swivelling gnomon arm: a short rod leaving the cap sideways, with a small upright plate and a hinge knob.
    //    These parts turn around the vertical axis through the top of the cap (click = turn the arm).
    {
        const glm::mat4 pivot = glm::translate(I, glm::vec3(0.0f, yTop + 0.030f, 0.0f));
        const glm::mat4 dir = glm::rotate(I, glm::radians(20.0f), glm::vec3(0, 1, 0));       // starting direction of the arm
        clear(); makeCylinder(0.0045f, 0.095f, 12, v, idx);
        addPart(v, idx, dir * glm::translate(I, glm::vec3(0.0475f + 0.030f, 0.0f, 0.0f))
                            * glm::rotate(I, -PI * 0.5f, glm::vec3(0, 0, 1)), BRASS, 1.0f, 96.0f, 0, true);
        parts_.back().pivot = pivot;
        clear(); makeBox(0.060f, 0.034f, 0.0035f, v, idx);                                   // plate, upright
        addPart(v, idx, dir * glm::translate(I, glm::vec3(0.100f, 0.014f, 0.0f)), BRASS, 1.0f, 96.0f, 0, true);
        parts_.back().pivot = pivot;
        clear(); makeCylinder(0.007f, 0.016f, 14, v, idx);                                   // hinge knob
        addPart(v, idx, dir * glm::translate(I, glm::vec3(0.030f, 0.0f, 0.0f))
                            * glm::rotate(I, PI * 0.5f, glm::vec3(1, 0, 0)), BRASS, 1.0f, 96.0f, 0, true);
        parts_.back().pivot = pivot;
    }

    initialized_ = true;
}

void CylinderDial::setTransform(const glm::vec3& pos, float scale, float yawDegrees) {
    model_ = glm::translate(glm::mat4(1.0f), pos);
    model_ = glm::rotate(model_, glm::radians(yawDegrees), glm::vec3(0, 1, 0));
    model_ = glm::scale(model_, glm::vec3(scale));
}

// ---------- drawing ----------
void CylinderDial::draw(GLuint program) const {
    updateInteraction();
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

void CylinderDial::drawPart(const Part& p, GLuint program) const {
    if (!p.vao) return;                            // do nothing before init()

    // the arm turns around the vertical axis through the top of the cap: pivot * rotation * local
    const glm::mat4 m = p.swings
        ? model_ * p.pivot * glm::rotate(glm::mat4(1.0f), glm::radians(yaw_), glm::vec3(0, 1, 0)) * p.local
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

// ---------- interaction ----------
void CylinderDial::updateInteraction() const {
    const double now = glfwGetTime();
    float dt = lastTime_ < 0.0 ? 0.0f : (float)(now - lastTime_);
    lastTime_ = now;
    if (dt > 0.1f) dt = 0.1f;                                  // no big jump after a pause

    // --- smooth turn of the arm toward the target angle ---
    yaw_ += (targetYaw_ - yaw_) * (1.0f - std::exp(-7.0f * dt));
    if (std::fabs(targetYaw_ - yaw_) < 0.02f) yaw_ = targetYaw_;
    if (targetYaw_ > 720.0f) { targetYaw_ -= 360.0f; yaw_ -= 360.0f; }   // keep the numbers small
}

// ---------- GPU upload ----------
void CylinderDial::upload(Part& p, const std::vector<Vertex>& v, const std::vector<unsigned>& idx) {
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

GLuint CylinderDial::createTexture(const std::vector<unsigned char>& rgb, int w, int h) {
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
void CylinderDial::makeBox(float w, float h, float d, std::vector<Vertex>& v, std::vector<unsigned>& idx) {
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
void CylinderDial::makeCylinder(float r, float h, int sectors, std::vector<Vertex>& v, std::vector<unsigned>& idx) {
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
// Open tube around the Y axis, centered at the origin. UV = (around 0..1, along 0..1) for engraved textures.
void CylinderDial::makeTube(float r, float h, int sectors, std::vector<Vertex>& v, std::vector<unsigned>& idx) {
    const float PI = glm::pi<float>();
    const unsigned base = (unsigned)v.size();
    for (int j = 0; j <= sectors; ++j) {
        const float u = (float)j / sectors, t = 2.0f * PI * u;
        const glm::vec3 n(std::cos(t), 0.0f, std::sin(t));
        v.push_back({ glm::vec3(r * std::cos(t),  h * 0.5f, r * std::sin(t)), n, glm::vec2(u, 1.0f) });
        v.push_back({ glm::vec3(r * std::cos(t), -h * 0.5f, r * std::sin(t)), n, glm::vec2(u, 0.0f) });
    }
    for (int j = 0; j < sectors; ++j) {
        const unsigned a = base + (unsigned)(j * 2);
        addQuad(v, idx, a, a + 1, a + 3, a + 2);
    }
}

void CylinderDial::makeLathe(const std::vector<glm::vec2>& prof, int sectors,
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

void CylinderDial::makeSectorFace(float rIn, float rOut, float a0, float a1, float z, bool front,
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

void CylinderDial::makeSectorSides(float rIn, float rOut, float a0, float a1, float thick, int segs,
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
// Brass shaft: brushed brass with engraved hour lines, month curves and the numbers 1..12.
// u = around the cylinder (0..1), v = along its height (0 bottom ... 1 top).
std::vector<unsigned char> CylinderDial::generateShaftPixels(int w, int h) {
    std::vector<unsigned char> img((size_t)w * h * 3);
    const float PI = glm::pi<float>();
    const glm::vec3 ink(0.16f, 0.10f, 0.03f);
    auto line = [](float dist, float halfWidth, float aa) { return clamp01((halfWidth - dist) / aa + 0.5f); };
    const float aa = 1.5f / (float)w;
    for (int y = 0; y < h; ++y) {
        const float v = ((float)y + 0.5f) / h;
        for (int x = 0; x < w; ++x) {
            const float u = ((float)x + 0.5f) / w;
            const float brush = noisePeriodic(u * 90.0f, v * 3.0f, 90, 3, 41);      // fine vertical brushing
            const float blot  = noisePeriodic(u * 6.0f, v * 8.0f, 6, 8, 43);
            glm::vec3 c = brassColor(0.45f + 0.30f * brush + 0.20f * blot);

            float k = 0.0f;
            // horizontal bands
            const float bands[6] = { 0.06f, 0.10f, 0.80f, 0.84f, 0.955f, 0.975f };
            for (float b : bands) k = std::max(k, line(std::fabs(v - b), 0.0025f, aa * 1.4f));
            // hour lines: 24 around, every second one long
            const float col = u * 24.0f;
            const float dcol = std::fabs(col - std::round(col)) / 24.0f;              // distance in u units
            const int ci = (int)std::lround(col) % 24;
            if (v > 0.12f && v < (ci % 2 == 0 ? 0.80f : 0.70f)) k = std::max(k, line(dcol, 0.0016f, aa));
            // month curves
            for (int m = 0; m < 5; ++m) {
                const float vm = 0.60f - 0.095f * (float)m + 0.040f * std::sin(2.0f * PI * (u + 0.07f * (float)m));
                k = std::max(k, line(std::fabs(v - vm), 0.0022f, aa * 1.4f));
            }
            // ticks along the top band
            if (v > 0.84f && v < 0.86f) k = std::max(k, line(std::fabs(u * 96.0f - std::round(u * 96.0f)) / 96.0f, 0.0012f, aa));

            c = c * (1.0f - 0.85f * k) + ink * (0.85f * k);
            unsigned char* p = &img[((size_t)y * w + x) * 3];
            p[0] = toByte(c.r); p[1] = toByte(c.g); p[2] = toByte(c.b);
        }
    }
    // numbers 1..12 in the top band, one per 30 degrees
    const int s = 4;
    for (int n = 1; n <= 12; ++n) {
        const std::string txt = std::to_string(n);
        const int tw = (int)txt.size() * 3 * s + ((int)txt.size() - 1) * s;
        int x0 = (int)std::lround(((float)n - 0.5f) / 12.0f * w) - tw / 2;
        const int yTop = (int)(0.90f * h) + (5 * s) / 2;
        for (char ch : txt) {
            const char* const* g = GLYPH[ch - '0'];
            for (int r = 0; r < 5; ++r)
                for (int cc = 0; cc < 3; ++cc) {
                    if (g[r][cc] != '1') continue;
                    for (int py = yTop - (r + 1) * s; py < yTop - r * s; ++py)
                        for (int px = x0 + cc * s; px < x0 + cc * s + s; ++px) {
                            if (px < 0 || px >= w || py < 0 || py >= h) continue;
                            unsigned char* p = &img[((size_t)py * w + px) * 3];
                            p[0] = toByte(p[0] / 255.0f * 0.15f + ink.r * 0.85f);
                            p[1] = toByte(p[1] / 255.0f * 0.15f + ink.g * 0.85f);
                            p[2] = toByte(p[2] / 255.0f * 0.15f + ink.b * 0.85f);
                        }
                }
            x0 += 4 * s;
        }
    }
    return img;
}
