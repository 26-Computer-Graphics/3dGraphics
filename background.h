#pragma once

#include <glm/glm.hpp>

class ShaderProgram;

class Background {
public:
    glm::vec3 position;

    explicit Background(const glm::vec3 &position = glm::vec3(0.0f));

    static bool initialize();
    static void shutdown();
    void draw(ShaderProgram *shader, bool withFloor = true) const;
};
