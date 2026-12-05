#include "Torquetum.h"
#include "Primitives.h"

// 부품 메시들의 메모리와 GPU 버퍼를 해제한다.
Torquetum::~Torquetum()
{
    delete base; delete equatorPlate; delete disk;
    delete bar; delete vane; delete pad; delete neck;
    delete crista; delete semis; delete rod; delete bracket;
    delete strut; delete bob;
}

// 부품 메시를 모두 만들고 GPU에 올린다. OpenGL 컨텍스트가 만들어진 뒤에 호출해야 한다.
void Torquetum::init()
{
    base = new TriMesh;         Primitives::makeBox(*base, BASE_W, BASE_T, BASE_D);
    equatorPlate = new TriMesh; Primitives::makeBox(*equatorPlate, BASE_D, PLATE_T, BASE_W);
    disk = new TriMesh;         Primitives::makeWedgeCylinder(*disk, DISK_R, DISK_H, eclipticAngle, 48);
    bar = new TriMesh;          Primitives::makeBox(*bar, BAR_W, BAR_T, BAR_L);
    vane = new TriMesh;         Primitives::makeBox(*vane, BAR_W, VANE_H, VANE_W);
    pad = new TriMesh;          Primitives::makeBox(*pad, PAD_W, PAD_T, PAD_W);
    neck = new TriMesh;         Primitives::makeCylinder(*neck, NECK_R, NECK_H, 24);
    crista = new TriMesh;       Primitives::makeRingArc(*crista, 0.0f, CRISTA_R, CRISTA_D, 0.0f, 360.0f, 64);
    semis = new TriMesh;        Primitives::makeRingArc(*semis, 0.0f, SEMIS_R, SEMIS_D, 180.0f, 360.0f, 32);
    rod = new TriMesh;          Primitives::makeBox(*rod, 1.0f, ROD_W, ROD_W);
    bracket = new TriMesh;      Primitives::makeBox(*bracket, BRACKET_W, BRACKET_W, 1.0f);
    strut = new TriMesh;        Primitives::makeCylinder(*strut, 1.0f, 1.0f, 12);
    bob = new TriMesh;          Primitives::makeSphere(*bob, BOB_R, 12, 8);

    TriMesh *all[] = { base, equatorPlate, disk, bar, vane, pad, neck, crista, semis, rod, bracket, strut, bob };
    for (TriMesh *m : all)
        m->initGL();
}

// 부품 하나에 모델 행렬과 색을 지정하고 그린다.
void Torquetum::drawPart(TriMesh *mesh, const glm::mat4 &M, const glm::vec3 &color, ShaderProgram *shader, bool metal)
{
    mesh->modelTransform = M;
    mesh->segColor = color;
    if (metal) shader->setMaterial(0.9f, 64.0f, true);
    else shader->setMaterial(0.15f, 12.0f, false);
    mesh->render(shader);
}

std::vector<glm::vec3> Torquetum::getNormals() const
{
    std::vector<glm::vec3> normals;
    const TriMesh *all[] = { base, equatorPlate, disk, bar, vane, pad, neck, crista, semis, rod, bracket, strut, bob };
    for (const TriMesh *m : all)
        if (m) normals.insert(normals.end(), m->getNormals().begin(), m->getNormals().end());
    return normals;
}

// 경첩 좌표계에서 +x 방향으로 dist만큼 떨어진, angleDeg만큼 기운 판 아래를 받치는 세로 막대의 행렬을 만든다.
glm::mat4 Torquetum::strutTransform(float dist, float angleDeg) const
{
    float a = glm::radians(angleDeg);
    float x = dist * cosf(a);
    float h = dist * sinf(a);
    glm::mat4 S = glm::translate(glm::mat4(1.0f), glm::vec3(x, 0.0f, 0.0f));
    return glm::scale(S, glm::vec3(STRUT_R, h, STRUT_R));
}

// 받침 → 뒤로 들린 판 → 윗면이 반대로 기운 쐐기형 원기둥 → 금색 일자 판 → 네 다리·기둥 → 세로 원판 → 브래킷·봉·반원판 순서로 조립한다. 다림추는 항상 수직.
void Torquetum::update(float dt)
{
    float target = spinning ? SPIN_SPEED : 0.0f;
    spinSpeed += (target - spinSpeed) * (1.0f - expf(-SPIN_EASE * dt));
    spinAngle = fmodf(spinAngle + spinSpeed * dt, 360.0f);
}

void Torquetum::draw(ShaderProgram *shader)
{
    using glm::mat4; using glm::vec3; using glm::vec4;
    const vec3 X(1, 0, 0), Y(0, 1, 0), Z(0, 0, 1);
    mat4 I(1.0f);

    glUseProgram(shader->program);
    mat4 M_base = glm::rotate(modelTransform, glm::radians(baseAngle), Y);
    drawPart(base, glm::translate(M_base, vec3(0, BASE_T * 0.5f, 0)), woodColor, shader);

    mat4 M_hinge = glm::translate(M_base, vec3(0, BASE_T, BASE_D * 0.5f));
    M_hinge = glm::rotate(M_hinge, glm::radians(90.0f), Y);
    mat4 M_plate = glm::rotate(M_hinge, glm::radians(equatorAngle), Z);
    drawPart(equatorPlate, glm::translate(M_plate, vec3(BASE_D * 0.5f, PLATE_T * 0.5f, 0)), woodColor, shader);
    drawPart(strut, M_hinge * strutTransform(BASE_D * 0.85f, equatorAngle), brassColor, shader, true);

    mat4 M_top = glm::translate(M_plate, vec3(BASE_D * 0.5f, PLATE_T, 0));
    M_top = glm::rotate(M_top, glm::radians(-baseAngle), Y);
    drawPart(disk, M_top, diskColor, shader);

    float topH = DISK_H + DISK_R * tanf(glm::radians(eclipticAngle));
    mat4 M_bar = glm::translate(M_top, vec3(0, topH, 0));
    M_bar = glm::rotate(M_bar, glm::radians(-eclipticAngle), Z);
    M_bar = glm::rotate(M_bar, glm::radians(diskAngle), Y);
    drawPart(bar, glm::translate(M_bar, vec3(0, BAR_T * 0.5f, 0)), brassColor, shader, true);
    for (float s : { -1.0f, 1.0f }) {
        vec3 p(0, BAR_T + VANE_H * 0.5f, s * (BAR_L * 0.5f - VANE_W * 0.5f));
        drawPart(vane, glm::translate(M_bar, p), brassColor, shader, true);
    }

    mat4 M_stand = glm::translate(M_bar, vec3(0, BAR_T, 0));
    M_stand = glm::rotate(M_stand, glm::radians(spinAngle), Y);
    drawPart(pad, glm::translate(M_stand, vec3(0, PAD_T * 0.5f, 0)), brassColor, shader, true);
    for (float sx : { -1.0f, 1.0f })
        for (float sz : { -1.0f, 1.0f }) {
            mat4 L = glm::translate(M_stand, vec3(sx * LEG_OFF, PAD_T, sz * LEG_OFF));
            drawPart(strut, glm::scale(L, vec3(LEG_R, LEG_H, LEG_R)), brassColor, shader, true);
        }
    drawPart(pad, glm::translate(M_stand, vec3(0, PAD_T * 1.5f + LEG_H, 0)), brassColor, shader, true);
    mat4 M_neck = glm::translate(M_stand, vec3(0, PAD_T * 2.0f + LEG_H, 0));
    M_neck = glm::rotate(M_neck, glm::radians(cristaAngle), Y);
    drawPart(neck, M_neck, brassColor, shader, true);

    mat4 M_crista = glm::translate(M_neck, vec3(0, NECK_H + CRISTA_R, 0));
    glEnable(GL_POLYGON_OFFSET_FILL);
    glPolygonOffset(-1.0f, -2.0f);
    drawPart(crista, M_crista, dialColor, shader, true);
    glDisable(GL_POLYGON_OFFSET_FILL);

    float zFront = CRISTA_D * 0.5f + SEMIS_GAP;
    float b = glm::radians(bracketAngle), r = glm::radians(rodAngle);
    vec3 B((CRISTA_R - BRACKET_W * 0.5f) * cosf(b), (CRISTA_R - BRACKET_W * 0.5f) * sinf(b), 0);
    mat4 M_bracket = glm::translate(M_crista, vec3(B.x, B.y, zFront * 0.5f));
    drawPart(bracket, glm::scale(M_bracket, vec3(1, 1, zFront + ROD_W)), woodColor, shader);

    vec3 C = B + SEMIS_R * vec3(cosf(r), sinf(r), 0);
    mat4 M_rod = glm::translate(M_crista, vec3(C.x, C.y, zFront));
    M_rod = glm::rotate(M_rod, r, Z);
    drawPart(rod, glm::scale(M_rod, vec3(SEMIS_R * 2.0f + BRACKET_W, 1, 1)), brassColor, shader, true);

    mat4 M_semis = glm::rotate(M_rod, glm::radians(-semisAngle), X);
    M_semis = glm::translate(M_semis, vec3(0, -ROD_W * 0.5f, 0));
    drawPart(semis, M_semis, semisColor, shader, true);

    vec3 center = vec3(M_rod * vec4(0, 0, ROD_W, 1));
    float s = glm::length(vec3(modelTransform[0]));
    float len = PLUMB_LEN * s;
    mat4 M_line = glm::translate(I, center - vec3(0, len, 0));
    drawPart(strut, glm::scale(M_line, vec3(0.004f * s, len, 0.004f * s)), lineColor, shader);
    drawPart(bob, glm::scale(glm::translate(I, center - vec3(0, len, 0)), vec3(s)), brassColor, shader, true);
}
