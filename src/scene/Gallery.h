#pragma once

#include <cmath>
#include <vector>
#include "ShaderProgram.h"

class Gallery
{
public:
    static constexpr int LAMP_COUNT = 6;

    glm::vec3 offset = glm::vec3(50.0f, 0.0f, 0.0f);
    float floorY = 0.0f;
    float frameZ = 7.5f;
    float wallThickness = 0.3f;
    float halfWidth = 10.0f;
    float depth = 16.0f;
    float height = 13.6f;
    float openingHalfWidth = 3.2f;
    float openingHeight = 6.6f;
    float frameWidth = 0.6f;
    float frameDepth = 0.25f;
    float exitHalfWidth = 1.3f;
    float exitHeight = 5.4f;
    glm::vec3 lampColor = glm::vec3(1.0f, 0.66f, 0.38f);
    glm::vec3 frameColor = glm::vec3(0.55f, 0.39f, 0.13f);
    float roomHalfWidth = 9.3f;
    float roomFrontZ = 11.39f;
    float roomBackZ = -2.6f;
    float roomHeight = 13.52f;

    Gallery() {}
    ~Gallery();

    void init();
    void draw(ShaderProgram *shader);
    void drawOpening(ShaderProgram *shader, bool inGallery, bool close);
    void drawRoomShell(ShaderProgram *shader);

    float backZ() const { return frameZ + depth; }
    bool inGallery(const glm::vec3 &p) const { return p.x > offset.x * 0.5f; }
    bool inOpening(float x) const { return std::fabs(x) < openingHalfWidth; }
    glm::vec4 roomClipPlane() const { return glm::vec4(0.0f, 0.0f, -1.0f, frameZ); }
    glm::vec4 galleryClipPlane() const { return glm::vec4(0.0f, 0.0f, 1.0f, -frameZ); }

private:
    struct Vertex {
        glm::vec3 position;
        glm::vec3 normal;
        glm::vec2 uv;
        float material;
    };

    struct Mesh {
        std::vector<Vertex> vertices;
        std::vector<unsigned int> indices;
        GLuint vao = 0, vbo = 0, ebo = 0;
    };

    Mesh room;
    Mesh frame;
    Mesh opening;
    Mesh toRoom;
    Mesh toGallery;
    Mesh shell;
    glm::vec3 lamps[LAMP_COUNT];

    void addQuad(Mesh &mesh, const glm::vec3 &a, const glm::vec3 &b, const glm::vec3 &c, const glm::vec3 &d,
                 const glm::vec3 &normal, float material, const glm::vec2 &uvScale);
    void addBox(Mesh &mesh, const glm::vec3 &minP, const glm::vec3 &maxP, float material);
    void addFrame(Mesh &mesh, float z0, float material);
    void build();
    void upload(Mesh &mesh);
    void release(Mesh &mesh);
    void drawMesh(const Mesh &mesh);
};
