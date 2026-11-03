#pragma once

#include <glm/glm.hpp>
#include "ShaderProgram.h"

class Lute {
public:
    glm::vec3 position;
    glm::vec3 rotation;
    float size;

    explicit Lute(const glm::vec3 &position = glm::vec3(0.0f), float size = 1.0f);
    ~Lute();
    Lute(const Lute &) = delete;
    Lute &operator=(const Lute &) = delete;

    void init();
    void draw(ShaderProgram *shader);

private:
    bool initialized = false;
};
