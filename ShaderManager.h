#pragma once

#include "ShaderProgram.h"

class ShaderManager
{
public:
    ShaderProgram torquetum;
    ShaderProgram lute;
    ShaderProgram celestialGlobe;
    ShaderProgram table;
    ShaderProgram carpet;

    void init();
    void setCamera(const glm::mat4 &view, const glm::mat4 &projection);
    void release();

private:
    void load(ShaderProgram &shader, const char *vshader, const char *fshader);
};
