#include "background.h"
#include "ShaderProgram.h"
#include "stb_image.h"
#include <glad/glad.h>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <array>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <limits>
#include <random>
#include <string>
#include <vector>
#include <algorithm>

namespace {
constexpr float floorHeight = -2.45f;
constexpr float curtainHeight = 13.44f;
constexpr float floorWidth = 13.0f * 1.41421356f;
constexpr float floorDepth = floorWidth;
constexpr float floorCenterZ = 2.2f;
constexpr float floorBack = -2.45f;
constexpr float floorFront = floorCenterZ + floorDepth * 0.5f;
constexpr float patternCenterZ = 0.9f;
constexpr float patternHalfSize = 3.0f;
constexpr int floorRows = 64;
constexpr GLsizei floorIndexCount = 6 * floorRows;
GLuint vao = 0, vbo = 0, ebo = 0, floorTexture = 0, curtainTexture = 0;
float floorTextureMean = 0.5f;
GLsizei indexCount = 0;

bool loadGrayscaleTexture(GLuint &texture, const char *path, GLint wrap, float *mean = nullptr) {
    int width = 0, height = 0, channels = 0;
    unsigned char *data = stbi_load(path, &width, &height, &channels, 1);
    if (!data) {
        std::cerr << "Failed to load texture: " << path << '\n';
        return false;
    }
    std::vector<unsigned char> pixels(data, data + static_cast<size_t>(width) * height);
    stbi_image_free(data);
    if (mean) {
        std::uint64_t total = 0;
        for (unsigned char value : pixels) total += value;
        *mean = static_cast<float>(double(total)/(255.0*pixels.size()));
    }

    GLint previousTexture = 0, previousAlignment = 0;
    glGetIntegerv(GL_TEXTURE_BINDING_2D,&previousTexture);
    glGetIntegerv(GL_UNPACK_ALIGNMENT,&previousAlignment);
    glGenTextures(1,&texture);
    if (!texture) return false;
    glBindTexture(GL_TEXTURE_2D,texture);
    glPixelStorei(GL_UNPACK_ALIGNMENT,1);
    glTexImage2D(GL_TEXTURE_2D,0,GL_R8,width,height,
                 0,GL_RED,GL_UNSIGNED_BYTE,pixels.data());
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,wrap);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,wrap);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
    glGenerateMipmap(GL_TEXTURE_2D);
    GLint uploadedWidth = 0;
    glGetTexLevelParameteriv(GL_TEXTURE_2D,0,GL_TEXTURE_WIDTH,&uploadedWidth);
    glPixelStorei(GL_UNPACK_ALIGNMENT,previousAlignment);
    glBindTexture(GL_TEXTURE_2D,static_cast<GLuint>(previousTexture));
    return uploadedWidth == width;
}

struct Vertex {
    glm::vec3 point;
    glm::vec3 normal;
    glm::vec2 uv;
    float material;
    float occlusion = 1.0f;
};

struct MeshBuilder {
    std::vector<Vertex> vertices;
    std::vector<unsigned int> indices;

    void quad(const glm::vec3 &a, const glm::vec3 &b, const glm::vec3 &c,
              const glm::vec3 &d, float material) {
        const glm::vec3 normal = glm::normalize(glm::cross(b - a, c - a));
        const glm::vec2 extent(glm::length(b - a), glm::length(d - a));
        const unsigned int first = static_cast<unsigned int>(vertices.size());
        vertices.insert(vertices.end(), {{a, normal, {0, 0}, material},
            {b, normal, {extent.x, 0}, material}, {c, normal, extent, material},
            {d, normal, {0, extent.y}, material}});
        indices.insert(indices.end(), {first, first + 1, first + 2, first, first + 2, first + 3});
    }

    template <typename Surface>
    void grid(int columns, int rows, float material, Surface surface, bool reverse = false,
              const glm::vec2 &uvScale = glm::vec2(1.0f)) {
        const unsigned int first = static_cast<unsigned int>(vertices.size());
        for (int row = 0; row <= rows; ++row) {
            const float v = float(row) / rows;
            for (int column = 0; column <= columns; ++column) {
                const float u = float(column) / columns;
                const glm::vec3 du = surface(u + 0.0005f, v) - surface(u - 0.0005f, v);
                const glm::vec3 dv = surface(u, v + 0.0005f) - surface(u, v - 0.0005f);
                const glm::vec3 normal = glm::normalize(glm::cross(du, dv)) * (reverse ? -1.0f : 1.0f);
                vertices.push_back({surface(u, v), normal, glm::vec2(u, v) * uvScale, material});
            }
        }
        for (int row = 0; row < rows; ++row) {
            for (int column = 0; column < columns; ++column) {
                const unsigned int a = first + row * (columns + 1) + column;
                const unsigned int b = a + 1, c = b + columns + 1, d = a + columns + 1;
                if (reverse) indices.insert(indices.end(), {a, c, b, a, d, c});
                else indices.insert(indices.end(), {a, b, c, a, c, d});
            }
        }
    }

};

constexpr int curtainFoldCount = 24;
constexpr int curtainCurveSegments = 1;
constexpr int curtainColumns = curtainFoldCount * curtainCurveSegments * 36;
constexpr int curtainRows = 24;
constexpr float curtainTopWidthRatio = 0.96f;

struct CurtainFold {
    float depth;
    float curl;
    float flare;
    float skew;
    float release;
};

struct CurtainEdge {
    float x;
    float lean;
    float bend;

    float position(float hanging) const {
        const float squared = hanging * hanging;
        return x + 3.0f * squared * (1.0f - hanging) * bend + squared * hanging * lean;
    }
};

const std::array<glm::vec2, 3 * curtainCurveSegments + 1> relaxedFold{{
    {0.0f, 0.0f}, {0.30f, 0.0f}, {0.70f, 1.0f}, {1.0f, 1.0f}
}};

const std::array<glm::vec2, 3 * curtainCurveSegments + 1> curledFold{{
    {0.0f, 0.0f}, {1.50f, 0.0f}, {-0.50f, 1.0f}, {1.0f, 1.0f}
}};

struct CurtainPattern {
    std::array<CurtainFold, curtainFoldCount> folds;
    std::array<CurtainEdge, curtainFoldCount + 1> edges;
    std::array<float, curtainRows + 1> depthScales{};
    float widthScale = 1.0f;
    double clothLength = 0.0;

    glm::vec3 rawPoint(float u, float v) const {
        u = glm::clamp(u, 0.0f, 1.0f);
        v = glm::clamp(v, 0.0f, 1.0f);
        const float coordinate = u * curtainFoldCount;
        const int index = glm::min(static_cast<int>(coordinate), curtainFoldCount - 1);
        const float curve = (coordinate - index) * curtainCurveSegments;
        const int segment = glm::min(static_cast<int>(curve), curtainCurveSegments - 1);
        const float t = curve - segment, s = 1.0f - t;
        const float hanging = 1.0f - v;
        const float drape = hanging * hanging;
        const CurtainFold &fold = folds[index];
        const float curl = fold.curl * (1.0f - fold.release * drape * (3.0f - 2.0f * hanging));
        std::array<glm::vec2, 4> control;
        for (int i = 0; i < 4; ++i)
            control[i] = glm::mix(relaxedFold[3 * segment + i], curledFold[3 * segment + i], curl);
        glm::vec2 profile = control[0] * (s * s * s) + control[1] * (3.0f * s * s * t) +
            control[2] * (3.0f * s * t * t) + control[3] * (t * t * t);
        constexpr float doubleTurn = 12.56637061f;
        const float roundedDepth = t - std::sin(doubleTurn * t) / doubleTurn;
        const float rounding = glm::smoothstep(1.20f, 1.40f, control[1].x);
        profile.y = glm::mix(profile.y, roundedDepth, rounding);
        profile.x += fold.skew * (0.3f + 0.7f * drape) * 4.0f * profile.x * (1.0f - profile.x);
        const float left = edges[index].position(hanging);
        const float right = edges[index + 1].position(hanging);
        const float sign = index % 2 == 0 ? 1.0f : -1.0f;
        const CurtainFold &next = folds[(index + 1) % curtainFoldCount];
        const float front = sign * fold.depth * (1.0f + fold.flare * drape);
        const float back = -sign * next.depth * (1.0f + next.flare * drape);
        return {glm::mix(left, right, profile.x), floorHeight + 0.025f + v * curtainHeight,
                -1.75f + glm::mix(front, back, profile.y)};
    }

    static float referenceDepthScale(float v) {
        const float hanging = 1.0f - v;
        return 1.0f - 0.12f * hanging * hanging * (3.0f - 2.0f * hanging);
    }

    static float widthRatio(float v) {
        const float hanging = 1.0f - glm::clamp(v, 0.0f, 1.0f);
        const float release = hanging * hanging * (3.0f - 2.0f * hanging);
        return glm::mix(curtainTopWidthRatio, 1.0f, release);
    }

    double measureClothLength() const {
        std::vector<glm::dvec2> segments((curtainRows + 1) * curtainColumns);
        double shortest = std::numeric_limits<double>::max(), deepest = 0.0;
        for (int row = 0; row <= curtainRows; ++row) {
            const float v = float(row) / curtainRows;
            const double depth = referenceDepthScale(v);
            glm::vec3 previous = rawPoint(0, v);
            double length = 0.0, depthLength = 0.0;
            for (int column = 0; column < curtainColumns; ++column) {
                const glm::vec3 point = rawPoint(float(column + 1) / curtainColumns, v);
                const glm::dvec2 delta(double(point.x) - previous.x, depth * (double(point.z) - previous.z));
                segments[row * curtainColumns + column] = delta * delta;
                length += glm::length(delta);
                depthLength += std::abs(delta.y);
                previous = point;
            }
            shortest = glm::min(shortest, length);
            deepest = glm::max(deepest, depthLength);
        }
        const double target = glm::max(shortest, deepest * 1.01);
        if (target == shortest) return target;
        double maximumScale = 1.0;
        for (int row = 0; row <= curtainRows; ++row) {
            double horizontalLength = 0.0;
            for (int column = 0; column < curtainColumns; ++column)
                horizontalLength += std::sqrt(segments[row * curtainColumns + column].x);
            double low = 0.0, high = target / horizontalLength;
            for (int iteration = 0; iteration < 24; ++iteration) {
                const double scale = (low + high) * 0.5;
                double length = 0.0;
                for (int column = 0; column < curtainColumns; ++column) {
                    const glm::dvec2 &delta = segments[row * curtainColumns + column];
                    length += std::sqrt(scale * scale * delta.x + delta.y);
                }
                if (length < target) low = scale;
                else high = scale;
            }
            maximumScale = glm::max(maximumScale, (low + high) * 0.5);
        }
        return target / maximumScale;
    }

    void preserveLength(double restLength) {
        std::vector<glm::dvec2> segments((curtainRows + 1) * curtainColumns);
        std::array<double, curtainRows + 1> depthLengths{};
        double maximumHorizontalLength = 0.0;
        for (int row = 0; row <= curtainRows; ++row) {
            const float v = float(row) / curtainRows;
            const double width = widthRatio(v);
            glm::vec3 previous = rawPoint(0, v);
            double horizontalLength = 0.0;
            for (int column = 0; column < curtainColumns; ++column) {
                const glm::vec3 point = rawPoint(float(column + 1) / curtainColumns, v);
                const glm::dvec2 delta(width * (double(point.x) - previous.x), double(point.z) - previous.z);
                segments[row * curtainColumns + column] = delta * delta;
                horizontalLength += std::abs(delta.x);
                depthLengths[row] += std::abs(delta.y);
                previous = point;
            }
            maximumHorizontalLength = glm::max(maximumHorizontalLength, horizontalLength);
        }
        widthScale = static_cast<float>(glm::min(1.0, restLength * 0.98 / maximumHorizontalLength));
        for (int row = 0; row <= curtainRows; ++row) {
            double low = 0.0, high = restLength / depthLengths[row];
            for (int iteration = 0; iteration < 24; ++iteration) {
                const double depth = (low + high) * 0.5;
                double length = 0.0;
                for (int column = 0; column < curtainColumns; ++column) {
                    const glm::dvec2 &delta = segments[row * curtainColumns + column];
                    length += std::sqrt(double(widthScale) * widthScale * delta.x + depth * depth * delta.y);
                }
                if (length < restLength) low = depth;
                else high = depth;
            }
            depthScales[row] = static_cast<float>((low + high) * 0.5);
        }
        clothLength = restLength;
    }

    glm::vec3 point(float u, float v) const {
        v = glm::clamp(v, 0.0f, 1.0f);
        glm::vec3 result = rawPoint(u, v);
        const float coordinate = v * curtainRows;
        const int row = glm::min(static_cast<int>(coordinate), curtainRows - 1);
        const float depth = glm::mix(depthScales[row], depthScales[row + 1], coordinate - row);
        result.x *= widthScale * widthRatio(v);
        result.z = -1.75f + (result.z + 1.75f) * depth;
        return result;
    }
};

CurtainPattern makeCurtainPattern(std::uint64_t seed) {
    std::seed_seq sequence{static_cast<std::uint32_t>(seed), static_cast<std::uint32_t>(seed >> 32)};
    std::mt19937 random(sequence);
    const auto sample = [&](float low, float high) {
        return std::uniform_real_distribution<float>(low, high)(random);
    };
    CurtainPattern profile;
    std::array<float, curtainFoldCount> widths;
    float totalWidth = 0.0f;
    float foldWidth = 1.0f;
    for (int i = 0; i < curtainFoldCount; ++i) {
        if (i % 2 == 0) foldWidth = sample(0.45f, 2.0f);
        widths[i] = foldWidth * sample(0.9f, 1.1f);
        totalWidth += widths[i];
        profile.folds[i] = {sample(0.28f, 0.50f), sample(0.82f, 1.0f),
                            sample(-0.15f, 0.05f), sample(-0.12f, 0.12f), sample(0.52f, 0.72f)};
    }
    profile.edges[0] = {-floorWidth * 0.5f, 0.0f, 0.0f};
    for (int i = 0; i < curtainFoldCount; ++i)
        profile.edges[i + 1] = {profile.edges[i].x + floorWidth * widths[i] / totalWidth,
                                0.0f, 0.0f};
    profile.edges.back() = {floorWidth * 0.5f, 0.0f, 0.0f};
    for (int i = 1; i < curtainFoldCount; ++i) {
        const float width = glm::min(profile.edges[i].x - profile.edges[i - 1].x,
                                      profile.edges[i + 1].x - profile.edges[i].x);
        profile.edges[i].lean = width * sample(-0.30f, 0.30f);
        profile.edges[i].bend = width * sample(-0.40f, 0.40f);
    }
    const double restLength = profile.measureClothLength();
    for (int i = 0; i < curtainFoldCount; ++i) {
        CurtainFold &fold = profile.folds[i];
        const bool layered = (i / 2) % 3 == 1;
        const float variation = (fold.curl - 0.82f) / 0.18f;
        fold.curl = layered ? glm::mix(1.16f, 1.28f, variation) : glm::mix(0.82f, 0.92f, variation);
        fold.release *= layered ? 0.16f : 0.30f;
    }
    for (CurtainEdge &edge : profile.edges) {
        edge.lean *= 0.5f;
        edge.bend *= 0.35f;
    }
    profile.preserveLength(restLength);
    for (int attempt = 0; profile.widthScale < 0.9999f && attempt < 8; ++attempt) {
        for (CurtainFold &fold : profile.folds) fold.curl = glm::mix(0.86f, fold.curl, 0.85f);
        profile.preserveLength(restLength);
    }
    return profile;
}

constexpr int clothColumns = 144;
constexpr int clothRows = 32;
constexpr int clothStride = clothColumns + 1;
constexpr int curtainMeshColumns = clothColumns * 3;
constexpr int curtainMeshRows = clothRows * 2;

struct ClothParticle {
    glm::vec3 position;
    glm::vec3 previous;
    float weight = 1.0f;
};

struct ClothLink {
    int a, b;
    float length, compliance;
    float lambda = 0.0f;
    bool tensionOnly = false;
};

struct CurtainProfile {
    std::vector<ClothParticle> particles;
    std::vector<int> pins;
    std::vector<float> occlusion;
    std::array<float, clothColumns> stripLengths{};
    double clothLength = 0.0;

    glm::vec3 point(float u, float v) const {
        const float x = glm::clamp(u, 0.0f, 1.0f) * clothColumns;
        const float y = glm::clamp(v, 0.0f, 1.0f) * clothRows;
        const int column = glm::min(static_cast<int>(x), clothColumns - 1);
        const int row = glm::min(static_cast<int>(y), clothRows - 1);
        const float t = x - column, s = y - row;
        const auto curve = [&](int r) {
            const auto get = [&](int c) { return particles[r * clothStride + glm::clamp(c, 0, clothColumns)].position; };
            const glm::vec3 b = get(column), c = get(column + 1);
            const glm::vec3 a = column ? get(column - 1) : 2.0f * b - c;
            const glm::vec3 d = column + 1 < clothColumns ? get(column + 2) : 2.0f * c - b;
            return 0.5f * ((2.0f * b) + (c - a) * t +
                (2.0f * a - 5.0f * b + 4.0f * c - d) * t * t +
                (-a + 3.0f * b - 3.0f * c + d) * t * t * t);
        };
        glm::vec3 result;
        if (s == 0.0f) result = curve(row);
        else if (s == 1.0f) result = curve(row + 1);
        else {
            const glm::vec3 b = curve(row), c = curve(row + 1);
            const glm::vec3 a = row ? curve(row - 1) : 2.0f * b - c;
            const glm::vec3 d = row + 1 < clothRows ? curve(row + 2) : 2.0f * c - b;
            result = 0.5f * ((2.0f * b) + (c - a) * s +
                (2.0f * a - 5.0f * b + 4.0f * c - d) * s * s +
                (-a + 3.0f * b - 3.0f * c + d) * s * s * s);
        }
        result.x = glm::clamp(result.x, -floorWidth * 0.5f, floorWidth * 0.5f);
        result.y = glm::max(result.y, floorHeight + 0.001f);
        return result;
    }

    float shade(float u, float v) const {
        const float x = glm::clamp(u, 0.0f, 1.0f) * clothColumns;
        const float y = glm::clamp(v, 0.0f, 1.0f) * clothRows;
        const int c = glm::min(static_cast<int>(x), clothColumns - 1);
        const int r = glm::min(static_cast<int>(y), clothRows - 1);
        const int i = r * clothStride + c;
        return glm::mix(glm::mix(occlusion[i], occlusion[i + 1], x - c),
            glm::mix(occlusion[i + clothStride], occlusion[i + clothStride + 1], x - c), y - r);
    }
};

#ifdef _MSC_VER
#pragma optimize("gt", on)
#endif

void projectClothLink(ClothLink &link, ClothParticle *particles, float inverseStepSquared) {
    ClothParticle &a = particles[link.a], &b = particles[link.b];
    const float dx = a.position.x - b.position.x;
    const float dy = a.position.y - b.position.y;
    const float dz = a.position.z - b.position.z;
    const float distance = std::sqrt(dx * dx + dy * dy + dz * dz);
    const float weight = a.weight + b.weight;
    if (distance < 0.000001f || weight == 0.0f) return;
    const float alpha = link.compliance * inverseStepSquared;
    float change = (link.length - distance - alpha * link.lambda) / (weight + alpha);
    if (link.tensionOnly && link.lambda + change > 0.0f) change = -link.lambda;
    link.lambda += change;
    const float moveA = a.weight * change / distance;
    const float moveB = b.weight * change / distance;
    a.position.x += dx * moveA; a.position.y += dy * moveA; a.position.z += dz * moveA;
    b.position.x -= dx * moveB; b.position.y -= dy * moveB; b.position.z -= dz * moveB;
}

void settleCloth(CurtainProfile &cloth, const CurtainPattern &pattern) {
    cloth.clothLength = pattern.clothLength;
    cloth.particles.resize(clothStride * (clothRows + 1));
    std::array<glm::vec3, curtainColumns + 1> section;
    std::array<double, curtainColumns + 1> lengths;
    std::array<double, clothColumns + 1> material;
    for (int column = 0; column <= clothColumns; ++column)
        material[column] = cloth.clothLength * column / clothColumns;
    const auto placeRow = [&](int row) {
        const float v = float(row) / clothRows;
        lengths[0] = 0.0;
        for (int column = 0; column <= curtainColumns; ++column) {
            section[column] = pattern.point(float(column) / curtainColumns, v);
            if (column) lengths[column] = lengths[column - 1] + glm::length(glm::dvec3(section[column] - section[column - 1]));
        }
        int segment = 1;
        for (int column = 0; column <= clothColumns; ++column) {
            const double target = lengths.back() * material[column] / cloth.clothLength;
            while (segment < curtainColumns && lengths[segment] < target) ++segment;
            const float t = static_cast<float>((target - lengths[segment - 1]) / (lengths[segment] - lengths[segment - 1]));
            const glm::vec3 p = glm::mix(section[segment - 1], section[segment], t);
            cloth.particles[row * clothStride + column] = {p, p, 1.0f};
        }
    };
    placeRow(clothRows);
    std::array<float, clothStride> headingDepth;
    for (int column = 0; column <= clothColumns; ++column)
        headingDepth[column] = cloth.particles[clothRows * clothStride + column].position.z + 1.75f;
    float low = 0.1f, high = 3.0f;
    for (int iteration = 0; iteration < 24; ++iteration) {
        const float depth = (low + high) * 0.5f;
        for (int column = 0; column <= clothColumns; ++column) {
            ClothParticle &particle = cloth.particles[clothRows * clothStride + column];
            particle.position.z = -1.75f + headingDepth[column] * depth;
        }
        double length = 0.0;
        glm::vec3 previous = cloth.point(0.0f, 1.0f);
        for (int column = 1; column <= curtainMeshColumns; ++column) {
            const glm::vec3 p = cloth.point(float(column) / curtainMeshColumns, 1.0f);
            length += glm::length(glm::dvec3(p) - glm::dvec3(previous));
            previous = p;
        }
        if (length < cloth.clothLength) low = depth;
        else high = depth;
    }
    material[0] = 0.0;
    for (int column = 0; column < clothColumns; ++column) {
        glm::vec3 previous = cloth.point(float(column) / clothColumns, 1.0f);
        float length = 0.0f;
        for (int sample = 1; sample <= 3; ++sample) {
            const glm::vec3 p = cloth.point((column + float(sample) / 3.0f) / clothColumns, 1.0f);
            length += glm::length(p - previous);
            previous = p;
        }
        cloth.stripLengths[column] = length;
        material[column + 1] = material[column] + length;
    }
    const float vertical = curtainHeight / clothRows;
    for (int row = 0; row < clothRows; ++row) {
        for (int column = 0; column <= clothColumns; ++column) {
            glm::vec3 p = cloth.particles[clothRows * clothStride + column].position;
            p.y = floorHeight + 0.025f + row * vertical;
            cloth.particles[row * clothStride + column] = {p, p, 1.0f};
        }
    }
    for (int column = 0; column <= clothColumns; ++column) {
        const int index = clothRows * clothStride + column;
        cloth.particles[index].previous = cloth.particles[index].position;
        cloth.particles[index].weight = 0.0f;
        cloth.pins.push_back(index);
    }
    std::array<float, clothColumns> restChords;
    for (int column = 0; column < clothColumns; ++column)
        restChords[column] = glm::length(cloth.particles[column + 1].position - cloth.particles[column].position);
    std::vector<ClothLink> stretch, shear, bending, tethers;
    stretch.reserve(cloth.particles.size() * 2);
    shear.reserve(cloth.particles.size() * 2);
    bending.reserve(cloth.particles.size() * 2);
    tethers.reserve(cloth.particles.size() * 2);
    for (int row = 0; row <= clothRows; ++row) {
        for (int column = 0; column <= clothColumns; ++column) {
            const int i = row * clothStride + column;
            const float horizontal = restChords[glm::min(column, clothColumns - 1)];
            const float diagonal = std::sqrt(horizontal * horizontal + vertical * vertical);
            if (column < clothColumns) stretch.push_back({i, i + 1, horizontal, 0.0f});
            if (row < clothRows) stretch.push_back({i, i + clothStride, vertical, 0.0f});
            if (column < clothColumns && row < clothRows) {
                shear.push_back({i, i + clothStride + 1, diagonal, 0.000002f});
                shear.push_back({i + 1, i + clothStride, diagonal, 0.000002f});
            }
            if (column + 2 <= clothColumns) {
                const float heading = glm::mix(0.65f, 1.0f,
                    glm::smoothstep(float(clothRows - 5), float(clothRows), float(row)));
                const float initialLength = glm::length(cloth.particles[i + 2].position - cloth.particles[i].position);
                bending.push_back({i, i + 2, glm::mix(horizontal + restChords[column + 1], initialLength, heading),
                    glm::mix(0.002f, 0.00002f, heading)});
            }
            if (row + 2 <= clothRows) bending.push_back({i, i + 2 * clothStride, 2.0f * vertical, 0.00005f});
            if (row == clothRows) continue;
            tethers.push_back({i, clothRows * clothStride + column, (clothRows - row) * vertical, 0.0f, 0.0f, true});
        }
    }
    constexpr float timeStep = 1.0f / 90.0f;
    constexpr float inverseStepSquared = 1.0f / (timeStep * timeStep);
    ClothParticle *particles = cloth.particles.data();
    const int particleCount = static_cast<int>(cloth.particles.size());
    const auto reset = [](std::vector<ClothLink> &links) {
        ClothLink *data = links.data();
        const int count = static_cast<int>(links.size());
        for (int i = 0; i < count; ++i) data[i].lambda = 0.0f;
    };
    const auto solve = [&](std::vector<ClothLink> &links, bool reverse) {
        ClothLink *data = links.data();
        const int count = static_cast<int>(links.size());
        if (reverse) for (int i = count - 1; i >= 0; --i) projectClothLink(data[i], particles, inverseStepSquared);
        else for (int i = 0; i < count; ++i) projectClothLink(data[i], particles, inverseStepSquared);
    };
    for (int step = 0; step < 160; ++step) {
        for (int i = 0; i < particleCount; ++i) {
            ClothParticle &particle = particles[i];
            if (particle.weight == 0.0f) continue;
            const glm::vec3 current = particle.position;
            particle.position.x += (current.x - particle.previous.x) * 0.92f;
            particle.position.y += (current.y - particle.previous.y) * 0.92f;
            particle.position.z += (current.z - particle.previous.z) * 0.92f;
            particle.position.y -= 9.81f * timeStep * timeStep;
            particle.previous = current;
        }
        reset(stretch); reset(shear); reset(bending); reset(tethers);
        for (int iteration = 0; iteration < 5; ++iteration) {
            const bool reverse = (step + iteration) % 2 != 0;
            solve(bending, reverse);
            solve(shear, reverse);
            solve(tethers, reverse);
            solve(stretch, reverse);
            for (int i = 0; i < particleCount; ++i) {
                ClothParticle &particle = particles[i];
                if (particle.weight == 0.0f) continue;
                particle.position.y = glm::max(particle.position.y, floorHeight + 0.025f);
                particle.position.x = glm::clamp(particle.position.x, -floorWidth * 0.5f, floorWidth * 0.5f);
                particle.position.z = glm::clamp(particle.position.z, -2.35f, -0.85f);
            }
        }
    }
    for (int iteration = 0; iteration < 64; ++iteration) {
        if (iteration % 8 == 0) {
            for (auto &link : stretch) {
                if (link.b != link.a + 1) continue;
                const int row = link.a / clothStride, column = link.a % clothStride;
                const float v = float(row) / clothRows;
                glm::vec3 previous = particles[link.a].position;
                float arc = 0.0f;
                for (int sample = 1; sample <= 3; ++sample) {
                    const glm::vec3 p = cloth.point((column + float(sample) / 3.0f) / clothColumns, v);
                    arc += glm::length(p - previous);
                    previous = p;
                }
                const float chord = glm::length(particles[link.b].position - particles[link.a].position);
                link.length = cloth.stripLengths[column] * chord / glm::max(arc, 0.00001f);
            }
        }
        reset(stretch);
        solve(stretch, iteration % 2 != 0);
    }
    cloth.occlusion.resize(cloth.particles.size(), 1.0f);
    for (int row = 0; row <= clothRows; ++row) {
        for (int column = 0; column <= clothColumns; ++column) {
            const int index = row * clothStride + column;
            const glm::vec3 p = cloth.particles[index].position;
            const glm::vec3 tangent = cloth.particles[row * clothStride + glm::min(column + 1, clothColumns)].position -
                cloth.particles[row * clothStride + glm::max(column - 1, 0)].position;
            glm::vec3 normal = glm::normalize(glm::vec3(-tangent.z, 0.0f, tangent.x));
            if (normal.z < 0.0f) normal = -normal;
            float horizon[2] = {};
            for (int offset = -12; offset <= 12; ++offset) {
                const int other = column + offset;
                if (std::abs(offset) < 2 || other < 0 || other > clothColumns) continue;
                const glm::vec3 delta = cloth.particles[row * clothStride + other].position - p;
                const float distance = glm::length(delta);
                if (distance < 0.0001f || distance > 1.2f) continue;
                const float blocking = glm::max(0.0f, glm::dot(normal, delta) / distance) * (1.0f - distance / 1.2f);
                horizon[offset > 0] = glm::max(horizon[offset > 0], blocking);
            }
            cloth.occlusion[index] = 1.0f - 0.28f * (horizon[0] + horizon[1]);
        }
    }
}

#ifdef _MSC_VER
#pragma optimize("", on)
#endif

CurtainProfile makeCurtainProfile(std::uint64_t seed) {
    CurtainProfile profile;
    settleCloth(profile, makeCurtainPattern(seed));
    return profile;
}

const CurtainProfile &curtainProfile() {
    static const CurtainProfile profile = [] {
        const auto time = static_cast<std::uint64_t>(std::chrono::high_resolution_clock::now().time_since_epoch().count());
        std::random_device random;
        return makeCurtainProfile(time ^ (static_cast<std::uint64_t>(random()) << 32) ^ random());
    }();
    return profile;
}

MeshBuilder createScene(const CurtainProfile &curtain = curtainProfile()) {
    MeshBuilder mesh;
    mesh.vertices.reserve(16 + (curtainMeshColumns + 1) * (curtainMeshRows + 1));
    mesh.indices.reserve(24 + 6 * curtainMeshColumns * curtainMeshRows);
    mesh.grid(1, floorRows, 2.0f, [](float u, float v) {
        return glm::vec3((u - 0.5f) * floorWidth, floorHeight,
                         floorBack + v * (floorFront - floorBack));
    }, true, glm::vec2(1.0f, (floorFront - floorBack) / floorDepth));
    const float wallTop = floorHeight + curtainHeight + 0.08f;
    const float left = -floorWidth * 0.5f, right = floorWidth * 0.5f;
    const float back = floorBack;
    const float front = floorFront;
    mesh.quad({left,floorHeight,back}, {right,floorHeight,back},
              {right,wallTop,back}, {left,wallTop,back}, 0.0f);
    const auto sideWall = [&](const glm::vec3 &a, const glm::vec3 &b, const glm::vec3 &d) {
        mesh.grid(floorRows, 1, 0.0f, [=](float u, float v) { return a + (b - a) * u + (d - a) * v; },
                  false, glm::vec2(glm::length(b - a), glm::length(d - a)));
    };
    sideWall({left,floorHeight,front}, {left,floorHeight,back}, {left,wallTop,front});
    sideWall({right,floorHeight,back}, {right,floorHeight,front}, {right,wallTop,back});
    const size_t firstCurtainVertex = mesh.vertices.size();
    mesh.grid(curtainMeshColumns, curtainMeshRows, 1.0f,
              [&](float u, float v) { return curtain.point(u, v); },
              false, glm::vec2(floorWidth / 13.0f, 1.0f));
    for (int row = 0; row <= curtainMeshRows; ++row) {
        float clothDistance = 0.0f;
        for (int column = 0; column <= curtainMeshColumns; ++column) {
            const size_t index = firstCurtainVertex + row * (curtainMeshColumns + 1) + column;
            Vertex &vertex = mesh.vertices[index];
            if (column) clothDistance += glm::length(vertex.point - mesh.vertices[index - 1].point);
            vertex.uv = glm::vec2(clothDistance / 2.4f, -float(row) * curtainHeight / (curtainMeshRows * 3.0f));
            vertex.occlusion = curtain.shade(float(column) / curtainMeshColumns, float(row) / curtainMeshRows);
        }
    }
    return mesh;
}

}

Background::Background(const glm::vec3 &pos) : position(pos) {}

bool Background::initialize() {
    if (vao) return true;
    if (!loadGrayscaleTexture(floorTexture,"assets/marble_stains.png",GL_CLAMP_TO_EDGE,&floorTextureMean) ||
        !loadGrayscaleTexture(curtainTexture,"assets/curtain_damask.png",GL_REPEAT)) {
        shutdown();
        return false;
    }
    const MeshBuilder mesh = createScene();
    GLint previousVao = 0, previousBuffer = 0;
    glGetIntegerv(GL_VERTEX_ARRAY_BINDING,&previousVao);
    glGetIntegerv(GL_ARRAY_BUFFER_BINDING,&previousBuffer);
    glGenVertexArrays(1,&vao);
    glGenBuffers(1,&vbo);
    glGenBuffers(1,&ebo);
    if (!vao || !vbo || !ebo) { shutdown(); return false; }
    glBindVertexArray(vao);
    glBindBuffer(GL_ARRAY_BUFFER,vbo);
    glBufferData(GL_ARRAY_BUFFER,mesh.vertices.size()*sizeof(Vertex),mesh.vertices.data(),GL_STATIC_DRAW);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER,ebo);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER,mesh.indices.size()*sizeof(unsigned int),mesh.indices.data(),GL_STATIC_DRAW);
    glVertexAttribPointer(0,3,GL_FLOAT,GL_FALSE,sizeof(Vertex),reinterpret_cast<const void *>(offsetof(Vertex,point)));
    glVertexAttribPointer(1,3,GL_FLOAT,GL_FALSE,sizeof(Vertex),reinterpret_cast<const void *>(offsetof(Vertex,normal)));
    glVertexAttribPointer(2,2,GL_FLOAT,GL_FALSE,sizeof(Vertex),reinterpret_cast<const void *>(offsetof(Vertex,uv)));
    glVertexAttribPointer(3,1,GL_FLOAT,GL_FALSE,sizeof(Vertex),reinterpret_cast<const void *>(offsetof(Vertex,material)));
    glVertexAttribPointer(4,1,GL_FLOAT,GL_FALSE,sizeof(Vertex),reinterpret_cast<const void *>(offsetof(Vertex,occlusion)));
    for (GLuint attribute=0; attribute<5; ++attribute) glEnableVertexAttribArray(attribute);
    glBindVertexArray(static_cast<GLuint>(previousVao));
    glBindBuffer(GL_ARRAY_BUFFER,static_cast<GLuint>(previousBuffer));
    indexCount = static_cast<GLsizei>(mesh.indices.size());
    return true;
}

void Background::shutdown() {
    if (floorTexture) glDeleteTextures(1,&floorTexture);
    if (curtainTexture) glDeleteTextures(1,&curtainTexture);
    if (ebo) glDeleteBuffers(1,&ebo);
    if (vbo) glDeleteBuffers(1,&vbo);
    if (vao) glDeleteVertexArrays(1,&vao);
    vao = vbo = ebo = floorTexture = curtainTexture = 0;
    indexCount = 0;
    floorTextureMean = 0.5f;
}

void Background::draw(ShaderProgram *shader, bool withFloor) const {
    if (!vao) return;
    GLint previousVao = 0, previousActiveTexture = 0, previousTexture = 0, previousCurtainTexture = 0;
    glGetIntegerv(GL_VERTEX_ARRAY_BINDING,&previousVao);
    glGetIntegerv(GL_ACTIVE_TEXTURE,&previousActiveTexture);
    glActiveTexture(GL_TEXTURE0);
    glGetIntegerv(GL_TEXTURE_BINDING_2D,&previousTexture);
    glBindTexture(GL_TEXTURE_2D,floorTexture);
    glActiveTexture(GL_TEXTURE2);
    glGetIntegerv(GL_TEXTURE_BINDING_2D,&previousCurtainTexture);
    glBindTexture(GL_TEXTURE_2D,curtainTexture);
    glUseProgram(shader->program);
    glUniform1i(glGetUniformLocation(shader->program,"floorTexture"),0);
    glUniform1i(glGetUniformLocation(shader->program,"curtainTexture"),2);
    glUniform1f(glGetUniformLocation(shader->program,"floorTextureMean"),floorTextureMean);
    glUniform3f(glGetUniformLocation(shader->program,"floorPattern"),0.0f,patternCenterZ,patternHalfSize);
    shader->setMaterial(0.35f,96.0f,false);
    shader->setModelMat(glm::translate(glm::mat4(1.0f),position));
    glBindVertexArray(vao);
    const GLsizei skipped = withFloor ? 0 : floorIndexCount;
    glDrawElements(GL_TRIANGLES,indexCount-skipped,GL_UNSIGNED_INT,reinterpret_cast<const void *>(skipped*sizeof(unsigned int)));
    glBindVertexArray(static_cast<GLuint>(previousVao));
    glBindTexture(GL_TEXTURE_2D,static_cast<GLuint>(previousCurtainTexture));
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D,static_cast<GLuint>(previousTexture));
    glActiveTexture(static_cast<GLenum>(previousActiveTexture));
}
