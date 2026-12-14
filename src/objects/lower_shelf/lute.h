#pragma once

#include <glm/glm.hpp>
#include <array>

class ShaderProgram;

class Lute {
public:
    glm::vec3 position;
    glm::vec3 rotation;
    float size;

    explicit Lute(const glm::vec3 &position = glm::vec3(0.0f), float size = 1.0f);

    static bool initialize();
    static void shutdown();

    void draw(ShaderProgram *shader) const;

private:
    std::array<float, 12> tuningHeadAngles{};
};
