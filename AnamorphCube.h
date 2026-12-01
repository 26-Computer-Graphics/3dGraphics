#pragma once

#include "Geometry.h"
#include "ShaderProgram.h"

class AnamorphCube
{
public:
    glm::vec3 center = glm::vec3(0.0f);
    glm::vec3 color = glm::vec3(0.86f, 0.82f, 0.72f);
    glm::vec3 secretEye = glm::vec3(0.0f, 5.0f, 0.0f);
    float planeY = 0.0f;
    float size = 0.6f;
    float depthSpread = 0.15f;

    AnamorphCube() {}
    ~AnamorphCube();
    AnamorphCube(const AnamorphCube &) = delete;
    AnamorphCube &operator=(const AnamorphCube &) = delete;

    void init();
    void draw(ShaderProgram *shader);
    std::vector<glm::vec3> getNormals() const;

private:
    TriMesh *mesh = nullptr;
};
