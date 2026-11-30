#pragma once

#include <glm/glm.hpp>
#include <memory>
#include <vector>

class PipeBundle {
public:
    struct Pipe {
        float length;
        float radius;
    };

    glm::vec3 position;
    glm::vec3 rotation{0.0f};
    glm::vec3 color{0.82f, 0.64f, 0.31f};
    glm::vec3 rimColor{0.94f, 0.83f, 0.52f};
    glm::vec3 bandColor{0.13f, 0.085f, 0.040f};
    float size = 1.0f;
    float gap = 0.0f;
    float bandLength = 0.38f;
    std::vector<Pipe> pipes{{0.64f, 0.055f}, {0.78f, 0.052f},
                             {0.88f, 0.049f}, {1.05f, 0.046f},
                             {0.74f, 0.043f}, {0.50f, 0.040f}};

    explicit PipeBundle(const glm::vec3 &position = glm::vec3(0.0f));

    static bool initialize();
    static void shutdown();
    void draw(const glm::mat4 &viewProjection, const glm::vec3 &cameraPosition) const;

private:
    struct Layout;
    static std::vector<std::weak_ptr<Layout>> layouts;
    mutable std::shared_ptr<Layout> layout;
    void prepareLayout() const;
};
