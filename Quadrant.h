#pragma once
// ============================================================
// Quadrant: quadrant (angle measuring instrument) object, shaped like the one in "The Ambassadors"
//   - tall wooden board with a big round hole (a thick C shape), a graduated brass-edged band
//     with numbers along the hole, two thick brass pins on the left edge, brass rivets
//   - stands directly on a thin brass ruler (no tall stand)
// No external model or image is used: everything is generated in code.
// Same interface as the other exhibits: init() / setTransform() / draw(GLuint program).
// Call init() once, after glfwMakeContextCurrent + gladLoad.
// Origin of the model = bottom center (y = 0 is the table top). Height is about 0.62.
//
// INTERACTION (built in; the main program only needs init / setTransform / draw):
//   a brass plumb bob on a thread hangs from the top of the round hole and swings like a pendulum.
//   Click the quadrant with the left mouse button to stop it (it settles smoothly), click again to swing again.
//   A click means: press and release without moving the mouse (so camera drags do not count).
//   The click test draws the quadrant once into a hidden buffer with the program that draw() receives,
//   so it needs no knowledge of the team's camera or shader names.
// ============================================================
#include <cstddef>
#include <vector>
#include <glad/glad.h>
#include <glm/glm.hpp>

class Quadrant {
public:
    Quadrant() = default;
    ~Quadrant();
    Quadrant(const Quadrant&) = delete;                 // prevent double-delete of GL objects
    Quadrant& operator=(const Quadrant&) = delete;

    void init();                                                        // build meshes + textures, upload to GPU
    void setTransform(const glm::vec3& pos, float scale = 1.0f,
                      float yawDegrees = 0.0f);                         // position, scale, rotation around Y
    void draw(GLuint program) const;                                    // program: shader program id in use

    // ---- optional settings for the pendulum (all can be ignored) ----
    void setPendulumEnabled(bool on) { swinging_ = on; }                // start / stop swinging by code
    bool pendulumEnabled() const { return swinging_; }
    void setSwing(float maxAngleDegrees, float periodSeconds) { swingMaxDeg_ = maxAngleDegrees; swingPeriod_ = periodSeconds; }
    void setInputEnabled(bool on) { inputEnabled_ = on; }               // false = ignore mouse clicks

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
        bool swings = false;                 // true: part of the pendulum (hangs from its pivot)
        glm::mat4 pivot = glm::mat4(1.0f);   // pivot frame of a swinging part (local is relative to it)
    };

    std::vector<Part> parts_;
    GLuint woodTex_ = 0, scaleTex_ = 0;      // textures owned by this class
    glm::mat4 model_ = glm::mat4(1.0f);
    bool initialized_ = false;

    // ---- pendulum + click state (mutable: draw() is const but animates by real time) ----
    float swingMaxDeg_ = 24.0f, swingPeriod_ = 2.4f;
    bool inputEnabled_ = true;
    mutable bool swinging_ = true;           // false = settles to hang straight
    mutable float amp_ = 1.0f;               // 0..1, eases toward 1 (swinging) or 0 (stopped)
    mutable float phase_ = 0.0f;             // radians
    mutable float angle_ = 0.0f;             // current swing angle (degrees)
    mutable double lastTime_ = -1.0;
    mutable bool mouseWasDown_ = false;
    mutable double pressX_ = 0.0, pressY_ = 0.0, pressTime_ = 0.0;
    mutable bool clickPending_ = false;
    mutable double clickX_ = 0.0, clickY_ = 0.0, clickTime_ = 0.0;
    mutable GLuint pickFbo_ = 0, pickTex_ = 0, pickDepth_ = 0;   // hidden buffer for the click test
    mutable int pickW_ = 0, pickH_ = 0;
    void updateInteraction(GLuint program) const;
    bool hitTest(GLuint program, double cursorX, double cursorY) const;
    void drawPartPick(const Part& p, GLuint program) const;      // flat white, used by the click test

    void addPart(const std::vector<Vertex>& v, const std::vector<unsigned>& idx,
                 const glm::mat4& local, const glm::vec3& color,
                 float specular, float shininess, GLuint texture = 0, bool swings = false);

    // ---- mesh generators (CPU only) ----
    static void makeBox(float w, float h, float d,
                        std::vector<Vertex>& v, std::vector<unsigned>& idx);
    static void makeCylinder(float r, float h, int sectors,             // axis = Y, centered at the origin
                             std::vector<Vertex>& v, std::vector<unsigned>& idx);
    // surface of revolution around Y: profile = (radius, y) points, bottom -> outer side -> top
    static void makeLathe(const std::vector<glm::vec2>& profile, int sectors,
                          std::vector<Vertex>& v, std::vector<unsigned>& idx);
    // flat face of an annular sector (angles a0..a1 in radians, radii rIn..rOut) at height z
    // upright board (x = 0..Wb, y = -Hb/2..Hb/2, thickness T) with a round hole centered at (cx, 0), radius Rh;
    // the hole breaks through the right edge, so the board is shaped like a thick letter C
    static void makeBoardWithHole(float Wb, float Hb, float T, float cx, float Rh,
                                  std::vector<Vertex>& v, std::vector<unsigned>& idx);
    static void makeSectorFace(float rIn, float rOut, float a0, float a1, float z, bool front,
                               int segs, bool scaleUV,
                               std::vector<Vertex>& v, std::vector<unsigned>& idx);
    // outer wall, inner wall (if rIn > 0) and the two straight ends of an annular sector
    static void makeSectorSides(float rIn, float rOut, float a0, float a1, float thick, int segs,
                                std::vector<Vertex>& v, std::vector<unsigned>& idx);

    // ---- procedural textures (CPU only) ----
    static std::vector<unsigned char> generateWoodPixels(int w, int h);
    static std::vector<unsigned char> generateScalePixels(int w, int h, int spanDeg);

    // ---- GPU helpers ----
    static GLuint createTexture(const std::vector<unsigned char>& rgb, int w, int h);
    static void upload(Part& p, const std::vector<Vertex>& v, const std::vector<unsigned>& idx);
    static void destroy(Part& p);
    void drawPart(const Part& p, GLuint program) const;
};
