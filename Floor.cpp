#include "Floor.h"
#include "Primitives.h"

Floor::~Floor()
{
    delete mesh;
}

void Floor::init()
{
    mesh = new TriMesh;
    Primitives::makeBox(*mesh, 2.0f * halfSize, THICKNESS, 2.0f * halfSize);
    mesh->initGL();
}

std::vector<glm::vec3> Floor::getNormals() const
{
    if (!mesh) return {};
    return mesh->vertNormals;
}

void Floor::draw(ShaderProgram *shader)
{
    glUseProgram(shader->program);
    shader->setMaterial(0.1f, 8.0f, false);
    mesh->modelTransform = glm::translate(glm::mat4(1.0f), glm::vec3(0.0f, topY - THICKNESS * 0.5f, 0.0f));
    mesh->segColor = color;
    mesh->render(shader);
}
