#include "Table.h"
#include "Primitives.h"

Table::~Table()
{
    delete box;
}

void Table::init()
{
    box = new TriMesh;
    Primitives::makeBox(*box, 1.0f, 1.0f, 1.0f);
    box->initGL();
}

std::vector<glm::vec3> Table::getNormals() const
{
    if (!box) return {};
    return box->getNormals();
}

glm::vec3 Table::topPoint(float x, float z) const
{
    return glm::vec3(modelTransform * glm::vec4(x, TOP_Y, z, 1.0f));
}

glm::vec3 Table::shelfPoint(float x, float z) const
{
    return glm::vec3(modelTransform * glm::vec4(x, SHELF_H, z, 1.0f));
}

void Table::drawBox(const glm::vec3 &center, const glm::vec3 &size, const glm::vec3 &color, ShaderProgram *shader)
{
    glm::mat4 M = glm::translate(modelTransform, center);
    box->modelTransform = glm::scale(M, size);
    box->segColor = color;
    box->render(shader);
}

void Table::drawLayeredBoard(float topY, ShaderProgram *shader)
{
    using glm::vec3;
    drawBox(vec3(0, topY - PLANK_T * 0.5f, 0), vec3(WIDTH, PLANK_T, DEPTH), plankColor, shader);
    float apronH = LAYER_H - PLANK_T;
    drawBox(vec3(0, topY - PLANK_T - apronH * 0.5f, 0),
            vec3(WIDTH - 2.0f * APRON_INSET, apronH, DEPTH - 2.0f * APRON_INSET), apronColor, shader);
}

void Table::draw(ShaderProgram *shader)
{
    using glm::vec3;
    glUseProgram(shader->program);
    shader->setMaterial(0.15f, 16.0f, false);

    const float px = WIDTH * 0.5f + POST_OUT - POST_W * 0.5f;
    const float pz = DEPTH * 0.5f + POST_OUT - POST_W * 0.5f;
    const float postH = TOP_H + POST_CAP;

    for (float sx : { -1.0f, 1.0f })
        for (float sz : { -1.0f, 1.0f })
            drawBox(vec3(sx * px, postH * 0.5f, sz * pz), vec3(POST_W, postH, POST_W), postColor, shader);

    drawLayeredBoard(SHELF_H, shader);
    drawLayeredBoard(TOP_H, shader);
}
