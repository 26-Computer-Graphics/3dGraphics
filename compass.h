#pragma once

#include <glm/glm.hpp>

class Compass {
public:
    glm::vec3 position;
    glm::vec3 rotation{0.0f};
    glm::vec3 color{0.72f, 0.74f, 0.77f};
    glm::vec3 tipColor{0.33f, 0.35f, 0.36f};
    float size = 1.0f;
    float openingAngle = 38.0f;

    explicit Compass(const glm::vec3 &position = glm::vec3(0.0f), float size = 1.0f);

    static bool initialize();
    static void shutdown();
    void startAnimation();
    void update(float deltaTime);

    bool isAnimating() const { return animating; }

    bool handleClick(const glm::vec3 &rayStart, const glm::vec3 &rayEnd);
    bool hit(const glm::vec3 &rayStart, const glm::vec3 &rayEnd, float *distance = nullptr) const;
    void draw(const glm::mat4 &viewProjection, const glm::vec3 &cameraPosition) const;

private:
    bool animating = false;
    double animationTime = 0.0;
    glm::mat4 modelMatrix() const;
};
