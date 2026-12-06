#include "Gallery.h"
#include <cstddef>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>

namespace {
const float WALL = 0.0f;
const float FLOOR = 1.0f;
const float CEILING = 2.0f;
const float FRAME = 3.0f;
const float LAMP = 4.0f;
const float SHELL = 5.0f;
const float EXIT_SIGN = 8.0f;
const float EXIT_VOID = 9.0f;
const float SIGN_CASE = 10.0f;
const float CANVAS = 7.0f;
}

Gallery::~Gallery()
{
    release(room);
    release(frame);
    release(opening);
    release(toRoom);
    release(toGallery);
    release(shell);
}

void Gallery::release(Mesh &mesh)
{
    if (mesh.vao) glDeleteVertexArrays(1, &mesh.vao);
    if (mesh.vbo) glDeleteBuffers(1, &mesh.vbo);
    if (mesh.ebo) glDeleteBuffers(1, &mesh.ebo);
    mesh.vao = mesh.vbo = mesh.ebo = 0;
}

void Gallery::addQuad(Mesh &mesh, const glm::vec3 &a, const glm::vec3 &b, const glm::vec3 &c, const glm::vec3 &d,
                      const glm::vec3 &normal, float material, const glm::vec2 &uvScale)
{
    unsigned int base = static_cast<unsigned int>(mesh.vertices.size());
    mesh.vertices.push_back({a, normal, glm::vec2(0.0f, 0.0f), material});
    mesh.vertices.push_back({b, normal, glm::vec2(uvScale.x, 0.0f), material});
    mesh.vertices.push_back({c, normal, glm::vec2(uvScale.x, uvScale.y), material});
    mesh.vertices.push_back({d, normal, glm::vec2(0.0f, uvScale.y), material});
    unsigned int quad[] = {base, base + 1, base + 2, base, base + 2, base + 3};
    mesh.indices.insert(mesh.indices.end(), quad, quad + 6);
}

void Gallery::addBox(Mesh &mesh, const glm::vec3 &lo, const glm::vec3 &hi, float material)
{
    glm::vec3 s = hi - lo;
    addQuad(mesh, {lo.x, lo.y, hi.z}, {hi.x, lo.y, hi.z}, {hi.x, hi.y, hi.z}, {lo.x, hi.y, hi.z}, {0, 0, 1}, material, {s.x, s.y});
    addQuad(mesh, {hi.x, lo.y, lo.z}, {lo.x, lo.y, lo.z}, {lo.x, hi.y, lo.z}, {hi.x, hi.y, lo.z}, {0, 0, -1}, material, {s.x, s.y});
    addQuad(mesh, {hi.x, lo.y, hi.z}, {hi.x, lo.y, lo.z}, {hi.x, hi.y, lo.z}, {hi.x, hi.y, hi.z}, {1, 0, 0}, material, {s.z, s.y});
    addQuad(mesh, {lo.x, lo.y, lo.z}, {lo.x, lo.y, hi.z}, {lo.x, hi.y, hi.z}, {lo.x, hi.y, lo.z}, {-1, 0, 0}, material, {s.z, s.y});
    addQuad(mesh, {lo.x, hi.y, hi.z}, {hi.x, hi.y, hi.z}, {hi.x, hi.y, lo.z}, {lo.x, hi.y, lo.z}, {0, 1, 0}, material, {s.x, s.z});
    addQuad(mesh, {lo.x, lo.y, lo.z}, {hi.x, lo.y, lo.z}, {hi.x, lo.y, hi.z}, {lo.x, lo.y, hi.z}, {0, -1, 0}, material, {s.x, s.z});
}

void Gallery::addFrame(Mesh &mesh, float z0, float material)
{
    const float y0 = floorY;
    const float ow = openingHalfWidth;
    const float oy = floorY + openingHeight;
    const float fw = frameWidth;
    const float z1 = frameZ + frameDepth;
    addBox(mesh, {-ow - fw, y0, z0}, {-ow, oy + fw, z1}, material);
    addBox(mesh, {ow, y0, z0}, {ow + fw, oy + fw, z1}, material);
    addBox(mesh, {-ow, oy, z0}, {ow, oy + fw, z1}, material);
}

void Gallery::build()
{
    const float y0 = floorY;
    const float y1 = floorY + height;
    const float zf = frameZ;
    const float zr = backZ();
    const float w = halfWidth;
    const float ow = openingHalfWidth;
    const float oy = floorY + openingHeight;

    addQuad(room, {-w, y0, zr}, {w, y0, zr}, {w, y0, zf}, {-w, y0, zf}, {0, 1, 0}, FLOOR, {2.0f * w, zr - zf});
    addQuad(room, {-w, y1, zf}, {w, y1, zf}, {w, y1, zr}, {-w, y1, zr}, {0, -1, 0}, CEILING, {2.0f * w, zr - zf});
    const float ew = exitHalfWidth;
    const float ey = y0 + exitHeight;
    const float reveal = wallThickness;
    addQuad(room, {w, y0, zr}, {ew, y0, zr}, {ew, y1, zr}, {w, y1, zr}, {0, 0, -1}, WALL, {w - ew, height});
    addQuad(room, {-ew, y0, zr}, {-w, y0, zr}, {-w, y1, zr}, {-ew, y1, zr}, {0, 0, -1}, WALL, {w - ew, height});
    addQuad(room, {ew, ey, zr}, {-ew, ey, zr}, {-ew, y1, zr}, {ew, y1, zr}, {0, 0, -1}, WALL, {2.0f * ew, y1 - ey});
    addQuad(room, {ew, y0, zr + reveal}, {-ew, y0, zr + reveal}, {-ew, ey, zr + reveal}, {ew, ey, zr + reveal}, {0, 0, -1}, EXIT_VOID, {1.0f, 1.0f});
    addQuad(room, {-ew, y0, zr}, {-ew, y0, zr + reveal}, {-ew, ey, zr + reveal}, {-ew, ey, zr}, {1, 0, 0}, EXIT_VOID, {1.0f, 1.0f});
    addQuad(room, {ew, y0, zr + reveal}, {ew, y0, zr}, {ew, ey, zr}, {ew, ey, zr + reveal}, {-1, 0, 0}, EXIT_VOID, {1.0f, 1.0f});
    addQuad(room, {-ew, ey, zr}, {ew, ey, zr}, {ew, ey, zr + reveal}, {-ew, ey, zr + reveal}, {0, -1, 0}, EXIT_VOID, {1.0f, 1.0f});
    const float trim = 0.22f;
    const float trimDepth = 0.08f;
    addBox(room, {-ew - trim, y0, zr - trimDepth}, {-ew, ey + trim, zr}, FRAME);
    addBox(room, {ew, y0, zr - trimDepth}, {ew + trim, ey + trim, zr}, FRAME);
    addBox(room, {-ew, ey, zr - trimDepth}, {ew, ey + trim, zr}, FRAME);

    const float signHalfWidth = 0.75f;
    const float signBottom = ey + trim + 0.45f;
    const float signTop = signBottom + 0.65f;
    const float signDepth = 0.22f;
    const float sz = zr - signDepth;
    addBox(room, {-signHalfWidth, signBottom, sz}, {signHalfWidth, signTop, zr}, SIGN_CASE);
    const float border = 0.05f;
    addQuad(room, {signHalfWidth - border, signBottom + border, sz - 0.002f}, {-signHalfWidth + border, signBottom + border, sz - 0.002f},
            {-signHalfWidth + border, signTop - border, sz - 0.002f}, {signHalfWidth - border, signTop - border, sz - 0.002f},
            {0, 0, -1}, EXIT_SIGN, {1.0f, 1.0f});
    addQuad(room, {-w, y0, zr}, {-w, y0, zf}, {-w, y1, zf}, {-w, y1, zr}, {1, 0, 0}, WALL, {zr - zf, height});
    addQuad(room, {w, y0, zf}, {w, y0, zr}, {w, y1, zr}, {w, y1, zf}, {-1, 0, 0}, WALL, {zr - zf, height});

    addQuad(room, {-w, y0, zf}, {-ow, y0, zf}, {-ow, y1, zf}, {-w, y1, zf}, {0, 0, 1}, WALL, {w - ow, height});
    addQuad(room, {ow, y0, zf}, {w, y0, zf}, {w, y1, zf}, {ow, y1, zf}, {0, 0, 1}, WALL, {w - ow, height});
    addQuad(room, {-ow, oy, zf}, {ow, oy, zf}, {ow, y1, zf}, {-ow, y1, zf}, {0, 0, 1}, WALL, {2.0f * ow, y1 - oy});
    const float sideFrames[2] = {zf + depth * 0.3f, zf + depth * 0.72f};
    for (float z : sideFrames) {
        for (int side = -1; side <= 1; side += 2) {
            const float x = side * w;
            const float outer = x - side * 0.2f;
            addBox(room, {glm::min(x, outer), y0 + 3.2f, z - 1.6f}, {glm::max(x, outer), y0 + 6.6f, z + 1.6f}, FRAME);
            glm::vec3 n(-float(side), 0.0f, 0.0f);
            const float cx = outer - side * 0.001f;
            if (side < 0)
                addQuad(room, {cx, y0 + 3.45f, z + 1.35f}, {cx, y0 + 3.45f, z - 1.35f}, {cx, y0 + 6.35f, z - 1.35f}, {cx, y0 + 6.35f, z + 1.35f}, n, CANVAS, {1.0f, 1.0f});
            else
                addQuad(room, {cx, y0 + 3.45f, z - 1.35f}, {cx, y0 + 3.45f, z + 1.35f}, {cx, y0 + 6.35f, z + 1.35f}, {cx, y0 + 6.35f, z - 1.35f}, n, CANVAS, {1.0f, 1.0f});
        }
    }

    const float lampY = y1 - 0.08f;
    const float lampZ[2] = {zf + depth * 0.3f, zf + depth * 0.7f};
    int lampIndex = 0;
    for (float z : lampZ) {
        addBox(room, {-w * 0.75f, lampY - 0.12f, z - 0.15f}, {w * 0.75f, lampY, z + 0.15f}, LAMP);
        for (int i = 0; i < 3; ++i)
            lamps[lampIndex++] = glm::vec3((i - 1) * w * 0.5f, lampY - 0.4f, z) + offset;
    }

    addFrame(frame, frameZ, FRAME);

    addQuad(opening, {-ow, y0, zf}, {ow, y0, zf}, {ow, oy, zf}, {-ow, oy, zf}, {0, 0, 1}, WALL, {1.0f, 1.0f});

    const float rw = roomHalfWidth;
    const float rz = roomFrontZ;
    const float ry = floorY + roomHeight;
    const float rb = roomBackZ;
    addQuad(shell, {rw, y0, rz}, {-rw, y0, rz}, {-rw, ry, rz}, {rw, ry, rz}, {0, 0, -1}, SHELL, {2.0f * rw, roomHeight});
    const int ceilingRows = 28;
    for (int i = 0; i < ceilingRows; ++i) {
        const float za = rb + (rz - rb) * i / ceilingRows;
        const float zc = rb + (rz - rb) * (i + 1) / ceilingRows;
        addQuad(shell, {-rw, ry, za}, {rw, ry, za}, {rw, ry, zc}, {-rw, ry, zc}, {0, -1, 0}, SHELL, {2.0f * rw, zc - za});
    }

    const float inset = 0.01f;
    const float tunnel = 0.6f;
    for (int dir = -1; dir <= 1; dir += 2) {
        Mesh &m = dir < 0 ? toRoom : toGallery;
        const float za = frameZ;
        const float zc = frameZ + dir * tunnel;
        const float ax = ow - inset;
        const float yb = y0 + inset;
        const float yt = oy - inset;
        addQuad(m, {-ax, yb, zc}, {ax, yb, zc}, {ax, yt, zc}, {-ax, yt, zc}, {0, 0, 1}, WALL, {1.0f, 1.0f});
        addQuad(m, {-ax, yb, za}, {-ax, yb, zc}, {-ax, yt, zc}, {-ax, yt, za}, {1, 0, 0}, WALL, {1.0f, 1.0f});
        addQuad(m, {ax, yb, zc}, {ax, yb, za}, {ax, yt, za}, {ax, yt, zc}, {-1, 0, 0}, WALL, {1.0f, 1.0f});
        addQuad(m, {-ax, yt, za}, {-ax, yt, zc}, {ax, yt, zc}, {ax, yt, za}, {0, -1, 0}, WALL, {1.0f, 1.0f});
        addQuad(m, {-ax, yb, zc}, {-ax, yb, za}, {ax, yb, za}, {ax, yb, zc}, {0, 1, 0}, WALL, {1.0f, 1.0f});
    }
}

void Gallery::upload(Mesh &mesh)
{
    glGenVertexArrays(1, &mesh.vao);
    glGenBuffers(1, &mesh.vbo);
    glGenBuffers(1, &mesh.ebo);
    glBindVertexArray(mesh.vao);
    glBindBuffer(GL_ARRAY_BUFFER, mesh.vbo);
    glBufferData(GL_ARRAY_BUFFER, mesh.vertices.size() * sizeof(Vertex), mesh.vertices.data(), GL_STATIC_DRAW);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, mesh.ebo);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, mesh.indices.size() * sizeof(unsigned int), mesh.indices.data(), GL_STATIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void *)offsetof(Vertex, position));
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void *)offsetof(Vertex, normal));
    glEnableVertexAttribArray(2);
    glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void *)offsetof(Vertex, uv));
    glEnableVertexAttribArray(3);
    glVertexAttribPointer(3, 1, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void *)offsetof(Vertex, material));
    glBindVertexArray(0);
}

void Gallery::init()
{
    build();
    upload(room);
    upload(frame);
    upload(opening);
    upload(toRoom);
    upload(toGallery);
    upload(shell);
}

void Gallery::drawMesh(const Mesh &mesh)
{
    glBindVertexArray(mesh.vao);
    glDrawElements(GL_TRIANGLES, static_cast<GLsizei>(mesh.indices.size()), GL_UNSIGNED_INT, 0);
    glBindVertexArray(0);
}

void Gallery::draw(ShaderProgram *shader)
{
    glUseProgram(shader->program);
    shader->setModelMat(glm::translate(glm::mat4(1.0f), offset));
    glUniform3fv(glGetUniformLocation(shader->program, "lampPos"), LAMP_COUNT, glm::value_ptr(lamps[0]));
    glUniform3fv(glGetUniformLocation(shader->program, "lampColor"), 1, glm::value_ptr(lampColor));
    glUniform1f(glGetUniformLocation(shader->program, "floorY"), floorY);
    drawMesh(room);
    drawMesh(frame);
}

void Gallery::drawOpening(ShaderProgram *shader, bool inGallery, bool close)
{
    glUseProgram(shader->program);
    shader->setModelMat(inGallery ? glm::translate(glm::mat4(1.0f), offset) : glm::mat4(1.0f));
    if (close)
        drawMesh(inGallery ? toRoom : toGallery);
    else
        drawMesh(opening);
}

void Gallery::drawRoomShell(ShaderProgram *shader)
{
    glUseProgram(shader->program);
    shader->setModelMat(glm::mat4(1.0f));
    drawMesh(shell);
}
