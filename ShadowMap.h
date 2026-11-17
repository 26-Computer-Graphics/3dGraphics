#pragma once

#include <glad\glad.h>
#include <glm/glm.hpp>
#include "ShaderProgram.h"

class ShadowMap
{
public:
    static constexpr int SIZE = 1024;
    static constexpr float NEAR_PLANE = 0.05f;
    static constexpr float FAR_PLANE = 12.0f;

    ShadowMap() {}
    ~ShadowMap();
    ShadowMap(const ShadowMap &) = delete;
    ShadowMap &operator=(const ShadowMap &) = delete;

    void init();
    void render(const glm::vec3 &lightPos, ShaderProgram *depthShader, void (*drawScene)(ShaderProgram *));
    void bindTexture(GLenum unit) const;

private:
    GLuint fbo = 0;
    GLuint depthCube = 0;
};
