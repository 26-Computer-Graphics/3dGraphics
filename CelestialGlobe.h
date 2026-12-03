#pragma once
// ============================================================
// CelestialGlobe: detailed celestial globe (v2)
//   - star-map sphere (procedural texture: stars, constellations, grid, ecliptic)
//   - thin brass meridian hoop, ecliptic hoop, horizon band, axis rod and pole caps
//   - four turned brass legs on a low wooden base plate (procedural wood texture)
// No external model or image is used: everything is generated in code.
// draw() takes only the shader program id (GLuint).
// Call init() once, after glfwMakeContextCurrent + gladLoad.
// Origin of the model = center of the sphere (sphere radius 0.5).
// ============================================================
#include <cstddef>
#include <vector>
#include <glad/glad.h>
#include <glm/glm.hpp>

class CelestialGlobe {
public:
    CelestialGlobe() = default;
    ~CelestialGlobe();
    CelestialGlobe(const CelestialGlobe&) = delete;             // prevent double-delete of GL objects
    CelestialGlobe& operator=(const CelestialGlobe&) = delete;

    void init();                                                // build meshes + textures, upload to GPU
    void setTransform(const glm::vec3& pos, float scale = 1.0f,
                      float yawDegrees = 0.0f);                 // position, scale, rotation around Y
    void draw(GLuint program) const;                            // program: shader program id in use
    void setSphereTexture(GLuint tex);                          // replace the star map (optional)

    // ---- interaction (built in: the main program only needs init / setTransform / draw) ----
    // draw() reads the keyboard itself and advances the spin by real time, so nothing else must be called.
    //   default keys:  G = auto spin on/off,  ',' and '.' = turn the globe by hand (rarely used by other code)
    // Optional settings (all can be ignored):
    void setInputEnabled(bool on) { inputEnabled_ = on; }                    // false = ignore the keyboard
    void setSpinKeys(int toggleKey, int leftKey, int rightKey) {             // GLFW_KEY_* codes
        keyToggle_ = toggleKey; keyLeft_ = leftKey; keyRight_ = rightKey; }
    void setAutoSpin(bool on) { autoSpin_ = on; }                            // slow automatic spin
    bool autoSpin() const { return autoSpin_; }
    void setSpinSpeed(float degPerSec) { spinSpeed_ = degPerSec; }           // auto spin speed
    void spin(float deltaDegrees);                                           // turn by code (e.g. from a mouse drag)
    float spinAngle() const { return spinDeg_; }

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
    };

    std::vector<Part> parts_;
    size_t sphereIndex_ = 0;                 // index of the star-map sphere in parts_
    GLuint starTex_ = 0, woodTex_ = 0;       // textures owned by this class
    glm::mat4 model_ = glm::mat4(1.0f);
    // spin state (mutable: draw() is const but advances the animation by real time)
    mutable float spinDeg_ = 0.0f;           // current rotation of the sphere (degrees)
    mutable double lastTime_ = -1.0;         // time of the previous draw() (seconds)
    mutable bool toggleWasDown_ = false;     // for detecting a single key press
    mutable bool autoSpin_ = true;           // auto spin starts ON so the interaction is visible at once
    float spinSpeed_ = 12.0f;                // automatic spin speed (degrees per second)
    bool inputEnabled_ = true;
    int keyToggle_ = 71, keyLeft_ = 44, keyRight_ = 46;     // GLFW_KEY_G, GLFW_KEY_COMMA, GLFW_KEY_PERIOD
    void updateInteraction() const;          // called at the start of draw()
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
