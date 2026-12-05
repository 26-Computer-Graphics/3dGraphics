#pragma once

#include <vector>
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
    ShaderProgram anamorph;
    ShaderProgram floor;
    ShaderProgram quadrant;
    ShaderProgram polyhedralSundial;
    ShaderProgram cylinderDial;
    ShaderProgram book;
    ShaderProgram terrestrialGlobe;
    ShaderProgram compass;
    ShaderProgram pipeBundle;
    ShaderProgram background;
    ShaderProgram gallery;
    ShaderProgram pick;
    ShaderProgram pickSkull;

    void init();
    void setCamera(const glm::mat4 &view, const glm::mat4 &projection);
    void setLight(const glm::vec3 &lightPos, const glm::vec3 &viewPos);
    void setShadow(int unit, float farPlane);
    void setSpot(const glm::vec3 &dir, float innerCos, float outerCos);
    void setLightStrength(float ambient, float diffuse);
    void setPicture(float flatten, const glm::vec3 &eye, const glm::vec4 &plane, float depth);
    void setClip(const glm::vec4 &plane);
    void release();

private:
    void load(ShaderProgram &shader, const char *vshader, const char *fshader);
    std::vector<ShaderProgram *> litPrograms();
};
