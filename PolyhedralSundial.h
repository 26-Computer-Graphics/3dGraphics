#pragma once
// ============================================================
// PolyhedralSundial: polyhedral sundial object, shaped like the one in "The Ambassadors"
//   - a four-sided block whose top is smaller than its bottom (truncated square pyramid),
//     tilted a little, resting on one bottom corner/edge on the table
//   - a dial plate on every side face and on the top (different layouts: numbered ring,
//     horizontal dial, small circles, rings), each with a low brass gnomon
//   - pale, matte yellow body (procedural textures)
// No external model or image is used: everything is generated in code.
// Same interface as the other exhibits: init() / setTransform() / draw(GLuint program).
// Call init() once, after glfwMakeContextCurrent + gladLoad.
// Origin of the model = point on the table below the middle of the block (y = 0 is the table top).
// Total height is about 0.3 (set scale in setTransform to resize).
//
// INTERACTION (built in; the main program only needs init / setTransform / draw):
//   click the sundial with the left mouse button and the block turns smoothly by 90 degrees (to the next face) around the
//   vertical axis, so the next dial plate faces you. A click means: press and release without moving the mouse
//   (camera drags do not count). The click test draws the sundial once into a hidden buffer with the program
//   that draw() receives, so it needs no knowledge of the team's camera or shader names.
// ============================================================
#include <cstddef>
#include <vector>
#include <glad/glad.h>
#include <glm/glm.hpp>

class PolyhedralSundial {
public:
    PolyhedralSundial() = default;
    ~PolyhedralSundial();
    PolyhedralSundial(const PolyhedralSundial&) = delete;               // prevent double-delete of GL objects
    PolyhedralSundial& operator=(const PolyhedralSundial&) = delete;

    void init();                                                        // build meshes + textures, upload to GPU
    void setTransform(const glm::vec3& pos, float scale = 1.0f,
                      float yawDegrees = 0.0f);                         // position, scale, rotation around Y
    void draw(GLuint program) const;                                    // program: shader program id in use

    // ---- optional settings (all can be ignored) ----
    void turnNext() { targetYaw_ += turnStep_; }                        // turn to the next dial by code
    void setTurnStep(float degrees) { turnStep_ = degrees; }            // angle per click (default -90)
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
    };

    std::vector<Part> parts_;
    GLuint woodTex_ = 0, paleTex_ = 0;       // textures owned by this class
    GLuint dialTex_[4] = { 0, 0, 0, 0 };     // four different dial layouts
    glm::mat4 model_ = glm::mat4(1.0f);
    bool initialized_ = false;

    // ---- turning + click state (mutable: draw() is const but animates by real time) ----
    float turnStep_ = -90.0f;                 // negative: the next dial plate comes to the front
    bool inputEnabled_ = true;
    mutable float yaw_ = 0.0f, targetYaw_ = 0.0f;   // current / wanted rotation (degrees)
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
                 float specular, float shininess, GLuint texture = 0);

    // ---- mesh generators (CPU only) ----
    static void makeBox(float w, float h, float d,
                        std::vector<Vertex>& v, std::vector<unsigned>& idx);
    static void makeCylinder(float r, float h, int sectors,             // axis = Y, centered at the origin
                             std::vector<Vertex>& v, std::vector<unsigned>& idx);
    // thin plate: triangle given in the (y, z) plane, extruded along X by thickness t
    static void makeTriPlate(const glm::vec2 p[3], float t,
                             std::vector<Vertex>& v, std::vector<unsigned>& idx);

    // ---- procedural textures (CPU only) ----
    static std::vector<unsigned char> generateWoodPixels(int w, int h, bool pale = false);
    static std::vector<unsigned char> generateDialPixels(int w, int h, float cutB, int variant);

    // ---- GPU helpers ----
    static GLuint createTexture(const std::vector<unsigned char>& rgb, int w, int h);
    static void upload(Part& p, const std::vector<Vertex>& v, const std::vector<unsigned>& idx);
    static void destroy(Part& p);
    void drawPart(const Part& p, GLuint program) const;
};
