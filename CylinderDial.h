#pragma once
// ============================================================
// CylinderDial: cylinder (pillar) sundial object, the slim brass column of "The Ambassadors"
//   - turned brass foot, a tall brass cylinder with engraved hour lines, month curves and numbers,
//     a turned cap with a small knob, and a swivelling gnomon arm with a triangular plate
// No external model or image is used: everything is generated in code.
// Same interface as the other exhibits: init() / setTransform() / draw(GLuint program).
// Call init() once, after glfwMakeContextCurrent + gladLoad.
// Origin of the model = bottom center of the foot (y = 0 is the table top). Height is about 0.45.
//
// INTERACTION (built in; the main program only needs init / setTransform / draw):
//   click the sundial with the left mouse button and the gnomon arm on top turns smoothly by 30 degrees
//   around the column (12 clicks = one full turn). A click means: press and release without moving the mouse
//   (camera drags do not count). The click test draws the sundial once into a hidden buffer with the program
//   that draw() receives, so it needs no knowledge of the team's camera or shader names.
// ============================================================
#include <cstddef>
#include <vector>
#include <glad/glad.h>
#include <glm/glm.hpp>

class CylinderDial {
public:
    CylinderDial() = default;
    ~CylinderDial();
    CylinderDial(const CylinderDial&) = delete;                 // prevent double-delete of GL objects
    CylinderDial& operator=(const CylinderDial&) = delete;

    void init();                                                        // build meshes + textures, upload to GPU
    void setTransform(const glm::vec3& pos, float scale = 1.0f,
                      float yawDegrees = 0.0f);                         // position, scale, rotation around Y
    void draw(GLuint program) const;                                    // program: shader program id in use

    // ---- optional settings (all can be ignored) ----
    void turnNext() { targetYaw_ += turnStep_; }                        // turn the arm by code
    void setTurnStep(float degrees) { turnStep_ = degrees; }            // angle per click (default 30)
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
        bool swings = false;                 // true: part of the turning arm
        glm::mat4 pivot = glm::mat4(1.0f);   // pivot frame of a turning part (local is relative to it)
    };

    std::vector<Part> parts_;
    GLuint shaftTex_ = 0;                    // texture owned by this class
    glm::mat4 model_ = glm::mat4(1.0f);
    bool initialized_ = false;

    // ---- turning + click state (mutable: draw() is const but animates by real time) ----
    float turnStep_ = 30.0f;
    bool inputEnabled_ = true;
    mutable float yaw_ = 0.0f, targetYaw_ = 0.0f;   // current / wanted arm rotation (degrees)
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
    // open tube around Y (UV: around 0..1, along 0..1)
    static void makeTube(float r, float h, int sectors,
                         std::vector<Vertex>& v, std::vector<unsigned>& idx);
    static void makeLathe(const std::vector<glm::vec2>& profile, int sectors,
                          std::vector<Vertex>& v, std::vector<unsigned>& idx);
    // flat face of an annular sector (angles a0..a1 in radians, radii rIn..rOut) at height z
    static void makeSectorFace(float rIn, float rOut, float a0, float a1, float z, bool front,
                               int segs, bool scaleUV,
                               std::vector<Vertex>& v, std::vector<unsigned>& idx);
    // outer wall, inner wall (if rIn > 0) and the two straight ends of an annular sector
    static void makeSectorSides(float rIn, float rOut, float a0, float a1, float thick, int segs,
                                std::vector<Vertex>& v, std::vector<unsigned>& idx);

    // ---- procedural textures (CPU only) ----
    static std::vector<unsigned char> generateShaftPixels(int w, int h);

    // ---- GPU helpers ----
    static GLuint createTexture(const std::vector<unsigned char>& rgb, int w, int h);
    static void upload(Part& p, const std::vector<Vertex>& v, const std::vector<unsigned>& idx);
    static void destroy(Part& p);
    void drawPart(const Part& p, GLuint program) const;
};
