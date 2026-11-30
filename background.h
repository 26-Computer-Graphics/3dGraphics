#pragma once

#include <glm/glm.hpp>

class Background {
public:
    glm::vec3 position;

    explicit Background(const glm::vec3 &position = glm::vec3(0.0f));

    static bool initialize();
    static void shutdown();
    void draw(const glm::mat4 &viewProjection, const glm::vec3 &cameraPosition) const;
};
