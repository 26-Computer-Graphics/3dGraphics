#pragma once
// ============================================================
// CelestialGlobe: detailed celestial globe (v2)
//   - star-map sphere (procedural texture: stars, constellations, grid, ecliptic)
//   - thin brass meridian hoop, ecliptic hoop, horizon band, axis rod and pole caps
//   - four turned brass legs on a low wooden base plate (procedural wood texture)
// No external model or image is used: everything is generated in code.
// draw() takes the ShaderProgram that holds this model's shader.
// Call init() once, after glfwMakeContextCurrent + gladLoad.
// Origin of the model = center of the sphere (sphere radius 0.5).
// ============================================================
#include <cstddef>
#include <vector>
#include <glad/glad.h>
#include <glm/glm.hpp>
#include "ShaderProgram.h"

class CelestialGlobe {
public:
    CelestialGlobe() = default;
    ~CelestialGlobe();
    CelestialGlobe(const CelestialGlobe&) = delete;             // prevent double-delete of GL objects
    CelestialGlobe& operator=(const CelestialGlobe&) = delete;

    void init();                                                // build meshes + textures, upload to GPU
    void setTransform(const glm::vec3& pos, float scale = 1.0f);// position and scale
    void draw(ShaderProgram* shader);
    std::vector<glm::vec3> getNormals() const;
    void setSphereTexture(GLuint tex);                          // replace the star map (optional)

private:
    struct Vertex { glm::vec3 pos; glm::vec3 normal; glm::vec2 uv; };

    struct Part {
        GLuint vao = 0, vbo = 0, ebo = 0;
        GLsizei indexCount = 0;
        glm::mat4 local = glm::mat4(1.0f);   // placement inside the globe
        glm::vec3 color = glm::vec3(1.0f);
        float specular = 0.5f;
        float shininess = 32.0f;
        GLuint texture = 0;                  // 0 means no texture
        std::vector<glm::vec3> normals;
    };

    std::vector<Part> parts_;
    size_t sphereIndex_ = 0;                 // index of the star-map sphere in parts_
    GLuint starTex_ = 0, woodTex_ = 0;       // textures owned by this class
    glm::mat4 model_ = glm::mat4(1.0f);
    bool initialized_ = false;

    void addPart(const std::vector<Vertex>& v, const std::vector<unsigned>& idx,
                 const glm::mat4& local, const glm::vec3& color,
                 float specular, float shininess, GLuint texture = 0);

    // ---- mesh generators (CPU only) ----
    static void makeSphere(float radius, int stacks, int sectors,
                           std::vector<Vertex>& v, std::vector<unsigned>& idx);
    static void makeTorus(float R, float r, int rings, int sides,
                          std::vector<Vertex>& v, std::vector<unsigned>& idx);
    static void makeCylinder(float r, float h, int sectors,
                             std::vector<Vertex>& v, std::vector<unsigned>& idx);
    // Surface of revolution around the Y axis. profile = (radius, y) points,
    // listed so that the outside is on the right-hand side (bottom -> outer side -> top).
    static void makeLathe(const std::vector<glm::vec2>& profile, int sectors,
                          std::vector<Vertex>& v, std::vector<unsigned>& idx);

    // ---- procedural textures (CPU only) ----
    static std::vector<unsigned char> generateStarPixels(int w, int h);
    static std::vector<unsigned char> generateWoodPixels(int w, int h);

    // ---- GPU helpers ----
    static GLuint createTexture(const std::vector<unsigned char>& rgb, int w, int h);
    static void upload(Part& p, const std::vector<Vertex>& v, const std::vector<unsigned>& idx);
    static void destroy(Part& p);
    void drawPart(const Part& p, GLuint program) const;
};
