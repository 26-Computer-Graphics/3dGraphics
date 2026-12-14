#pragma once
// ============================================================
// Skull: human skull object (the anamorphic skull of "The Ambassadors")
//   - cranium, face, cheekbones, deep eye sockets, nose opening, ear holes, skull seams,
//     separate lower jaw (slightly open) and 28 individual teeth
//   - built from smooth signed-distance shapes and meshed in code (no model file, no image file)
//   - bone texture is a small gradient; the vertex UV picks the color from ambient occlusion,
//     so cavities, sockets and seams look dark automatically
// Same interface as the other exhibits: init() / setTransform() / draw(GLuint program).
// Call init() once, after glfwMakeContextCurrent + gladLoad.
// Origin of the model = bottom of the lower jaw, centered (y = 0 is the floor).
// The face looks toward +Z. Length (back to teeth) is about 1.0, height about 0.95.
//
// ANAMORPHIC MODE (as in the painting): call setAnamorphicView(eye, volume) BEFORE init(). Every vertex of
// an upright skull that stands at pos and faces the eye is moved along its line of sight from the eye, away
// from the eye, toward the floor. volume = 0 gives a flat picture on the floor, volume = 1 the normal upright
// skull; in between the skull is a long, real 3D body that lies on the floor. Seen from the eye position it looks like a normal,
// lit skull; seen from anywhere else it is a long smear on the floor, like Holbein's skull.
// pos = where the (virtual) skull stands on the floor, scale = its size, the yaw is ignored.
// The eye must be lower than the top of the skull's projection ray limit: keep eye.y > 1.3 * height.
// Note: init() samples a 3D grid on the CPU, so it takes a second or two in a Debug build.
// ============================================================
#include <cstddef>
#include <functional>
#include <vector>
#include <glad/glad.h>
#include <glm/glm.hpp>

class Skull {
public:
    Skull() = default;
    ~Skull();
    Skull(const Skull&) = delete;                       // prevent double-delete of GL objects
    Skull& operator=(const Skull&) = delete;

    void init();                                                        // build meshes + textures, upload to GPU
    void setTransform(const glm::vec3& pos, float scale = 1.0f,
                      float yawDegrees = 0.0f);                         // position, scale, rotation around Y
    void setStretch(const glm::vec3& stretch);                          // optional: stretch the upright skull
    void setAnamorphicView(const glm::vec3& eye, float volume = 0.60f); // call before init(); see above
    void draw(GLuint program) const;                                    // program: shader program id in use

private:
    struct Vertex { glm::vec3 pos; glm::vec3 normal; glm::vec2 uv; };

    struct Part {
        GLuint vao = 0, vbo = 0, ebo = 0;
        GLsizei indexCount = 0;
        glm::mat4 local = glm::mat4(1.0f);   // placement inside the object
        glm::vec3 color = glm::vec3(1.0f);
        float specular = 0.5f;
        float shininess = 32.0f;
        GLuint texture = 0;                  // 0 means no texture
    };

    std::vector<Part> parts_;
    GLuint boneTex_ = 0;                     // texture owned by this class
    glm::mat4 model_ = glm::mat4(1.0f);
    glm::vec3 pos_ = glm::vec3(0.0f);
    float scale_ = 1.0f, yaw_ = 0.0f;
    glm::vec3 stretch_ = glm::vec3(1.0f);
    bool anamorphic_ = false;                // true: vertices are projected onto the floor in addPart()
    glm::vec3 eye_ = glm::vec3(0.0f);
    float volume_ = 0.60f;                   // 0 = flat on the floor ... 1 = upright skull
    bool initialized_ = false;

    void updateModel();
    void addPart(const std::vector<Vertex>& v, const std::vector<unsigned>& idx,
                 const glm::mat4& local, const glm::vec3& color,
                 float specular, float shininess, GLuint texture = 0);

    // ---- mesh generators (CPU only) ----
    // Turns a signed distance function (negative inside) into a smooth triangle mesh.
    // Vertex UV = (brightness from ambient occlusion, low-frequency stain value).
    static void meshFromSdf(const std::function<float(const glm::vec3&)>& sdf,
                            const glm::vec3& lo, const glm::vec3& hi, float step,
                            std::vector<Vertex>& v, std::vector<unsigned>& idx,
                            const std::function<float(const glm::vec3&)>& extraDark = nullptr);
    // unit sphere (radius 1) with sectors x stacks, appended with a transform
    static void appendSphere(const glm::mat4& m, int stacks, int sectors,
                             std::vector<Vertex>& v, std::vector<unsigned>& idx);

    // ---- procedural texture (CPU only) ----
    static std::vector<unsigned char> generateBonePixels(int w, int h);

    // ---- GPU helpers ----
    static GLuint createTexture(const std::vector<unsigned char>& rgb, int w, int h);
    static void upload(Part& p, const std::vector<Vertex>& v, const std::vector<unsigned>& idx);
    static void destroy(Part& p);
    void drawPart(const Part& p, GLuint program) const;
};
