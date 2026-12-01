#pragma once

#include "Skull.h"
#include "ShaderProgram.h"

class AnamorphSkull
{
public:
    glm::vec3 floorPos = glm::vec3(0.0f);
    float scale = 0.7f;
    float yaw = 0.0f;
    float roll = 0.0f;
    float pitch = 0.0f;
    glm::vec3 rollAxis = glm::vec3(0.0f, 0.0f, 1.0f);
    glm::vec3 secretEye = glm::vec3(0.0f, 5.0f, 0.0f);
    float planeY = 0.0f;
    float depthSpread = 0.15f;
    float anamorphAmount = 1.0f;

    static constexpr float HEIGHT = 0.95f;
    static constexpr float LENGTH = 1.0f;

    void init();
    void draw(ShaderProgram *shader);
    glm::vec3 center() const;

private:
    Skull skull;
};
