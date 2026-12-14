#include "Skull.h"

#include <algorithm>
#include <cmath>
#include <utility>
#include <vector>
#include <glm/gtc/constants.hpp>
#include <glm/gtc/matrix_inverse.hpp>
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

float hash3(int x, int y, int z, int seed) {
    unsigned h = (unsigned)x * 374761393u + (unsigned)y * 668265263u
               + (unsigned)z * 2246822519u + (unsigned)seed * 2147483647u;
    h = (h ^ (h >> 13)) * 1274126177u;
    h ^= h >> 16;
    return (float)(h & 0xFFFFFF) / 16777216.0f;
}

// smooth value noise in 3D, result 0..1
float noise3(const glm::vec3& p, int seed) {
    const glm::vec3 f0 = glm::floor(p);
    glm::vec3 f = p - f0;
    f = f * f * (3.0f - 2.0f * f);
    const int ix = (int)f0.x, iy = (int)f0.y, iz = (int)f0.z;
    float c[2][2][2];
    for (int dz = 0; dz < 2; ++dz)
        for (int dy = 0; dy < 2; ++dy)
            for (int dx = 0; dx < 2; ++dx)
                c[dz][dy][dx] = hash3(ix + dx, iy + dy, iz + dz, seed);
    auto lerp = [](float a, float b, float t) { return a + (b - a) * t; };
    float x00 = lerp(c[0][0][0], c[0][0][1], f.x), x10 = lerp(c[0][1][0], c[0][1][1], f.x);
    float x01 = lerp(c[1][0][0], c[1][0][1], f.x), x11 = lerp(c[1][1][0], c[1][1][1], f.x);
    return lerp(lerp(x00, x10, f.y), lerp(x01, x11, f.y), f.z);
}

inline float clamp01(float x) { return x < 0.0f ? 0.0f : (x > 1.0f ? 1.0f : x); }
inline unsigned char toByte(float x) { return (unsigned char)(clamp01(x) * 255.0f); }

// ---- signed distance primitives (negative inside) ----
float sdEllipsoid(const glm::vec3& p, const glm::vec3& c, const glm::vec3& r) {
    const glm::vec3 q = p - c;
    const float k0 = glm::length(q / r);
    const float k1 = glm::length(q / (r * r));
    if (k1 < 1e-8f) return -std::min(r.x, std::min(r.y, r.z));
    return k0 * (k0 - 1.0f) / k1;
}

float sdCapsule(const glm::vec3& p, const glm::vec3& a, const glm::vec3& b, float r) {
    const glm::vec3 pa = p - a, ba = b - a;
    const float h = clamp01(glm::dot(pa, ba) / glm::dot(ba, ba));
    return glm::length(pa - ba * h) - r;
}

// smooth union / smooth subtraction
float smin(float a, float b, float k) {
    const float h = std::max(k - std::fabs(a - b), 0.0f) / k;
    return std::min(a, b) - h * h * k * 0.25f;
}
float smax(float a, float b, float k) { return -smin(-a, -b, k); }

// ---- the skull: cranium, face, cheekbones, eye sockets, nose opening ----
// Space: x = left/right, y = up, z = toward the face. The mirror plane is x = 0.
float sdSkullUpper(const glm::vec3& p) {
    const glm::vec3 q(std::fabs(p.x), p.y, p.z);

    float d = sdEllipsoid(q, { 0.00f,  0.00f, -0.08f }, { 0.37f, 0.34f, 0.45f });         // cranium
    d = smin(d, sdEllipsoid(q, { 0.00f, -0.17f,  0.21f }, { 0.22f, 0.22f, 0.25f }), 0.06f); // face block
    d = smin(d, sdEllipsoid(q, { 0.13f,  0.02f,  0.30f }, { 0.16f, 0.06f, 0.11f }), 0.04f); // brow ridge
    d = smin(d, sdEllipsoid(q, { 0.25f, -0.15f,  0.20f }, { 0.060f, 0.065f, 0.10f }), 0.05f); // cheekbone
    d = smin(d, sdCapsule(q, { 0.29f, -0.13f, 0.16f }, { 0.355f, -0.11f, -0.10f }, 0.026f), 0.03f); // zygomatic arch
    d = smin(d, sdEllipsoid(q, { 0.00f, -0.31f,  0.29f }, { 0.17f, 0.065f, 0.16f }), 0.05f); // upper jaw ridge
    d = smin(d, sdEllipsoid(q, { 0.27f, -0.28f, -0.17f }, { 0.05f, 0.07f, 0.05f }), 0.03f); // mastoid

    // eye sockets (deep, slightly squarish)
    const float eye = sdEllipsoid(q, { 0.135f, -0.06f, 0.36f }, { 0.105f, 0.092f, 0.21f });   // same numbers in darkSkullUpper
    d = smax(d, -eye, 0.022f);
    // nose opening: a tall pear shape
    float nose = sdEllipsoid(q, { 0.00f, -0.15f, 0.47f }, { 0.040f, 0.085f, 0.15f });
    nose = smin(nose, sdEllipsoid(q, { 0.03f, -0.20f, 0.46f }, { 0.04f, 0.05f, 0.12f }), 0.03f);
    d = smax(d, -nose, 0.02f);
    // temple dent and ear hole
    d = smax(d, -sdEllipsoid(q, { 0.37f, -0.07f, 0.06f }, { 0.07f, 0.10f, 0.11f }), 0.04f);
    d = smax(d, -sdEllipsoid(q, { 0.345f, -0.20f, -0.12f }, { 0.03f, 0.03f, 0.03f }), 0.01f);
    return d;
}

// ---- lower jaw (mandible) ----
float sdSkullJaw(const glm::vec3& p) {
    const glm::vec3 q(std::fabs(p.x), p.y, p.z);

    float d = sdCapsule(q, { 0.27f, -0.43f, -0.06f }, { 0.11f, -0.51f, 0.30f }, 0.042f);   // body
    d = smin(d, sdCapsule(q, { 0.11f, -0.51f, 0.30f }, { 0.00f, -0.535f, 0.345f }, 0.032f), 0.02f);
    d = smin(d, sdEllipsoid(q, { 0.00f, -0.525f, 0.33f }, { 0.10f, 0.05f, 0.06f }), 0.03f);  // chin
    d = smin(d, sdEllipsoid(q, { 0.00f, -0.475f, 0.27f }, { 0.13f, 0.035f, 0.13f }), 0.03f); // tooth ridge
    d = smin(d, sdEllipsoid(q, { 0.285f, -0.27f, -0.04f }, { 0.024f, 0.13f, 0.085f }), 0.04f); // ramus
    d = smin(d, sdCapsule(q, { 0.285f, -0.17f, -0.03f }, { 0.285f, -0.16f, -0.09f }, 0.028f), 0.02f); // condyle
    d = smin(d, sdCapsule(q, { 0.285f, -0.17f, 0.04f }, { 0.27f, -0.25f, 0.12f }, 0.016f), 0.02f);  // coronoid
    return d;
}

// extra darkness (multiplier 0..1) for the cranium + face: deep sockets, nose opening, ear holes, skull seams
float darkSkullUpper(const glm::vec3& p) {
    const glm::vec3 q(std::fabs(p.x), p.y, p.z);
    auto hole = [](float d, float soft) { return clamp01(d / soft); };            // 0 inside the hole, 1 outside
    float m = 1.0f;
    m = std::min(m, 0.15f + 0.85f * hole(sdEllipsoid(q, { 0.135f, -0.06f, 0.36f }, { 0.105f, 0.092f, 0.21f }) - 0.004f, 0.05f));
    m = std::min(m, 0.10f + 0.90f * hole(sdEllipsoid(q, { 0.0f, -0.15f, 0.47f }, { 0.050f, 0.095f, 0.16f }) - 0.004f, 0.04f));
    m = std::min(m, 0.20f + 0.80f * hole(sdEllipsoid(q, { 0.345f, -0.20f, -0.12f }, { 0.03f, 0.03f, 0.03f }) - 0.002f, 0.03f));
    // skull seams: sagittal (along the top), coronal (across the top), lambdoid (at the back)
    auto seam = [](float dist) { return 0.55f + 0.45f * clamp01(std::fabs(dist) / 0.008f); };
    if (p.y > 0.12f && p.z > -0.35f && p.z < 0.25f) m *= seam(p.x);
    if (p.y > 0.02f) m *= seam(p.z - (0.07f - 0.25f * p.x * p.x));
    if (p.y > 0.00f && p.z < -0.15f) m *= seam(p.z + 0.30f + 0.35f * p.x * p.x);
    // slightly darker where the jaw meets the upper face (behind the teeth) is handled by ambient occlusion
    return m;
}

} // namespace

// ---------- create / destroy ----------
Skull::~Skull() {
    for (Part& p : parts_) destroy(p);
    if (boneTex_) glDeleteTextures(1, &boneTex_);
}

void Skull::destroy(Part& p) {
    if (p.vao) glDeleteVertexArrays(1, &p.vao);
    if (p.vbo) glDeleteBuffers(1, &p.vbo);
    if (p.ebo) glDeleteBuffers(1, &p.ebo);
    p.vao = p.vbo = p.ebo = 0;
    p.indexCount = 0;
}

void Skull::addPart(const std::vector<Vertex>& v, const std::vector<unsigned>& idx,
                    const glm::mat4& local, const glm::vec3& color,
                    float specular, float shininess, GLuint texture) {
    Part p;
    if (!anamorphic_) {
        upload(p, v, idx);
        p.local = local;
    } else {
        // Place an upright skull at pos_ facing the eye, then project every vertex from the eye onto the floor.
        // Normals stay those of the upright skull (so the smear is shaded like a skull seen from the eye).
        const glm::vec3 toEye = eye_ - pos_;
        const float yawFace = std::atan2(toEye.x, toEye.z);
        const glm::mat4 Wv = glm::translate(glm::mat4(1.0f), pos_)
                           * glm::rotate(glm::mat4(1.0f), yawFace, glm::vec3(0, 1, 0))
                           * glm::scale(glm::mat4(1.0f), glm::vec3(scale_)) * local;
        const glm::mat3 R = glm::mat3(glm::rotate(glm::mat4(1.0f), yawFace, glm::vec3(0, 1, 0)));
        const float floorY = pos_.y + 0.002f;
        const float dCenter = glm::length(eye_ - (pos_ + glm::vec3(0.0f, 0.45f * scale_, 0.0f)));
        std::vector<Vertex> w = v;
        for (Vertex& x : w) {
            glm::vec3 P = glm::vec3(Wv * glm::vec4(x.pos, 1.0f));
            P.y = std::min(P.y, eye_.y - 0.05f);                                 // stay below the eye
            // s = 1 keeps the point where it is, s = tFloor puts it on the floor (same line of sight from the eye)
            const float tFloor = (eye_.y - floorY) / (eye_.y - P.y);
            const float s = tFloor + volume_ * (1.0f - tFloor);
            glm::vec3 Q = eye_ + (P - eye_) * s;
            if (volume_ < 0.001f) {
                // completely flat: tiny relief so that the near side lies above the far side
                const float depth = glm::clamp(0.5f + (dCenter - glm::length(P - eye_)) / (1.4f * scale_), 0.0f, 1.0f);
                Q.y = floorY + 0.03f * depth;
            }
            x.pos = Q;
            x.normal = glm::normalize(R * x.normal);   // keep the shading of the upright skull seen from the eye
        }
        upload(p, w, idx);
        p.local = glm::mat4(1.0f);
    }
    p.color = color;
    p.specular = specular;
    p.shininess = shininess;
    p.texture = texture;
    parts_.push_back(p);
}

void Skull::init() {
    if (initialized_) return;

    const glm::mat4 I(1.0f);
    const glm::vec3 TOOTH(0.93f, 0.89f, 0.76f);
    const float PI = glm::pi<float>();

    // The lowest point of the jaw is y = -0.58 in model space; lift everything so it becomes y = 0.
    const glm::mat4 root = glm::translate(I, glm::vec3(0.0f, 0.585f, 0.0f));

    boneTex_ = createTexture(generateBonePixels(256, 64), 256, 64);

    std::vector<Vertex> v;
    std::vector<unsigned> idx;
    auto clear = [&]() { v.clear(); idx.clear(); };

    // 1) cranium + face
    clear();
    meshFromSdf(sdSkullUpper, glm::vec3(-0.45f, -0.45f, -0.58f), glm::vec3(0.45f, 0.42f, 0.60f), 0.013f, v, idx, darkSkullUpper);
    addPart(v, idx, root, glm::vec3(1.0f), 0.15f, 16.0f, boneTex_);

    // 2) lower jaw, opened a little around the jaw joint
    const glm::vec3 hinge(0.0f, -0.17f, -0.06f);
    const glm::mat4 jaw = root * glm::translate(I, hinge)
                               * glm::rotate(I, glm::radians(7.0f), glm::vec3(1, 0, 0))
                               * glm::translate(I, -hinge);
    clear();
    meshFromSdf(sdSkullJaw, glm::vec3(-0.40f, -0.64f, -0.16f), glm::vec3(0.40f, -0.10f, 0.45f), 0.012f, v, idx);
    addPart(v, idx, jaw, glm::vec3(1.0f), 0.15f, 16.0f, boneTex_);

    // 3) teeth: one flattened ellipsoid per tooth along a horseshoe curve
    //    upper row hangs from the upper jaw, lower row stands on the mandible
    for (int row = 0; row < 2; ++row) {
        clear();
        const float zc = (row == 0) ? 0.285f : 0.265f;          // center of the arch
        const float ax = (row == 0) ? 0.135f : 0.118f;          // half width of the arch
        const float bz = (row == 0) ? 0.150f : 0.135f;          // half depth of the arch
        const float yc = (row == 0) ? -0.375f : -0.435f;        // vertical center of a tooth
        const float hh = (row == 0) ? 0.034f : 0.030f;          // half height
        const int N = 14;
        for (int i = 0; i < N; ++i) {
            const float t = -1.28f + 2.56f * ((float)i + 0.5f) / (float)N;
            const float s = std::sin(t), c = std::cos(t);
            const glm::vec3 pos(ax * s, yc, zc + bz * c);
            const glm::vec3 nrm = glm::normalize(glm::vec3(s / ax, 0.0f, c / bz));
            const float yaw = std::atan2(nrm.x, nrm.z);
            const float back = std::fabs(s);                    // 0 at the front, 1 at the sides
            const float width = 0.0120f + 0.0070f * back;         // half width along the arch
            const float thick = 0.014f + 0.006f * back;         // half thickness
            const float tall = hh * (1.0f - 0.18f * back);
            appendSphere(glm::translate(I, pos) * glm::rotate(I, yaw, glm::vec3(0, 1, 0))
                         * glm::scale(I, glm::vec3(width, tall, thick)), 8, 12, v, idx);
        }
        addPart(v, idx, row == 0 ? root : jaw, TOOTH, 0.35f, 40.0f);
    }
    (void)PI;

    initialized_ = true;
    updateModel();
}

void Skull::updateModel() {
    if (anamorphic_) { model_ = glm::mat4(1.0f); return; }       // vertices are already in world space
    model_ = glm::translate(glm::mat4(1.0f), pos_);
    model_ = glm::rotate(model_, glm::radians(yaw_), glm::vec3(0, 1, 0));
    model_ = glm::scale(model_, stretch_ * scale_);
}

void Skull::setTransform(const glm::vec3& pos, float scale, float yawDegrees) {
    pos_ = pos; scale_ = scale; yaw_ = yawDegrees;
    updateModel();
}

void Skull::setAnamorphicView(const glm::vec3& eye, float volume) {
    anamorphic_ = true;
    eye_ = eye;
    volume_ = glm::clamp(volume, 0.0f, 1.0f);
    updateModel();
}

void Skull::setStretch(const glm::vec3& stretch) {
    stretch_ = stretch;
    updateModel();
}

// ---------- drawing ----------
void Skull::draw(GLuint program) const {
    for (const Part& p : parts_) drawPart(p, program);
}

void Skull::drawPart(const Part& p, GLuint program) const {
    if (!p.vao) return;                            // do nothing before init()

    const glm::mat4 m = model_ * p.local;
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
void Skull::upload(Part& p, const std::vector<Vertex>& v, const std::vector<unsigned>& idx) {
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

GLuint Skull::createTexture(const std::vector<unsigned char>& rgb, int w, int h) {
    GLuint tex = 0;
    glGenTextures(1, &tex);
    glBindTexture(GL_TEXTURE_2D, tex);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB8, w, h, 0, GL_RGB, GL_UNSIGNED_BYTE, rgb.data());
    glGenerateMipmap(GL_TEXTURE_2D);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);   // gradient: never wrap around
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glBindTexture(GL_TEXTURE_2D, 0);
    return tex;
}

// ---------- mesh generation ----------
// Naive surface nets: sample the function on a grid, put one vertex in every cell that the surface crosses,
// and connect the vertices of the four cells around every grid edge that crosses the surface.
void Skull::meshFromSdf(const std::function<float(const glm::vec3&)>& f,
                        const glm::vec3& lo, const glm::vec3& hi, float step,
                        std::vector<Vertex>& v, std::vector<unsigned>& idx,
                        const std::function<float(const glm::vec3&)>& extraDark) {
    const int nx = (int)std::ceil((hi.x - lo.x) / step) + 1;
    const int ny = (int)std::ceil((hi.y - lo.y) / step) + 1;
    const int nz = (int)std::ceil((hi.z - lo.z) / step) + 1;

    std::vector<float> s((size_t)nx * ny * nz);
    auto S = [&](int x, int y, int z) -> float& { return s[((size_t)z * ny + y) * nx + x]; };
    for (int z = 0; z < nz; ++z)
        for (int y = 0; y < ny; ++y)
            for (int x = 0; x < nx; ++x)
                S(x, y, z) = f(lo + glm::vec3((float)x, (float)y, (float)z) * step);

    const int cx = nx - 1, cy = ny - 1, cz = nz - 1;
    std::vector<int> cell((size_t)cx * cy * cz, -1);
    auto C = [&](int x, int y, int z) -> int& { return cell[((size_t)z * cy + y) * cx + x]; };

    static const int off[8][3] = { {0,0,0},{1,0,0},{0,1,0},{1,1,0},{0,0,1},{1,0,1},{0,1,1},{1,1,1} };
    static const int edge[12][2] = { {0,1},{2,3},{4,5},{6,7},{0,2},{1,3},{4,6},{5,7},{0,4},{1,5},{2,6},{3,7} };

    const unsigned firstVertex = (unsigned)v.size();
    for (int z = 0; z < cz; ++z)
        for (int y = 0; y < cy; ++y)
            for (int x = 0; x < cx; ++x) {
                float c[8];
                int inside = 0;
                for (int k = 0; k < 8; ++k) {
                    c[k] = S(x + off[k][0], y + off[k][1], z + off[k][2]);
                    if (c[k] < 0.0f) ++inside;
                }
                if (inside == 0 || inside == 8) continue;

                glm::vec3 sum(0.0f);
                int cnt = 0;
                for (int e = 0; e < 12; ++e) {
                    const int a = edge[e][0], b = edge[e][1];
                    if ((c[a] < 0.0f) == (c[b] < 0.0f)) continue;
                    const float t = c[a] / (c[a] - c[b]);
                    const glm::vec3 pa((float)off[a][0], (float)off[a][1], (float)off[a][2]);
                    const glm::vec3 pb((float)off[b][0], (float)off[b][1], (float)off[b][2]);
                    sum += pa + (pb - pa) * t;
                    ++cnt;
                }
                const glm::vec3 pos = lo + (glm::vec3((float)x, (float)y, (float)z) + sum / (float)cnt) * step;

                // normal from the gradient of the function
                const float e = step * 0.5f;
                glm::vec3 g(f(pos + glm::vec3(e, 0, 0)) - f(pos - glm::vec3(e, 0, 0)),
                            f(pos + glm::vec3(0, e, 0)) - f(pos - glm::vec3(0, e, 0)),
                            f(pos + glm::vec3(0, 0, e)) - f(pos - glm::vec3(0, 0, e)));
                const float gl = glm::length(g);
                g = gl > 1e-8f ? g / gl : glm::vec3(0, 1, 0);

                C(x, y, z) = (int)v.size();
                v.push_back({ pos, g, glm::vec2(1.0f, 0.5f) });
            }

    // quads around every sign-changing grid edge
    for (int z = 0; z < nz; ++z)
        for (int y = 0; y < ny; ++y)
            for (int x = 0; x < nx; ++x) {
                const int p[3] = { x, y, z };
                const int n[3] = { nx, ny, nz };
                for (int a = 0; a < 3; ++a) {
                    if (p[a] + 1 >= n[a]) continue;                  // edge leaves the grid
                    const int b = (a + 1) % 3, c = (a + 2) % 3;
                    if (p[b] < 1 || p[c] < 1 || p[b] >= n[b] - 1 || p[c] >= n[c] - 1) continue;
                    int q1[3] = { x, y, z };
                    q1[a] += 1;
                    if ((S(x, y, z) < 0.0f) == (S(q1[0], q1[1], q1[2]) < 0.0f)) continue;

                    int cc[4][3];
                    for (int k = 0; k < 4; ++k) { cc[k][0] = x; cc[k][1] = y; cc[k][2] = z; }
                    cc[1][b] -= 1;
                    cc[2][b] -= 1; cc[2][c] -= 1;
                    cc[3][c] -= 1;
                    int id[4];
                    bool ok = true;
                    for (int k = 0; k < 4; ++k) {
                        id[k] = C(cc[k][0], cc[k][1], cc[k][2]);
                        if (id[k] < 0) ok = false;
                    }
                    if (ok) addQuad(v, idx, (unsigned)id[0], (unsigned)id[1], (unsigned)id[2], (unsigned)id[3]);
                }
            }

    // UV: x = brightness from ambient occlusion (dark in cavities), y = slow stain variation
    for (size_t i = firstVertex; i < v.size(); ++i) {
        const glm::vec3 pos = v[i].pos, nrm = v[i].normal;
        float occ = 0.0f, w = 1.0f;
        for (int k = 0; k < 4; ++k) {
            const float d = 0.02f + 0.05f * (float)k;
            occ += w * std::max(0.0f, d - f(pos + nrm * d));
            w *= 0.8f;
        }
        float ao = clamp01(1.0f - 3.2f * occ);
        if (extraDark) ao *= extraDark(pos);
        const float stain = clamp01(0.15f + 0.85f * (0.6f * noise3(pos * 9.0f, 5) + 0.4f * noise3(pos * 31.0f, 9)));
        v[i].uv = glm::vec2(ao, stain);
    }
}

// UV sphere (radius 1) transformed by m, appended to v / idx
void Skull::appendSphere(const glm::mat4& m, int stacks, int sectors,
                         std::vector<Vertex>& v, std::vector<unsigned>& idx) {
    const float PI = glm::pi<float>();
    const glm::mat3 nm = glm::inverseTranspose(glm::mat3(m));
    const unsigned base = (unsigned)v.size();
    for (int i = 0; i <= stacks; ++i) {
        const float phi = PI * (float)i / stacks;
        for (int j = 0; j <= sectors; ++j) {
            const float th = 2.0f * PI * (float)j / sectors;
            const glm::vec3 p(std::sin(phi) * std::cos(th), std::cos(phi), std::sin(phi) * std::sin(th));
            v.push_back({ glm::vec3(m * glm::vec4(p, 1.0f)), glm::normalize(nm * p), glm::vec2(0.0f) });
        }
    }
    for (int i = 0; i < stacks; ++i)
        for (int j = 0; j < sectors; ++j) {
            const unsigned a = base + (unsigned)(i * (sectors + 1) + j);
            const unsigned b = a + (unsigned)(sectors + 1);
            addTri(v, idx, a, b, a + 1);
            addTri(v, idx, a + 1, b, b + 1);
        }
}

// ---------- procedural texture ----------
// Gradient for the bone: x = brightness (0 dark brown ... 1 ivory), y = stain (0 clean ... 1 yellow-brown).
std::vector<unsigned char> Skull::generateBonePixels(int w, int h) {
    std::vector<unsigned char> img((size_t)w * h * 3);
    const glm::vec3 dark(0.07f, 0.045f, 0.025f), mid(0.46f, 0.36f, 0.22f), light(0.93f, 0.88f, 0.74f);
    for (int y = 0; y < h; ++y) {
        const float s = (float)y / (h - 1);
        for (int x = 0; x < w; ++x) {
            const float t = (float)x / (w - 1);
            glm::vec3 c = t < 0.55f ? glm::mix(dark, mid, t / 0.55f) : glm::mix(mid, light, (t - 0.55f) / 0.45f);
            c = glm::mix(c, c * glm::vec3(0.92f, 0.78f, 0.56f), s * 0.75f);       // yellow-brown stain
            unsigned char* p = &img[((size_t)y * w + x) * 3];
            p[0] = toByte(c.r); p[1] = toByte(c.g); p[2] = toByte(c.b);
        }
    }
    return img;
}
