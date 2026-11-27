#pragma once

#include "ShaderProgram.h"

class ShaderManager
{
public:
    ShaderProgram torquetum;
    ShaderProgram lute;
    ShaderProgram celestialGlobe;
    ShaderProgram table;
    ShaderProgram shadowDepth;
    ShaderProgram carpet;

    void init();
    void setCamera(const glm::mat4 &view, const glm::mat4 &projection);
    void setLight(const glm::vec3 &lightPos, const glm::vec3 &viewPos);
    void setShadow(int unit, float farPlane);
    void release();

private:
    void load(ShaderProgram &shader, const char *vshader, const char *fshader);
};
