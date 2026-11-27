#include "ShaderManager.h"

void ShaderManager::load(ShaderProgram &shader, const char *vshader, const char *fshader)
{
    shader.initShader(vshader, fshader);
    shader.setupShader();
}

void ShaderManager::init()
{
    load(torquetum, "torquetum_mesh_vshader.glsl", "torquetum_mesh_fshader.glsl");
    load(lute, "lute_mesh_vshader.glsl", "lute_mesh_fshader.glsl");
    load(celestialGlobe, "celestialglobe_mesh_vshader.glsl", "celestialglobe_mesh_fshader.glsl");
    load(table, "table_mesh_vshader.glsl", "table_mesh_fshader.glsl");
    load(carpet, "carpet_mesh_vshader.glsl", "carpet_mesh_fshader.glsl");
}

void ShaderManager::setCamera(const glm::mat4 &view, const glm::mat4 &projection)
{
    ShaderProgram *all[] = { &torquetum, &lute, &celestialGlobe, &table, &carpet };
    for (ShaderProgram *s : all) {
        glUseProgram(s->program);
        s->setViewMat(view);
        s->setProjMat(projection);
    }
}

void ShaderManager::release()
{
    ShaderProgram *all[] = { &torquetum, &lute, &celestialGlobe, &table, &carpet };
    for (ShaderProgram *s : all)
        glDeleteProgram(s->program);
}
