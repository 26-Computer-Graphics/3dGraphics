#pragma once

#include <glm/glm.hpp>

class Globe {
public:
    glm::vec3 position;
    glm::vec3 rotation{0.0f};
    glm::vec3 color{1.0f};
    glm::vec3 handleColor{0.90f, 0.78f, 0.52f};
    float radius;

    explicit Globe(const glm::vec3 &position = glm::vec3(0.0f), float radius = 0.62f);

    static bool initialize();
    static void shutdown();
    void startSpin();
    void update(float deltaTime);
    bool handleClick(const glm::vec3 &rayStart, const glm::vec3 &rayEnd);
    bool hit(const glm::vec3 &rayStart, const glm::vec3 &rayEnd, float *distance = nullptr) const;
    void draw(const glm::mat4 &viewProjection, const glm::vec3 &cameraPosition) const;

private:
    double spinAngle = 0.0;
    double angularSpeed = 0.0;
    double fastSpinRemaining = 0.0;
    glm::mat4 modelMatrix() const;
};
