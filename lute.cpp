#include "lute.h"

#include <glad/glad.h>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <cmath>
#include <iostream>
#include <random>
#include <vector>

namespace {
constexpr float pi = 3.14159265358979323846f;
constexpr float bodyRadius = 0.70f;
constexpr float lowerNeckRadius = 0.14f;
constexpr float upperNeckRadius = 0.09f;
constexpr float pegboxLength = 0.70f;
constexpr float shaftHeight = 1.89f;
constexpr float tuningPegScale = 0.80f;
constexpr float shaftRadius = 0.012f * tuningPegScale;
constexpr int stringCount = 12;
constexpr float pegboxWidth = 0.18f;
constexpr float cheekWidth = 0.04f;
constexpr float cheekOffset = (pegboxWidth - cheekWidth) * 0.5f;
constexpr float cheekTiltDegrees = 2.0f;
constexpr float bodyStretch = 1.30f;
constexpr int bodyRings = 48;
const float bodyJoinAngle = std::asin(lowerNeckRadius / bodyRadius);
const float neckBottom =
    bodyRadius * (1.0f - bodyStretch) + bodyRadius * bodyStretch * std::cos(bodyJoinAngle);
constexpr float neckTop = 1.85f;
const float neckLength = neckTop - neckBottom;
constexpr float neckJointEnd = 1.93f;
const glm::vec3 bodyColor(0.76f, 0.53f, 0.30f);
const glm::vec3 neckColor = bodyColor;
const glm::vec3 shaftColor(0.48f, 0.32f, 0.095f);
const glm::vec3 stringColor(0.94f, 0.92f, 0.86f);
constexpr float stringOpacity = 0.45f;
enum class WoodPart { None, Neck, NeckJoint, RightCheek, LeftCheek, PegboxPlate };

GLuint compileShader(GLenum type, const char *source) {
    GLuint shader = glCreateShader(type);
    glShaderSource(shader, 1, &source, nullptr);
    glCompileShader(shader);
    GLint ok = GL_FALSE;
    glGetShaderiv(shader, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        char log[2048] = {};
        glGetShaderInfoLog(shader, sizeof(log), nullptr, log);
        std::cerr << "Shader error: " << log << '\n';
        glDeleteShader(shader);
        return 0;
    }
    return shader;
}

GLuint createProgram() {
    const char *vertexSource = R"(
        #version 330 core
        layout(location = 0) in vec3 aPos;
        layout(location = 1) in vec3 aNormal;
        uniform mat4 uMVP;
        uniform mat4 uModel;
        uniform mat3 uNormalMatrix;
        out vec3 vPosition;
        out vec3 vWorldPosition;
        out vec3 vNormal;

        void main() {
            vPosition = aPos;
            vWorldPosition = vec3(uModel * vec4(aPos, 1.0));
            vNormal = uNormalMatrix * aNormal;
            gl_Position = uMVP * vec4(aPos, 1.0);
        }
    )";
    const char *fragmentSource = R"(
        #version 330 core
        uniform vec3 uColor;
        uniform float uOpacity;
        uniform bool uRelief;
        uniform vec3 uCameraPosition;
        uniform float uSpecularStrength;
        uniform float uShininess;
        uniform bool uMetallic;
        uniform int uWoodPart;
        uniform vec2 uPegboxProfile;
        in vec3 vPosition;
        in vec3 vWorldPosition;
        in vec3 vNormal;
        out vec4 FragColor;

        float specularHighlight(vec3 normal, vec3 viewDirection, vec3 lightDirection) {
            vec3 halfVector = lightDirection + viewDirection;
            halfVector /= max(length(halfVector), 0.0001);
            float nDotL = max(dot(normal, lightDirection), 0.0);
            float nDotV = max(dot(normal, viewDirection), 0.0);
            return pow(max(dot(normal, halfVector), 0.0), uShininess) * nDotL * step(0.0001, nDotV);
        }

        float woodOcclusion() {
            if (uWoodPart == 1) {
                float base = 1.0 - smoothstep(-0.5, -0.40, vPosition.y);
                float top = smoothstep(0.42, 0.5, vPosition.y);
                return 1.0 - 0.10 * base - 0.07 * top;
            }
            if (uWoodPart == 2) {
                float joint = 1.0 - smoothstep(0.0, 0.14, 0.5 - abs(vPosition.y));
                return 1.0 - 0.08 * joint;
            }
            if (uWoodPart == 3 || uWoodPart == 4) {
                float inside = (uWoodPart == 3 ? -1.0 : 1.0) * vPosition.x;
                float innerFace = smoothstep(0.40, 0.49, inside);
                float base = 1.0 - smoothstep(-0.5, -0.20, vPosition.y);
                float root = smoothstep(0.37, 0.5, vPosition.z);
                return 1.0 - 0.16 * innerFace * base - 0.08 * root;
            }
            if (uWoodPart == 5) {
                float halfWidth = uPegboxProfile.x + vPosition.z * uPegboxProfile.y;
                float edge = 1.0 - smoothstep(0.0, 0.018, halfWidth - abs(vPosition.x));
                float innerFace = smoothstep(0.004, 0.010, vPosition.y);
                float root = 1.0 - smoothstep(0.0, 0.045, -vPosition.z);
                return 1.0 - 0.18 * edge * innerFace - 0.08 * root;
            }
            return 1.0;
        }

        void main() {
            if (uOpacity < 1.0 && !gl_FrontFacing) discard;
            float shade = 1.0;
            if (uRelief) {
                vec3 normal = normalize(cross(dFdx(vPosition), dFdy(vPosition)));
                shade = 0.72 + 0.28 * abs(dot(normal, normalize(vec3(1.0, 0.7, 1.0))));
            }
            vec3 color = uColor * shade;
            if (uWoodPart != 0) {
                vec3 normal = cross(dFdx(vWorldPosition), dFdy(vWorldPosition));
                normal /= max(length(normal), 0.00000001);
                if (dot(normal, uCameraPosition - vWorldPosition) < 0.0) normal = -normal;
                vec3 lightDirection = normalize(vec3(-0.45, 0.8, -0.7));
                float diffuse = max(dot(normal, lightDirection), 0.0);
                color *= (0.64 + 0.36 * diffuse) * woodOcclusion();
            } else if (uSpecularStrength > 0.0) {
                vec3 normal = normalize(vNormal);
                vec3 lightDirection = normalize(vec3(-0.45, 0.8, -0.7));
                vec3 toCamera = uCameraPosition - vWorldPosition;
                vec3 viewDirection = toCamera / max(length(toCamera), 0.0001);
                float nDotL = max(dot(normal, lightDirection), 0.0);
                float specular = specularHighlight(normal, viewDirection, lightDirection);
                specular +=
                    0.8 * specularHighlight(normal, viewDirection, normalize(vec3(-0.6, -0.9, 1.0)));
                color *= uMetallic ? 0.38 + 0.32 * nDotL : 0.72 + 0.28 * nDotL;
                vec3 reflectionColor = uMetallic
                                           ? uColor / max(max(uColor.r, max(uColor.g, uColor.b)), 0.0001)
                                           : vec3(1.0, 0.98, 0.94);
                color += reflectionColor * uSpecularStrength * specular;
            }
            FragColor = vec4(color, uOpacity);
        }
    )";
    GLuint vertex = compileShader(GL_VERTEX_SHADER, vertexSource);
    GLuint fragment = compileShader(GL_FRAGMENT_SHADER, fragmentSource);
    if (!vertex || !fragment) {
        if (vertex) glDeleteShader(vertex);
        if (fragment) glDeleteShader(fragment);
        return 0;
    }
    GLuint shaderProgram = glCreateProgram();
    glAttachShader(shaderProgram, vertex);
    glAttachShader(shaderProgram, fragment);
    glLinkProgram(shaderProgram);
    GLint ok = GL_FALSE;
    glGetProgramiv(shaderProgram, GL_LINK_STATUS, &ok);
    if (!ok) {
        char log[2048] = {};
        glGetProgramInfoLog(shaderProgram, sizeof(log), nullptr, log);
        std::cerr << "Link error: " << log << '\n';
    }
    glDeleteShader(vertex);
    glDeleteShader(fragment);
    if (!ok) {
        glDeleteProgram(shaderProgram);
        return 0;
    }
    return shaderProgram;
}

struct Mesh {
    GLuint vao = 0, vbo = 0, ebo = 0, normalVbo = 0;
    GLsizei count = 0;

    void upload(const std::vector<float> &vertices, const std::vector<unsigned int> &indices,
                const std::vector<glm::vec3> &normals = {}) {
        count = static_cast<GLsizei>(indices.size());
        glGenVertexArrays(1, &vao);
        glGenBuffers(1, &vbo);
        glGenBuffers(1, &ebo);
        glBindVertexArray(vao);
        glBindBuffer(GL_ARRAY_BUFFER, vbo);
        glBufferData(GL_ARRAY_BUFFER, vertices.size() * sizeof(float), vertices.data(),
                     GL_STATIC_DRAW);
        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, ebo);
        glBufferData(GL_ELEMENT_ARRAY_BUFFER, indices.size() * sizeof(unsigned int), indices.data(),
                     GL_STATIC_DRAW);
        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 3 * sizeof(float), nullptr);
        glEnableVertexAttribArray(0);
        if (!normals.empty()) {
            glGenBuffers(1, &normalVbo);
            glBindBuffer(GL_ARRAY_BUFFER, normalVbo);
            glBufferData(GL_ARRAY_BUFFER, normals.size() * sizeof(glm::vec3), normals.data(),
                         GL_STATIC_DRAW);
            glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(glm::vec3), nullptr);
            glEnableVertexAttribArray(1);
        }
        glBindVertexArray(0);
        glBindBuffer(GL_ARRAY_BUFFER, 0);
    }

    void draw() const {
        glBindVertexArray(vao);
        glDrawElements(GL_TRIANGLES, count, GL_UNSIGNED_INT, nullptr);
    }

    void destroy() {
        if (normalVbo) glDeleteBuffers(1, &normalVbo);
        if (ebo) glDeleteBuffers(1, &ebo);
        if (vbo) glDeleteBuffers(1, &vbo);
        if (vao) glDeleteVertexArrays(1, &vao);
        ebo = vbo = vao = normalVbo = 0;
        count = 0;
    }
};

Mesh createCube() {
    Mesh mesh;
    std::vector<float> vertices = {-0.5f, -0.5f, -0.5f, 0.5f,  -0.5f, -0.5f, 0.5f, 0.5f,
                                   -0.5f, -0.5f, 0.5f,  -0.5f, -0.5f, -0.5f, 0.5f, 0.5f,
                                   -0.5f, 0.5f,  0.5f,  0.5f,  0.5f,  -0.5f, 0.5f, 0.5f};
    std::vector<unsigned int> indices = {0, 1, 2, 0, 2, 3, 4, 6, 5, 4, 7, 6, 4, 5, 1, 4, 1, 0,
                                         3, 2, 6, 3, 6, 7, 1, 5, 6, 1, 6, 2, 4, 0, 3, 4, 3, 7};
    mesh.upload(vertices, indices);
    return mesh;
}

Mesh createPegboxPlate() {
    const float angle = glm::radians(cheekTiltDegrees);
    const float nearHalfWidth = cheekOffset - cheekWidth * 0.5f / std::cos(angle) + 0.002f;
    const float farHalfWidth = nearHalfWidth - pegboxLength * std::tan(angle);
    const std::vector<float> vertices = {
        -nearHalfWidth, 0.0f,   0.0f,          nearHalfWidth, 0.0f,   0.0f,
        farHalfWidth,   0.0f,   -pegboxLength, -farHalfWidth, 0.0f,   -pegboxLength,
        -nearHalfWidth, 0.012f, 0.0f,          nearHalfWidth, 0.012f, 0.0f,
        farHalfWidth,   0.012f, -pegboxLength, -farHalfWidth, 0.012f, -pegboxLength};
    const std::vector<unsigned int> indices = {0, 2, 1, 0, 3, 2, 4, 5, 6, 4, 6, 7,
                                               0, 1, 5, 0, 5, 4, 1, 2, 6, 1, 6, 5,
                                               2, 3, 7, 2, 7, 6, 3, 0, 4, 3, 4, 7};
    Mesh mesh;
    mesh.upload(vertices, indices);
    return mesh;
}

Mesh createNeck(int sectors = 48) {
    std::vector<float> vertices;
    std::vector<unsigned int> indices;
    for (int s = 0; s <= sectors; ++s) {
        const float angle = pi * s / sectors;
        const float x = std::cos(angle);
        const float z = (s == 0 || s == sectors) ? 0.0f : -std::sin(angle);
        vertices.insert(vertices.end(), {lowerNeckRadius * x, -0.5f, lowerNeckRadius * z,
                                         upperNeckRadius * x, 0.5f, upperNeckRadius * z});
    }
    for (int s = 0; s < sectors; ++s) {
        const unsigned int a = static_cast<unsigned int>(2 * s);
        indices.insert(indices.end(), {a, a + 2, a + 1, a + 1, a + 2, a + 3});
    }
    const unsigned int last = static_cast<unsigned int>(2 * sectors);
    indices.insert(indices.end(), {0, 1, last, 1, last + 1, last});
    const unsigned int lowerCenter = static_cast<unsigned int>(vertices.size() / 3);
    const unsigned int upperCenter = lowerCenter + 1;
    vertices.insert(vertices.end(), {0.0f, -0.5f, 0.0f, 0.0f, 0.5f, 0.0f});
    for (int s = 0; s < sectors; ++s) {
        const unsigned int a = static_cast<unsigned int>(2 * s);
        indices.insert(indices.end(), {lowerCenter, a + 2, a, upperCenter, a + 1, a + 3});
    }
    Mesh mesh;
    mesh.upload(vertices, indices);
    return mesh;
}

Mesh createTuningShaft(int sectors = 24) {
    std::vector<float> vertices;
    std::vector<glm::vec3> normals;
    std::vector<unsigned int> indices;
    for (int s = 0; s <= sectors; ++s) {
        const float angle = 2.0f * pi * s / sectors;
        const float y = std::cos(angle), z = std::sin(angle);
        vertices.insert(vertices.end(), {-0.5f, y, z, 0.5f, y, z});
        normals.insert(normals.end(), 2, glm::vec3(0, y, z));
    }
    for (int s = 0; s < sectors; ++s) {
        const unsigned int a = static_cast<unsigned int>(2 * s);
        indices.insert(indices.end(), {a, a + 2, a + 1, a + 1, a + 2, a + 3});
    }
    for (int side : {-1, 1}) {
        const unsigned int center = static_cast<unsigned int>(vertices.size() / 3);
        vertices.insert(vertices.end(), {side * 0.5f, 0.0f, 0.0f});
        normals.emplace_back(float(side), 0, 0);
        for (int s = 0; s <= sectors; ++s) {
            const float angle = 2.0f * pi * s / sectors;
            vertices.insert(vertices.end(), {side * 0.5f, std::cos(angle), std::sin(angle)});
            normals.emplace_back(float(side), 0, 0);
        }
        for (int s = 0; s < sectors; ++s) {
            const unsigned int a = center + 1 + s;
            if (side < 0)
                indices.insert(indices.end(), {center, a + 1, a});
            else
                indices.insert(indices.end(), {center, a, a + 1});
        }
    }
    Mesh mesh;
    mesh.upload(vertices, indices, normals);
    return mesh;
}

Mesh createFretPlate(int sectors = 48) {
    std::vector<float> vertices;
    std::vector<unsigned int> indices;
    for (int s = 0; s <= sectors; ++s) {
        const float angle = pi * s / sectors;
        const float x = std::cos(angle);
        const float z = (s == 0 || s == sectors) ? 0.0f : -std::sin(angle);
        vertices.insert(vertices.end(), {x, -0.5f, z, x, 0.5f, z});
    }
    const unsigned int lower = static_cast<unsigned int>(vertices.size() / 3);
    const unsigned int upper = lower + 1;
    vertices.insert(vertices.end(), {0.0f, -0.5f, 0.0f, 0.0f, 0.5f, 0.0f});
    for (int s = 0; s < sectors; ++s) {
        const unsigned int a = static_cast<unsigned int>(2 * s);
        indices.insert(indices.end(), {a, a + 2, a + 1, a + 1, a + 2, a + 3, lower, a + 2, a, upper,
                                       a + 1, a + 3});
    }
    const unsigned int last = static_cast<unsigned int>(2 * sectors);
    indices.insert(indices.end(), {0, 1, last, 1, last + 1, last});
    Mesh mesh;
    mesh.upload(vertices, indices);
    return mesh;
}

glm::vec2 bodyProfile(int ring) {
    if (ring == bodyRings) return glm::vec2(0.0f, -1.0f);
    const float angle = bodyJoinAngle + (pi - bodyJoinAngle) * ring / bodyRings;
    return glm::vec2(std::sin(angle), std::cos(angle));
}

Mesh createHemisphere(int sectors = 48) {
    Mesh mesh;
    std::vector<float> vertices;
    std::vector<glm::vec3> normals;
    std::vector<unsigned int> indices;
    for (int r = 0; r <= bodyRings; ++r) {
        const glm::vec2 profile = bodyProfile(r);
        for (int s = 0; s <= sectors; ++s) {
            const float phi = pi * s / sectors;
            const float z = s == 0 || s == sectors ? 0.0f : -profile.x * std::sin(phi);
            const glm::vec3 point(profile.x * std::cos(phi), profile.y, z);
            vertices.insert(vertices.end(), {point.x, point.y, point.z});
            normals.push_back(point);
        }
    }
    for (int r = 0; r < bodyRings; ++r) {
        for (int s = 0; s < sectors; ++s) {
            unsigned int a = r * (sectors + 1) + s;
            unsigned int b = a + sectors + 1;
            indices.insert(indices.end(), {a, b, a + 1});
            if (r < bodyRings - 1) indices.insert(indices.end(), {a + 1, b, b + 1});
        }
    }
    mesh.upload(vertices, indices, normals);
    return mesh;
}

Mesh createSphere(int rings = 20, int sectors = 32) {
    std::vector<float> vertices;
    std::vector<glm::vec3> normals;
    std::vector<unsigned int> indices;
    for (int r = 0; r <= rings; ++r) {
        const float theta = pi * r / rings;
        for (int s = 0; s <= sectors; ++s) {
            const float phi = 2.0f * pi * s / sectors;
            const glm::vec3 normal(std::sin(theta) * std::cos(phi), std::cos(theta),
                                   std::sin(theta) * std::sin(phi));
            vertices.insert(vertices.end(), {normal.x, normal.y, normal.z});
            normals.push_back(normal);
        }
    }
    for (int r = 0; r < rings; ++r) {
        for (int s = 0; s < sectors; ++s) {
            const unsigned int a = static_cast<unsigned int>(r * (sectors + 1) + s);
            const unsigned int b = a + sectors + 1;
            if (r > 0) indices.insert(indices.end(), {a, a + 1, b});
            if (r < rings - 1) indices.insert(indices.end(), {a + 1, b + 1, b});
        }
    }
    Mesh mesh;
    mesh.upload(vertices, indices, normals);
    return mesh;
}

Mesh createBodyRibs() {
    constexpr int ribCount = 10;
    constexpr int steps = 80;
    const glm::vec3 radii(bodyRadius, bodyRadius * bodyStretch, bodyRadius);
    std::vector<float> vertices;
    std::vector<glm::vec3> normals;
    std::vector<unsigned int> indices;
    for (int rib = 0; rib < ribCount; ++rib) {
        const float phi = pi * (rib + 1) / (ribCount + 1);
        const unsigned int start = static_cast<unsigned int>(vertices.size() / 3);
        for (int step = 0; step <= steps; ++step) {
            const float t = static_cast<float>(step) / steps;
            const float theta = bodyJoinAngle + (pi - 0.10f - bodyJoinAngle) * t;
            for (int edge = -1; edge <= 1; ++edge) {
                const float angle = phi + edge * 0.012f;
                const glm::vec3 unit(std::sin(theta) * std::cos(angle), std::cos(theta),
                                     -std::sin(theta) * std::sin(angle));
                const glm::vec3 normal = glm::normalize(unit / radii);
                const float height = edge == 0 ? 0.012f * std::sin(pi * t) : 0.0f;
                const glm::vec3 point = radii * unit + normal * height;
                vertices.insert(vertices.end(), {point.x, point.y, point.z});
                normals.push_back(normal);
            }
        }
        for (int step = 0; step < steps; ++step) {
            for (unsigned int side = 0; side < 2; ++side) {
                const unsigned int a = start + 3 * step + side;
                indices.insert(indices.end(), {a, a + 3, a + 1, a + 1, a + 3, a + 4});
            }
        }
    }
    Mesh mesh;
    mesh.upload(vertices, indices, normals);
    return mesh;
}

glm::vec3 bezier(const glm::vec3 &a, const glm::vec3 &b, const glm::vec3 &c, const glm::vec3 &d,
                 float t) {
    const float u = 1.0f - t;
    return u * u * u * a + 3.0f * u * u * t * b + 3.0f * u * t * t * c + t * t * t * d;
}

void appendStringTube(const std::vector<glm::vec3> &path, float radius,
                      std::vector<float> &vertices, std::vector<unsigned int> &indices) {
    constexpr int sides = 10;
    const unsigned int base = static_cast<unsigned int>(vertices.size() / 3);
    glm::vec3 normal(1.0f, 0.0f, 0.0f);
    for (size_t p = 0; p < path.size(); ++p) {
        const glm::vec3 tangent =
            glm::normalize(path[p + 1 < path.size() ? p + 1 : p] - path[p > 0 ? p - 1 : p]);
        normal -= tangent * glm::dot(normal, tangent);
        if (glm::dot(normal, normal) < 0.000001f) {
            const glm::vec3 reference =
                std::abs(tangent.y) < 0.9f ? glm::vec3(0, 1, 0) : glm::vec3(0, 0, 1);
            normal = glm::cross(tangent, reference);
        }
        normal = glm::normalize(normal);
        const glm::vec3 binormal = glm::cross(tangent, normal);
        for (int side = 0; side < sides; ++side) {
            const float angle = 2.0f * pi * side / sides;
            const glm::vec3 point =
                path[p] + radius * (std::cos(angle) * normal + std::sin(angle) * binormal);
            vertices.insert(vertices.end(), {point.x, point.y, point.z});
        }
        if (p == 0) continue;
        const unsigned int ring = base + static_cast<unsigned int>(p) * sides;
        for (unsigned int side = 0; side < sides; ++side) {
            const unsigned int next = (side + 1) % sides;
            indices.insert(indices.end(), {ring - sides + side, ring - sides + next, ring + side,
                                           ring + side, ring - sides + next, ring + next});
        }
    }
    const unsigned int cap = static_cast<unsigned int>(vertices.size() / 3);
    vertices.insert(vertices.end(), {path.front().x, path.front().y, path.front().z, path.back().x,
                                     path.back().y, path.back().z});
    const unsigned int last = base + static_cast<unsigned int>(path.size() - 1) * sides;
    for (unsigned int side = 0; side < sides; ++side) {
        const unsigned int next = (side + 1) % sides;
        indices.insert(indices.end(),
                       {cap, base + next, base + side, cap + 1, last + side, last + next});
    }
}

Mesh createStrings() {
    constexpr int count = stringCount;
    constexpr float radius = 0.0012f;
    constexpr float coilRadius = shaftRadius + radius;
    constexpr float turns = 1.5f;
    constexpr float pitch = 0.0035f;
    constexpr float endHalfWidth = cheekOffset - cheekWidth * 0.5f - 0.010f;
    const glm::vec3 bodyOffset(0, bodyRadius * (1.0f - bodyStretch), 0);
    std::vector<float> vertices;
    std::vector<unsigned int> indices;
    for (int string = 0; string < count; ++string) {
        const float across = 2.0f * string / (count - 1) - 1.0f;
        const glm::vec3 bridge = bodyOffset + glm::vec3(across * 0.165f, -0.48f, 0.05f);
        const glm::vec3 nut(across * endHalfWidth, neckJointEnd, 0.014f);
        const glm::vec3 straightDirection = glm::normalize(nut - bridge);
        const glm::vec3 bendStart = nut - straightDirection * 0.025f;
        const glm::vec3 shoulder(across * endHalfWidth, neckJointEnd + 0.014f, -0.016f);
        const float distance = pegboxLength * (string + 1) / (count + 1);
        const float angle = glm::radians(cheekTiltDegrees);
        const float innerHalfWidth =
            cheekOffset - distance * std::tan(angle) - cheekWidth * 0.5f / std::cos(angle);
        const float windingSide = across >= 0.0f ? -1.0f : 1.0f;
        const float coilX = across * (innerHalfWidth - 0.012f);
        const glm::vec3 contact(coilX, shaftHeight + coilRadius, -distance);
        const glm::vec3 leadDirection = glm::normalize(contact - shoulder);
        const glm::vec3 coilTangent =
            glm::normalize(glm::vec3(windingSide * pitch / (2.0f * pi), 0, -coilRadius));
        std::vector<glm::vec3> path;
        for (int step = 0; step <= 24; ++step)
            path.push_back(glm::mix(bridge, bendStart, step / 24.0f));
        for (int step = 1; step <= 24; ++step)
            path.push_back(bezier(bendStart, bendStart + straightDirection * 0.025f,
                                  shoulder - leadDirection * 0.010f, shoulder, step / 24.0f));
        const float leadHandle = glm::length(contact - shoulder) * 0.25f;
        for (int step = 1; step <= 32; ++step)
            path.push_back(bezier(shoulder, shoulder + leadDirection * leadHandle,
                                  contact - coilTangent * 0.012f, contact, step / 32.0f));
        for (int step = 1; step <= 96; ++step) {
            const float turn = turns * step / 96.0f;
            const float theta = 2.0f * pi * turn;
            path.emplace_back(coilX + windingSide * pitch * turn,
                              shaftHeight + coilRadius * std::cos(theta),
                              -distance - coilRadius * std::sin(theta));
        }
        appendStringTube(path, radius, vertices, indices);
    }
    Mesh mesh;
    mesh.upload(vertices, indices);
    return mesh;
}

Mesh createSoundboard(bool cutEdge) {
    constexpr float holeRadius = 0.29f;
    constexpr float holeCenterY = 0.24f;
    constexpr float thickness = 0.055f;
    std::vector<float> vertices;
    std::vector<unsigned int> indices;
    constexpr int jointSegments = 8;
    constexpr int sectors = bodyRings * 2 + jointSegments;
    for (int s = 0; s <= sectors; ++s) {
        glm::vec2 outer;
        if (s <= 2 * bodyRings) {
            const int ring = s <= bodyRings ? s : 2 * bodyRings - s;
            const glm::vec2 profile = bodyProfile(ring);
            outer = glm::vec2((s <= bodyRings ? -1.0f : 1.0f) * profile.x, bodyStretch * profile.y);
        } else {
            const glm::vec2 profile = bodyProfile(0);
            const float t = static_cast<float>(s - 2 * bodyRings) / jointSegments;
            outer = glm::vec2(glm::mix(profile.x, -profile.x, t), bodyStretch * profile.y);
        }
        const glm::vec2 holeDirection = glm::normalize(outer - glm::vec2(0, holeCenterY));
        const float holeX = holeRadius * holeDirection.x;
        const float holeY = holeCenterY + holeRadius * holeDirection.y;
        if (cutEdge) {
            vertices.insert(vertices.end(), {holeX, holeY, 0.0f, holeX, holeY, -thickness});
        } else {
            vertices.insert(vertices.end(), {outer.x, outer.y, 0.0f, holeX, holeY, 0.0f});
        }
    }
    for (int s = 0; s < sectors; ++s) {
        const unsigned int a = static_cast<unsigned int>(2 * s);
        indices.insert(indices.end(), {a, a + 2, a + 1, a + 1, a + 2, a + 3});
    }
    Mesh mesh;
    const std::vector<glm::vec3> normals(cutEdge ? 0 : vertices.size() / 3, glm::vec3(0, 0, 1));
    mesh.upload(vertices, indices, normals);
    return mesh;
}

GLuint program = 0;
GLint mvpLocation = -1;
GLint modelLocation = -1, normalMatrixLocation = -1, cameraPositionLocation = -1;
GLint specularStrengthLocation = -1, shininessLocation = -1;
GLint metallicLocation = -1;
GLint colorLocation = -1;
GLint opacityLocation = -1;
GLint reliefLocation = -1;
GLint woodPartLocation = -1, pegboxProfileLocation = -1;
Mesh cube;
Mesh neck;
Mesh fretPlate;
Mesh hemisphere;
Mesh soundboard;
Mesh soundHoleEdge;
Mesh pegboxPlate;
Mesh tuningShaft;
Mesh tuningBall;
Mesh bodyRibs;
Mesh strings;

void drawPart(const glm::mat4 &vp, const glm::mat4 &root, const Mesh &mesh, const glm::vec3 &offset,
              const glm::vec3 &scale, const glm::vec3 &color, bool relief = false,
              float specularStrength = 0.0f, float shininess = 32.0f, bool metallic = false,
              WoodPart woodPart = WoodPart::None) {
    glm::mat4 local = glm::translate(glm::mat4(1.0f), offset);
    local = glm::scale(local, scale);
    const glm::mat4 model = root * local;
    const glm::mat4 mvp = vp * model;
    glUniformMatrix4fv(mvpLocation, 1, GL_FALSE, glm::value_ptr(mvp));
    if (specularStrength > 0.0f || woodPart != WoodPart::None) {
        const glm::mat3 normalMatrix = glm::transpose(glm::inverse(glm::mat3(model)));
        glUniformMatrix4fv(modelLocation, 1, GL_FALSE, glm::value_ptr(model));
        glUniformMatrix3fv(normalMatrixLocation, 1, GL_FALSE, glm::value_ptr(normalMatrix));
    }
    glUniform3fv(colorLocation, 1, glm::value_ptr(color));
    glUniform1i(reliefLocation, relief ? 1 : 0);
    glUniform1f(specularStrengthLocation, specularStrength);
    glUniform1f(shininessLocation, shininess);
    glUniform1i(metallicLocation, metallic ? 1 : 0);
    glUniform1i(woodPartLocation, static_cast<int>(woodPart));
    mesh.draw();
}

void drawWoodPart(const glm::mat4 &vp, const glm::mat4 &root, const Mesh &mesh,
                  const glm::vec3 &offset, const glm::vec3 &scale, WoodPart part) {
    drawPart(vp, root, mesh, offset, scale, neckColor, false, 0.0f, 32.0f, false, part);
}

void drawStrings(const glm::mat4 &vp, const glm::mat4 &root) {
    const GLboolean wasBlendEnabled = glIsEnabled(GL_BLEND);
    GLboolean previousDepthMask = GL_TRUE;
    GLint previousSrcRgb = 0, previousDstRgb = 0, previousSrcAlpha = 0, previousDstAlpha = 0;
    GLint previousEquationRgb = 0, previousEquationAlpha = 0;
    glGetBooleanv(GL_DEPTH_WRITEMASK, &previousDepthMask);
    glGetIntegerv(GL_BLEND_SRC_RGB, &previousSrcRgb);
    glGetIntegerv(GL_BLEND_DST_RGB, &previousDstRgb);
    glGetIntegerv(GL_BLEND_SRC_ALPHA, &previousSrcAlpha);
    glGetIntegerv(GL_BLEND_DST_ALPHA, &previousDstAlpha);
    glGetIntegerv(GL_BLEND_EQUATION_RGB, &previousEquationRgb);
    glGetIntegerv(GL_BLEND_EQUATION_ALPHA, &previousEquationAlpha);
    glEnable(GL_BLEND);
    glBlendEquationSeparate(GL_FUNC_ADD, GL_FUNC_ADD);
    glBlendFuncSeparate(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    glDepthMask(GL_FALSE);
    glUniform1f(opacityLocation, stringOpacity);
    drawPart(vp, root, strings, glm::vec3(0.0f), glm::vec3(1.0f), stringColor);
    glUniform1f(opacityLocation, 1.0f);
    glDepthMask(previousDepthMask);
    glBlendFuncSeparate(previousSrcRgb, previousDstRgb, previousSrcAlpha, previousDstAlpha);
    glBlendEquationSeparate(previousEquationRgb, previousEquationAlpha);
    if (!wasBlendEnabled) glDisable(GL_BLEND);
}
}

Lute::Lute(const glm::vec3 &pos, float scale) : position(pos), rotation(0.0f), size(scale) {
    static std::mt19937 generator(std::random_device{}());
    std::uniform_real_distribution<float> angle(0.0f, pi);
    for (float &headAngle : tuningHeadAngles)
        headAngle = angle(generator);
}

bool Lute::initialize() {
    if (program) return true;
    program = createProgram();
    if (!program) return false;
    mvpLocation = glGetUniformLocation(program, "uMVP");
    modelLocation = glGetUniformLocation(program, "uModel");
    normalMatrixLocation = glGetUniformLocation(program, "uNormalMatrix");
    cameraPositionLocation = glGetUniformLocation(program, "uCameraPosition");
    specularStrengthLocation = glGetUniformLocation(program, "uSpecularStrength");
    shininessLocation = glGetUniformLocation(program, "uShininess");
    metallicLocation = glGetUniformLocation(program, "uMetallic");
    colorLocation = glGetUniformLocation(program, "uColor");
    opacityLocation = glGetUniformLocation(program, "uOpacity");
    reliefLocation = glGetUniformLocation(program, "uRelief");
    woodPartLocation = glGetUniformLocation(program, "uWoodPart");
    pegboxProfileLocation = glGetUniformLocation(program, "uPegboxProfile");
    GLint previousVao = 0, previousBuffer = 0;
    glGetIntegerv(GL_VERTEX_ARRAY_BINDING, &previousVao);
    glGetIntegerv(GL_ARRAY_BUFFER_BINDING, &previousBuffer);
    cube = createCube();
    neck = createNeck();
    fretPlate = createFretPlate();
    pegboxPlate = createPegboxPlate();
    tuningShaft = createTuningShaft();
    tuningBall = createSphere();
    hemisphere = createHemisphere();
    bodyRibs = createBodyRibs();
    soundboard = createSoundboard(false);
    soundHoleEdge = createSoundboard(true);
    strings = createStrings();
    glBindVertexArray(static_cast<GLuint>(previousVao));
    glBindBuffer(GL_ARRAY_BUFFER, static_cast<GLuint>(previousBuffer));
    return true;
}

void Lute::shutdown() {
    strings.destroy();
    tuningBall.destroy();
    tuningShaft.destroy();
    bodyRibs.destroy();
    pegboxPlate.destroy();
    soundHoleEdge.destroy();
    soundboard.destroy();
    hemisphere.destroy();
    cube.destroy();
    neck.destroy();
    fretPlate.destroy();
    if (program) glDeleteProgram(program);
    program = 0;
    mvpLocation = colorLocation = reliefLocation = -1;
    opacityLocation = -1;
    modelLocation = normalMatrixLocation = cameraPositionLocation = -1;
    specularStrengthLocation = shininessLocation = -1;
    metallicLocation = -1;
    woodPartLocation = pegboxProfileLocation = -1;
}

void Lute::draw(const glm::mat4 &vp, const glm::vec3 &cameraPosition) const {
    if (!program) return;
    glm::mat4 root(1.0f);
    root = glm::translate(root, position);
    root = glm::rotate(root, glm::radians(rotation.x), glm::vec3(1, 0, 0));
    root = glm::rotate(root, glm::radians(rotation.y), glm::vec3(0, 1, 0));
    root = glm::rotate(root, glm::radians(rotation.z), glm::vec3(0, 0, 1));
    root = glm::scale(root, glm::vec3(size));

    GLint previousProgram = 0, previousVao = 0;
    glGetIntegerv(GL_CURRENT_PROGRAM, &previousProgram);
    glGetIntegerv(GL_VERTEX_ARRAY_BINDING, &previousVao);
    glUseProgram(program);
    glUniform1f(opacityLocation, 1.0f);
    glUniform3fv(cameraPositionLocation, 1, glm::value_ptr(cameraPosition));
    const float cheekAngle = glm::radians(cheekTiltDegrees);
    glUniform2f(pegboxProfileLocation,
                cheekOffset - cheekWidth * 0.5f / std::cos(cheekAngle) + 0.002f,
                std::tan(cheekAngle));
    const glm::vec3 bodyOffset(0.0f, bodyRadius * (1.0f - bodyStretch), 0.0f);
    drawPart(vp, root, hemisphere, bodyOffset,
             glm::vec3(bodyRadius, bodyRadius * bodyStretch, bodyRadius), bodyColor, false, 0.42f);
    drawPart(vp, root, bodyRibs, bodyOffset, glm::vec3(1.0f), bodyColor, true, 0.42f);
    drawPart(vp, root, hemisphere, bodyOffset + glm::vec3(0, 0, -0.025f),
             glm::vec3(0.65f, bodyRadius * bodyStretch - 0.05f, 0.65f),
             glm::vec3(0.12f, 0.065f, 0.025f));
    drawPart(vp, root, soundboard, bodyOffset, glm::vec3(bodyRadius),
             glm::vec3(0.86f, 0.67f, 0.40f), false, 0.30f, 32.0f);
    drawPart(vp, root, soundHoleEdge, bodyOffset, glm::vec3(bodyRadius),
             glm::vec3(0.38f, 0.22f, 0.10f));
    drawPart(vp, root, cube, bodyOffset + glm::vec3(0.0f, -0.48f, 0.025f),
             glm::vec3(0.42f, 0.10f, 0.05f), glm::vec3(0.32f, 0.17f, 0.08f));
    drawWoodPart(vp, root, neck, glm::vec3(0, (neckBottom + neckTop) * 0.5f, 0),
                 glm::vec3(1.0f, neckLength, 1.0f), WoodPart::Neck);
    constexpr float jointStart = neckTop - 0.02f;
    drawWoodPart(vp, root, cube, glm::vec3(0.0f, (jointStart + neckJointEnd) * 0.5f, -0.013f),
                 glm::vec3(pegboxWidth, neckJointEnd - jointStart, 0.026f), WoodPart::NeckJoint);
    constexpr int fretCount = 8;
    constexpr float fingerboardStart = 0.70f;
    constexpr float fingerboardEnd = neckTop;
    for (int fret = 1; fret <= fretCount; ++fret) {
        const float y =
            fingerboardStart + (fingerboardEnd - fingerboardStart) * fret / (fretCount + 1);
        const float neckT = (y - neckBottom) / neckLength;
        const float radius = glm::mix(lowerNeckRadius, upperNeckRadius, neckT);
        const float plateRadius = radius + 0.003f;
        drawPart(vp, root, fretPlate, glm::vec3(0.0f, y, 0.0015f),
                 glm::vec3(plateRadius, 0.0035f, plateRadius), glm::vec3(0.96f, 0.90f, 0.72f));
    }
    for (int side = -1; side <= 1; side += 2) {
        glm::mat4 cheekRoot = glm::translate(root, glm::vec3(side * cheekOffset, 1.885f, 0.0f));
        cheekRoot = glm::rotate(cheekRoot, glm::radians(side * cheekTiltDegrees),
                                glm::vec3(0.0f, 1.0f, 0.0f));
        drawWoodPart(vp, cheekRoot, cube, glm::vec3(0.0f, 0.0f, -pegboxLength * 0.5f),
                     glm::vec3(cheekWidth, 0.09f, pegboxLength),
                     side > 0 ? WoodPart::RightCheek : WoodPart::LeftCheek);
    }
    drawWoodPart(vp, root, pegboxPlate, glm::vec3(0.0f, 1.84f, 0.0f), glm::vec3(1.0f),
                 WoodPart::PegboxPlate);
    constexpr int shaftCount = stringCount;
    constexpr float shaftOverhang = 0.009f * tuningPegScale;
    constexpr float alternatingExtension = 0.040f * tuningPegScale;
    for (int shaft = 1; shaft <= shaftCount; ++shaft) {
        const float distance = pegboxLength * shaft / (shaftCount + 1);
        const float outerHalfWidth = cheekOffset - distance * std::tan(cheekAngle) +
                                     cheekWidth * 0.5f / std::cos(cheekAngle);
        const float extendedSide = shaft % 2 == 1 ? -1.0f : 1.0f;
        drawPart(vp, root, tuningShaft,
                 glm::vec3(extendedSide * alternatingExtension * 0.5f, shaftHeight, -distance),
                 glm::vec3(2.0f * (outerHalfWidth + shaftOverhang) + alternatingExtension,
                           shaftRadius, shaftRadius),
                 shaftColor, false, 0.65f, 48.0f, true);
        const float tipX = extendedSide * (outerHalfWidth + shaftOverhang + alternatingExtension -
                                           0.004f * tuningPegScale);
        glm::mat4 headRoot = glm::translate(root, glm::vec3(tipX, shaftHeight, -distance));
        headRoot = glm::rotate(headRoot, tuningHeadAngles[shaft - 1], glm::vec3(1, 0, 0));
        for (int lobe = -1; lobe <= 1; lobe += 2) {
            drawPart(vp, headRoot, tuningBall,
                     glm::vec3(0.0f, lobe * 0.011f * tuningPegScale, 0.0f),
                     glm::vec3(0.016f * tuningPegScale), shaftColor, false, 0.65f, 48.0f, true);
        }
    }
    drawStrings(vp, root);
    glBindVertexArray(static_cast<GLuint>(previousVao));
    glUseProgram(static_cast<GLuint>(previousProgram));
}
