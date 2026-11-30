#pragma once

#include "Geometry.h"
#include "ShaderProgram.h"

class Floor
{
public:
    glm::vec3 color = glm::vec3(0.62f, 0.58f, 0.52f);
    float topY = 0.0f;
    float halfSize = 15.0f;

    Floor() {}
    ~Floor();
    Floor(const Floor &) = delete;
    Floor &operator=(const Floor &) = delete;

    void init();
    void draw(ShaderProgram *shader);
    std::vector<glm::vec3> getNormals() const;

    static constexpr float THICKNESS = 0.1f;

private:
    TriMesh *mesh = nullptr;
};
