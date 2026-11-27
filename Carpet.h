#pragma once

#include "Geometry.h"
#include "ShaderProgram.h"

class Carpet
{
public:
    glm::mat4 modelTransform = glm::mat4(1.0f);

    Carpet() {}
    ~Carpet();
    Carpet(const Carpet &) = delete;
    Carpet &operator=(const Carpet &) = delete;

    void init(const char *textureFile = "carpet.jpg");
    void draw(ShaderProgram *shader);
    std::vector<glm::vec3> getNormals() const;

    glm::vec3 surfacePoint(float x, float z) const;

    static constexpr float HALF_W = 1.68f + 0.012f;
    static constexpr float HALF_D = 0.65f + 0.012f;
    static constexpr float LIFT = 0.008f;
    static constexpr float EDGE_R = 0.03f;

    static constexpr float FLAT_W = 4.55f;
    static constexpr float FLAT_D = 1.96f;
    static constexpr float LEFT_DROP = 0.70f;
    static constexpr float FRONT_LINE = 0.907f;

    static constexpr float PLEAT = 0.30f;
    static constexpr float FRONT_WAVE = 0.035f, FRONT_WAVE_LEN = 0.85f;
    static constexpr float SIDE_WAVE = 0.07f, SIDE_WAVE_LEN = 0.45f;

private:
    TriMesh *mesh = nullptr;
    GLuint texture = 0;

    glm::vec3 drape(float s, float t) const;
    void loadTexture(const char *file);
};
