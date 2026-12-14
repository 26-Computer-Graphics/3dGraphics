#include "Primitives.h"
#include <glm/gtc/constants.hpp>
#include <cmath>

namespace
{
    // 정점 하나(위치, 법선, UV)를 메시에 추가하고 그 정점의 번호를 반환한다.
    unsigned int addVertex(TriMesh &m, const glm::vec3 &p, const glm::vec3 &n, const glm::vec2 &uv)
    {
        m.vertices.push_back(glm::vec4(p, 1.0f));
        m.vertNormals.push_back(n);
        m.texCoords.push_back(uv);
        return (unsigned int)m.vertices.size() - 1;
    }

    // 반시계 방향 사각형 a-b-c-d를 삼각형 2개로 나눠 추가한다. 모서리마다 법선과 UV를 따로 받는다.
    void addQuad(TriMesh &m,
                 const glm::vec3 &a, const glm::vec3 &b, const glm::vec3 &c, const glm::vec3 &d,
                 const glm::vec3 &na, const glm::vec3 &nb, const glm::vec3 &nc, const glm::vec3 &nd,
                 const glm::vec2 &ta, const glm::vec2 &tb, const glm::vec2 &tc, const glm::vec2 &td)
    {
        unsigned int i0 = addVertex(m, a, na, ta);
        unsigned int i1 = addVertex(m, b, nb, tb);
        unsigned int i2 = addVertex(m, c, nc, tc);
        unsigned int i3 = addVertex(m, d, nd, td);
        m.indices.insert(m.indices.end(), { i0, i1, i2, i0, i2, i3 });
    }

    // 네 모서리가 같은 법선을 쓰는 평평한 사각형을 추가한다. UV는 단위 정사각형.
    void addFlatQuad(TriMesh &m, const glm::vec3 &a, const glm::vec3 &b,
                     const glm::vec3 &c, const glm::vec3 &d, const glm::vec3 &n)
    {
        addQuad(m, a, b, c, d, n, n, n, n,
                glm::vec2(0, 0), glm::vec2(1, 0), glm::vec2(1, 1), glm::vec2(0, 1));
    }

    // 메시를 다 채운 뒤 정점 수와 삼각형 수를 갱신한다.
    void finish(TriMesh &m)
    {
        m.NumVertices = (int)m.vertices.size();
        m.NumTris = (int)m.indices.size() / 3;
    }
}

// 원점 중심의 상자(w × h × d)를 만든다. 면마다 정점을 따로 두어 각진 법선을 갖게 한다.
void Primitives::makeBox(TriMesh &m, float w, float h, float d)
{
    float x = w * 0.5f, y = h * 0.5f, z = d * 0.5f;

    glm::vec3 p000(-x, -y, -z), p100(x, -y, -z), p110(x, y, -z), p010(-x, y, -z);
    glm::vec3 p001(-x, -y,  z), p101(x, -y,  z), p111(x, y,  z), p011(-x, y,  z);

    addFlatQuad(m, p001, p101, p111, p011, glm::vec3( 0,  0,  1));
    addFlatQuad(m, p100, p000, p010, p110, glm::vec3( 0,  0, -1));
    addFlatQuad(m, p101, p100, p110, p111, glm::vec3( 1,  0,  0));
    addFlatQuad(m, p000, p001, p011, p010, glm::vec3(-1,  0,  0));
    addFlatQuad(m, p011, p111, p110, p010, glm::vec3( 0,  1,  0));
    addFlatQuad(m, p000, p100, p101, p001, glm::vec3( 0, -1,  0));
    finish(m);
}

// y = 0 바닥에 서서 높이 hgt까지 올라가는 원기둥을 만든다. 옆면은 매끄러운 법선, 위·아래 뚜껑 포함.
void Primitives::makeCylinder(TriMesh &m, float r, float hgt, int seg)
{
    const float TWO_PI = 2.0f * glm::pi<float>();

    for (int i = 0; i < seg; i++) {
        float a0 = TWO_PI * i / seg, a1 = TWO_PI * (i + 1) / seg;
        glm::vec3 d0(cosf(a0), 0, sinf(a0)), d1(cosf(a1), 0, sinf(a1));
        float u0 = (float)i / seg, u1 = (float)(i + 1) / seg;

        addQuad(m, d0 * r, d1 * r, d1 * r + glm::vec3(0, hgt, 0), d0 * r + glm::vec3(0, hgt, 0),
                d0, d1, d1, d0,
                glm::vec2(u0, 0), glm::vec2(u1, 0), glm::vec2(u1, 1), glm::vec2(u0, 1));

        glm::vec3 up(0, 1, 0);
        unsigned int c  = addVertex(m, glm::vec3(0, hgt, 0), up, glm::vec2(0.5f, 0.5f));
        unsigned int t1 = addVertex(m, d1 * r + glm::vec3(0, hgt, 0), up,
                                    glm::vec2(0.5f + 0.5f * d1.x, 0.5f + 0.5f * d1.z));
        unsigned int t0 = addVertex(m, d0 * r + glm::vec3(0, hgt, 0), up,
                                    glm::vec2(0.5f + 0.5f * d0.x, 0.5f + 0.5f * d0.z));
        m.indices.insert(m.indices.end(), { c, t1, t0 });

        glm::vec3 dn(0, -1, 0);
        unsigned int cb = addVertex(m, glm::vec3(0, 0, 0), dn, glm::vec2(0.5f, 0.5f));
        unsigned int b0 = addVertex(m, d0 * r, dn, glm::vec2(0.5f + 0.5f * d0.x, 0.5f + 0.5f * d0.z));
        unsigned int b1 = addVertex(m, d1 * r, dn, glm::vec2(0.5f + 0.5f * d1.x, 0.5f + 0.5f * d1.z));
        m.indices.insert(m.indices.end(), { cb, b0, b1 });
    }
    finish(m);
}

// 밑면은 y = 0에 평평하고 윗면만 slopeDeg만큼 기운 원기둥을 만든다. +x 쪽 높이가 lowHeight로 가장 낮고, -x 쪽으로 갈수록 높아진다.
void Primitives::makeWedgeCylinder(TriMesh &m, float r, float lowH, float slopeDeg, int seg)
{
    const float TWO_PI = 2.0f * glm::pi<float>();
    float t = tanf(glm::radians(slopeDeg));
    auto topY = [&](float x) { return lowH + (r - x) * t; };
    glm::vec3 up = glm::normalize(glm::vec3(t, 1.0f, 0.0f)), dn(0, -1, 0);
    float cy = topY(0.0f);

    for (int i = 0; i < seg; i++) {
        float a0 = TWO_PI * i / seg, a1 = TWO_PI * (i + 1) / seg;
        glm::vec3 d0(cosf(a0), 0, sinf(a0)), d1(cosf(a1), 0, sinf(a1));
        glm::vec3 b0 = d0 * r, b1 = d1 * r;
        glm::vec3 t0 = b0 + glm::vec3(0, topY(b0.x), 0), t1 = b1 + glm::vec3(0, topY(b1.x), 0);
        float u0 = (float)i / seg, u1 = (float)(i + 1) / seg;

        addQuad(m, b0, b1, t1, t0, d0, d1, d1, d0,
                glm::vec2(u0, 0), glm::vec2(u1, 0), glm::vec2(u1, 1), glm::vec2(u0, 1));

        unsigned int c  = addVertex(m, glm::vec3(0, cy, 0), up, glm::vec2(0.5f, 0.5f));
        unsigned int k1 = addVertex(m, t1, up, glm::vec2(0.5f + 0.5f * d1.x, 0.5f + 0.5f * d1.z));
        unsigned int k0 = addVertex(m, t0, up, glm::vec2(0.5f + 0.5f * d0.x, 0.5f + 0.5f * d0.z));
        m.indices.insert(m.indices.end(), { c, k1, k0 });

        unsigned int cb = addVertex(m, glm::vec3(0, 0, 0), dn, glm::vec2(0.5f, 0.5f));
        unsigned int e0 = addVertex(m, b0, dn, glm::vec2(0.5f + 0.5f * d0.x, 0.5f + 0.5f * d0.z));
        unsigned int e1 = addVertex(m, b1, dn, glm::vec2(0.5f + 0.5f * d1.x, 0.5f + 0.5f * d1.z));
        m.indices.insert(m.indices.end(), { cb, e0, e1 });
    }
    finish(m);
}

// xy 평면에 놓인 두께 depth의 고리(또는 일부 호)를 만든다. 각도는 +x에서 +y 방향 도(degree) 단위.
void Primitives::makeRingArc(TriMesh &m, float rIn, float rOut, float depth,
                             float startDeg, float endDeg, int seg)
{
    float a0 = glm::radians(startDeg), a1 = glm::radians(endDeg);
    float z = depth * 0.5f;
    glm::vec3 front(0, 0, 1), back(0, 0, -1);

    for (int i = 0; i < seg; i++) {
        float t0 = a0 + (a1 - a0) * i / seg, t1 = a0 + (a1 - a0) * (i + 1) / seg;
        glm::vec3 d0(cosf(t0), sinf(t0), 0), d1(cosf(t1), sinf(t1), 0);
        float u0 = (float)i / seg, u1 = (float)(i + 1) / seg;

        addQuad(m, d0 * rIn + front * z, d0 * rOut + front * z, d1 * rOut + front * z, d1 * rIn + front * z,
                front, front, front, front,
                glm::vec2(u0, 0), glm::vec2(u0, 1), glm::vec2(u1, 1), glm::vec2(u1, 0));
        addQuad(m, d1 * rIn + back * z, d1 * rOut + back * z, d0 * rOut + back * z, d0 * rIn + back * z,
                back, back, back, back,
                glm::vec2(u1, 0), glm::vec2(u1, 1), glm::vec2(u0, 1), glm::vec2(u0, 0));

        addQuad(m, d0 * rOut + back * z, d1 * rOut + back * z, d1 * rOut + front * z, d0 * rOut + front * z,
                d0, d1, d1, d0,
                glm::vec2(u0, 0), glm::vec2(u1, 0), glm::vec2(u1, 1), glm::vec2(u0, 1));
        addQuad(m, d1 * rIn + back * z, d0 * rIn + back * z, d0 * rIn + front * z, d1 * rIn + front * z,
                -d1, -d0, -d0, -d1,
                glm::vec2(u1, 0), glm::vec2(u0, 0), glm::vec2(u0, 1), glm::vec2(u1, 1));
    }

    if (fabsf(endDeg - startDeg) < 359.9f) {
        glm::vec3 ds(cosf(a0), sinf(a0), 0), de(cosf(a1), sinf(a1), 0);
        glm::vec3 ns(sinf(a0), -cosf(a0), 0);
        glm::vec3 ne(-sinf(a1), cosf(a1), 0);
        addFlatQuad(m, ds * rIn + back * z, ds * rOut + back * z, ds * rOut + front * z, ds * rIn + front * z, ns);
        addFlatQuad(m, de * rOut + back * z, de * rIn + back * z, de * rIn + front * z, de * rOut + front * z, ne);
    }
    finish(m);
}

// 원점 중심, 반지름 r인 구를 경도(sectors) × 위도(stacks) 칸으로 나눠 만든다.
void Primitives::makeSphere(TriMesh &m, float r, int sectors, int stacks)
{
    const float PI = glm::pi<float>();
    for (int i = 0; i < stacks; i++) {
        float p0 = PI * 0.5f - PI * i / stacks, p1 = PI * 0.5f - PI * (i + 1) / stacks;
        for (int j = 0; j < sectors; j++) {
            float s0 = 2.0f * PI * j / sectors, s1 = 2.0f * PI * (j + 1) / sectors;
            auto dir = [](float p, float s) { return glm::vec3(cosf(p) * cosf(s), sinf(p), cosf(p) * sinf(s)); };
            glm::vec3 a = dir(p1, s0), b = dir(p1, s1), c = dir(p0, s1), d = dir(p0, s0);
            float u0 = (float)j / sectors, u1 = (float)(j + 1) / sectors;
            float v0 = (float)i / stacks, v1 = (float)(i + 1) / stacks;
            addQuad(m, a * r, b * r, c * r, d * r, a, b, c, d,
                    glm::vec2(u0, v1), glm::vec2(u1, v1), glm::vec2(u1, v0), glm::vec2(u0, v0));
        }
    }
    finish(m);
}
