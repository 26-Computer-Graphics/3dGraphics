#include "AnamorphCube.h"
#include "Primitives.h"

AnamorphCube::~AnamorphCube()
{
    delete mesh;
}

void AnamorphCube::init()
{
    mesh = new TriMesh;
    Primitives::makeBox(*mesh, size, size, size);
    mesh->initGL();
}

std::vector<glm::vec3> AnamorphCube::getNormals() const
{
    if (!mesh) return {};
    return mesh->vertNormals;
}

void AnamorphCube::draw(ShaderProgram *shader)
{
    glUseProgram(shader->program);
    glUniform3fv(glGetUniformLocation(shader->program, "secretEye"), 1, glm::value_ptr(secretEye));
    glUniform1f(glGetUniformLocation(shader->program, "planeY"), planeY);
    glUniform1f(glGetUniformLocation(shader->program, "farDist"), glm::length(center - secretEye) + size);
    glUniform1f(glGetUniformLocation(shader->program, "depthSpread"), depthSpread);
    shader->setMaterial(0.25f, 16.0f, false);

    mesh->modelTransform = glm::translate(glm::mat4(1.0f), center);
    mesh->segColor = color;
    mesh->render(shader);
}
