#include "CelestialGlobe.h"
#include <GLFW/glfw3.h>

#include <algorithm>
#include <cmath>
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
// small helpers for procedural textures
// ------------------------------------------------------------
namespace {

struct Rng {
    unsigned s;
    explicit Rng(unsigned seed) : s(seed ? seed : 1u) {}
    unsigned next() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s; }
    float f() { return (float)(next() & 0xFFFFFF) / 16777216.0f; }   // [0,1)
};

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

// alpha-blend a color (0..1) onto pixel (x wraps horizontally)
void blendPx(unsigned char* px, int w, int h, int x, int y, float r, float g, float b, float a) {
    if (y < 0 || y >= h) return;
    x %= w; if (x < 0) x += w;
    unsigned char* p = px + ((size_t)y * w + x) * 3;
    float col[3] = { r, g, b };
    for (int k = 0; k < 3; ++k) {
        float v = p[k] * (1.0f - a) + col[k] * 255.0f * a;
        p[k] = (unsigned char)(v < 0.0f ? 0.0f : (v > 255.0f ? 255.0f : v));
    }
}

void disc(unsigned char* px, int w, int h, float cx, float cy, float rad,
          float r, float g, float b, float a) {
    int y0 = (int)std::floor(cy - rad - 1.0f), y1 = (int)std::ceil(cy + rad + 1.0f);
    int x0 = (int)std::floor(cx - rad - 1.0f), x1 = (int)std::ceil(cx + rad + 1.0f);
    for (int y = y0; y <= y1; ++y) {
        if (y < 0 || y >= h) continue;
        for (int x = x0; x <= x1; ++x) {
            float dx = x + 0.5f - cx, dy = y + 0.5f - cy;
            float cov = clamp01(rad - std::sqrt(dx * dx + dy * dy) + 0.5f);
            if (cov > 0.0f) blendPx(px, w, h, x, y, r, g, b, a * cov);
        }
    }
}

// soft round blob: opacity falls off smoothly toward the edge (no hard outline)
void blob(unsigned char* px, int w, int h, float cx, float cy, float rad,
          float r, float g, float b, float a) {
    int y0 = (int)std::floor(cy - rad), y1 = (int)std::ceil(cy + rad);
    int x0 = (int)std::floor(cx - rad), x1 = (int)std::ceil(cx + rad);
    for (int y = y0; y <= y1; ++y) {
        if (y < 0 || y >= h) continue;
        for (int x = x0; x <= x1; ++x) {
            float dx = x + 0.5f - cx, dy = y + 0.5f - cy;
            float t = 1.0f - std::sqrt(dx * dx + dy * dy) / rad;
            if (t <= 0.0f) continue;
            blendPx(px, w, h, x, y, r, g, b, a * t * t * (3.0f - 2.0f * t));
        }
    }
}

void line(unsigned char* px, int w, int h, float x0, float y0, float x1, float y1,
          float thickness, float r, float g, float b, float a) {
    float dx = x1 - x0, dy = y1 - y0;
    float len = std::sqrt(dx * dx + dy * dy);
    int steps = std::max(1, (int)std::ceil(len / 0.6f));
    for (int i = 0; i <= steps; ++i) {
        float t = (float)i / steps;
        disc(px, w, h, x0 + dx * t, y0 + dy * t, thickness * 0.5f, r, g, b, a);
    }
}

// random point on the sphere in texture coordinates (uniform on the sphere surface)
void randomStarPos(Rng& rng, int w, int h, float& x, float& y) {
    const float PI = glm::pi<float>();
    x = rng.f() * w;
    y = (std::asin(2.0f * rng.f() - 1.0f) / PI + 0.5f) * h;
}

} // namespace

// ---------- create / destroy ----------
CelestialGlobe::~CelestialGlobe() {
    for (Part& p : parts_) destroy(p);
    if (starTex_) glDeleteTextures(1, &starTex_);
    if (woodTex_) glDeleteTextures(1, &woodTex_);
}

void CelestialGlobe::destroy(Part& p) {
    if (p.vao) glDeleteVertexArrays(1, &p.vao);
    if (p.vbo) glDeleteBuffers(1, &p.vbo);
    if (p.ebo) glDeleteBuffers(1, &p.ebo);
    p.vao = p.vbo = p.ebo = 0;
    p.indexCount = 0;
}

void CelestialGlobe::addPart(const std::vector<Vertex>& v, const std::vector<unsigned>& idx,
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

void CelestialGlobe::init() {
    if (initialized_) return;

    const float PI = glm::pi<float>();
    const glm::vec3 BRASS(0.86f, 0.70f, 0.34f);          // pale gold like the painting
    const glm::vec3 WHITE(1.0f);
    const glm::mat4 I(1.0f);
    // the globe axis is tilted 23.5 degrees (like the real object)
    const glm::mat4 tilt = glm::rotate(I, glm::radians(23.5f), glm::vec3(0, 0, 1));

    // textures (generated in code)
    starTex_ = createTexture(generateStarPixels(4096, 2048), 4096, 2048);
    woodTex_ = createTexture(generateWoodPixels(512, 512), 512, 512);

    std::vector<Vertex> v;
    std::vector<unsigned> idx;
    auto clear = [&]() { v.clear(); idx.clear(); };

    // 1) star-map sphere (body)
    makeSphere(0.5f, 96, 96, v, idx);
    sphereIndex_ = parts_.size();
    addPart(v, idx, tilt, WHITE, 0.45f, 64.0f, starTex_);

    // 2) axis rod + pole caps
    clear(); makeCylinder(0.011f, 1.30f, 24, v, idx);
    addPart(v, idx, tilt, BRASS, 1.0f, 96.0f);
    clear(); makeSphere(0.030f, 24, 24, v, idx);
    addPart(v, idx, tilt * glm::translate(I, glm::vec3(0, 0.65f, 0)), BRASS, 1.0f, 96.0f);
    addPart(v, idx, tilt * glm::translate(I, glm::vec3(0, -0.65f, 0)), BRASS, 1.0f, 96.0f);

    // 3) two thin brass hoops that cross like in the painting
    //    meridian hoop: a circle containing the axis (plane XY)
    clear(); makeTorus(0.575f, 0.011f, 192, 12, v, idx);
    addPart(v, idx, tilt * glm::rotate(I, PI * 0.5f, glm::vec3(1, 0, 0)), BRASS, 1.0f, 96.0f);
    //    ecliptic hoop: the equator plane tilted another 23.5 degrees
    clear(); makeTorus(0.553f, 0.009f, 192, 12, v, idx);
    addPart(v, idx, tilt * glm::rotate(I, glm::radians(23.5f), glm::vec3(1, 0, 0)), BRASS, 1.0f, 96.0f);

    // 4) horizon ring: a thin flat brass band around the sphere (level, not tilted)
    {
        std::vector<glm::vec2> ring = {
            { 0.535f, -0.010f }, { 0.640f, -0.010f }, { 0.640f, 0.010f }, { 0.535f, 0.010f }, { 0.535f, -0.010f } };
        clear(); makeLathe(ring, 192, v, idx);
        addPart(v, idx, I, BRASS, 1.0f, 96.0f);
    }

    // 5) four turned brass legs (balusters) standing on the base plate
    {
        std::vector<glm::vec2> baluster = {
            { 0.000f, -0.400f }, { 0.045f, -0.400f }, { 0.045f, -0.370f }, { 0.030f, -0.350f },
            { 0.030f, -0.260f }, { 0.052f, -0.220f }, { 0.036f, -0.180f }, { 0.030f, -0.110f },
            { 0.030f,  0.300f }, { 0.045f,  0.340f }, { 0.045f,  0.400f }, { 0.000f,  0.400f } };
        clear(); makeLathe(baluster, 32, v, idx);
        for (int k = 0; k < 4; ++k) {
            float a = PI * 0.25f + k * PI * 0.5f;
            glm::mat4 m = glm::translate(I, glm::vec3(0.60f * std::cos(a), -0.40f, 0.60f * std::sin(a)));
            addPart(v, idx, m, BRASS, 1.0f, 96.0f);
        }
    }

    // 6) low wooden base plate under the legs
    {
        std::vector<glm::vec2> plate = {
            { 0.00f, -0.86f }, { 0.80f, -0.86f }, { 0.80f, -0.84f }, { 0.76f, -0.82f },
            { 0.76f, -0.81f }, { 0.72f, -0.80f }, { 0.00f, -0.80f } };
        clear(); makeLathe(plate, 128, v, idx);
        addPart(v, idx, I, WHITE, 0.25f, 32.0f, woodTex_);
    }

    initialized_ = true;
}

void CelestialGlobe::setSphereTexture(GLuint tex) {
    if (sphereIndex_ < parts_.size()) parts_[sphereIndex_].texture = tex;
}

void CelestialGlobe::setTransform(const glm::vec3& pos, float scale, float yawDegrees) {
    model_ = glm::translate(glm::mat4(1.0f), pos);
    model_ = glm::rotate(model_, glm::radians(yawDegrees), glm::vec3(0, 1, 0));
    model_ = glm::scale(model_, glm::vec3(scale));
}

// ---------- interaction ----------
void CelestialGlobe::spin(float deltaDegrees) {
    spinDeg_ = std::fmod(spinDeg_ + deltaDegrees, 360.0f);
}

// Advances the spin using real time. It is safe to call several times per frame (for example a shadow pass
// and a normal pass): the second call sees almost no elapsed time and changes nothing visible.
void CelestialGlobe::updateInteraction() const {
    const double now = glfwGetTime();
    float dt = lastTime_ < 0.0 ? 0.0f : (float)(now - lastTime_);
    lastTime_ = now;
    if (dt > 0.1f) dt = 0.1f;                                  // no big jump after a pause

    GLFWwindow* win = inputEnabled_ ? glfwGetCurrentContext() : nullptr;
    if (win) {
        const bool down = glfwGetKey(win, keyToggle_) == GLFW_PRESS;
        if (down && !toggleWasDown_) autoSpin_ = !autoSpin_;   // one toggle per key press
        toggleWasDown_ = down;
        float dir = 0.0f;
        if (glfwGetKey(win, keyLeft_)  == GLFW_PRESS) dir -= 1.0f;
        if (glfwGetKey(win, keyRight_) == GLFW_PRESS) dir += 1.0f;
        if (dir != 0.0f) spinDeg_ = std::fmod(spinDeg_ + dir * 60.0f * dt, 360.0f);
    }
    if (autoSpin_) spinDeg_ = std::fmod(spinDeg_ + spinSpeed_ * dt, 360.0f);
}

// ---------- drawing ----------
void CelestialGlobe::draw(GLuint program) const {
    updateInteraction();                           // keyboard + animation, so main needs no extra calls
    for (const Part& p : parts_) drawPart(p, program);
}

void CelestialGlobe::drawPart(const Part& p, GLuint program) const {
    if (!p.vao) return;                            // do nothing before init()

    glm::mat4 m = model_ * p.local;
    if (&p == &parts_[sphereIndex_])               // only the star-map sphere turns; the frame stays still
        m = m * glm::rotate(glm::mat4(1.0f), glm::radians(spinDeg_), glm::vec3(0, 1, 0));
    glUniformMatrix4fv(glGetUniformLocation(program, U_MODEL), 1, GL_FALSE, glm::value_ptr(m));
    glUniform3fv(glGetUniformLocation(program, U_COLOR), 1, glm::value_ptr(p.color));
    glUniform1f(glGetUniformLocation(program, U_SPECULAR), p.specular);
    glUniform1f(glGetUniformLocation(program, U_SHININESS), p.shininess);
    glUniform1i(glGetUniformLocation(program, U_USE_TEX), p.texture != 0 ? 1 : 0);
    if (p.texture) {
        glUniform1i(glGetUniformLocation(program, U_SAMPLER), 0);
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, p.texture);
    }

    glBindVertexArray(p.vao);
    glDrawElements(GL_TRIANGLES, p.indexCount, GL_UNSIGNED_INT, nullptr);
    glBindVertexArray(0);
}

// ---------- GPU upload ----------
void CelestialGlobe::upload(Part& p, const std::vector<Vertex>& v, const std::vector<unsigned>& idx) {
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

GLuint CelestialGlobe::createTexture(const std::vector<unsigned char>& rgb, int w, int h) {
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
void CelestialGlobe::makeSphere(float radius, int stacks, int sectors,
                                std::vector<Vertex>& verts, std::vector<unsigned>& idx) {
    const float PI = glm::pi<float>();
    unsigned base0 = (unsigned)verts.size();
    for (int i = 0; i <= stacks; ++i) {
        float v = (float)i / stacks;
        float phi = PI * v;                        // top (0) to bottom (pi)
        for (int j = 0; j <= sectors; ++j) {
            float u = (float)j / sectors;
            float theta = 2.0f * PI * u;           // full turn
            glm::vec3 n(std::sin(phi) * std::cos(theta), std::cos(phi), std::sin(phi) * std::sin(theta));
            verts.push_back({ n * radius, n, glm::vec2(u, 1.0f - v) });
        }
    }
    for (int i = 0; i < stacks; ++i)
        for (int j = 0; j < sectors; ++j) {
            unsigned a = base0 + (unsigned)(i * (sectors + 1) + j);
            unsigned b = a + (unsigned)(sectors + 1);
            idx.insert(idx.end(), { a, a + 1, b,  a + 1, b + 1, b });   // outside is the front face (CCW)
        }
}

void CelestialGlobe::makeTorus(float R, float r, int rings, int sides,
                               std::vector<Vertex>& verts, std::vector<unsigned>& idx) {
    const float PI = glm::pi<float>();
    unsigned base0 = (unsigned)verts.size();
    for (int i = 0; i <= rings; ++i) {
        float theta = 2.0f * PI * i / rings;
        glm::vec3 c(R * std::cos(theta), 0.0f, R * std::sin(theta));   // ring center line
        for (int j = 0; j <= sides; ++j) {
            float phi = 2.0f * PI * j / sides;
            glm::vec3 n(std::cos(phi) * std::cos(theta), std::sin(phi), std::cos(phi) * std::sin(theta));
            verts.push_back({ c + n * r, n, glm::vec2((float)i / rings, (float)j / sides) });
        }
    }
    for (int i = 0; i < rings; ++i)
        for (int j = 0; j < sides; ++j) {
            unsigned a = base0 + (unsigned)(i * (sides + 1) + j);
            unsigned b = a + (unsigned)(sides + 1);
            idx.insert(idx.end(), { a, a + 1, b,  a + 1, b + 1, b });   // outside is the front face
        }
}

// cylinder: centered at the origin, height h. side + top/bottom caps
void CelestialGlobe::makeCylinder(float r, float h, int sectors,
                                  std::vector<Vertex>& verts, std::vector<unsigned>& idx) {
    const float PI = glm::pi<float>();
    const float hy = h * 0.5f;

    // side
    const unsigned side0 = (unsigned)verts.size();
    for (int j = 0; j <= sectors; ++j) {
        float u = (float)j / sectors;
        float t = 2.0f * PI * u;
        glm::vec3 n(std::cos(t), 0.0f, std::sin(t));
        verts.push_back({ glm::vec3(r * std::cos(t),  hy, r * std::sin(t)), n, glm::vec2(u, 1.0f) });
        verts.push_back({ glm::vec3(r * std::cos(t), -hy, r * std::sin(t)), n, glm::vec2(u, 0.0f) });
    }
    for (int j = 0; j < sectors; ++j) {
        unsigned a = side0 + (unsigned)(j * 2);    // top, bottom, next top, next bottom
        idx.insert(idx.end(), { a, a + 2, a + 1,  a + 2, a + 3, a + 1 });   // outside is the front face
    }

    // caps (cap 0: top +y, cap 1: bottom -y)
    for (int cap = 0; cap < 2; ++cap) {
        float y = (cap == 0) ? hy : -hy;
        glm::vec3 n(0.0f, (cap == 0) ? 1.0f : -1.0f, 0.0f);
        const unsigned center = (unsigned)verts.size();
        verts.push_back({ glm::vec3(0.0f, y, 0.0f), n, glm::vec2(0.5f, 0.5f) });
        for (int j = 0; j <= sectors; ++j) {
            float t = 2.0f * PI * j / sectors;
            verts.push_back({ glm::vec3(r * std::cos(t), y, r * std::sin(t)), n,
                              glm::vec2(0.5f + 0.5f * std::cos(t), 0.5f + 0.5f * std::sin(t)) });
        }
        for (int j = 0; j < sectors; ++j) {
            unsigned a = center + 1 + (unsigned)j;
            if (cap == 0) idx.insert(idx.end(), { center, a + 1, a });
            else          idx.insert(idx.end(), { center, a, a + 1 });
        }
    }
}

// surface of revolution around the Y axis.
// Normals are averaged between neighbouring profile segments unless the corner is sharp.
void CelestialGlobe::makeLathe(const std::vector<glm::vec2>& prof, int sectors,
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
            float c = std::cos(t), sn = std::sin(t);
            verts.push_back({ glm::vec3(prof[s].x * c, prof[s].y, prof[s].x * sn),
                              glm::vec3(nA.x * c, nA.y, nA.x * sn), glm::vec2(u, cum[s] / total) });
            verts.push_back({ glm::vec3(prof[s + 1].x * c, prof[s + 1].y, prof[s + 1].x * sn),
                              glm::vec3(nB.x * c, nB.y, nB.x * sn), glm::vec2(u, cum[s + 1] / total) });
        }
        for (int j = 0; j < sectors; ++j) {
            unsigned a = base0 + (unsigned)(j * 2);        // A_j, B_j, A_j+1, B_j+1
            idx.insert(idx.end(), { a, a + 1, a + 2,  a + 2, a + 1, a + 3 });
        }
    }
}

// ---------- procedural textures ----------
// Star map: blue sky, golden grid (every 15 deg), ecliptic, constellations and stars.
// Texture row 0 = south pole, last row = north pole (matches the sphere UV).
std::vector<unsigned char> CelestialGlobe::generateStarPixels(int w, int h) {
    std::vector<unsigned char> img((size_t)w * h * 3);
    unsigned char* px = img.data();
    const float PI = glm::pi<float>();
    const float s = (float)w / 4096.0f;                    // scale for sizes in texels

    // background: teal-blue sky with lighter painted-looking patches (like the painting)
    for (int y = 0; y < h; ++y) {
        float v = (float)y / h;
        for (int x = 0; x < w; ++x) {
            float u = (float)x / w;
            float n1 = noisePeriodic(u * 6.0f, v * 3.0f, 6, 3, 1);
            float n2 = noisePeriodic(u * 20.0f, v * 10.0f, 20, 10, 2);
            float n3 = noisePeriodic(u * 64.0f, v * 32.0f, 64, 32, 7);
            float patch = clamp01((n1 * 0.6f + n2 * 0.4f - 0.42f) * 2.6f);   // light patches
            float grain = 0.85f + 0.15f * n3;                                // painted brush grain
            float r = (0.05f + 0.30f * patch) * grain;
            float g = (0.20f + 0.38f * patch) * grain;
            float b = (0.38f + 0.34f * patch) * grain;
            unsigned char* p = px + ((size_t)y * w + x) * 3;
            p[0] = (unsigned char)(clamp01(r) * 255.0f);
            p[1] = (unsigned char)(clamp01(g) * 255.0f);
            p[2] = (unsigned char)(clamp01(b) * 255.0f);
        }
    }

    // golden grid: meridians and parallels every 15 degrees (equator brighter)
    const float GR = 0.88f, GG = 0.72f, GB = 0.36f;
    int tw = std::max(1, (int)std::ceil(2.2f * s));
    for (int k = 0; k < 24; ++k) {
        int cx = (int)((float)k * w / 24.0f);
        for (int y = 0; y < h; ++y)
            for (int dx = -tw; dx <= tw; ++dx)
                blendPx(px, w, h, cx + dx, y, GR, GG, GB, 0.22f * (1.0f - (float)std::abs(dx) / (tw + 1)));
    }
    for (int k = 1; k < 12; ++k) {
        int cy = (int)((float)k * h / 12.0f);
        float a0 = (k == 6) ? 0.45f : 0.22f;
        int th = (k == 6) ? tw + 1 : tw;
        for (int dy = -th; dy <= th; ++dy)
            for (int x = 0; x < w; ++x)
                blendPx(px, w, h, x, cy + dy, GR, GG, GB, a0 * (1.0f - (float)std::abs(dy) / (th + 1)));
    }

    // ecliptic: great circle inclined 23.5 degrees to the equator
    for (int x = 0; x < w; ++x) {
        float yc = h * (0.5f + (23.5f / 180.0f) * std::sin(2.0f * PI * x / w));
        disc(px, w, h, (float)x + 0.5f, yc, 3.2f * s, 0.95f, 0.55f, 0.30f, 0.60f);
    }

    Rng rng(20241102u);

    // constellations: random-walk stick figures
    for (int c = 0; c < 42; ++c) {
        float cx, cy;
        randomStarPos(rng, w, h, cx, cy);
        if (cy < h * 0.12f || cy > h * 0.88f) continue;     // avoid the stretched polar region
        int pts = 5 + (int)(rng.next() % 4);
        std::vector<glm::vec2> p(pts);
        p[0] = glm::vec2(cx, cy);
        float ang = rng.f() * 2.0f * PI;
        for (int i = 1; i < pts; ++i) {
            ang += (rng.f() - 0.5f) * 2.2f;
            float len = (110.0f + rng.f() * 230.0f) * s;
            p[i] = p[i - 1] + glm::vec2(std::cos(ang), std::sin(ang)) * len;
        }
        for (int i = 0; i < pts; ++i)
            blob(px, w, h, p[i].x, p[i].y, (130.0f + rng.f() * 150.0f) * s, 0.70f, 0.85f, 0.95f, 0.20f);
        for (int i = 0; i + 1 < pts; ++i)
            line(px, w, h, p[i].x, p[i].y, p[i + 1].x, p[i + 1].y, 2.4f * s, 0.92f, 0.78f, 0.42f, 0.55f);
        for (int i = 0; i < pts; ++i) {
            float rad = (5.0f + rng.f() * 6.0f) * s;
            disc(px, w, h, p[i].x, p[i].y, rad * 2.4f, 1.0f, 0.95f, 0.75f, 0.14f);   // glow
            disc(px, w, h, p[i].x, p[i].y, rad, 1.0f, 0.97f, 0.85f, 1.0f);          // star
        }
    }

    // scattered stars
    for (int i = 0; i < 3200; ++i) {
        float x, y;
        randomStarPos(rng, w, h, x, y);
        float q = rng.f();
        float rad = (2.2f + q * q * q * 7.0f) * s;
        float bright = 0.55f + 0.45f * rng.f();
        float tint = rng.f();
        float r = bright * (0.85f + 0.15f * tint), g = bright * (0.88f + 0.10f * tint), b = bright;
        if (rad > 5.0f * s) disc(px, w, h, x, y, rad * 2.3f, r, g, b, 0.12f);
        disc(px, w, h, x, y, rad, r, g, b, 1.0f);
    }
    return img;
}

// Dark walnut wood grain (tileable).
std::vector<unsigned char> CelestialGlobe::generateWoodPixels(int w, int h) {
    std::vector<unsigned char> img((size_t)w * h * 3);
    const float PI = glm::pi<float>();
    for (int y = 0; y < h; ++y) {
        float v = (float)y / h;
        for (int x = 0; x < w; ++x) {
            float u = (float)x / w;
            float warp = 1.8f * noisePeriodic(u * 8.0f, v * 4.0f, 8, 4, 5);
            float grain = 0.5f + 0.5f * std::sin(2.0f * PI * (14.0f * u + warp));
            float fine = noisePeriodic(u * 64.0f, v * 8.0f, 64, 8, 9);
            float blot = noisePeriodic(u * 6.0f, v * 6.0f, 6, 6, 3);
            float t = clamp01(0.50f * grain + 0.32f * fine + 0.18f * blot);
            float r = 0.16f + (0.44f - 0.16f) * t;
            float g = 0.08f + (0.25f - 0.08f) * t;
            float b = 0.035f + (0.11f - 0.035f) * t;
            unsigned char* p = &img[((size_t)y * w + x) * 3];
            p[0] = (unsigned char)(clamp01(r) * 255.0f);
            p[1] = (unsigned char)(clamp01(g) * 255.0f);
            p[2] = (unsigned char)(clamp01(b) * 255.0f);
        }
    }
    return img;
}
