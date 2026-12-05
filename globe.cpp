#include "globe.h"

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <Windows.h>
#include <wincodec.h>
#include <wrl/client.h>
#include <glad/glad.h>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <cmath>
#include <cstddef>
#include <iostream>
#include <limits>
#include <random>
#include <string>
#include <vector>

#pragma comment(lib, "windowscodecs.lib")
#pragma comment(lib, "ole32.lib")

namespace {
GLuint program = 0, vao = 0, vbo = 0, ebo = 0, mapTexture = 0;
GLint mvpLocation = -1, modelLocation = -1, colorLocation = -1, handleColorLocation = -1;
GLint mapTextureLocation = -1;
GLint cameraPositionLocation = -1;
GLsizei indexCount = 0;
constexpr float pi = 3.14159265359f;

struct ComSession {
    HRESULT result = CoInitializeEx(nullptr, COINIT_MULTITHREADED);

    ~ComSession() {
        if (SUCCEEDED(result)) CoUninitialize();
    }
};

bool loadMapTexture() {
    std::wstring path(32768, L'\0');
    const DWORD pathLength = GetModuleFileNameW(nullptr, &path[0], static_cast<DWORD>(path.size()));
    if (!pathLength || pathLength >= path.size()) return false;
    path.resize(pathLength);
    const auto separator = path.find_last_of(L"\\/");
    if (separator == std::wstring::npos) return false;
    path.resize(separator + 1);
    path += L"assets\\BottomGlobe-antique.png";

    ComSession com;
    if (FAILED(com.result) && com.result != RPC_E_CHANGED_MODE) return false;
    using Microsoft::WRL::ComPtr;
    ComPtr<IWICImagingFactory> factory;
    ComPtr<IWICBitmapDecoder> decoder;
    ComPtr<IWICBitmapFrameDecode> frame;
    ComPtr<IWICFormatConverter> converter;
    HRESULT result = CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER,
                                      IID_PPV_ARGS(factory.GetAddressOf()));
    if (SUCCEEDED(result))
        result = factory->CreateDecoderFromFilename(path.c_str(), nullptr, GENERIC_READ,
                                                    WICDecodeMetadataCacheOnLoad,
                                                    decoder.GetAddressOf());
    if (SUCCEEDED(result)) result = decoder->GetFrame(0, frame.GetAddressOf());
    UINT width = 0, height = 0;
    if (SUCCEEDED(result)) result = frame->GetSize(&width, &height);
    if (SUCCEEDED(result) && (!width || !height || width > 4096 || height > 4096))
        result = E_INVALIDARG;
    if (SUCCEEDED(result)) result = factory->CreateFormatConverter(converter.GetAddressOf());
    if (SUCCEEDED(result))
        result = converter->Initialize(frame.Get(), GUID_WICPixelFormat32bppRGBA,
                                       WICBitmapDitherTypeNone, nullptr, 0.0,
                                       WICBitmapPaletteTypeCustom);
    std::vector<unsigned char> pixels;
    if (SUCCEEDED(result)) {
        pixels.resize(static_cast<size_t>(width) * height * 4);
        result = converter->CopyPixels(nullptr, width * 4, static_cast<UINT>(pixels.size()),
                                       pixels.data());
    }
    if (FAILED(result)) {
        std::wcerr << L"Failed to load globe texture: " << path << L" (" << result << L")\n";
        return false;
    }

    GLint previousTexture = 0, previousAlignment = 0;
    glGetIntegerv(GL_TEXTURE_BINDING_2D, &previousTexture);
    glGetIntegerv(GL_UNPACK_ALIGNMENT, &previousAlignment);
    glGenTextures(1, &mapTexture);
    if (!mapTexture) return false;
    glBindTexture(GL_TEXTURE_2D, mapTexture);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, static_cast<GLsizei>(width),
                 static_cast<GLsizei>(height), 0, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glGenerateMipmap(GL_TEXTURE_2D);
    GLint uploadedWidth = 0;
    glGetTexLevelParameteriv(GL_TEXTURE_2D, 0, GL_TEXTURE_WIDTH, &uploadedWidth);
    glPixelStorei(GL_UNPACK_ALIGNMENT, previousAlignment);
    glBindTexture(GL_TEXTURE_2D, static_cast<GLuint>(previousTexture));
    return uploadedWidth == static_cast<GLint>(width);
}

struct Vertex {
    glm::vec3 position;
    glm::vec3 normal;
    float handle;
    glm::vec2 uv{0.0f};
};

struct Mesh {
    std::vector<Vertex> vertices;
    std::vector<unsigned int> indices;
    glm::vec3 minimum{std::numeric_limits<float>::max()};
    glm::vec3 maximum{-std::numeric_limits<float>::max()};
};

void appendSphere(Mesh &mesh, const glm::vec3 &center, const glm::vec3 &scale, int slices,
                  int stacks, float handle) {
    const unsigned int first = static_cast<unsigned int>(mesh.vertices.size());
    const auto vertex = [&](const glm::vec3 &direction, const glm::vec2 &uv) {
        mesh.vertices.push_back(
            {center + scale * direction, glm::normalize(direction / scale), handle, uv});
    };
    for (int row = 1; row < stacks; ++row) {
        const float latitude = pi * row / stacks;
        for (int column = 0; column <= slices; ++column) {
            const float u = static_cast<float>(column) / slices;
            const float longitude = 2.0f * pi * u - pi;
            const float x = column == 0 || column == slices ? 0.0f : std::sin(longitude);
            const float z = column == 0 || column == slices ? -1.0f : std::cos(longitude);
            vertex(glm::vec3(std::sin(latitude) * x, std::cos(latitude), std::sin(latitude) * z),
                   glm::vec2(u, static_cast<float>(row) / stacks));
        }
    }
    const unsigned int stride = slices + 1;
    for (int column = 0; column < slices; ++column) {
        const unsigned int current = first + column, next = current + 1;
        const float poleU = (column + 0.5f) / slices;
        const unsigned int top = static_cast<unsigned int>(mesh.vertices.size());
        vertex(glm::vec3(0, 1, 0), glm::vec2(poleU, 0));
        const unsigned int bottom = static_cast<unsigned int>(mesh.vertices.size());
        vertex(glm::vec3(0, -1, 0), glm::vec2(poleU, 1));
        mesh.indices.insert(mesh.indices.end(), {top, current, next});
        for (int row = 0; row < stacks - 2; ++row) {
            const unsigned int a = current + row * stride, b = next + row * stride;
            const unsigned int c = a + stride, d = b + stride;
            mesh.indices.insert(mesh.indices.end(), {a, c, b, b, c, d});
        }
        const unsigned int a = current + (stacks - 2) * stride;
        const unsigned int b = next + (stacks - 2) * stride;
        mesh.indices.insert(mesh.indices.end(), {a, bottom, b});
    }
}

void appendHemisphere(Mesh &mesh, float side, float base, float radius, float topRadius = 0.0f) {
    constexpr unsigned int segments = 32;
    constexpr unsigned int rows = 12;
    const bool hasPole = topRadius == 0.0f;
    const float topLatitude = std::asin(topRadius / radius);
    const unsigned int first = static_cast<unsigned int>(mesh.vertices.size());
    const glm::vec3 center(0, side * base, 0);
    if (hasPole)
        mesh.vertices.push_back(
            {center + glm::vec3(0, side * radius, 0), glm::vec3(0, side, 0), 1.0f});
    for (unsigned int row = hasPole ? 1 : 0; row <= rows; ++row) {
        const float latitude = glm::mix(topLatitude, 0.5f * pi, static_cast<float>(row) / rows);
        const float height = row == rows ? 0.0f : std::cos(latitude);
        const float radial = row == rows ? 1.0f : std::sin(latitude);
        for (unsigned int column = 0; column < segments; ++column) {
            const float angle = 2.0f * pi * column / segments;
            const glm::vec3 normal(radial * std::cos(angle), side * height,
                                   radial * std::sin(angle));
            mesh.vertices.push_back({center + radius * normal, normal, 1.0f});
        }
    }
    const auto triangle = [&](unsigned int a, unsigned int b, unsigned int c) {
        if (side > 0.0f)
            mesh.indices.insert(mesh.indices.end(), {a, b, c});
        else
            mesh.indices.insert(mesh.indices.end(), {a, c, b});
    };
    const unsigned int firstRing = first + (hasPole ? 1 : 0);
    const unsigned int ringCount = rows + (hasPole ? 0 : 1);
    for (unsigned int column = 0; column < segments; ++column) {
        const unsigned int current = firstRing + column;
        const unsigned int next = firstRing + (column + 1) % segments;
        if (hasPole) triangle(first, next, current);
        for (unsigned int row = 0; row < ringCount - 1; ++row) {
            const unsigned int a = current + row * segments, b = next + row * segments;
            const unsigned int c = a + segments, d = b + segments;
            triangle(a, b, c);
            triangle(b, d, c);
        }
    }
}

void appendHandleShaft(Mesh &mesh, float side, float base, float length) {
    constexpr unsigned int segments = 32;
    constexpr unsigned int rows = 32;
    const glm::vec2 profile[] = {{0.0f, 0.12f}, {0.30f, 0.065f}, {1.0f, 0.145f}};
    constexpr int lastProfilePoint = sizeof(profile) / sizeof(profile[0]) - 1;
    const unsigned int first = static_cast<unsigned int>(mesh.vertices.size());
    for (unsigned int row = 0; row <= rows; ++row) {
        const float t = static_cast<float>(row) / rows;
        int section = 0;
        while (section < lastProfilePoint - 1 && t > profile[section + 1].x)
            ++section;
        const glm::vec2 a = profile[section], b = profile[section + 1];
        const float u = (t - a.x) / (b.x - a.x);
        const float radius = glm::mix(a.y, b.y, u * u * (3.0f - 2.0f * u));
        const float slope = (b.y - a.y) * 6.0f * u * (1.0f - u) / ((b.x - a.x) * length);
        for (unsigned int column = 0; column < segments; ++column) {
            const float angle = 2.0f * pi * column / segments;
            const float x = std::cos(angle), z = std::sin(angle);
            const glm::vec3 normal = glm::normalize(glm::vec3(x, -side * slope, z));
            mesh.vertices.push_back(
                {glm::vec3(radius * x, side * (base + length * t), radius * z), normal, 1.0f});
        }
    }
    for (unsigned int row = 0; row < rows; ++row) {
        for (unsigned int column = 0; column < segments; ++column) {
            const unsigned int a = first + row * segments + column;
            const unsigned int b = a + segments;
            const unsigned int c = first + row * segments + (column + 1) % segments;
            const unsigned int d = c + segments;
            if (side > 0.0f)
                mesh.indices.insert(mesh.indices.end(), {a, b, c, c, b, d});
            else
                mesh.indices.insert(mesh.indices.end(), {a, c, b, c, d, b});
        }
    }
    for (int end = 0; end < 2; ++end) {
        const float y = side * (base + length * end);
        const float radius = profile[end ? lastProfilePoint : 0].y;
        const glm::vec3 normal(0, side * (end ? 1.0f : -1.0f), 0);
        const unsigned int center = static_cast<unsigned int>(mesh.vertices.size());
        mesh.vertices.push_back({glm::vec3(0, y, 0), normal, 1.0f});
        for (unsigned int column = 0; column < segments; ++column) {
            const float angle = 2.0f * pi * column / segments;
            mesh.vertices.push_back(
                {glm::vec3(radius * std::cos(angle), y, radius * std::sin(angle)), normal, 1.0f});
        }
        for (unsigned int column = 0; column < segments; ++column) {
            const unsigned int a = center + 1 + column, b = center + 1 + (column + 1) % segments;
            if (normal.y > 0.0f)
                mesh.indices.insert(mesh.indices.end(), {center, b, a});
            else
                mesh.indices.insert(mesh.indices.end(), {center, a, b});
        }
    }
    const float domeRadius = profile[lastProfilePoint].y * 0.875f;
    const float smallDomeRadius = domeRadius / 3.0f;
    const float smallDomeBase =
        base + length + std::sqrt(domeRadius * domeRadius - smallDomeRadius * smallDomeRadius);
    appendHemisphere(mesh, side, base + length, domeRadius, smallDomeRadius);
    appendHemisphere(mesh, side, smallDomeBase, smallDomeRadius);
}

Mesh createMesh() {
    Mesh mesh;
    appendSphere(mesh, glm::vec3(0), glm::vec3(1), 64, 32, 0.0f);
    constexpr float handleBase = 1.03f;
    constexpr float handleScale = 0.75f;
    for (float side : {-1.0f, 1.0f}) {
        const size_t firstHandleVertex = mesh.vertices.size();
        appendSphere(mesh, glm::vec3(0, side * handleBase, 0), glm::vec3(0.17f, 0.055f, 0.17f), 32,
                     16, 1.0f);
        appendHandleShaft(mesh, side, handleBase, 0.75f);
        const glm::vec3 attachment(0, side, 0);
        for (size_t index = firstHandleVertex; index < mesh.vertices.size(); ++index) {
            glm::vec3 &position = mesh.vertices[index].position;
            position = attachment + (position - attachment) * handleScale;
        }
    }
    for (const Vertex &vertex : mesh.vertices) {
        mesh.minimum = glm::min(mesh.minimum, vertex.position);
        mesh.maximum = glm::max(mesh.maximum, vertex.position);
    }
    return mesh;
}

const Mesh &globeMesh() {
    static const Mesh mesh = createMesh();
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
        std::cerr << "Globe shader error: " << log << '\n';
        glDeleteShader(shader);
        return 0;
    }
    return shader;
}
}

Globe::Globe(const glm::vec3 &pos, float sphereRadius) : position(pos), radius(sphereRadius) {}

void Globe::startSpin() {
    static std::mt19937 random(std::random_device{}());
    fastSpinRemaining = std::uniform_real_distribution<double>(0.5, 1.5)(random);
    angularSpeed = 720.0;
}

void Globe::update(float deltaTime) {
    if (!std::isfinite(deltaTime) || deltaTime <= 0.0f || angularSpeed <= 0.0) return;
    double remaining = deltaTime;
    const double fastTime = glm::min(remaining, fastSpinRemaining);
    double angle = angularSpeed * fastTime;
    fastSpinRemaining -= fastTime;
    remaining -= fastTime;
    if (remaining > 0.0) {
        constexpr double damping = 2.0;
        constexpr double stopSpeed = 1.0;
        const double stoppingTime = glm::max(std::log(angularSpeed / stopSpeed) / damping, 0.0);
        const double brakingTime = glm::min(remaining, stoppingTime);
        const double nextSpeed = angularSpeed * std::exp(-damping * brakingTime);
        angle += (angularSpeed - nextSpeed) / damping;
        angularSpeed = remaining >= stoppingTime ? 0.0 : nextSpeed;
    }
    spinAngle = std::fmod(spinAngle + angle, 360.0);
}

bool Globe::handleClick(const glm::vec3 &rayStart, const glm::vec3 &rayEnd) {
    if (!hit(rayStart, rayEnd)) return false;
    startSpin();
    return true;
}

bool Globe::hit(const glm::vec3 &rayStart, const glm::vec3 &rayEnd, float *distance) const {
    if (distance) *distance = std::numeric_limits<float>::infinity();
    const glm::vec3 worldDirection = rayEnd - rayStart;
    const float worldLength = glm::length(worldDirection);
    if (!std::isfinite(worldLength) || worldLength < 0.000001f) return false;
    const glm::mat4 inverse = glm::inverse(modelMatrix());
    const glm::vec3 origin(inverse * glm::vec4(rayStart, 1.0f));
    const glm::vec3 direction(inverse * glm::vec4(worldDirection, 0.0f));
    const Mesh &mesh = globeMesh();
    float enter = 0.0f, exit = 1.0f;
    for (int axis = 0; axis < 3; ++axis) {
        if (std::abs(direction[axis]) < 0.00000001f) {
            if (origin[axis] < mesh.minimum[axis] || origin[axis] > mesh.maximum[axis])
                return false;
        } else {
            const float a = (mesh.minimum[axis] - origin[axis]) / direction[axis];
            const float b = (mesh.maximum[axis] - origin[axis]) / direction[axis];
            enter = glm::max(enter, glm::min(a, b));
            exit = glm::min(exit, glm::max(a, b));
            if (enter > exit) return false;
        }
    }
    float nearest = std::numeric_limits<float>::infinity();
    bool bodyHit = false;
    for (size_t index = 0; index < mesh.indices.size(); index += 3) {
        const glm::vec3 &a = mesh.vertices[mesh.indices[index]].position;
        const glm::vec3 edge1 = mesh.vertices[mesh.indices[index + 1]].position - a;
        const glm::vec3 edge2 = mesh.vertices[mesh.indices[index + 2]].position - a;
        const glm::vec3 p = glm::cross(direction, edge2);
        const float determinant = glm::dot(edge1, p);
        if (std::abs(determinant) < 0.00000001f) continue;
        const glm::vec3 toOrigin = origin - a;
        const float u = glm::dot(toOrigin, p) / determinant;
        if (u < 0.0f || u > 1.0f) continue;
        const glm::vec3 q = glm::cross(toOrigin, edge1);
        const float v = glm::dot(direction, q) / determinant;
        if (v < 0.0f || u + v > 1.0f) continue;
        const float t = glm::dot(edge2, q) / determinant;
        if (t >= 0.0f && t <= 1.0f && t < nearest) {
            nearest = t;
            bodyHit = mesh.vertices[mesh.indices[index]].handle < 0.5f;
        }
    }
    if (distance && bodyHit) *distance = nearest * worldLength;
    return bodyHit;
}

bool Globe::initialize() {
    if (program) return true;
    const char *vertexSource = R"(
        #version 330 core
        layout(location = 0) in vec3 aPosition;
        layout(location = 1) in vec3 aNormal;
        layout(location = 2) in float aHandle;
        layout(location = 3) in vec2 aUV;
        uniform mat4 uMVP;
        uniform mat4 uModel;
        out vec3 vPosition;
        out vec3 vNormal;
        out vec2 vUV;
        flat out float vHandle;

        void main() {
            vPosition = vec3(uModel * vec4(aPosition, 1.0));
            vNormal = mat3(uModel) * aNormal;
            vUV = aUV;
            vHandle = aHandle;
            gl_Position = uMVP * vec4(aPosition, 1.0);
        }
    )";
    const char *fragmentSource = R"(
        #version 330 core
        in vec3 vPosition;
        in vec3 vNormal;
        in vec2 vUV;
        flat in float vHandle;
        uniform vec3 uColor;
        uniform vec3 uHandleColor;
        uniform sampler2D uMapTexture;
        uniform vec3 uCameraPosition;
        out vec4 FragColor;

        float lineCoverage(float distance, float halfWidth, float pixelWidth) {
            float width = max(pixelWidth, 0.00001);
            return clamp((distance + halfWidth) / width + 0.5, 0.0, 1.0) -
                   clamp((distance - halfWidth) / width + 0.5, 0.0, 1.0);
        }

        void main() {
            vec3 normal = normalize(vNormal);
            vec3 lightDirection = normalize(vec3(-0.45, 0.8, 0.7));
            float diffuse = max(dot(normal, lightDirection), 0.0);
            vec3 color = uHandleColor;
            if (vHandle < 0.5) {
                vec2 grid = vUV * vec2(12.0, 6.0);
                vec2 distance = abs(fract(grid + 0.5) - 0.5);
                vec2 pixelWidth = fwidth(grid);
                float meridian = lineCoverage(distance.x, 0.006, pixelWidth.x);
                float parallel = lineCoverage(distance.y, 0.006, pixelWidth.y);
                float equator = lineCoverage(abs(grid.y - 3.0), 0.012, pixelWidth.y);
                float ink = max(0.60 * max(meridian, parallel), 0.75 * equator);
                color = mix(texture(uMapTexture, vUV).rgb, vec3(0.30, 0.20, 0.15), ink) * uColor;
            }
            vec3 shadedColor = color * (0.38 + 0.62 * diffuse);
            if (vHandle < 0.5) {
                vec3 toCamera = uCameraPosition - vPosition;
                vec3 viewDirection = toCamera / max(length(toCamera), 0.0001);
                vec3 halfVector = lightDirection + viewDirection;
                halfVector /= max(length(halfVector), 0.0001);
                float nDotH = clamp(dot(normal, halfVector), 0.0, 1.0);
                float reflection = 0.10 * pow(nDotH, 24.0);
                float facing = step(0.0001, dot(normal, viewDirection));
                shadedColor += vec3(1.0, 0.98, 0.94) * reflection * diffuse * facing;
            }
            FragColor = vec4(shadedColor, 1.0);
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
        std::cerr << "Globe link error: " << log << '\n';
        shutdown();
        return false;
    }
    mvpLocation = glGetUniformLocation(program, "uMVP");
    modelLocation = glGetUniformLocation(program, "uModel");
    colorLocation = glGetUniformLocation(program, "uColor");
    handleColorLocation = glGetUniformLocation(program, "uHandleColor");
    mapTextureLocation = glGetUniformLocation(program, "uMapTexture");
    cameraPositionLocation = glGetUniformLocation(program, "uCameraPosition");
    if (!loadMapTexture()) {
        shutdown();
        return false;
    }
    const Mesh &mesh = globeMesh();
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
                          reinterpret_cast<const void *>(offsetof(Vertex, handle)));
    glVertexAttribPointer(3, 2, GL_FLOAT, GL_FALSE, sizeof(Vertex),
                          reinterpret_cast<const void *>(offsetof(Vertex, uv)));
    for (GLuint attribute = 0; attribute < 4; ++attribute)
        glEnableVertexAttribArray(attribute);
    glBindVertexArray(static_cast<GLuint>(previousVao));
    glBindBuffer(GL_ARRAY_BUFFER, static_cast<GLuint>(previousBuffer));
    indexCount = static_cast<GLsizei>(mesh.indices.size());
    return true;
}

void Globe::shutdown() {
    if (mapTexture) glDeleteTextures(1, &mapTexture);
    if (ebo) glDeleteBuffers(1, &ebo);
    if (vbo) glDeleteBuffers(1, &vbo);
    if (vao) glDeleteVertexArrays(1, &vao);
    if (program) glDeleteProgram(program);
    program = vao = vbo = ebo = mapTexture = 0;
    indexCount = 0;
    mvpLocation = modelLocation = colorLocation = handleColorLocation = -1;
    mapTextureLocation = -1;
    cameraPositionLocation = -1;
}

glm::mat4 Globe::modelMatrix() const {
    glm::mat4 model = glm::translate(glm::mat4(1.0f), position);
    model = glm::rotate(model, glm::radians(rotation.x), glm::vec3(1, 0, 0));
    model = glm::rotate(model, glm::radians(rotation.y), glm::vec3(0, 1, 0));
    model = glm::rotate(model, glm::radians(rotation.z), glm::vec3(0, 0, 1));
    model = glm::rotate(model, glm::radians(static_cast<float>(spinAngle)), glm::vec3(0, 1, 0));
    return glm::scale(model, glm::vec3(glm::max(radius, 0.01f)));
}

void Globe::draw(const glm::mat4 &viewProjection, const glm::vec3 &cameraPosition) const {
    if (!program) return;
    const glm::mat4 model = modelMatrix();
    const glm::mat4 mvp = viewProjection * model;
    GLint previousProgram = 0, previousVao = 0, previousActiveTexture = 0, previousTexture = 0;
    glGetIntegerv(GL_CURRENT_PROGRAM, &previousProgram);
    glGetIntegerv(GL_VERTEX_ARRAY_BINDING, &previousVao);
    glGetIntegerv(GL_ACTIVE_TEXTURE, &previousActiveTexture);
    glActiveTexture(GL_TEXTURE0);
    glGetIntegerv(GL_TEXTURE_BINDING_2D, &previousTexture);
    glBindTexture(GL_TEXTURE_2D, mapTexture);
    glUseProgram(program);
    glUniform1i(mapTextureLocation, 0);
    glUniform3fv(cameraPositionLocation, 1, glm::value_ptr(cameraPosition));
    glBindVertexArray(vao);
    glUniformMatrix4fv(mvpLocation, 1, GL_FALSE, glm::value_ptr(mvp));
    glUniformMatrix4fv(modelLocation, 1, GL_FALSE, glm::value_ptr(model));
    glUniform3fv(colorLocation, 1, glm::value_ptr(color));
    glUniform3fv(handleColorLocation, 1, glm::value_ptr(handleColor));
    glDrawElements(GL_TRIANGLES, indexCount, GL_UNSIGNED_INT, nullptr);
    glBindVertexArray(static_cast<GLuint>(previousVao));
    glUseProgram(static_cast<GLuint>(previousProgram));
    glBindTexture(GL_TEXTURE_2D, static_cast<GLuint>(previousTexture));
    glActiveTexture(static_cast<GLenum>(previousActiveTexture));
}
