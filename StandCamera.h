#pragma once

#include <vector>
#include "ShaderProgram.h"

class StandCamera
{
public:
    glm::vec3 bodyColor = glm::vec3(0.26f, 0.15f, 0.07f);
    glm::vec3 bellowsColor = glm::vec3(0.07f, 0.06f, 0.055f);
    glm::vec3 brassColor = glm::vec3(0.70f, 0.52f, 0.20f);
    glm::vec3 legColor = glm::vec3(0.36f, 0.23f, 0.11f);

    StandCamera() {}
    ~StandCamera();

    void init(const glm::vec3 &lensPos, const glm::vec3 &direction, float floorY);
    void draw(ShaderProgram *body, ShaderProgram *glow);
    glm::vec2 footprintMin() const { return footMin; }
    glm::vec2 footprintMax() const { return footMax; }

private:
    struct Vertex {
        glm::vec3 position;
        glm::vec3 normal;
        glm::vec2 uv;
        float material;
    };
    struct Part {
        unsigned int first;
        unsigned int count;
        glm::vec3 color;
        float specular;
        bool metal;
    };

    std::vector<Vertex> vertices;
    std::vector<unsigned int> indices;
    std::vector<Part> parts;
    unsigned int glowFirst = 0, glowCount = 0;
    GLuint vao = 0, vbo = 0, ebo = 0;
    glm::vec2 footMin = glm::vec2(0.0f), footMax = glm::vec2(0.0f);

    void addTriangle(const glm::vec3 &a, const glm::vec3 &b, const glm::vec3 &c, float material);
    void addQuad(const glm::vec3 &a, const glm::vec3 &b, const glm::vec3 &c, const glm::vec3 &d, float material);
    void addBox(const glm::vec3 &center, const glm::vec3 &u, const glm::vec3 &v, const glm::vec3 &w, float material);
    void addFrustum(const glm::vec3 &c0, const glm::vec3 &c1, const glm::vec3 &u, const glm::vec3 &v, float h0, float h1, float material);
    void addCylinder(const glm::vec3 &base, const glm::vec3 &axis, float radius, float length, float material);
    void addDisk(const glm::vec3 &center, const glm::vec3 &axis, float radius, float material);
    void addBeam(const glm::vec3 &a, const glm::vec3 &b, float half, float material);
    void beginPart();
    void endPart(const glm::vec3 &color, float specular, bool metal);
};
