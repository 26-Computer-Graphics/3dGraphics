#pragma once

#include "Geometry.h"
#include "ShaderProgram.h"

class Table
{
public:
    glm::mat4 modelTransform = glm::mat4(1.0f);

    glm::vec3 plankColor = glm::vec3(0.55f, 0.38f, 0.20f);
    glm::vec3 apronColor = glm::vec3(0.42f, 0.27f, 0.14f);
    glm::vec3 postColor  = glm::vec3(0.32f, 0.20f, 0.10f);

    Table() {}
    ~Table();
    Table(const Table &) = delete;
    Table &operator=(const Table &) = delete;

    void init();
    void draw(ShaderProgram *shader);
    std::vector<glm::vec3> getNormals() const;

    glm::vec3 topPoint(float x, float z) const;
    glm::vec3 shelfPoint(float x, float z) const;

    static constexpr float WIDTH = 2.4f * 1.4f, DEPTH = 1.0f * 1.3f;
    static constexpr float BASE_SHELF_H = 0.50f * 1.3f;
    static constexpr float SHELF_H = BASE_SHELF_H * 1.2f;
    static constexpr float LAYER_H = BASE_SHELF_H * 2.0f / 3.0f / 3.0f;
    static constexpr float TOP_H = BASE_SHELF_H + 1.5f * 1.3f;
    static constexpr float PLANK_T = 0.06f * 0.7f;
    static constexpr float APRON_INSET = 0.025f;
    static constexpr float POST_W = 0.09f, POST_OUT = 0.012f, POST_CAP = 0.003f;
    static constexpr float TOP_Y = TOP_H;

private:
    TriMesh *box = nullptr;

    void drawBox(const glm::vec3 &center, const glm::vec3 &size, const glm::vec3 &color, ShaderProgram *shader);
    void drawLayeredBoard(float topY, ShaderProgram *shader);
};
