#include "ShaderManager.h"

void ShaderManager::load(ShaderProgram &shader, const char *vshader, const char *fshader)
{
    shader.initShader(vshader, fshader);
    shader.setupShader();
}

std::vector<ShaderProgram *> ShaderManager::litPrograms()
{
    return { &torquetum, &lute, &celestialGlobe, &table, &carpet, &anamorph,
             &quadrant, &polyhedralSundial, &cylinderDial, &book, &terrestrialGlobe, &compass, &pipeBundle, &background, &gallery };
}

void ShaderManager::init()
{
    load(torquetum, "shaders/torquetum_mesh_vshader.glsl", "shaders/torquetum_mesh_fshader.glsl");
    load(lute, "shaders/lute_mesh_vshader.glsl", "shaders/lute_mesh_fshader.glsl");
    load(celestialGlobe, "shaders/celestialglobe_mesh_vshader.glsl", "shaders/celestialglobe_mesh_fshader.glsl");
    load(table, "shaders/table_mesh_vshader.glsl", "shaders/table_mesh_fshader.glsl");
    load(shadowDepth, "shaders/shadow_depth_vshader.glsl", "shaders/shadow_depth_fshader.glsl");
    load(carpet, "shaders/carpet_mesh_vshader.glsl", "shaders/carpet_mesh_fshader.glsl");
    load(anamorph, "shaders/anamorph_mesh_vshader.glsl", "shaders/anamorph_mesh_fshader.glsl");
    load(quadrant, "shaders/celestialglobe_mesh_vshader.glsl", "shaders/celestialglobe_mesh_fshader.glsl");
    load(polyhedralSundial, "shaders/celestialglobe_mesh_vshader.glsl", "shaders/celestialglobe_mesh_fshader.glsl");
    load(cylinderDial, "shaders/celestialglobe_mesh_vshader.glsl", "shaders/celestialglobe_mesh_fshader.glsl");
    load(book, "shaders/book_mesh_vshader.glsl", "shaders/book_mesh_fshader.glsl");
    load(terrestrialGlobe, "shaders/globe_mesh_vshader.glsl", "shaders/globe_mesh_fshader.glsl");
    load(compass, "shaders/compass_mesh_vshader.glsl", "shaders/compass_mesh_fshader.glsl");
    load(pipeBundle, "shaders/pipebundle_mesh_vshader.glsl", "shaders/pipebundle_mesh_fshader.glsl");
    load(background, "shaders/background_mesh_vshader.glsl", "shaders/background_mesh_fshader.glsl");
    load(gallery, "shaders/gallery_mesh_vshader.glsl", "shaders/gallery_mesh_fshader.glsl");
    load(pick, "shaders/pick_vshader.glsl", "shaders/pick_fshader.glsl");
    load(pickSkull, "shaders/anamorph_mesh_vshader.glsl", "shaders/pick_fshader.glsl");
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

void ShaderManager::setPicture(float flatten, const glm::vec3 &eye, const glm::vec4 &plane, float depth)
{
    for (ShaderProgram *s : litPrograms()) {
        glUseProgram(s->program);
        glUniform1f(glGetUniformLocation(s->program, "flatten"), flatten);
        glUniform3fv(glGetUniformLocation(s->program, "pictureEye"), 1, &eye[0]);
        glUniform4fv(glGetUniformLocation(s->program, "picturePlane"), 1, &plane[0]);
        glUniform1f(glGetUniformLocation(s->program, "pictureDepth"), depth);
    }
}

void ShaderManager::setClip(const glm::vec4 &plane)
{
    for (ShaderProgram *s : litPrograms()) {
        glUseProgram(s->program);
        glUniform4fv(glGetUniformLocation(s->program, "clipPlane"), 1, &plane[0]);
    }
}

void ShaderManager::release()
{
    for (ShaderProgram *s : litPrograms())
        glDeleteProgram(s->program);
    glDeleteProgram(shadowDepth.program);
    glDeleteProgram(pick.program);
    glDeleteProgram(pickSkull.program);
}
