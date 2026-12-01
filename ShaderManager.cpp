#include "ShaderManager.h"

void ShaderManager::load(ShaderProgram &shader, const char *vshader, const char *fshader)
{
    shader.initShader(vshader, fshader);
    shader.setupShader();
}

std::vector<ShaderProgram *> ShaderManager::litPrograms()
{
    return { &torquetum, &lute, &celestialGlobe, &table, &carpet, &anamorph, &floor,
             &quadrant, &polyhedralSundial, &cylinderDial, &book, &pipeBundle, &background };
}

void ShaderManager::init()
{
    load(torquetum, "torquetum_mesh_vshader.glsl", "torquetum_mesh_fshader.glsl");
    load(lute, "lute_mesh_vshader.glsl", "lute_mesh_fshader.glsl");
    load(celestialGlobe, "celestialglobe_mesh_vshader.glsl", "celestialglobe_mesh_fshader.glsl");
    load(table, "table_mesh_vshader.glsl", "table_mesh_fshader.glsl");
    load(shadowDepth, "shadow_depth_vshader.glsl", "shadow_depth_fshader.glsl");
    load(carpet, "carpet_mesh_vshader.glsl", "carpet_mesh_fshader.glsl");
    load(anamorph, "anamorph_mesh_vshader.glsl", "anamorph_mesh_fshader.glsl");
    load(floor, "floor_mesh_vshader.glsl", "floor_mesh_fshader.glsl");
    load(quadrant, "celestialglobe_mesh_vshader.glsl", "celestialglobe_mesh_fshader.glsl");
    load(polyhedralSundial, "celestialglobe_mesh_vshader.glsl", "celestialglobe_mesh_fshader.glsl");
    load(cylinderDial, "celestialglobe_mesh_vshader.glsl", "celestialglobe_mesh_fshader.glsl");
    load(book, "book_mesh_vshader.glsl", "book_mesh_fshader.glsl");
    load(pipeBundle, "pipebundle_mesh_vshader.glsl", "pipebundle_mesh_fshader.glsl");
    load(background, "background_mesh_vshader.glsl", "background_mesh_fshader.glsl");
}

void ShaderManager::setCamera(const glm::mat4 &view, const glm::mat4 &projection)
{
    for (ShaderProgram *s : litPrograms()) {
        glUseProgram(s->program);
        s->setViewMat(view);
        s->setProjMat(projection);
    }
}

void ShaderManager::setLight(const glm::vec3 &lightPos, const glm::vec3 &viewPos)
{
    for (ShaderProgram *s : litPrograms()) {
        glUseProgram(s->program);
        s->setLightPos(lightPos);
        s->setViewPos(viewPos);
    }
}

void ShaderManager::setShadow(int unit, float farPlane)
{
    for (ShaderProgram *s : litPrograms()) {
        glUseProgram(s->program);
        s->setShadowMap(unit);
        s->setFarPlane(farPlane);
    }
}

void ShaderManager::setSpot(const glm::vec3 &dir, float innerCos, float outerCos)
{
    for (ShaderProgram *s : litPrograms()) {
        glUseProgram(s->program);
        s->setSpot(dir, innerCos, outerCos);
    }
}

void ShaderManager::setLightStrength(float ambient, float diffuse)
{
    for (ShaderProgram *s : litPrograms()) {
        glUseProgram(s->program);
        s->setLightStrength(ambient, diffuse);
    }
}

void ShaderManager::release()
{
    for (ShaderProgram *s : litPrograms())
        glDeleteProgram(s->program);
    glDeleteProgram(shadowDepth.program);
}
