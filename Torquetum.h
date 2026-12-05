#pragma once

#include "Geometry.h"
#include "ShaderProgram.h"

class Torquetum
{
public:
    float equatorAngle  = 20.0f;
    float eclipticAngle = 20.0f;
    float diskAngle     = 0.0f;
    float cristaAngle   = -55.0f;
    float bracketAngle  = 140.0f;
    float rodAngle      = -35.0f;
    float semisAngle    = 0.0f;
    float baseAngle     = 0.0f;

    glm::mat4 modelTransform = glm::mat4(1.0f);

    glm::vec3 woodColor  = glm::vec3(0.45f, 0.28f, 0.15f);
    glm::vec3 diskColor  = glm::vec3(0.30f, 0.17f, 0.08f);
    glm::vec3 brassColor = glm::vec3(0.80f, 0.62f, 0.25f);
    glm::vec3 dialColor  = glm::vec3(0.88f, 0.76f, 0.52f);
    glm::vec3 semisColor = glm::vec3(0.70f, 0.55f, 0.32f);
    glm::vec3 lineColor  = glm::vec3(0.10f, 0.10f, 0.10f);

    Torquetum() {}
    ~Torquetum();
    Torquetum(const Torquetum &) = delete;
    Torquetum &operator=(const Torquetum &) = delete;

    void init();
    void draw(ShaderProgram *shader);
    void toggleSpin() { spinning = !spinning; }
    bool isSpinning() const { return spinning; }
    void update(float dt);
    std::vector<glm::vec3> getNormals() const;

    static constexpr float BASE_W = 0.8f, BASE_D = 0.8f, BASE_T = 0.04f;
    static constexpr float PLATE_T = 0.03f;
    static constexpr float DISK_R = 0.30f, DISK_H = 0.04f;
    static constexpr float BAR_L = 0.56f, BAR_W = 0.07f, BAR_T = 0.015f;
    static constexpr float VANE_W = 0.02f, VANE_H = 0.05f;
    static constexpr float PAD_W = 0.09f, PAD_T = 0.012f;
    static constexpr float LEG_R = 0.008f, LEG_H = 0.08f, LEG_OFF = 0.028f;
    static constexpr float NECK_R = 0.018f, NECK_H = 0.05f;
    static constexpr float CRISTA_R = 0.26f, CRISTA_D = 0.012f;
    static constexpr float SEMIS_R = 0.25f, SEMIS_D = 0.010f, SEMIS_GAP = 0.03f;
    static constexpr float ROD_W = 0.012f, BRACKET_W = 0.035f;
    static constexpr float STRUT_R = 0.012f;
    static constexpr float PLUMB_LEN = 0.22f, BOB_R = 0.010f;

private:
    bool spinning = false;
    float spinSpeed = 0.0f;
    float spinAngle = 0.0f;
    static constexpr float SPIN_SPEED = 30.0f, SPIN_EASE = 2.5f;

    TriMesh *base = nullptr, *equatorPlate = nullptr, *disk = nullptr;
    TriMesh *bar = nullptr, *vane = nullptr, *pad = nullptr, *neck = nullptr;
    TriMesh *crista = nullptr, *semis = nullptr, *rod = nullptr, *bracket = nullptr;
    TriMesh *strut = nullptr, *bob = nullptr;

    void drawPart(TriMesh *mesh, const glm::mat4 &M, const glm::vec3 &color, ShaderProgram *shader, bool metal = false);
    glm::mat4 strutTransform(float dist, float angleDeg) const;
};
