#include "Carpet.h"
#include <algorithm>
#include <iostream>
#include <glm/gtc/constants.hpp>

#define STB_IMAGE_IMPLEMENTATION
#include "stb_image.h"

Carpet::~Carpet()
{
    delete mesh;
    if (texture) glDeleteTextures(1, &texture);
}

glm::vec3 Carpet::drape(float s, float t) const
{
    const float topW = 2.0f * HALF_W;
    const float rightEdge = LEFT_DROP + topW;

    float aL = glm::max(LEFT_DROP - s, 0.0f);
    float aR = glm::max(s - rightEdge, 0.0f);
    float b = glm::max(t - FRONT_LINE, 0.0f);

    float x0 = -HALF_W + glm::clamp(s - LEFT_DROP, 0.0f, topW);
    float z0 = HALF_D - glm::max(FRONT_LINE - t, 0.0f);
    glm::vec3 p(x0, LIFT, z0);

    float a = aL > 0.0f ? aL : aR;
    float side = aL > 0.0f ? -1.0f : 1.0f;
    float d = glm::sqrt(a * a + b * b);
    if (d <= 0.0f) return p;

    glm::vec3 out = glm::normalize(glm::vec3(side * a, 0.0f, b));
    float theta = glm::atan(b, a);

    float bendLen = glm::half_pi<float>() * EDGE_R;
    float horiz, down;
    if (d < bendLen) {
        horiz = EDGE_R * glm::sin(d / EDGE_R);
        down = EDGE_R * (1.0f - glm::cos(d / EDGE_R));
    }
    else {
        horiz = EDGE_R;
        down = EDGE_R + (d - bendLen);
    }

    float hang = glm::smoothstep(0.0f, 0.6f, d - bendLen);
    float frontWave = 0.5f + 0.5f * glm::sin(glm::two_pi<float>() * x0 / FRONT_WAVE_LEN + 1.3f);
    float sideWave = 0.5f + 0.5f * glm::sin(glm::two_pi<float>() * z0 / SIDE_WAVE_LEN + 0.4f);
    float w = glm::sin(theta);
    float wave = hang * glm::mix(SIDE_WAVE * sideWave, FRONT_WAVE * frontWave, w * w);
    float pleat = PLEAT * glm::max(d - bendLen, 0.0f) * glm::sin(2.0f * theta);

    p += out * (horiz + wave + pleat);
    p.y -= down;
    return p;
}

void Carpet::loadTexture(const char *file)
{
    glGenTextures(1, &texture);
    glBindTexture(GL_TEXTURE_2D, texture);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);

    int texWidth, texHeight, texChannels;
    unsigned char *data = stbi_load(file, &texWidth, &texHeight, &texChannels, 3);
    if (!data) {
        std::cout << "Fail to load " << file << std::endl;
        return;
    }
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB, texWidth, texHeight, 0, GL_RGB, GL_UNSIGNED_BYTE, data);
    glGenerateMipmap(GL_TEXTURE_2D);
    stbi_image_free(data);
}

void Carpet::init(const char *textureFile)
{
    mesh = new TriMesh;

    const float rightEdge = LEFT_DROP + 2.0f * HALF_W;
    std::vector<float> ss, ts;
    for (int i = 0; i <= 180; ++i) ss.push_back(FLAT_W * i / 180.0f);
    for (int j = 0; j <= 80; ++j) ts.push_back(FLAT_D * j / 80.0f);
    for (int k = -4; k <= 4; ++k) {
        float e = k * EDGE_R * 0.5f;
        ss.push_back(LEFT_DROP + e);
        ss.push_back(rightEdge + e);
        ts.push_back(FRONT_LINE + e);
    }
    auto tidy = [](std::vector<float> &v, float hi) {
        std::sort(v.begin(), v.end());
        std::vector<float> r;
        for (float x : v)
            if (x >= 0.0f && x <= hi && (r.empty() || x - r.back() > 1e-4f)) r.push_back(x);
        v = r;
    };
    tidy(ss, FLAT_W);
    tidy(ts, FLAT_D);

    const int nu = static_cast<int>(ss.size()), nv = static_cast<int>(ts.size());
    std::vector<glm::vec3> pos(nu * nv);
    for (int j = 0; j < nv; ++j)
        for (int i = 0; i < nu; ++i)
            pos[j * nu + i] = drape(ss[i], ts[j]);

    for (int j = 0; j < nv; ++j) {
        for (int i = 0; i < nu; ++i) {
            glm::vec3 ds = pos[j * nu + glm::min(i + 1, nu - 1)] - pos[j * nu + glm::max(i - 1, 0)];
            glm::vec3 dt = pos[glm::min(j + 1, nv - 1) * nu + i] - pos[glm::max(j - 1, 0) * nu + i];
            glm::vec3 n = glm::cross(dt, ds);
            mesh->vertices.push_back(glm::vec4(pos[j * nu + i], 1.0f));
            mesh->vertNormals.push_back(glm::length(n) > 1e-8f ? glm::normalize(n) : glm::vec3(0, 1, 0));
            mesh->texCoords.push_back(glm::vec2(ss[i] / FLAT_W, ts[j] / FLAT_D));
        }
    }
    for (int j = 0; j < nv - 1; ++j) {
        for (int i = 0; i < nu - 1; ++i) {
            unsigned int k = j * nu + i;
            mesh->indices.insert(mesh->indices.end(), { k, k + 1, k + nu + 1, k, k + nu + 1, k + nu });
        }
    }

    mesh->NumVertices = static_cast<int>(mesh->vertices.size());
    mesh->NumTris = static_cast<int>(mesh->indices.size() / 3);
    mesh->segColor = glm::vec3(1.0f);
    mesh->initGL();

    loadTexture(textureFile);
}

std::vector<glm::vec3> Carpet::getNormals() const
{
    if (!mesh) return {};
    return mesh->vertNormals;
}

glm::vec3 Carpet::surfacePoint(float x, float z) const
{
    return glm::vec3(modelTransform * glm::vec4(x, LIFT, z, 1.0f));
}

void Carpet::draw(ShaderProgram *shader)
{
    glUseProgram(shader->program);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, texture);
    glUniform1i(glGetUniformLocation(shader->program, "carpetTex"), 0);
    mesh->modelTransform = modelTransform;
    mesh->render(shader);
}
