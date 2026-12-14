#include "StandCamera.h"
#include <cstddef>
#include <cmath>
#include <glm/gtc/constants.hpp>

namespace {
const int SEGMENTS = 24;
const float GLOW = 4.0f;
unsigned int partStart = 0;
}

StandCamera::~StandCamera()
{
    if (vao) glDeleteVertexArrays(1, &vao);
    if (vbo) glDeleteBuffers(1, &vbo);
    if (ebo) glDeleteBuffers(1, &ebo);
}

void StandCamera::addTriangle(const glm::vec3 &a, const glm::vec3 &b, const glm::vec3 &c, float material)
{
    glm::vec3 n = glm::normalize(glm::cross(b - a, c - a));
    unsigned int base = static_cast<unsigned int>(vertices.size());
    vertices.push_back({a, n, glm::vec2(0.0f), material});
    vertices.push_back({b, n, glm::vec2(0.0f), material});
    vertices.push_back({c, n, glm::vec2(0.0f), material});
    indices.insert(indices.end(), {base, base + 1, base + 2});
}

void StandCamera::addQuad(const glm::vec3 &a, const glm::vec3 &b, const glm::vec3 &c, const glm::vec3 &d, float material)
{
    addTriangle(a, b, c, material);
    addTriangle(a, c, d, material);
}

void StandCamera::addBox(const glm::vec3 &c, const glm::vec3 &u, const glm::vec3 &v, const glm::vec3 &w, float material)
{
    glm::vec3 p[8];
    for (int i = 0; i < 8; ++i)
        p[i] = c + u * ((i & 1) ? 1.0f : -1.0f) + v * ((i & 2) ? 1.0f : -1.0f) + w * ((i & 4) ? 1.0f : -1.0f);
    addQuad(p[4], p[5], p[7], p[6], material);
    addQuad(p[1], p[0], p[2], p[3], material);
    addQuad(p[5], p[1], p[3], p[7], material);
    addQuad(p[0], p[4], p[6], p[2], material);
    addQuad(p[6], p[7], p[3], p[2], material);
    addQuad(p[0], p[1], p[5], p[4], material);
}

void StandCamera::addFrustum(const glm::vec3 &c0, const glm::vec3 &c1, const glm::vec3 &u, const glm::vec3 &v, float h0, float h1, float material)
{
    glm::vec3 a[4] = {c0 + (-u - v) * h0, c0 + (u - v) * h0, c0 + (u + v) * h0, c0 + (-u + v) * h0};
    glm::vec3 b[4] = {c1 + (-u - v) * h1, c1 + (u - v) * h1, c1 + (u + v) * h1, c1 + (-u + v) * h1};
    for (int i = 0; i < 4; ++i) {
        int j = (i + 1) % 4;
        addQuad(a[i], a[j], b[j], b[i], material);
    }
}

void StandCamera::addCylinder(const glm::vec3 &base, const glm::vec3 &axis, float radius, float length, float material)
{
    glm::vec3 w = glm::normalize(axis);
    glm::vec3 u = glm::normalize(glm::cross(std::fabs(w.y) < 0.9f ? glm::vec3(0, 1, 0) : glm::vec3(1, 0, 0), w));
    glm::vec3 v = glm::cross(w, u);
    for (int i = 0; i < SEGMENTS; ++i) {
        float a0 = glm::two_pi<float>() * i / SEGMENTS;
        float a1 = glm::two_pi<float>() * (i + 1) / SEGMENTS;
        glm::vec3 r0 = (u * cosf(a0) + v * sinf(a0)) * radius;
        glm::vec3 r1 = (u * cosf(a1) + v * sinf(a1)) * radius;
        unsigned int baseIndex = static_cast<unsigned int>(vertices.size());
        vertices.push_back({base + r0, glm::normalize(r0), glm::vec2(0.0f), material});
        vertices.push_back({base + r1, glm::normalize(r1), glm::vec2(0.0f), material});
        vertices.push_back({base + r1 + w * length, glm::normalize(r1), glm::vec2(0.0f), material});
        vertices.push_back({base + r0 + w * length, glm::normalize(r0), glm::vec2(0.0f), material});
        indices.insert(indices.end(), {baseIndex, baseIndex + 1, baseIndex + 2, baseIndex, baseIndex + 2, baseIndex + 3});
    }
}

void StandCamera::addDisk(const glm::vec3 &center, const glm::vec3 &axis, float radius, float material)
{
    glm::vec3 w = glm::normalize(axis);
    glm::vec3 u = glm::normalize(glm::cross(std::fabs(w.y) < 0.9f ? glm::vec3(0, 1, 0) : glm::vec3(1, 0, 0), w));
    glm::vec3 v = glm::cross(w, u);
    for (int i = 0; i < SEGMENTS; ++i) {
        float a0 = glm::two_pi<float>() * i / SEGMENTS;
        float a1 = glm::two_pi<float>() * (i + 1) / SEGMENTS;
        addTriangle(center, center + (u * cosf(a0) + v * sinf(a0)) * radius, center + (u * cosf(a1) + v * sinf(a1)) * radius, material);
    }
}

void StandCamera::addBeam(const glm::vec3 &a, const glm::vec3 &b, float half, float material)
{
    glm::vec3 w = (b - a) * 0.5f;
    glm::vec3 dir = glm::normalize(w);
    glm::vec3 u = glm::normalize(glm::cross(std::fabs(dir.y) < 0.9f ? glm::vec3(0, 1, 0) : glm::vec3(1, 0, 0), dir)) * half;
    glm::vec3 v = glm::normalize(glm::cross(dir, u)) * half;
    addBox((a + b) * 0.5f, u, v, w, material);
}

void StandCamera::beginPart()
{
    partStart = static_cast<unsigned int>(indices.size());
}

void StandCamera::endPart(const glm::vec3 &color, float specular, bool metal)
{
    parts.push_back({partStart, static_cast<unsigned int>(indices.size()) - partStart, color, specular, metal});
}

void StandCamera::init(const glm::vec3 &lensPos, const glm::vec3 &direction, float floorY)
{
    glm::vec3 f = glm::normalize(direction);
    glm::vec3 r = glm::normalize(glm::cross(f, glm::vec3(0.0f, 1.0f, 0.0f)));
    glm::vec3 up = glm::cross(r, f);

    glm::vec3 lensFront = lensPos;
    glm::vec3 lensBase = lensFront - f * 0.45f;
    glm::vec3 board = lensBase - f * 0.05f;
    glm::vec3 bodyFront = board - f * 0.55f;
    glm::vec3 bodyCenter = bodyFront - f * 0.45f;

    beginPart();
    addBox(bodyCenter, r * 0.6f, up * 0.6f, f * 0.45f, 0.0f);
    addBox(board, r * 0.42f, up * 0.42f, f * 0.05f, 0.0f);
    endPart(bodyColor, 0.25f, false);

    beginPart();
    addFrustum(bodyFront, board - f * 0.05f, r, up, 0.5f, 0.34f, 0.0f);
    endPart(bellowsColor, 0.1f, false);

    beginPart();
    addCylinder(lensBase, f, 0.22f, 0.45f, 0.0f);
    addCylinder(lensFront - f * 0.12f, f, 0.25f, 0.06f, 0.0f);
    endPart(brassColor, 0.8f, true);

    glowFirst = static_cast<unsigned int>(indices.size());
    addDisk(lensFront + f * 0.001f, f, 0.19f, GLOW);
    glowCount = static_cast<unsigned int>(indices.size()) - glowFirst;

    glm::vec3 head = bodyCenter - up * 0.6f;
    glm::vec3 column = glm::vec3(head.x, head.y - 0.35f, head.z);
    beginPart();
    addBeam(head, column, 0.12f, 0.0f);
    const float spread = 0.85f;
    for (int i = 0; i < 3; ++i) {
        float a = glm::two_pi<float>() * i / 3.0f + 0.5f;
        glm::vec3 foot(column.x + spread * cosf(a), floorY, column.z + spread * sinf(a));
        addBeam(column, foot, 0.07f, 0.0f);
    }
    endPart(legColor, 0.2f, false);
    footMin = glm::vec2(column.x - spread, column.z - spread);
    footMax = glm::vec2(column.x + spread, column.z + spread);

    glGenVertexArrays(1, &vao);
    glGenBuffers(1, &vbo);
    glGenBuffers(1, &ebo);
    glBindVertexArray(vao);
    glBindBuffer(GL_ARRAY_BUFFER, vbo);
    glBufferData(GL_ARRAY_BUFFER, vertices.size() * sizeof(Vertex), vertices.data(), GL_STATIC_DRAW);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, ebo);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, indices.size() * sizeof(unsigned int), indices.data(), GL_STATIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void *)offsetof(Vertex, position));
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void *)offsetof(Vertex, normal));
    glEnableVertexAttribArray(2);
    glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void *)offsetof(Vertex, uv));
    glEnableVertexAttribArray(3);
    glVertexAttribPointer(3, 1, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void *)offsetof(Vertex, material));
    glBindVertexArray(0);
}

void StandCamera::draw(ShaderProgram *body, ShaderProgram *glow)
{
    glBindVertexArray(vao);
    glUseProgram(body->program);
    body->setModelMat(glm::mat4(1.0f));
    for (const Part &part : parts) {
        body->setSegColor(part.color);
        body->setMaterial(part.specular, 32.0f, part.metal);
        glDrawElements(GL_TRIANGLES, part.count, GL_UNSIGNED_INT, (void *)(part.first * sizeof(unsigned int)));
    }
    glUseProgram(glow->program);
    glow->setModelMat(glm::mat4(1.0f));
    glUniform3f(glGetUniformLocation(glow->program, "lampColor"), 1.0f, 0.9f, 0.75f);
    glDrawElements(GL_TRIANGLES, glowCount, GL_UNSIGNED_INT, (void *)(glowFirst * sizeof(unsigned int)));
    glBindVertexArray(0);
}
