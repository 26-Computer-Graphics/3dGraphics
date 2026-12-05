#include "compass.h"

#include <glad/glad.h>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <array>
#include <cmath>
#include <cstddef>
#include <initializer_list>
#include <iostream>
#include <limits>
#include <utility>
#include <vector>

namespace {
GLuint program = 0, vao = 0, vbo = 0;
GLint mvpLocation = -1, modelLocation = -1, colorLocation = -1, cameraLocation = -1;
constexpr float pi = 3.14159265359f;
constexpr float jointHeight = 0.44f, legLength = 1.0f, legOffset = 0.007f;
constexpr double riseDuration = 0.7, spinDuration = 1.6, lowerDuration = 0.7;

struct Vertex {
    glm::vec3 position;
    glm::vec3 normal;
    float shade = 1.0f;
};

struct Mesh {
    GLint first = 0;
    GLsizei count = 0;
};

Mesh cylinder, blade, point, collar, dome;
std::vector<Vertex> pickingVertices;

struct Part {
    Mesh mesh;
    glm::mat4 model;
    glm::vec3 color;
};

float halfOpeningAngle(float openingAngle) {
    return glm::radians(glm::clamp(openingAngle, 2.0f, 110.0f) * 0.5f);
}

std::array<Part, 8> parts(const Compass &compass) {
    std::array<Part, 8> result;
    size_t index = 0;
    const glm::mat4 joint = glm::translate(glm::mat4(1.0f), glm::vec3(0, jointHeight, 0));
    const float angle = halfOpeningAngle(compass.openingAngle);
    for (float side : {-1.0f, 1.0f}) {
        const glm::mat4 leg = glm::rotate(glm::translate(joint, glm::vec3(0, 0, side * legOffset)),
                                          side * angle, glm::vec3(0, 0, 1));
        result[index++] = {blade, leg, compass.color};
        result[index++] = {collar, leg, compass.color * 0.88f};
        result[index++] = {point, leg, compass.tipColor};
    }
    const glm::mat4 axle = glm::rotate(joint, pi * 0.5f, glm::vec3(1, 0, 0));
    result[index++] = {cylinder, glm::scale(axle, glm::vec3(0.148f, 0.055f, 0.148f)),
                       compass.color * 0.82f};
    const glm::mat4 cap =
        glm::rotate(glm::translate(joint, glm::vec3(0, 0, 0.0275f)), pi * 0.5f, glm::vec3(1, 0, 0));
    result[index] = {dome, glm::scale(cap, glm::vec3(0.062f, 0.034f, 0.062f)), compass.color};
    return result;
}

float ease(float t) {
    t = glm::clamp(t, 0.0f, 1.0f);
    return t * t * t * (t * (6.0f * t - 15.0f) + 10.0f);
}

void triangle(std::vector<Vertex> &vertices, const Vertex &a, const Vertex &b, const Vertex &c) {
    const glm::vec3 area = glm::cross(b.position - a.position, c.position - a.position);
    if (glm::dot(area, area) > 1.0e-16f) vertices.insert(vertices.end(), {a, b, c});
}

void face(std::vector<Vertex> &vertices, const glm::vec3 &a, const glm::vec3 &b, const glm::vec3 &c,
          const glm::vec3 &d, const std::array<float, 4> &shade = {1.0f, 1.0f, 1.0f, 1.0f}) {
    const glm::vec3 normal = glm::normalize(glm::cross(b - a, c - a));
    triangle(vertices, {a, normal, shade[0]}, {b, normal, shade[1]}, {c, normal, shade[2]});
    triangle(vertices, {a, normal, shade[0]}, {c, normal, shade[2]}, {d, normal, shade[3]});
}

Mesh lathe(std::vector<Vertex> &vertices, std::initializer_list<glm::vec2> outline) {
    Mesh mesh{static_cast<GLint>(vertices.size()), 0};
    const std::vector<glm::vec2> profile(outline);
    constexpr int segments = 40;
    for (size_t row = 0; row + 1 < profile.size(); ++row) {
        const glm::vec2 a = profile[row], b = profile[row + 1];
        const glm::vec2 slope = b - a;
        const auto vertex = [&](glm::vec2 p, float angle) {
            const float x = std::cos(angle), z = std::sin(angle);
            return Vertex{{p.x * x, p.y, p.x * z},
                          glm::normalize(glm::vec3(slope.y * x, -slope.x, slope.y * z))};
        };
        for (int segment = 0; segment < segments; ++segment) {
            const float start = 2.0f * pi * segment / segments;
            const float end = 2.0f * pi * (segment + 1) / segments;
            const Vertex p0 = vertex(a, start), p1 = vertex(b, start);
            const Vertex p2 = vertex(b, end), p3 = vertex(a, end);
            triangle(vertices, p0, p1, p2);
            triangle(vertices, p0, p2, p3);
        }
    }
    mesh.count = static_cast<GLsizei>(vertices.size()) - mesh.first;
    return mesh;
}

Mesh hemisphere(std::vector<Vertex> &vertices) {
    Mesh mesh{static_cast<GLint>(vertices.size()), 0};
    constexpr int rings = 16, segments = 40;
    const auto vertex = [&](int ring, int segment) {
        const float latitude = 0.5f * pi * ring / rings;
        const float longitude = 2.0f * pi * segment / segments;
        const float radius = ring == rings ? 0.0f : std::cos(latitude);
        const glm::vec3 position(radius * std::cos(longitude), std::sin(latitude),
                                 radius * std::sin(longitude));
        return Vertex{position, position};
    };
    for (int segment = 0; segment < segments; ++segment) {
        const Vertex a = vertex(0, segment), b = vertex(0, segment + 1);
        triangle(vertices, {{0, 0, 0}, {0, -1, 0}}, {a.position, {0, -1, 0}},
                 {b.position, {0, -1, 0}});
        for (int ring = 0; ring < rings; ++ring) {
            const Vertex p0 = vertex(ring, segment), p1 = vertex(ring + 1, segment);
            const Vertex p2 = vertex(ring + 1, segment + 1), p3 = vertex(ring, segment + 1);
            triangle(vertices, p0, p1, p2);
            triangle(vertices, p0, p2, p3);
        }
    }
    mesh.count = static_cast<GLsizei>(vertices.size()) - mesh.first;
    return mesh;
}

std::array<glm::vec3, 8> bevelRing(float y, float width, float depth) {
    const float bevel = glm::min(0.004f, glm::min(width, depth) * 0.4f);
    return {{{width - bevel, y, -depth},
             {width, y, -depth + bevel},
             {width, y, depth - bevel},
             {width - bevel, y, depth},
             {-width + bevel, y, depth},
             {-width, y, depth - bevel},
             {-width, y, -depth + bevel},
             {-width + bevel, y, -depth}}};
}

Mesh taperedBar(std::vector<Vertex> &vertices, float start, float end, float startWidth,
                float endWidth, float startDepth, float endDepth, float sideGrooveDepth = 0.0f) {
    Mesh mesh{static_cast<GLint>(vertices.size()), 0};
    const auto section = [&](float y, float width, float depth) {
        const auto outline = bevelRing(y, width, depth);
        std::vector<glm::vec3> points(outline.begin(), outline.end());
        if (sideGrooveDepth > 0.0f) {
            const float mouth = depth * 0.58f;
            const float floor = width - glm::min(sideGrooveDepth, width * 0.25f);
            points.insert(points.begin() + 6, {{-width, y, mouth},
                                               {-floor, y, mouth * 0.55f},
                                               {-floor, y, -mouth * 0.55f},
                                               {-width, y, -mouth}});
            points.insert(points.begin() + 2, {{width, y, -mouth},
                                               {floor, y, -mouth * 0.55f},
                                               {floor, y, mouth * 0.55f},
                                               {width, y, mouth}});
        }
        return points;
    };
    const auto top = section(start, startWidth, startDepth);
    const auto bottom = section(end, endWidth, endDepth);
    const auto grooveShade = [&](const glm::vec3 &p, float width, float depth) {
        if (sideGrooveDepth <= 0.0f || std::abs(p.z) > depth * 0.58f) return 1.0f;
        const float inset = glm::min(sideGrooveDepth, width * 0.25f);
        const float recessed = glm::clamp((width - std::abs(p.x)) / inset, 0.0f, 1.0f);
        return glm::mix(1.0f, 0.75f, recessed);
    };
    for (size_t i = 0; i < top.size(); ++i) {
        const size_t next = (i + 1) % top.size();
        face(vertices, top[i], top[next], bottom[next], bottom[i],
             {grooveShade(top[i], startWidth, startDepth),
              grooveShade(top[next], startWidth, startDepth),
              grooveShade(bottom[next], endWidth, endDepth),
              grooveShade(bottom[i], endWidth, endDepth)});
        triangle(vertices, {{0, start, 0}, {0, 1, 0}}, {top[next], {0, 1, 0}}, {top[i], {0, 1, 0}});
        triangle(vertices, {{0, end, 0}, {0, -1, 0}}, {bottom[i], {0, -1, 0}},
                 {bottom[next], {0, -1, 0}});
    }
    mesh.count = static_cast<GLsizei>(vertices.size()) - mesh.first;
    return mesh;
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
        std::cerr << "Compass shader error: " << log << '\n';
        glDeleteShader(shader);
        return 0;
    }
    return shader;
}
}

Compass::Compass(const glm::vec3 &pos, float scale) : position(pos), size(scale) {}

bool Compass::initialize() {
    if (program) return true;
    const char *vertexSource = R"(
        #version 330 core
        layout(location = 0) in vec3 aPosition;
        layout(location = 1) in vec3 aNormal;
        layout(location = 2) in float aShade;
        uniform mat4 uMVP;
        uniform mat4 uModel;
        out vec3 vPosition;
        out vec3 vNormal;
        out float vShade;

        void main() {
            vPosition = vec3(uModel * vec4(aPosition, 1.0));
            vNormal = transpose(inverse(mat3(uModel))) * aNormal;
            vShade = aShade;
            gl_Position = uMVP * vec4(aPosition, 1.0);
        }
    )";
    const char *fragmentSource = R"(
        #version 330 core
        in vec3 vPosition;
        in vec3 vNormal;
        in float vShade;
        uniform vec3 uColor;
        uniform vec3 uCameraPosition;
        out vec4 FragColor;

        void main() {
            vec3 normal = normalize(vNormal);
            vec3 light = normalize(vec3(-0.45, 0.8, 0.7));
            vec3 toCamera = uCameraPosition - vPosition;
            vec3 view = toCamera / max(length(toCamera), 0.0001);
            vec3 halfVector = light + view;
            halfVector /= max(length(halfVector), 0.0001);
            float diffuse = max(dot(normal, light), 0.0);
            float nDotH = max(dot(normal, halfVector), 0.0);
            float shine = 0.95 * pow(nDotH, 80.0) + 0.32 * pow(nDotH, 12.0);
            shine *= step(0.0001, dot(normal, view)) * diffuse;
            vec3 metal = mix(uColor, vec3(1.0), 0.55);
            FragColor = vec4((uColor * (0.34 + 0.58 * diffuse) + metal * shine) * vShade, 1.0);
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
    GLint linked = GL_FALSE;
    glGetProgramiv(program, GL_LINK_STATUS, &linked);
    if (!linked) {
        char log[2048] = {};
        glGetProgramInfoLog(program, sizeof(log), nullptr, log);
        std::cerr << "Compass link error: " << log << '\n';
        shutdown();
        return false;
    }
    mvpLocation = glGetUniformLocation(program, "uMVP");
    modelLocation = glGetUniformLocation(program, "uModel");
    colorLocation = glGetUniformLocation(program, "uColor");
    cameraLocation = glGetUniformLocation(program, "uCameraPosition");

    std::vector<Vertex> vertices;
    cylinder = lathe(
        vertices,
        {{0, -0.5f}, {0.44f, -0.5f}, {0.5f, -0.44f}, {0.5f, 0.44f}, {0.44f, 0.5f}, {0, 0.5f}});
    blade = taperedBar(vertices, 0.015f, -0.78f, 0.034f, 0.0155f, 0.014f, 0.009f);
    point = taperedBar(vertices, -0.78f, -legLength, 0.0155f, 0.0008f, 0.009f, 0.0008f);
    collar = taperedBar(vertices, -0.06f, -0.382f, 0.039f, 0.033f, 0.022f, 0.020f, 0.0045f);
    taperedBar(vertices, -0.37f, -0.40f, 0.037f, 0.035f, 0.022f, 0.0215f);
    collar.count = static_cast<GLsizei>(vertices.size()) - collar.first;
    dome = hemisphere(vertices);

    GLint previousVao = 0, previousBuffer = 0;
    glGetIntegerv(GL_VERTEX_ARRAY_BINDING, &previousVao);
    glGetIntegerv(GL_ARRAY_BUFFER_BINDING, &previousBuffer);
    glGenVertexArrays(1, &vao);
    glGenBuffers(1, &vbo);
    if (!vao || !vbo) {
        shutdown();
        return false;
    }
    glBindVertexArray(vao);
    glBindBuffer(GL_ARRAY_BUFFER, vbo);
    glBufferData(GL_ARRAY_BUFFER, vertices.size() * sizeof(Vertex), vertices.data(),
                 GL_STATIC_DRAW);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex),
                          reinterpret_cast<void *>(offsetof(Vertex, position)));
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex),
                          reinterpret_cast<void *>(offsetof(Vertex, normal)));
    glVertexAttribPointer(2, 1, GL_FLOAT, GL_FALSE, sizeof(Vertex),
                          reinterpret_cast<void *>(offsetof(Vertex, shade)));
    glEnableVertexAttribArray(0);
    glEnableVertexAttribArray(1);
    glEnableVertexAttribArray(2);
    glBindVertexArray(static_cast<GLuint>(previousVao));
    glBindBuffer(GL_ARRAY_BUFFER, static_cast<GLuint>(previousBuffer));
    pickingVertices = std::move(vertices);
    return true;
}

void Compass::shutdown() {
    if (vbo) glDeleteBuffers(1, &vbo);
    if (vao) glDeleteVertexArrays(1, &vao);
    if (program) glDeleteProgram(program);
    program = vao = vbo = 0;
    mvpLocation = modelLocation = colorLocation = cameraLocation = -1;
    pickingVertices.clear();
}

void Compass::startAnimation() {
    if (animating) return;
    animating = true;
    animationTime = 0.0;
}

void Compass::update(float deltaTime) {
    if (!animating || !std::isfinite(deltaTime) || deltaTime <= 0.0f) return;
    animationTime += static_cast<double>(deltaTime);
    if (animationTime >= riseDuration + spinDuration + lowerDuration) {
        animating = false;
        animationTime = 0.0;
    }
}

glm::mat4 Compass::modelMatrix() const {
    glm::mat4 model = glm::translate(glm::mat4(1.0f), position);
    model = glm::rotate(model, glm::radians(rotation.x), glm::vec3(1, 0, 0));
    model = glm::rotate(model, glm::radians(rotation.y), glm::vec3(0, 1, 0));
    model = glm::rotate(model, glm::radians(rotation.z), glm::vec3(0, 0, 1));
    model = glm::scale(model, glm::vec3(glm::max(size, 0.001f)));
    if (!animating) return model;

    float lift = 1.0f, spin = 0.0f;
    if (animationTime < riseDuration) {
        lift = ease(static_cast<float>(animationTime / riseDuration));
    } else if (animationTime < riseDuration + spinDuration) {
        spin = 2.0f * pi * ease(static_cast<float>((animationTime - riseDuration) / spinDuration));
    } else {
        lift =
            1.0f -
            ease(static_cast<float>((animationTime - riseDuration - spinDuration) / lowerDuration));
    }
    const float angle = halfOpeningAngle(openingAngle);
    const float halfSpan = legLength * std::sin(angle);
    const glm::vec3 leftTip(-halfSpan, jointHeight - legLength * std::cos(angle), -legOffset);
    const glm::vec3 pivot(model * glm::vec4(leftTip, 1.0f));
    const glm::vec3 span = glm::normalize(glm::mat3(model) * glm::vec3(halfSpan, 0, legOffset));
    const glm::vec3 bodyUp = glm::normalize(glm::mat3(model) * glm::vec3(0, 1, 0));
    const glm::vec3 up(0, 1, 0);
    glm::vec3 horizontalSpan(span.x, 0, span.z);
    if (glm::dot(horizontalSpan, horizontalSpan) < 0.000001f)
        horizontalSpan = glm::vec3(1, 0, 0);
    else
        horizontalSpan = glm::normalize(horizontalSpan);
    const glm::mat3 restingBasis(span, bodyUp, glm::normalize(glm::cross(span, bodyUp)));
    const glm::mat3 standingBasis(horizontalSpan, up, glm::cross(horizontalSpan, up));
    const glm::quat standingRotation =
        glm::normalize(glm::quat_cast(standingBasis * glm::transpose(restingBasis)));
    const glm::quat liftRotation = glm::slerp(glm::quat(1, 0, 0, 0), standingRotation, lift);
    glm::mat4 motion = glm::translate(glm::mat4(1.0f), pivot);
    motion = glm::rotate(motion, spin, up);
    motion *= glm::mat4_cast(liftRotation);
    return glm::translate(motion, -pivot) * model;
}

bool Compass::hit(const glm::vec3 &rayStart, const glm::vec3 &rayEnd, float *distance) const {
    if (distance) *distance = std::numeric_limits<float>::infinity();
    const glm::vec3 worldDirection = rayEnd - rayStart;
    const float worldLength = glm::length(worldDirection);
    if (pickingVertices.empty() || !std::isfinite(worldLength) || worldLength < 0.000001f)
        return false;
    const glm::mat4 inverse = glm::inverse(modelMatrix());
    const glm::vec3 origin(inverse * glm::vec4(rayStart, 1.0f));
    const glm::vec3 direction(inverse * glm::vec4(worldDirection, 0.0f));
    constexpr float edgeTolerance = 0.0005f;
    float nearest = 1.0f;
    bool found = false;
    for (const Part &part : parts(*this)) {
        const glm::mat4 partInverse = glm::inverse(part.model);
        const glm::vec3 localOrigin(partInverse * glm::vec4(origin, 1.0f));
        const glm::vec3 localDirection(partInverse * glm::vec4(direction, 0.0f));
        for (GLint i = part.mesh.first; i < part.mesh.first + part.mesh.count; i += 3) {
            const glm::vec3 a = pickingVertices[i].position;
            const glm::vec3 edge1 = pickingVertices[i + 1].position - a;
            const glm::vec3 edge2 = pickingVertices[i + 2].position - a;
            const glm::vec3 p = glm::cross(localDirection, edge2);
            const float determinant = glm::dot(edge1, p);
            if (std::abs(determinant) < 0.00000001f) continue;
            const glm::vec3 offset = localOrigin - a;
            const float u = glm::dot(offset, p) / determinant;
            if (u < -edgeTolerance || u > 1.0f + edgeTolerance) continue;
            const glm::vec3 q = glm::cross(offset, edge1);
            const float v = glm::dot(localDirection, q) / determinant;
            if (v < -edgeTolerance || u + v > 1.0f + edgeTolerance) continue;
            const float t = glm::dot(edge2, q) / determinant;
            if (t < 0.0f || t > nearest) continue;
            nearest = t;
            found = true;
        }
    }
    if (found && distance) *distance = nearest * worldLength;
    return found;
}

bool Compass::handleClick(const glm::vec3 &rayStart, const glm::vec3 &rayEnd) {
    if (!hit(rayStart, rayEnd)) return false;
    startAnimation();
    return true;
}

void Compass::draw(const glm::mat4 &viewProjection, const glm::vec3 &cameraPosition) const {
    if (!program) return;
    GLint previousProgram = 0, previousVao = 0;
    glGetIntegerv(GL_CURRENT_PROGRAM, &previousProgram);
    glGetIntegerv(GL_VERTEX_ARRAY_BINDING, &previousVao);
    glUseProgram(program);
    glBindVertexArray(vao);
    glUniform3fv(cameraLocation, 1, glm::value_ptr(cameraPosition));

    const glm::mat4 model = modelMatrix();
    for (const Part &part : parts(*this)) {
        const glm::mat4 partModel = model * part.model;
        const glm::mat4 mvp = viewProjection * partModel;
        glUniformMatrix4fv(mvpLocation, 1, GL_FALSE, glm::value_ptr(mvp));
        glUniformMatrix4fv(modelLocation, 1, GL_FALSE, glm::value_ptr(partModel));
        glUniform3fv(colorLocation, 1, glm::value_ptr(part.color));
        glDrawArrays(GL_TRIANGLES, part.mesh.first, part.mesh.count);
    }
    glBindVertexArray(static_cast<GLuint>(previousVao));
    glUseProgram(static_cast<GLuint>(previousProgram));
}
