#include "pipe_bundle.h"

#include <glad/glad.h>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <iostream>
#include <limits>

namespace {
GLuint program = 0, vao = 0, vbo = 0, ebo = 0;
GLint mvpLocation = -1, modelLocation = -1, colorLocation = -1, rimColorLocation = -1;
GLint cameraPositionLocation = -1, specularStrengthLocation = -1;
GLint radiusToLengthLocation = -1, holesLocation = -1, cutHolesLocation = -1;
GLsizei pipeIndexCount = 0, bandIndexCount = 0;
size_t pipeVertexCount = 0;
constexpr int radialSegments = 32;
constexpr float bandRadiusScale = 1.20f;
constexpr float bandContactRadiusScale = 1.12f;
constexpr std::array<float, 6> woodTones{{1.0f, 0.94f, 1.03f, 0.90f, 0.98f, 0.95f}};
const std::array<glm::vec2, 7> holes{{{-0.38f, 0.34f},
                                      {-0.23f, 0.26f},
                                      {-0.13f, 0.28f},
                                      {0.13f, 0.26f},
                                      {0.225f, 0.25f},
                                      {0.32f, 0.24f},
                                      {0.415f, 0.23f}}};

struct Vertex {
    glm::vec3 position;
    glm::vec3 normal;
    float inner;
    float holeOffset = 0.0f;
};

struct Mesh {
    std::vector<Vertex> vertices;
    std::vector<unsigned int> indices;
};

Mesh meshData;

void appendTube(Mesh &mesh, float innerRadius, int axialSegments) {
    constexpr int segments = radialSegments;
    constexpr float twoPi = 6.28318530718f;
    const auto surface = [&](float radiusA, float zA, float radiusB, float zB, float normalZ,
                             float radialSign, float inner, int rows) {
        const unsigned int first = static_cast<unsigned int>(mesh.vertices.size());
        for (int row = 0; row <= rows; ++row) {
            const float t = static_cast<float>(row) / rows;
            for (int i = 0; i <= segments; ++i) {
                const float angle = twoPi * i / segments;
                const glm::vec3 radial(std::cos(angle), std::sin(angle), 0.0f);
                const glm::vec3 normal = radial * radialSign + glm::vec3(0, 0, normalZ);
                mesh.vertices.push_back(
                    {radial * glm::mix(radiusA, radiusB, t) + glm::vec3(0, 0, glm::mix(zA, zB, t)),
                     normal, inner});
            }
        }
        for (int row = 0; row < rows; ++row) {
            for (int i = 0; i < segments; ++i) {
                const unsigned int a = first + row * (segments + 1) + i;
                const unsigned int b = a + segments + 1;
                mesh.indices.insert(mesh.indices.end(), {a, a + 1, b, a + 1, b + 1, b});
            }
        }
    };
    surface(1.0f, -0.5f, 1.0f, 0.5f, 0.0f, 1.0f, 0.0f, axialSegments);
    surface(innerRadius, 0.5f, innerRadius, -0.5f, 0.0f, -1.0f, 1.0f, 1);
    surface(1.0f, 0.5f, innerRadius, 0.5f, 1.0f, 0.0f, 0.0f, 1);
    surface(innerRadius, -0.5f, 1.0f, -0.5f, -1.0f, 0.0f, 0.0f, 1);
}

Mesh createPipe() {
    constexpr float innerRadius = 0.62f;
    constexpr float twoPi = 6.28318530718f;
    Mesh mesh;
    appendTube(mesh, innerRadius, 16);
    constexpr int holeSegments = 24;
    for (const glm::vec2 &hole : holes) {
        const unsigned int first = static_cast<unsigned int>(mesh.vertices.size());
        for (int i = 0; i <= holeSegments; ++i) {
            const float angle = twoPi * i / holeSegments;
            const float x = hole.y * std::cos(angle);
            const float offset = hole.y * std::sin(angle);
            const glm::vec3 normal(-std::cos(angle), 0.0f, -std::sin(angle));
            mesh.vertices.push_back(
                {glm::vec3(x, std::sqrt(1.0f - x * x), hole.x), normal, 2.0f, offset});
            mesh.vertices.push_back(
                {glm::vec3(x, std::sqrt(innerRadius * innerRadius - x * x), hole.x), normal, 2.0f,
                 offset});
        }
        for (unsigned int i = 0; i < holeSegments; ++i) {
            const unsigned int a = first + 2 * i, b = a + 2;
            mesh.indices.insert(mesh.indices.end(), {a, a + 1, b, b, a + 1, b + 1});
        }
    }
    return mesh;
}

struct Cylinder {
    glm::dvec3 center{0.0};
    glm::dmat3 rotation{1.0};
    std::array<glm::dvec3, radialSegments> ring;
    glm::dvec3 halfAxis, extent{0.0};
    double radius = 0.0, halfLength = 0.0;
};

struct PlacedPipe {
    std::array<Cylinder, 2> cylinders;
};

Cylinder makeCylinder(double radius, double length, const glm::dmat3 &rotation) {
    Cylinder cylinder;
    cylinder.radius = radius;
    cylinder.halfLength = length * 0.5;
    cylinder.rotation = rotation;
    cylinder.halfAxis = rotation[2] * cylinder.halfLength;
    for (int i = 0; i < radialSegments; ++i) {
        const double angle = 6.283185307179586 * i / radialSegments;
        cylinder.ring[i] = radius * (rotation[0] * std::cos(angle) + rotation[1] * std::sin(angle));
        cylinder.extent = glm::max(cylinder.extent, glm::abs(cylinder.ring[i]));
    }
    cylinder.extent += glm::abs(cylinder.halfAxis);
    return cylinder;
}

glm::dvec3 support(const Cylinder &cylinder, const glm::dvec3 &direction) {
    const double x = glm::dot(direction, cylinder.rotation[0]);
    const double y = glm::dot(direction, cylinder.rotation[1]);
    const int index =
        static_cast<int>(std::llround(std::atan2(y, x) * radialSegments / 6.283185307179586));
    return cylinder.center + cylinder.ring[(index + radialSegments) % radialSegments] +
           (glm::dot(direction, cylinder.halfAxis) >= 0.0 ? cylinder.halfAxis : -cylinder.halfAxis);
}

glm::dvec3 reduceSimplex(std::array<glm::dvec3, 4> &points, int &count) {
    glm::dvec3 closest = points[0];
    double best = glm::dot(closest, closest);
    unsigned int mask = 1;
    const auto consider = [&](const glm::dvec3 &point, unsigned int vertices) {
        const double distance = glm::dot(point, point);
        if (distance < best) {
            best = distance;
            closest = point;
            mask = vertices;
        }
    };
    for (int i = 0; i < count; ++i) {
        consider(points[i], 1u << i);
        for (int j = i + 1; j < count; ++j) {
            const glm::dvec3 edge = points[j] - points[i];
            const double length = glm::dot(edge, edge);
            if (length > 1e-24) {
                const double t = glm::clamp(-glm::dot(points[i], edge) / length, 0.0, 1.0);
                consider(points[i] + edge * t, (1u << i) | (1u << j));
            }
            for (int k = j + 1; k < count; ++k) {
                const glm::dvec3 side = points[k] - points[i];
                const double dot = glm::dot(edge, side), sideLength = glm::dot(side, side);
                const double determinant = length * sideLength - dot * dot;
                if (determinant <= 1e-24) continue;
                const double a = -glm::dot(points[i], edge), b = -glm::dot(points[i], side);
                const double u = (a * sideLength - b * dot) / determinant;
                const double v = (b * length - a * dot) / determinant;
                if (u >= 0.0 && v >= 0.0 && u + v <= 1.0)
                    consider(points[i] + edge * u + side * v, (1u << i) | (1u << j) | (1u << k));
            }
        }
    }
    if (count == 4) {
        const glm::dmat3 basis(points[1] - points[0], points[2] - points[0], points[3] - points[0]);
        if (std::abs(glm::determinant(basis)) > 1e-20) {
            const glm::dvec3 weights = glm::inverse(basis) * -points[0];
            if (weights.x >= 0.0 && weights.y >= 0.0 && weights.z >= 0.0 &&
                weights.x + weights.y + weights.z <= 1.0)
                return glm::dvec3(0.0);
        }
    }
    int retained = 0;
    for (int i = 0; i < count; ++i)
        if (mask & (1u << i)) points[retained++] = points[i];
    count = retained;
    return closest;
}

double separation(const Cylinder &a, const Cylinder &b) {
    const auto difference = [&](const glm::dvec3 &direction) {
        return support(a, direction) - support(b, -direction);
    };
    glm::dvec3 direction = a.center - b.center;
    if (glm::dot(direction, direction) < 1e-20) direction = glm::dvec3(0, 1, 0);
    std::array<glm::dvec3, 4> simplex;
    simplex[0] = difference(direction);
    int count = 1;
    glm::dvec3 closest = simplex[0];
    for (int iteration = 0; iteration < 64; ++iteration) {
        const double distance = glm::dot(closest, closest);
        if (distance < 1e-20) return 0.0;
        const glm::dvec3 point = difference(-closest);
        if (distance - glm::dot(closest, point) <= 1e-13) return std::sqrt(distance);
        bool duplicate = false;
        for (int i = 0; i < count; ++i)
            duplicate |= glm::dot(point - simplex[i], point - simplex[i]) < 1e-24;
        if (duplicate) return std::sqrt(distance);
        simplex[count++] = point;
        closest = reduceSimplex(simplex, count);
    }
    return glm::length(closest);
}

void movePipe(PlacedPipe &pipe, const glm::dvec3 &center) {
    for (Cylinder &cylinder : pipe.cylinders)
        cylinder.center = center;
}

bool collides(const PlacedPipe &pipe, const std::vector<PlacedPipe> &placed, double clearance) {
    for (const PlacedPipe &other : placed)
        for (const Cylinder &a : pipe.cylinders) {
            for (const Cylinder &b : other.cylinders) {
                const glm::dvec3 bounds = a.extent + b.extent + glm::dvec3(clearance);
                if (glm::any(glm::greaterThan(glm::abs(a.center - b.center), bounds))) continue;
                if (separation(a, b) < clearance) return true;
            }
        }
    return false;
}

double restHeight(PlacedPipe pipe, const std::vector<PlacedPipe> &placed, double clearance) {
    const double floor = std::max(pipe.cylinders[0].extent.y, pipe.cylinders[1].extent.y);
    double high = floor;
    for (const PlacedPipe &other : placed)
        for (const Cylinder &shape : other.cylinders)
            high = std::max(high, shape.center.y + shape.extent.y + floor + 0.02);
    glm::dvec3 center = pipe.cylinders[0].center;
    const double step = std::max(0.001, pipe.cylinders[0].radius * 0.5);
    while (high > floor) {
        double low = std::max(floor, high - step);
        center.y = low;
        movePipe(pipe, center);
        if (collides(pipe, placed, clearance)) {
            for (int iteration = 0; iteration < 22; ++iteration) {
                center.y = (low + high) * 0.5;
                movePipe(pipe, center);
                if (collides(pipe, placed, clearance))
                    low = center.y;
                else
                    high = center.y;
            }
            return high;
        }
        high = low;
    }
    return floor;
}

std::vector<PlacedPipe> placePipes(const std::vector<PipeBundle::Pipe> &pipes, double sleeveLength,
                                   double gap) {
    constexpr std::array<double, 6> offsets{{-0.006, 0.008, -0.003, 0.004, -0.007, 0.006}};
    constexpr std::array<double, 6> yaw{{0, 0, 0, -0.4, -0.2, 0.3}};
    constexpr std::array<double, 6> pitch{{0, 0, 0, 0.15, -0.10, 0.20}};
    constexpr std::array<double, 6> roll{{-2, 1, -2, 2, -1, 3}};
    std::vector<PlacedPipe> placed;
    size_t bottomCount = 1;
    while (bottomCount * (bottomCount + 1) / 2 < pipes.size())
        ++bottomCount;
    const double clearance = std::max(gap, 0.0) + 0.000003;
    size_t first = 0, previous = 0;
    for (size_t row = bottomCount; row > 0 && first < pipes.size(); --row) {
        const size_t count = std::min(row, pipes.size() - first);
        for (size_t i = 0; i < count; ++i) {
            const size_t index = first + i, style = index % offsets.size();
            glm::dmat4 orientation(1.0);
            if (first > 0) {
                orientation =
                    glm::rotate(orientation, glm::radians(yaw[style]), glm::dvec3(0, 1, 0));
                orientation =
                    glm::rotate(orientation, glm::radians(pitch[style]), glm::dvec3(1, 0, 0));
            }
            orientation = glm::rotate(orientation, glm::radians(roll[style]), glm::dvec3(0, 0, 1));
            PlacedPipe pipe{
                {makeCylinder(pipes[index].radius, pipes[index].length, glm::dmat3(orientation)),
                 makeCylinder(pipes[index].radius * bandContactRadiusScale, sleeveLength,
                              glm::dmat3(orientation))}};
            glm::dvec3 center(0, std::max(pipe.cylinders[0].extent.y, pipe.cylinders[1].extent.y),
                              offsets[style]);
            if (first == 0)
                center.y = pipe.cylinders[1].extent.y * bandRadiusScale / bandContactRadiusScale;
            if (first == 0 && i > 0) {
                double low = placed.back().cylinders[0].center.x;
                double high = low + placed.back().cylinders[1].extent.x +
                              pipe.cylinders[1].extent.x + clearance + 0.02;
                for (int iteration = 0; iteration < 26; ++iteration) {
                    center.x = (low + high) * 0.5;
                    movePipe(pipe, center);
                    if (collides(pipe, placed, clearance))
                        low = center.x;
                    else
                        high = center.x;
                }
                center.x = high;
            } else if (first > 0) {
                const double left = placed[previous + i].cylinders[0].center.x;
                const double right = placed[previous + i + 1].cylinders[0].center.x;
                const auto heightAt = [&](double x) {
                    glm::dvec3 candidate = center;
                    candidate.x = x;
                    movePipe(pipe, candidate);
                    return restHeight(pipe, placed, clearance);
                };
                int best = 0;
                double minimum = std::numeric_limits<double>::max();
                for (int sample = 0; sample <= 8; ++sample) {
                    const double height = heightAt(glm::mix(left, right, sample / 8.0));
                    if (height < minimum) {
                        minimum = height;
                        best = sample;
                    }
                }
                double low = glm::mix(left, right, std::max(best - 1, 0) / 8.0);
                double high = glm::mix(left, right, std::min(best + 1, 8) / 8.0);
                constexpr double ratio = 0.6180339887498948;
                double x1 = high - ratio * (high - low), x2 = low + ratio * (high - low);
                double y1 = heightAt(x1), y2 = heightAt(x2);
                for (int iteration = 0; iteration < 24; ++iteration) {
                    if (y1 < y2) {
                        high = x2;
                        x2 = x1;
                        y2 = y1;
                        x1 = high - ratio * (high - low);
                        y1 = heightAt(x1);
                    } else {
                        low = x1;
                        x1 = x2;
                        y1 = y2;
                        x2 = low + ratio * (high - low);
                        y2 = heightAt(x2);
                    }
                }
                center.x = (low + high) * 0.5;
                center.y = heightAt(center.x);
            }
            movePipe(pipe, center);
            placed.push_back(pipe);
        }
        previous = first;
        first += count;
    }
    if (!placed.empty()) {
        for (PlacedPipe &pipe : placed) {
            const Cylinder &body = pipe.cylinders[0];
            pipe.cylinders[1] =
                makeCylinder(body.radius * bandRadiusScale, sleeveLength, body.rotation);
            pipe.cylinders[1].center = body.center;
        }
        double left = std::numeric_limits<double>::max(), right = -left;
        for (size_t i = 0; i < std::min(bottomCount, placed.size()); ++i) {
            const Cylinder &band = placed[i].cylinders[1];
            left = std::min(left, band.center.x - band.extent.x);
            right = std::max(right, band.center.x + band.extent.x);
        }
        for (PlacedPipe &pipe : placed)
            movePipe(pipe, pipe.cylinders[0].center - glm::dvec3((left + right) * 0.5, 0, 0));
    }
    return placed;
}

float contactShade(const glm::dvec3 &point, const glm::dvec3 &normal, size_t owner,
                   const std::vector<PlacedPipe> &placed) {
    double visibility = 1.0;
    const double reach = placed[owner].cylinders[0].radius * 1.25;
    for (size_t i = 0; i < placed.size(); ++i) {
        if (i == owner) continue;
        double occlusion = 0.0;
        for (const Cylinder &shape : placed[i].cylinders) {
            const glm::dvec3 local = glm::transpose(shape.rotation) * (point - shape.center);
            const double radial = glm::length(glm::dvec2(local));
            const glm::dvec2 distance(radial - shape.radius, std::abs(local.z) - shape.halfLength);
            const double outside = glm::length(glm::max(distance, glm::dvec2(0.0))) +
                                   std::min(std::max(distance.x, distance.y), 0.0);
            if (outside >= reach) continue;
            const double factor = std::min(1.0, shape.radius / std::max(radial, 1e-12));
            const glm::dvec3 nearest(local.x * factor, local.y * factor,
                                     glm::clamp(local.z, -shape.halfLength, shape.halfLength));
            glm::dvec3 toward = shape.rotation * (nearest - local);
            if (glm::dot(toward, toward) < 1e-14)
                toward = shape.rotation * (glm::dvec3(0, 0, nearest.z) - local);
            const double facing =
                std::max(glm::dot(normal, toward / std::max(glm::length(toward), 1e-12)), 0.0);
            const double proximity = 1.0 - glm::clamp(outside / reach, 0.0, 1.0);
            occlusion = std::max(occlusion, facing * proximity * proximity);
        }
        visibility *= 1.0 - 0.70 * occlusion;
    }
    return static_cast<float>(std::max(visibility, 0.30));
}

glm::mat4 cylinderModel(const Cylinder &shape) {
    glm::mat4 frame(shape.rotation);
    frame[3] = glm::vec4(glm::vec3(shape.center), 1.0f);
    return glm::scale(frame,
                      glm::vec3(static_cast<float>(shape.radius), static_cast<float>(shape.radius),
                                static_cast<float>(2.0 * shape.halfLength)));
}

GLuint compileShader(GLenum type, const char *source) {
    const GLuint shader = glCreateShader(type);
    if (!shader) return 0;
    glShaderSource(shader, 1, &source, nullptr);
    glCompileShader(shader);
    GLint ok = GL_FALSE;
    glGetShaderiv(shader, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        char log[2048] = {};
        glGetShaderInfoLog(shader, sizeof(log), nullptr, log);
        std::cerr << "PipeBundle shader error: " << log << '\n';
        glDeleteShader(shader);
        return 0;
    }
    return shader;
}
}

struct PipeBundle::Layout {
    std::vector<Pipe> source;
    float bandLength = 0.0f, gap = 0.0f;
    std::vector<std::array<glm::mat4, 2>> models;
    std::vector<float> shades;
    GLuint shadeBuffer = 0;

    ~Layout() {
        if (shadeBuffer) glDeleteBuffers(1, &shadeBuffer);
    }
};

std::vector<std::weak_ptr<PipeBundle::Layout>> PipeBundle::layouts;

PipeBundle::PipeBundle(const glm::vec3 &pos) : position(pos) {}

bool PipeBundle::initialize() {
    if (program) return true;
    const char *vertexSource = R"(
        #version 330 core
        layout(location = 0) in vec3 aPosition;
        layout(location = 1) in vec3 aNormal;
        layout(location = 2) in float aInner;
        layout(location = 3) in float aHoleOffset;
        layout(location = 4) in float aContactShade;
        uniform mat4 uMVP;
        uniform mat4 uModel;
        uniform float uRadiusToLength;
        out vec3 vPosition;
        out vec3 vWorldPosition;
        out vec3 vNormal;
        out float vInner;
        out float vHoleWall;
        flat out int vEndFace;
        out float vContactShade;

        void main() {
            vPosition = aPosition;
            vPosition.z += aHoleOffset * uRadiusToLength;
            vWorldPosition = vec3(uModel * vec4(vPosition, 1.0));
            vec3 normal = aNormal;
            vHoleWall = step(1.5, aInner);
            if (vHoleWall > 0.5) normal.z /= uRadiusToLength;
            vNormal = transpose(inverse(mat3(uModel))) * normal;
            vInner = min(aInner, 1.0);
            vEndFace = aInner < 0.5 && abs(aNormal.z) > 0.5 ? 1 : 0;
            vContactShade = aContactShade;
            gl_Position = uMVP * vec4(vPosition, 1.0);
        }
    )";
    const char *fragmentSource = R"(
        #version 330 core
        in vec3 vPosition;
        in vec3 vWorldPosition;
        in vec3 vNormal;
        in float vInner;
        in float vHoleWall;
        flat in int vEndFace;
        in float vContactShade;
        uniform vec3 uColor;
        uniform vec3 uRimColor;
        uniform vec3 uCameraPosition;
        uniform float uSpecularStrength;
        uniform float uRadiusToLength;
        uniform vec2 uHoles[7];
        uniform bool uCutHoles;
        out vec4 FragColor;

        void main() {
            if (uCutHoles && vPosition.y > 0.0 && vHoleWall < 0.5) {
                for (int i = 0; i < 7; ++i) {
                    vec2 distance = vec2(vPosition.x, (vPosition.z - uHoles[i].x) / uRadiusToLength);
                    if (dot(distance, distance) < uHoles[i].y * uHoles[i].y) discard;
                }
            }
            vec3 normal = normalize(vNormal);
            if (!gl_FrontFacing) normal = -normal;
            vec3 lightDirection = normalize(vec3(-0.45, 0.8, 0.7));
            float diffuse = max(dot(normal, lightDirection), 0.0);
            float shade = (0.55 + 0.45 * diffuse) * mix(1.0, 0.28, vInner);
            vec3 materialColor = uCutHoles && vEndFace != 0 ? uRimColor : uColor;
            vec3 color = materialColor * shade;
            if (uSpecularStrength > 0.0 && vInner < 0.5) {
                vec3 glossLightDirection = normalize(vec3(-0.45, 0.8, -0.7));
                vec3 toCamera = uCameraPosition - vWorldPosition;
                vec3 viewDirection = toCamera / max(length(toCamera), 0.0001);
                vec3 halfVector = glossLightDirection + viewDirection;
                halfVector /= max(length(halfVector), 0.0001);
                float nDotL = max(dot(normal, glossLightDirection), 0.0);
                float nDotV = max(dot(normal, viewDirection), 0.0);
                float specular = pow(max(dot(normal, halfVector), 0.0), 32.0);
                color += vec3(1.0, 0.98, 0.94) * uSpecularStrength * specular * nDotL * step(0.0001, nDotV);
            }
            FragColor = vec4(color * vContactShade, 1.0);
        }
    )";
    const GLuint vertex = compileShader(GL_VERTEX_SHADER, vertexSource);
    const GLuint fragment = compileShader(GL_FRAGMENT_SHADER, fragmentSource);
    if (!vertex || !fragment) {
        if (vertex) glDeleteShader(vertex);
        if (fragment) glDeleteShader(fragment);
        return false;
    }
    program = glCreateProgram();
    if (!program) {
        glDeleteShader(vertex);
        glDeleteShader(fragment);
        return false;
    }
    glAttachShader(program, vertex);
    glAttachShader(program, fragment);
    glLinkProgram(program);
    glDeleteShader(vertex);
    glDeleteShader(fragment);
    GLint ok = GL_FALSE;
    glGetProgramiv(program, GL_LINK_STATUS, &ok);
    if (!ok) {
        char log[2048] = {};
        glGetProgramInfoLog(program, sizeof(log), nullptr, log);
        std::cerr << "PipeBundle link error: " << log << '\n';
        shutdown();
        return false;
    }
    mvpLocation = glGetUniformLocation(program, "uMVP");
    modelLocation = glGetUniformLocation(program, "uModel");
    colorLocation = glGetUniformLocation(program, "uColor");
    rimColorLocation = glGetUniformLocation(program, "uRimColor");
    cameraPositionLocation = glGetUniformLocation(program, "uCameraPosition");
    specularStrengthLocation = glGetUniformLocation(program, "uSpecularStrength");
    radiusToLengthLocation = glGetUniformLocation(program, "uRadiusToLength");
    holesLocation = glGetUniformLocation(program, "uHoles[0]");
    cutHolesLocation = glGetUniformLocation(program, "uCutHoles");
    meshData = createPipe();
    Mesh &mesh = meshData;
    pipeIndexCount = static_cast<GLsizei>(mesh.indices.size());
    pipeVertexCount = mesh.vertices.size();
    appendTube(mesh, 1.0f / bandRadiusScale, 12);
    bandIndexCount = static_cast<GLsizei>(mesh.indices.size()) - pipeIndexCount;
    GLint previousVao = 0, previousBuffer = 0;
    glGetIntegerv(GL_VERTEX_ARRAY_BINDING, &previousVao);
    glGetIntegerv(GL_ARRAY_BUFFER_BINDING, &previousBuffer);
    glGenVertexArrays(1, &vao);
    glGenBuffers(1, &vbo);
    glGenBuffers(1, &ebo);
    if (!vao || !vbo || !ebo) {
        shutdown();
        return false;
    }
    glBindVertexArray(vao);
    glBindBuffer(GL_ARRAY_BUFFER, vbo);
    glBufferData(GL_ARRAY_BUFFER, mesh.vertices.size() * sizeof(Vertex), mesh.vertices.data(),
                 GL_STATIC_DRAW);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, ebo);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, mesh.indices.size() * sizeof(unsigned int),
                 mesh.indices.data(), GL_STATIC_DRAW);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex),
                          reinterpret_cast<const void *>(offsetof(Vertex, position)));
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex),
                          reinterpret_cast<const void *>(offsetof(Vertex, normal)));
    glVertexAttribPointer(2, 1, GL_FLOAT, GL_FALSE, sizeof(Vertex),
                          reinterpret_cast<const void *>(offsetof(Vertex, inner)));
    glVertexAttribPointer(3, 1, GL_FLOAT, GL_FALSE, sizeof(Vertex),
                          reinterpret_cast<const void *>(offsetof(Vertex, holeOffset)));
    glEnableVertexAttribArray(0);
    glEnableVertexAttribArray(1);
    glEnableVertexAttribArray(2);
    glEnableVertexAttribArray(3);
    glEnableVertexAttribArray(4);
    glBindVertexArray(static_cast<GLuint>(previousVao));
    glBindBuffer(GL_ARRAY_BUFFER, static_cast<GLuint>(previousBuffer));
    return true;
}

void PipeBundle::shutdown() {
    for (const auto &entry : layouts) {
        if (const auto cached = entry.lock()) {
            if (cached->shadeBuffer) glDeleteBuffers(1, &cached->shadeBuffer);
            cached->shadeBuffer = 0;
        }
    }
    layouts.clear();
    if (ebo) glDeleteBuffers(1, &ebo);
    if (vbo) glDeleteBuffers(1, &vbo);
    if (vao) glDeleteVertexArrays(1, &vao);
    if (program) glDeleteProgram(program);
    program = vao = vbo = ebo = 0;
    mvpLocation = modelLocation = colorLocation = rimColorLocation = -1;
    cameraPositionLocation = specularStrengthLocation = -1;
    radiusToLengthLocation = holesLocation = cutHolesLocation = -1;
    pipeIndexCount = bandIndexCount = 0;
    pipeVertexCount = 0;
    meshData = Mesh{};
}

void PipeBundle::prepareLayout() const {
    bool matches = layout && layout->source.size() == pipes.size() &&
                   layout->bandLength == bandLength && layout->gap == gap;
    if (matches) {
        for (size_t i = 0; i < pipes.size(); ++i)
            matches &= pipes[i].length == layout->source[i].length &&
                       pipes[i].radius == layout->source[i].radius;
    }
    if (!matches) {
        auto prepared = std::make_shared<Layout>();
        prepared->source = pipes;
        prepared->bandLength = bandLength;
        prepared->gap = gap;
        std::vector<Pipe> valid;
        for (const Pipe &pipe : pipes)
            if (pipe.length > 0.0f && pipe.radius > 0.0f) valid.push_back(pipe);
        const auto placed = placePipes(valid, glm::max(bandLength, 0.001f), glm::max(gap, 0.0f));
        prepared->shades.reserve(placed.size() * meshData.vertices.size());
        for (size_t i = 0; i < placed.size(); ++i) {
            prepared->models.push_back(
                {cylinderModel(placed[i].cylinders[0]), cylinderModel(placed[i].cylinders[1])});
            for (size_t v = 0; v < meshData.vertices.size(); ++v) {
                const Vertex &vertex = meshData.vertices[v];
                if (vertex.inner > 0.5f) {
                    prepared->shades.push_back(1.0f);
                    continue;
                }
                const Cylinder &shape = placed[i].cylinders[v < pipeVertexCount ? 0 : 1];
                const glm::dvec3 scale(shape.radius, shape.radius, 2.0 * shape.halfLength);
                const glm::dvec3 point =
                    shape.center + shape.rotation * (glm::dvec3(vertex.position) * scale);
                const glm::dvec3 normal =
                    glm::normalize(shape.rotation * (glm::dvec3(vertex.normal) / scale));
                prepared->shades.push_back(contactShade(point, normal, i, placed));
            }
        }
        layout = std::move(prepared);
    }
    if (!layout->shadeBuffer && !layout->shades.empty()) {
        GLint previous = 0;
        glGetIntegerv(GL_ARRAY_BUFFER_BINDING, &previous);
        glGenBuffers(1, &layout->shadeBuffer);
        glBindBuffer(GL_ARRAY_BUFFER, layout->shadeBuffer);
        glBufferData(GL_ARRAY_BUFFER, layout->shades.size() * sizeof(float), layout->shades.data(),
                     GL_STATIC_DRAW);
        glBindBuffer(GL_ARRAY_BUFFER, static_cast<GLuint>(previous));
        layouts.erase(
            std::remove_if(layouts.begin(), layouts.end(),
                           [](const std::weak_ptr<Layout> &entry) { return entry.expired(); }),
            layouts.end());
        layouts.push_back(layout);
    }
}

void PipeBundle::draw(const glm::mat4 &viewProjection, const glm::vec3 &cameraPosition) const {
    if (!program) return;
    prepareLayout();
    if (!layout->shadeBuffer) return;
    glm::mat4 root = glm::translate(glm::mat4(1.0f), position);
    root = glm::rotate(root, glm::radians(rotation.x), glm::vec3(1, 0, 0));
    root = glm::rotate(root, glm::radians(rotation.y), glm::vec3(0, 1, 0));
    root = glm::rotate(root, glm::radians(rotation.z), glm::vec3(0, 0, 1));
    root = glm::scale(root, glm::vec3(glm::max(size, 0.001f)));
    GLint previousProgram = 0, previousVao = 0, previousBuffer = 0;
    glGetIntegerv(GL_CURRENT_PROGRAM, &previousProgram);
    glGetIntegerv(GL_VERTEX_ARRAY_BINDING, &previousVao);
    glGetIntegerv(GL_ARRAY_BUFFER_BINDING, &previousBuffer);
    glUseProgram(program);
    glUniform3fv(cameraPositionLocation, 1, glm::value_ptr(cameraPosition));
    glUniform3fv(rimColorLocation, 1, glm::value_ptr(rimColor));
    glBindVertexArray(vao);
    glBindBuffer(GL_ARRAY_BUFFER, layout->shadeBuffer);
    glUniform2fv(holesLocation, static_cast<GLsizei>(holes.size()), glm::value_ptr(holes[0]));
    const auto drawPart = [&](const glm::mat4 &model, const glm::vec3 &material, bool isBand) {
        const glm::mat4 mvp = viewProjection * model;
        glUniform3fv(colorLocation, 1, glm::value_ptr(material));
        glUniform1f(specularStrengthLocation, isBand ? 0.0f : 0.50f);
        glUniform1i(cutHolesLocation, isBand ? GL_FALSE : GL_TRUE);
        glUniform1f(radiusToLengthLocation,
                    glm::length(glm::vec3(model[0])) / glm::length(glm::vec3(model[2])));
        glUniformMatrix4fv(mvpLocation, 1, GL_FALSE, glm::value_ptr(mvp));
        glUniformMatrix4fv(modelLocation, 1, GL_FALSE, glm::value_ptr(model));
        const size_t offset = isBand ? pipeIndexCount * sizeof(unsigned int) : 0;
        glDrawElements(GL_TRIANGLES, isBand ? bandIndexCount : pipeIndexCount, GL_UNSIGNED_INT,
                       reinterpret_cast<const void *>(offset));
    };
    for (size_t i = 0; i < layout->models.size(); ++i) {
        const size_t offset = i * meshData.vertices.size() * sizeof(float);
        glVertexAttribPointer(4, 1, GL_FLOAT, GL_FALSE, sizeof(float),
                              reinterpret_cast<const void *>(offset));
        drawPart(root * layout->models[i][0], color * woodTones[i % woodTones.size()], false);
        drawPart(root * layout->models[i][1], bandColor, true);
    }
    glBindVertexArray(static_cast<GLuint>(previousVao));
    glBindBuffer(GL_ARRAY_BUFFER, static_cast<GLuint>(previousBuffer));
    glUseProgram(static_cast<GLuint>(previousProgram));
}
