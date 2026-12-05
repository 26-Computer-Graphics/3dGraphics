#include "book.h"
#include "book_pose_data.h"

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <Windows.h>
#include <wincodec.h>
#include <wrl/client.h>
#include <glad/glad.h>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <iostream>
#include <limits>
#include <string>
#include <vector>

#pragma comment(lib, "windowscodecs.lib")
#pragma comment(lib, "ole32.lib")

namespace {
GLuint program = 0, vao = 0, vbo = 0, ebo = 0;
GLuint materialVbo = 0, leatherTexture = 0;
GLuint pageUvVbo = 0;
std::array<GLuint, 2> pageTextures{};
GLint mvpLocation = -1, colorLocation = -1;
GLint modelLocation = -1, cameraLocation = -1, leatherLocation = -1;
GLint materialSizeLocation = -1, patternOffsetLocation = -1, textureLocation = -1;
GLint pageTextureLocation = -1, pagePrintLocation = -1, pageSideLocation = -1;
constexpr std::array<float, 24> cubeVertices = {
    -0.5f, -0.5f, -0.5f, 0.5f, -0.5f, -0.5f, 0.5f, 0.5f, -0.5f, -0.5f, 0.5f, -0.5f,
    -0.5f, -0.5f, 0.5f,  0.5f, -0.5f, 0.5f,  0.5f, 0.5f, 0.5f,  -0.5f, 0.5f, 0.5f};
constexpr int curveSegments = 32;
constexpr std::array<size_t, 2> coverPartIndices{0, 2};
using CurvedVertices = std::array<float, 12 * (curveSegments + 1)>;

bool loadPageTexture(const wchar_t *filename, GLuint &texture) {
    std::wstring path(32768, L'\0');
    const DWORD pathLength = GetModuleFileNameW(nullptr, &path[0], static_cast<DWORD>(path.size()));
    if (!pathLength || pathLength >= path.size()) return false;
    path.resize(pathLength);
    const auto separator = path.find_last_of(L"\\/");
    if (separator == std::wstring::npos) return false;
    path.resize(separator + 1);
    path += L"assets\\";
    path += filename;

    struct ComSession {
        HRESULT result = CoInitializeEx(nullptr, COINIT_MULTITHREADED);

        ~ComSession() {
            if (SUCCEEDED(result)) CoUninitialize();
        }
    } com;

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
        pixels.resize(size_t(width) * height * 4);
        result = converter->CopyPixels(nullptr, width * 4, static_cast<UINT>(pixels.size()),
                                       pixels.data());
    }
    if (FAILED(result)) {
        std::wcerr << L"Failed to load book page texture: " << path << L" (" << result << L")\n";
        return false;
    }
    GLint previousTexture = 0, previousAlignment = 0;
    glGetIntegerv(GL_TEXTURE_BINDING_2D, &previousTexture);
    glGetIntegerv(GL_UNPACK_ALIGNMENT, &previousAlignment);
    glGenTextures(1, &texture);
    if (!texture) return false;
    glBindTexture(GL_TEXTURE_2D, texture);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, static_cast<GLsizei>(width),
                 static_cast<GLsizei>(height), 0, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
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

bool createLeatherTexture() {
    constexpr int size = 256;
    const auto randomValue = [](int x, int y, int period, std::uint32_t seed) {
        x = (x % period + period) % period;
        y = (y % period + period) % period;
        std::uint32_t value = std::uint32_t(x) * 374761393u + std::uint32_t(y) * 668265263u + seed;
        value = (value ^ (value >> 13)) * 1274126177u;
        value ^= value >> 16;
        return float(value & 0x00ffffffu) / 16777215.0f;
    };
    const auto noise = [&](glm::vec2 uv, int period) {
        const glm::vec2 point = uv * float(period);
        const glm::ivec2 cell(glm::floor(point));
        const glm::vec2 fraction = glm::fract(point);
        const glm::vec2 weight = fraction * fraction * (3.0f - 2.0f * fraction);
        return glm::mix(glm::mix(randomValue(cell.x, cell.y, period, 15731u),
                                 randomValue(cell.x + 1, cell.y, period, 15731u), weight.x),
                        glm::mix(randomValue(cell.x, cell.y + 1, period, 15731u),
                                 randomValue(cell.x + 1, cell.y + 1, period, 15731u), weight.x),
                        weight.y);
    };
    std::vector<float> heights(size * size), mottling(size * size);
    for (int y = 0; y < size; ++y) {
        for (int x = 0; x < size; ++x) {
            const glm::vec2 uv = (glm::vec2(x, y) + 0.5f) / float(size);
            constexpr int cells = 24;
            const glm::vec2 point = uv * float(cells);
            const glm::ivec2 cell(glm::floor(point));
            float first = 100.0f, second = 100.0f;
            for (int j = -1; j <= 1; ++j) {
                for (int i = -1; i <= 1; ++i) {
                    const int cx = cell.x + i, cy = cell.y + j;
                    const glm::vec2 center = glm::vec2(cx, cy) + 0.1f +
                                             0.8f * glm::vec2(randomValue(cx, cy, cells, 4271u),
                                                              randomValue(cx, cy, cells, 9127u));
                    const float distance = glm::length(point - center);
                    if (distance < first) {
                        second = first;
                        first = distance;
                    } else
                        second = glm::min(second, distance);
                }
            }
            const size_t index = size_t(y) * size + x;
            heights[index] =
                0.78f * glm::smoothstep(0.015f, 0.22f, second - first) + 0.22f * noise(uv, 64);
            mottling[index] = 0.72f * noise(uv, 4) + 0.28f * noise(uv, 9);
        }
    }
    const auto height = [&](int x, int y) {
        return heights[size_t((y + size) % size) * size + (x + size) % size];
    };
    const auto byte = [](float value) {
        return static_cast<unsigned char>(glm::clamp(value, 0.0f, 1.0f) * 255.0f + 0.5f);
    };
    std::vector<unsigned char> pixels(size * size * 4);
    for (int y = 0; y < size; ++y) {
        for (int x = 0; x < size; ++x) {
            const size_t index = size_t(y) * size + x;
            const glm::vec3 normal =
                glm::normalize(glm::vec3((height(x - 1, y) - height(x + 1, y)) * 0.55f,
                                         (height(x, y - 1) - height(x, y + 1)) * 0.55f, 1.0f));
            pixels[4 * index] = byte(normal.x * 0.5f + 0.5f);
            pixels[4 * index + 1] = byte(normal.y * 0.5f + 0.5f);
            pixels[4 * index + 2] = byte(heights[index]);
            pixels[4 * index + 3] = byte(mottling[index]);
        }
    }
    GLint previousTexture = 0;
    glGetIntegerv(GL_TEXTURE_BINDING_2D, &previousTexture);
    glGenTextures(1, &leatherTexture);
    if (!leatherTexture) return false;
    glBindTexture(GL_TEXTURE_2D, leatherTexture);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, size, size, 0, GL_RGBA, GL_UNSIGNED_BYTE,
                 pixels.data());
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glGenerateMipmap(GL_TEXTURE_2D);
    glBindTexture(GL_TEXTURE_2D, static_cast<GLuint>(previousTexture));
    return true;
}

const std::vector<unsigned int> curveIndices = [] {
    std::vector<unsigned int> indices{0, 2, 1, 0, 3, 2};
    for (unsigned int segment = 0; segment < curveSegments; ++segment) {
        for (unsigned int side = 0; side < 4; ++side) {
            const unsigned int a = 4 * segment + side;
            const unsigned int b = 4 * segment + (side + 1) % 4;
            indices.insert(indices.end(), {a, b, a + 4, b, b + 4, a + 4});
        }
    }
    constexpr unsigned int end = 4 * curveSegments;
    indices.insert(indices.end(), {end, end + 1, end + 2, end, end + 2, end + 3});
    return indices;
}();

CurvedVertices bendBlock(const glm::mat4 &spine, float restLength) {
    CurvedVertices vertices{};
    const glm::vec3 span(spine[1]);
    const glm::vec3 thickness(spine[0]);
    const glm::vec3 depth(spine[2]);
    const glm::vec3 midpoint = glm::vec3(spine[3]) - thickness * 0.5f;
    const float thicknessLength = glm::length(thickness);
    if (restLength <= 0.0f || thicknessLength <= 0.0f) return vertices;
    const float chord = glm::length(span);
    const glm::vec3 direction = chord > 0.0f ? span / chord : glm::vec3(0, 1, 0);
    const glm::vec3 inward = thickness / thicknessLength;
    float halfAngle = 0.0f;
    if (restLength > chord + 0.000001f) {
        const float ratio = chord / restLength;
        float low = 0.0f, high = 3.14159265359f;
        for (int iteration = 0; iteration < 24; ++iteration) {
            const float mid = (low + high) * 0.5f;
            const float chordRatio =
                std::sin(mid) / (curveSegments * std::sin(mid / curveSegments));
            if (chordRatio > ratio)
                low = mid;
            else
                high = mid;
        }
        halfAngle = (low + high) * 0.5f;
    }
    for (int i = 0; i <= curveSegments; ++i) {
        const float t = 2.0f * i / curveSegments - 1.0f;
        const float angle = t * halfAngle;
        glm::vec3 edge = midpoint + span * (t * 0.5f);
        if (halfAngle > 0.0f && i != 0 && i != curveSegments) {
            const float radius =
                restLength / (2.0f * curveSegments * std::sin(halfAngle / curveSegments));
            edge = midpoint + radius * (direction * std::sin(angle) -
                                        inward * (std::cos(angle) - std::cos(halfAngle)));
        }
        const glm::vec3 width =
            thicknessLength * (inward * std::cos(angle) - direction * std::sin(angle));
        const glm::vec3 corners[] = {edge - depth * 0.5f, edge + width - depth * 0.5f,
                                     edge + width + depth * 0.5f, edge + depth * 0.5f};
        for (int corner = 0; corner < 4; ++corner) {
            for (int axis = 0; axis < 3; ++axis) {
                vertices[12 * i + 3 * corner + axis] = corners[corner][axis];
            }
        }
    }
    return vertices;
}

constexpr int firstPageRing = 3;
constexpr int lastPageRing = 29;
constexpr int paperLayers = 7;
constexpr int paperNodes = 25;
constexpr int paperIterationsPerFrame = 8;
constexpr int initialPaperIterations = 600;
constexpr int settlingPaperIterations = 720;

std::array<glm::mat4, 2> setSquareParts(const glm::mat4 &frame) {
    const glm::vec3 along = glm::normalize(glm::vec3(frame[0]));
    const glm::vec3 axis = glm::normalize(glm::vec3(frame[2]));
    const float width = glm::length(glm::vec3(frame[0]));
    const float length = glm::length(glm::vec3(frame[2]));
    const float reach = length * 0.25f;
    const glm::vec3 elbow = glm::vec3(frame[3]) + axis * ((length - width) * 0.5f);
    const glm::mat4 shortArm(glm::vec4(along * reach, 0), frame[1], glm::vec4(axis * width, 0),
                             glm::vec4(elbow + along * ((width + reach) * 0.5f), 1));
    return {frame, shortArm};
}

glm::vec4 setSquareEndPlane(const glm::mat4 &part, size_t arm) {
    const float length = glm::length(glm::vec3(part[arm == 0 ? 2 : 0]));
    const float width = glm::length(glm::vec3(part[arm == 0 ? 0 : 2]));
    return glm::vec4(arm == 0 ? width : length, 0.0f, arm == 0 ? -length : -width,
                     (width - length) * 0.5f);
}

std::array<float, 24> setSquareVertices(const glm::mat4 &part, size_t arm) {
    auto vertices = cubeVertices;
    const glm::vec4 plane = setSquareEndPlane(part, arm);
    const int axis = arm == 0 ? 2 : 0;
    for (size_t i = 0; i < vertices.size(); i += 3) {
        const glm::vec3 point = glm::make_vec3(vertices.data() + i);
        const float distance = glm::dot(plane, glm::vec4(point, 1));
        if (distance > 0.0f) vertices[i + axis] -= distance / plane[axis];
    }
    return vertices;
}

constexpr int pageSteps = 48;
constexpr int pageRingSize = 2 * (pageSteps + 1);
constexpr size_t pageFloatCount = 3 * pageRingSize * (curveSegments + 1);

const std::vector<unsigned int> pageIndices = [] {
    std::vector<unsigned int> indices;
    for (unsigned int row = 0; row < curveSegments; ++row) {
        for (unsigned int j = 0; j < pageRingSize; ++j) {
            const unsigned int a = row * pageRingSize + j;
            const unsigned int b = row * pageRingSize + (j + 1) % pageRingSize;
            indices.insert(indices.end(),
                           {a, b, a + pageRingSize, b, b + pageRingSize, a + pageRingSize});
        }
    }
    for (unsigned int j = 0; j < pageSteps; ++j) {
        const unsigned int k = pageRingSize - 1 - j;
        indices.insert(indices.end(), {j, k, j + 1, j + 1, k, k - 1});
    }
    constexpr unsigned int end = curveSegments * pageRingSize;
    for (unsigned int j = 0; j < pageSteps; ++j) {
        const unsigned int k = pageRingSize - 1 - j;
        indices.insert(indices.end(),
                       {end + j, end + j + 1, end + k, end + j + 1, end + k - 1, end + k});
    }
    return indices;
}();

glm::vec3 bindingPoint(const CurvedVertices &spine, float ring) {
    const int a = static_cast<int>(ring);
    const int b = glm::min(a + 1, curveSegments);
    const auto point = [&](int index) {
        return (glm::make_vec3(spine.data() + 12 * index + 3) +
                glm::make_vec3(spine.data() + 12 * index + 6)) *
               0.5f;
    };
    return glm::mix(point(a), point(b), ring - a);
}

float pageLayerGap(const CurvedVertices &spine, const std::array<glm::mat4, 5> &frames, int packet,
                   float bindingRing) {
    const int start = packet == 0 ? firstPageRing : lastPageRing;
    const glm::vec3 normal = glm::normalize(glm::vec3(frames[2 * packet][1]));
    return std::abs(glm::dot(bindingPoint(spine, bindingRing) - bindingPoint(spine, float(start)),
                             normal)) /
           (paperLayers - 1);
}

bool sameFrames(const std::array<glm::mat4, 5> &a, const std::array<glm::mat4, 5> &b) {
    for (size_t part = 0; part < a.size(); ++part)
        for (int axis = 0; axis < 4; ++axis)
            if (glm::any(glm::notEqual(a[part][axis], b[part][axis]))) return false;
    return true;
}

struct PaperPacket {
    std::vector<glm::vec3> *nodes;
    std::array<glm::vec3, paperLayers> roots;
    glm::vec3 along, normal;
    float spacing, layerGap;

    glm::vec3 &point(int layer, int node) { return (*nodes)[layer * paperNodes + node]; }
};

void preserveLength(PaperPacket &packet, int layer, int node) {
    glm::vec3 &a = packet.point(layer, node);
    glm::vec3 &b = packet.point(layer, node + 1);
    const glm::vec3 edge = b - a;
    const float length = glm::length(edge);
    if (length < 0.0000001f) return;
    const glm::vec3 correction = edge * ((length - packet.spacing) / length);
    if (node == 0)
        b -= correction;
    else {
        a += correction * 0.5f;
        b -= correction * 0.5f;
    }
}

void resistBending(PaperPacket &packet, int layer, int node) {
    const float movable = node > 1 ? 1.0f : 0.0f;
    const glm::vec3 curvature = packet.point(layer, node - 1) - 2.0f * packet.point(layer, node) +
                                packet.point(layer, node + 1);
    const glm::vec3 correction = curvature * (0.8f / (movable + 5.0f));
    packet.point(layer, node - 1) -= movable * correction;
    packet.point(layer, node) += 2.0f * correction;
    packet.point(layer, node + 1) -= correction;
}

void separateLayers(PaperPacket &lower, int lowerLayer, PaperPacket &upper, int upperLayer,
                    float gap, const glm::vec3 &along, const glm::vec3 &normal,
                    bool lowerFixed = false) {
    std::array<float, paperNodes> coordinates;
    for (int node = 0; node < paperNodes; ++node)
        coordinates[node] = glm::dot(lower.point(lowerLayer, node), along);
    int segment = 0;
    for (int j = 1; j < paperNodes; ++j) {
        glm::vec3 &point = upper.point(upperLayer, j);
        const float x = glm::dot(point, along);
        while (segment > 0 && x < coordinates[segment])
            --segment;
        while (segment < paperNodes - 2 && x > coordinates[segment + 1])
            ++segment;
        const float left = coordinates[segment], right = coordinates[segment + 1];
        if (x < left || x > right || right - left < 0.0000001f) continue;
        glm::vec3 &a = lower.point(lowerLayer, segment);
        glm::vec3 &b = lower.point(lowerLayer, segment + 1);
        const float t = (x - left) / (right - left);
        const float separation = glm::dot(point - glm::mix(a, b, t), normal);
        if (separation < gap) {
            const float wa = !lowerFixed && segment > 0 ? 1.0f : 0.0f;
            const float wb = lowerFixed ? 0.0f : 1.0f;
            const float u = 1.0f - t;
            const glm::vec3 correction =
                normal * ((gap - separation) / (1.0f + wa * u * u + wb * t * t));
            point += correction;
            a -= wa * u * correction;
            b -= wb * t * correction;
        }
    }
}

struct CoverContact {
    glm::vec3 center, along, normal;
    float halfWidth, halfThickness;
};

void supportBindingEdge(PaperPacket &packet, int layer, const CoverContact &cover, float padding) {
    const glm::vec3 &root = packet.point(layer, 0);
    glm::vec3 &next = packet.point(layer, 1);
    const float ax = glm::dot(root - cover.center, cover.along);
    const float bx = glm::dot(next - cover.center, cover.along);
    const float dx = bx - ax;
    if (std::abs(dx) < 0.0000001f) return;
    const float left = (-cover.halfWidth - ax) / dx;
    const float right = (cover.halfWidth - ax) / dx;
    const float enter = glm::max(0.0f, glm::min(left, right));
    const float exit = glm::min(1.0f, glm::max(left, right));
    if (enter > exit) return;
    const float ay = glm::dot(root - cover.center, cover.normal);
    const float by = glm::dot(next - cover.center, cover.normal);
    const float t = ay < by ? enter : exit;
    if (t < 0.000001f) return;
    const float height = glm::mix(ay, by, t);
    const float support = cover.halfThickness + 0.0008f;
    if (height < support && height > -cover.halfThickness - padding)
        next += cover.normal * ((support - height) / t);
}

struct BookmarkContact {
    glm::vec3 center, along, normal, axis;
    float halfWidth, halfHeight, length;
    int contactNode = (paperNodes - 1) / 2;
    float contactBlend = 0.0f;

    glm::mat4 transform() const {
        return glm::mat4(glm::vec4(along * (2.0f * halfWidth), 0),
                         glm::vec4(normal * (2.0f * halfHeight), 0), glm::vec4(axis * length, 0),
                         glm::vec4(center, 1));
    }
};

BookmarkContact makeBookmark(const glm::vec3 &support, const glm::vec3 &along,
                             const glm::vec3 &normal, const std::array<glm::mat4, 5> &frames,
                             float scale, float thicknessScale) {
    scale = glm::max(scale, 0.01f);
    const float thickness = glm::length(glm::vec3(frames[0][1]));
    const float back = (-glm::length(glm::vec3(frames[3][2])) * 0.5f - thickness * 0.2f) * scale;
    const float front = (glm::length(glm::vec3(frames[0][2])) * 0.5f + thickness * 2.5f) * scale;
    const glm::vec3 axis = glm::normalize(glm::vec3(frames[0][2]));
    const float halfHeight = thickness * 0.15f * scale * glm::max(thicknessScale, 0.01f);
    return {support + normal * halfHeight + axis * ((back + front) * 0.5f),
            along,
            normal,
            axis,
            thickness * 0.90f * scale,
            halfHeight,
            front - back};
}

BookmarkContact restingBookmark(PaperPacket &lower, const std::array<glm::mat4, 5> &frames,
                                float scale, float thicknessScale) {
    const glm::vec3 middle = lower.point(paperLayers - 1, (paperNodes - 1) / 2);
    BookmarkContact bookmark =
        makeBookmark(middle, lower.along, lower.normal, frames, scale, thicknessScale);
    float height = 0.0f;
    for (int j = 0; j < paperNodes - 1; ++j) {
        const glm::vec3 a = lower.point(paperLayers - 1, j) - middle;
        const glm::vec3 b = lower.point(paperLayers - 1, j + 1) - middle;
        const float ax = glm::dot(a, lower.along), bx = glm::dot(b, lower.along);
        const float ay = glm::dot(a, lower.normal), by = glm::dot(b, lower.normal);
        const float left = glm::max(-bookmark.halfWidth, glm::min(ax, bx));
        const float right = glm::min(bookmark.halfWidth, glm::max(ax, bx));
        if (left > right || std::abs(bx - ax) < 0.0000001f) continue;
        const float slope = (by - ay) / (bx - ax);
        const float x = slope >= 0.0f ? right : left;
        const float support = ay + (x - ax) * slope;
        if (support >= height) {
            height = support;
            bookmark.contactNode = j;
            bookmark.contactBlend = glm::clamp((x - ax) / (bx - ax), 0.0f, 1.0f);
        }
    }
    bookmark.center += lower.normal * (height + 0.0004f);
    return bookmark;
}

void supportOnBookmark(PaperPacket &upper, const BookmarkContact &bookmark, int layer, int node,
                       bool inflateLayers = true) {
    glm::vec3 &a = upper.point(layer, node);
    glm::vec3 &b = upper.point(layer, node + 1);
    const float padding =
        (inflateLayers ? (paperLayers - 1 - layer) * upper.layerGap : 0.0f) + 0.0007f;
    const float halfWidth = bookmark.halfWidth + padding;
    const float halfHeight = bookmark.halfHeight + padding;
    const float ax = glm::dot(a - bookmark.center, bookmark.along);
    const float bx = glm::dot(b - bookmark.center, bookmark.along);
    const float ay = glm::dot(a - bookmark.center, bookmark.normal);
    const float by = glm::dot(b - bookmark.center, bookmark.normal);
    const float left = glm::max(-halfWidth, glm::min(ax, bx));
    const float right = glm::min(halfWidth, glm::max(ax, bx));
    if (left > right) return;
    float t = ay < by ? 0.0f : 1.0f;
    if (std::abs(bx - ax) > 0.0000001f) {
        const float slope = (by - ay) / (bx - ax);
        const float x = slope >= 0.0f ? left : right;
        t = glm::clamp((x - ax) / (bx - ax), 0.0f, 1.0f);
    }
    const float penetration = halfHeight - glm::mix(ay, by, t);
    if (penetration <= 0.0f) return;
    const float wa = node > 0 ? 1.0f : 0.0f;
    const float u = 1.0f - t;
    const float weight = wa * u * u + t * t;
    if (weight < 0.000001f) return;
    const glm::vec3 correction = bookmark.normal * (penetration / weight);
    a += wa * u * correction;
    b += t * correction;
}

void relaxPaper(std::array<PaperPacket, 2> &packets, const std::array<glm::mat4, 5> &frames,
                int iterations, const glm::mat4 *closingCover, bool bookmarkEnabled,
                float bookmarkScale, float bookmarkThicknessScale) {
    std::array<CoverContact, 2> covers;
    for (int p = 0; p < 2; ++p) {
        covers[p] = {glm::vec3(frames[2 * p][3]), packets[p].along, packets[p].normal,
                     glm::length(glm::vec3(frames[2 * p][0])) * 0.5f,
                     glm::length(glm::vec3(frames[2 * p][1])) * 0.5f};
    }
    const glm::vec3 depth = glm::normalize(glm::vec3(frames[0][2]));
    const glm::vec3 gravity =
        glm::vec3(0, -9.81f, 0) - depth * glm::dot(depth, glm::vec3(0, -9.81f, 0));
    constexpr float relaxationStep = 0.00125f;
    constexpr float sampleScale = 32.0f / (paperNodes - 1);
    constexpr float loadScale = sampleScale * sampleScale * sampleScale * sampleScale;
    const glm::vec3 load = gravity * (relaxationStep * relaxationStep * loadScale);
    const float contactPadding = glm::length(glm::vec3(frames[3][0])) / 16.0f;
    for (int iteration = 0; iteration < iterations; ++iteration) {
        if (closingCover && bookmarkEnabled) {
            const BookmarkContact contact =
                restingBookmark(packets[0], frames, bookmarkScale, bookmarkThicknessScale);
            const glm::vec3 inward = -glm::normalize(glm::vec3((*closingCover)[1]));
            const float clearance =
                glm::dot(contact.center - glm::vec3((*closingCover)[3]), inward) -
                glm::length(glm::vec3((*closingCover)[1])) * 0.5f;
            const float required =
                contact.halfHeight + packets[1].layerGap * (paperLayers - 1) + 0.002f;
            const float vertical = -glm::dot(inward, contact.normal);
            const float compression =
                vertical > 0.0001f
                    ? glm::clamp((required - clearance) / vertical, 0.0f, packets[0].spacing * 0.5f)
                    : 0.0f;
            const float t = contact.contactBlend, u = 1.0f - t;
            const glm::vec3 contactMove = contact.normal * (compression / (u * u + t * t));
            if (contact.contactNode > 0)
                packets[0].point(paperLayers - 1, contact.contactNode) -= u * contactMove;
            packets[0].point(paperLayers - 1, contact.contactNode + 1) -= t * contactMove;
        }
        for (PaperPacket &packet : packets) {
            for (int layer = 0; layer < paperLayers; ++layer) {
                for (int j = 1; j < paperNodes; ++j)
                    packet.point(layer, j) += load;
                for (int j = 1; j < paperNodes - 1; ++j)
                    resistBending(packet, layer, j);
                for (int j = paperNodes - 2; j > 0; --j)
                    resistBending(packet, layer, j);
                packet.point(layer, 1) =
                    glm::mix(packet.point(layer, 1),
                             packet.roots[layer] + packet.along * packet.spacing, 0.1f);
                for (int j = 0; j < paperNodes - 1; ++j)
                    preserveLength(packet, layer, j);
                for (int j = paperNodes - 2; j >= 0; --j)
                    preserveLength(packet, layer, j);
                for (int j = 1; j < paperNodes; ++j) {
                    const float forward =
                        glm::dot(packet.point(layer, j) - packet.point(layer, j - 1), packet.along);
                    if (forward >= packet.spacing * 0.1f) continue;
                    const glm::vec3 correction = packet.along * (packet.spacing * 0.1f - forward);
                    packet.point(layer, j) += correction * (j == 1 ? 1.0f : 0.5f);
                    if (j > 1) packet.point(layer, j - 1) -= correction * 0.5f;
                }
            }
            for (int layer = 1; layer < paperLayers; ++layer)
                separateLayers(packet, layer - 1, packet, layer, packet.layerGap, packet.along,
                               packet.normal);
            for (int layer = paperLayers - 1; layer > 0; --layer)
                separateLayers(packet, layer - 1, packet, layer, packet.layerGap, packet.along,
                               packet.normal);
        }
        separateLayers(packets[0], paperLayers - 1, packets[1], paperLayers - 1, 0.0f,
                       packets[0].along, packets[0].normal);
        if (bookmarkEnabled) {
            const BookmarkContact bookmark =
                restingBookmark(packets[0], frames, bookmarkScale, bookmarkThicknessScale);
            for (int layer = 0; layer < paperLayers; ++layer) {
                for (int node = 0; node < paperNodes - 1; ++node)
                    supportOnBookmark(packets[1], bookmark, layer, node);
                for (int node = paperNodes - 2; node >= 0; --node)
                    supportOnBookmark(packets[1], bookmark, layer, node);
            }
        }
        for (PaperPacket &packet : packets) {
            for (int layer = 0; layer < paperLayers; ++layer) {
                for (int j = 1; j < paperNodes; ++j) {
                    glm::vec3 &point = packet.point(layer, j);
                    for (const CoverContact &cover : covers) {
                        const glm::vec3 offset = point - cover.center;
                        const float x = glm::dot(offset, cover.along);
                        const float height = glm::dot(offset, cover.normal);
                        if (std::abs(x) <= cover.halfWidth + contactPadding &&
                            height < cover.halfThickness + 0.0008f &&
                            height > -cover.halfThickness - contactPadding) {
                            point += cover.normal * (cover.halfThickness + 0.0008f - height);
                        }
                    }
                }
                for (const CoverContact &cover : covers)
                    supportBindingEdge(packet, layer, cover, contactPadding);
                packet.point(layer, 0) = packet.roots[layer];
            }
        }
    }
}

void correctBakedContacts(std::array<PaperPacket, 2> &packets,
                          const std::array<glm::mat4, 5> &frames, bool bookmarkEnabled,
                          float bookmarkScale, float bookmarkThicknessScale,
                          bool lowerFixed = false) {
    std::array<CoverContact, 2> covers;
    for (int p = 0; p < 2; ++p)
        covers[p] = {glm::vec3(frames[2 * p][3]), packets[p].along, packets[p].normal,
                     glm::length(glm::vec3(frames[2 * p][0])) * 0.5f,
                     glm::length(glm::vec3(frames[2 * p][1])) * 0.5f};
    const float padding = glm::length(glm::vec3(frames[3][0])) / 16.0f;
    for (int pass = 0; pass < 2; ++pass) {
        for (int p = lowerFixed ? 1 : 0; p < 2; ++p) {
            PaperPacket &packet = packets[p];
            for (int layer = 1; layer < paperLayers; ++layer)
                separateLayers(packet, layer - 1, packet, layer, packet.layerGap, packet.along,
                               packet.normal);
        }
        separateLayers(packets[0], paperLayers - 1, packets[1], paperLayers - 1, 0.0f,
                       packets[0].along, packets[0].normal, lowerFixed);
        if (bookmarkEnabled) {
            const BookmarkContact bookmark =
                restingBookmark(packets[0], frames, bookmarkScale, bookmarkThicknessScale);
            for (int layer = 0; layer < paperLayers; ++layer) {
                for (int node = 0; node < paperNodes - 1; ++node)
                    supportOnBookmark(packets[1], bookmark, layer, node, !lowerFixed);
                for (int node = paperNodes - 2; node >= 0; --node)
                    supportOnBookmark(packets[1], bookmark, layer, node, !lowerFixed);
            }
        }
        for (int p = lowerFixed ? 1 : 0; p < 2; ++p) {
            PaperPacket &packet = packets[p];
            for (int layer = 0; layer < paperLayers; ++layer) {
                for (int node = 1; node < paperNodes; ++node) {
                    glm::vec3 &point = packet.point(layer, node);
                    for (const CoverContact &cover : covers) {
                        const glm::vec3 offset = point - cover.center;
                        const float x = glm::dot(offset, cover.along);
                        const float y = glm::dot(offset, cover.normal);
                        if (std::abs(x) <= cover.halfWidth + padding &&
                            y < cover.halfThickness + 0.0008f && y > -cover.halfThickness - padding)
                            point += cover.normal * (cover.halfThickness + 0.0008f - y);
                    }
                }
                for (const CoverContact &cover : covers)
                    supportBindingEdge(packet, layer, cover, padding);
                packet.point(layer, 0) = packet.roots[layer];
            }
        }
    }
}

void makePageMesh(std::vector<float> &vertices, const PaperPacket &packet,
                  const CurvedVertices &spine, int firstRing, float lastRing,
                  const glm::vec3 &halfDepth) {
    vertices.resize(pageFloatCount);
    for (int row = 0; row <= curveSegments; ++row) {
        const float t = static_cast<float>(row) / curveSegments;
        const float layer = t * (paperLayers - 1);
        const int a = glm::min(static_cast<int>(layer), paperLayers - 2);
        const float blend = layer - a;
        const glm::vec3 root = bindingPoint(spine, glm::mix(float(firstRing), float(lastRing), t));
        const glm::vec3 correction = root - glm::mix(packet.roots[a], packet.roots[a + 1], blend);
        const auto sample = [&](int node) {
            return glm::mix((*packet.nodes)[a * paperNodes + node],
                            (*packet.nodes)[(a + 1) * paperNodes + node], blend) +
                   correction;
        };
        for (int j = 0; j < pageRingSize; ++j) {
            const bool front = j <= pageSteps;
            const int column = front ? j : pageRingSize - 1 - j;
            const float node = float(column * (paperNodes - 1)) / pageSteps;
            const int left = glm::min(static_cast<int>(node), paperNodes - 2);
            const glm::vec3 point = glm::mix(sample(left), sample(left + 1), node - left) +
                                    (front ? -halfDepth : halfDepth);
            for (int axis = 0; axis < 3; ++axis)
                vertices[3 * (row * pageRingSize + j) + axis] = point[axis];
        }
    }
}

template <typename Vertices>
float meshHitFraction(const Vertices &vertices, const std::vector<unsigned int> &indices,
                      const glm::vec3 &rayStart, const glm::vec3 &direction) {
    float nearest = std::numeric_limits<float>::infinity();
    for (size_t i = 0; i < indices.size(); i += 3) {
        const glm::vec3 a = glm::make_vec3(vertices.data() + 3 * indices[i]);
        const glm::vec3 ab = glm::make_vec3(vertices.data() + 3 * indices[i + 1]) - a;
        const glm::vec3 ac = glm::make_vec3(vertices.data() + 3 * indices[i + 2]) - a;
        const glm::vec3 p = glm::cross(direction, ac);
        const float det = glm::dot(ab, p);
        if (std::abs(det) < 0.000001f) continue;
        const glm::vec3 offset = rayStart - a;
        const float u = glm::dot(offset, p) / det;
        const glm::vec3 q = glm::cross(offset, ab);
        const float v = glm::dot(direction, q) / det;
        const float t = glm::dot(ac, q) / det;
        if (u >= 0.0f && v >= 0.0f && u + v <= 1.0f && t >= 0.0f && t <= 1.0f)
            nearest = glm::min(nearest, t);
    }
    return nearest;
}

float bookmarkHitFraction(const glm::mat4 &frame, const glm::vec3 &start,
                          const glm::vec3 &direction) {
    float nearest = std::numeric_limits<float>::infinity();
    const auto parts = setSquareParts(frame);
    for (size_t arm = 0; arm < parts.size(); ++arm) {
        const glm::mat4 &part = parts[arm];
        const glm::mat4 inverse = glm::inverse(part);
        const glm::vec3 origin(inverse * glm::vec4(start, 1));
        const glm::vec3 ray(inverse * glm::vec4(direction, 0));
        float enter = 0.0f, exit = 1.0f;
        for (int axis = 0; axis < 3; ++axis) {
            if (std::abs(ray[axis]) < 0.000001f) {
                if (std::abs(origin[axis]) > 0.5f) exit = -1.0f;
                continue;
            }
            const float a = (-0.5f - origin[axis]) / ray[axis];
            const float b = (0.5f - origin[axis]) / ray[axis];
            enter = glm::max(enter, glm::min(a, b));
            exit = glm::min(exit, glm::max(a, b));
        }
        const glm::vec4 plane = setSquareEndPlane(part, arm);
        const float distance = glm::dot(plane, glm::vec4(origin, 1));
        const float rate = glm::dot(glm::vec3(plane), ray);
        if (std::abs(rate) < 0.000001f) {
            if (distance > 0.0f) exit = -1.0f;
        } else if (rate > 0.0f)
            exit = glm::min(exit, -distance / rate);
        else
            enter = glm::max(enter, -distance / rate);
        if (enter <= exit) nearest = glm::min(nearest, enter);
    }
    return nearest;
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
        std::cerr << "Book shader error: " << log << '\n';
        glDeleteShader(shader);
        return 0;
    }
    return shader;
}
}

Book::Book(const glm::vec3 &pos, const glm::vec3 &extent, bool withBookmark)
    : position(pos), rotation(0.0f), dimensions(extent), color(0.48f, 0.19f, 0.13f),
      bookmarkEnabled(withBookmark) {
    if (!bookmarkEnabled) return;
    float length = 0.0f;
    const auto frames = parts(length, 0.0f);
    const auto spine = bendBlock(frames[1], length);
    const glm::vec3 normal = glm::normalize(glm::vec3(frames[0][1]));
    const BookmarkContact bookmark =
        makeBookmark(bindingPoint(spine, float(pageBindingRing())) + glm::vec3(frames[3][0]) * 0.5f,
                     glm::normalize(glm::vec3(frames[0][0])), normal, frames, bookmarkScale,
                     bookmarkThicknessScale);
    bookmarkFrame = bookmark.transform();
    bookmarkClearance = bookmark.halfHeight +
                        std::abs(glm::dot(bindingPoint(spine, float(lastPageRing)) -
                                              bindingPoint(spine, float(pageBindingRing())),
                                          normal)) +
                        0.002f;
    openingAngle = minimumClosingAngle();
}

bool Book::initialize() {
    if (program) return true;
    const char *vertexSource = R"(
        #version 330 core
        layout(location = 0) in vec3 aPos;
        layout(location = 1) in vec3 aMaterialPosition;
        layout(location = 2) in vec2 aPageUV;
        uniform mat4 uMVP;
        uniform mat4 uModel;
        out vec3 vPosition;
        out vec3 vWorldPosition;
        out vec3 vMaterialPosition;
        out vec2 vPageUV;

        void main() {
            vPosition = aPos;
            vWorldPosition = vec3(uModel * vec4(aPos, 1.0));
            vMaterialPosition = aMaterialPosition;
            vPageUV = aPageUV;
            gl_Position = uMVP * vec4(aPos, 1.0);
        }
    )";
    const char *fragmentSource = R"(
        #version 330 core
        in vec3 vPosition;
        in vec3 vWorldPosition;
        in vec3 vMaterialPosition;
        in vec2 vPageUV;
        uniform vec3 uColor;
        uniform vec3 uCameraPosition;
        uniform vec3 uMaterialSize;
        uniform vec2 uPatternOffset;
        uniform bool uLeather;
        uniform sampler2D uLeatherTexture;
        uniform sampler2D uPageTexture;
        uniform bool uPagePrint;
        uniform float uPageSide;
        out vec4 FragColor;

        void main() {
            if (!uLeather) {
                vec3 normal = normalize(cross(dFdx(vPosition), dFdy(vPosition)));
                float shade = 0.65 + 0.35 * abs(dot(normal, normalize(vec3(0.4, 1.0, 0.7))));
                vec3 color = uColor;
                if (uPagePrint) {
                    vec2 uv = vec2(0.5 + 0.5 * uPageSide * vPageUV.x, vPageUV.y);
                    vec4 artwork = texture(uPageTexture, uv);
                    color *= mix(vec3(1.0), artwork.rgb, artwork.a);
                }
                FragColor = vec4(color * shade, 1.0);
                return;
            }
            vec3 materialNormal = abs(cross(dFdx(vMaterialPosition), dFdy(vMaterialPosition)));
            vec2 uv, size;
            if (materialNormal.y >= max(materialNormal.x, materialNormal.z)) {
                uv = vMaterialPosition.xz + 0.5;
                size = uMaterialSize.xz;
            } else if (materialNormal.x >= materialNormal.z) {
                uv = vMaterialPosition.yz + 0.5;
                size = uMaterialSize.yz;
            } else {
                uv = vMaterialPosition.xy + 0.5;
                size = uMaterialSize.xy;
            }
            vec2 grainUV = uv * size * 4.0 + uPatternOffset;
            vec4 grain = texture(uLeatherTexture, grainUV);
            float mottle = texture(uLeatherTexture, uv + uPatternOffset).a;
            vec3 dx = dFdx(vWorldPosition), dy = dFdy(vWorldPosition);
            vec3 normal = normalize(cross(dx, dy));
            vec3 toCamera = uCameraPosition - vWorldPosition;
            vec3 viewDirection = toCamera / max(length(toCamera), 0.00001);
            if (dot(normal, viewDirection) < 0.0) normal = -normal;
            vec2 du = dFdx(grainUV), dv = dFdy(grainUV);
            vec3 acrossY = cross(dy, normal), acrossX = cross(normal, dx);
            vec3 tangent = acrossY * du.x + acrossX * dv.x;
            vec3 bitangent = acrossY * du.y + acrossX * dv.y;
            float inverseScale =
                inversesqrt(max(max(dot(tangent, tangent), dot(bitangent, bitangent)), 1e-12));
            vec2 bump = (grain.rg * 2.0 - 1.0) * 1.6;
            normal = normalize(normal * sqrt(max(1.0 - dot(bump, bump), 0.01)) +
                               inverseScale * (tangent * bump.x + bitangent * bump.y));
            vec3 lightDirection = normalize(vec3(-0.45, 0.8, 0.7));
            float diffuse = max(dot(normal, lightDirection), 0.0);
            vec3 halfVector = lightDirection + viewDirection;
            halfVector /= max(length(halfVector), 0.00001);
            float nDotH = max(dot(normal, halfVector), 0.0);
            float gloss = 0.75 * pow(nDotH, mix(12.0, 20.0, mottle)) + 0.25 * pow(nDotH, 4.0);
            float tint = mix(0.80, 1.14, grain.b) * mix(0.90, 1.10, mottle);
            vec3 color = uColor * tint * (0.65 + 0.35 * diffuse);
            color += vec3(1.0, 0.97, 0.93) * (0.12 * gloss * diffuse);
            FragColor = vec4(color, 1.0);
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
        std::cerr << "Book link error: " << log << '\n';
        shutdown();
        return false;
    }
    mvpLocation = glGetUniformLocation(program, "uMVP");
    colorLocation = glGetUniformLocation(program, "uColor");
    modelLocation = glGetUniformLocation(program, "uModel");
    cameraLocation = glGetUniformLocation(program, "uCameraPosition");
    leatherLocation = glGetUniformLocation(program, "uLeather");
    materialSizeLocation = glGetUniformLocation(program, "uMaterialSize");
    patternOffsetLocation = glGetUniformLocation(program, "uPatternOffset");
    textureLocation = glGetUniformLocation(program, "uLeatherTexture");
    pageTextureLocation = glGetUniformLocation(program, "uPageTexture");
    pagePrintLocation = glGetUniformLocation(program, "uPagePrint");
    pageSideLocation = glGetUniformLocation(program, "uPageSide");
    if (!createLeatherTexture() || !loadPageTexture(L"SmallBookPage.png", pageTextures[0]) ||
        !loadPageTexture(L"BigBookPage.png", pageTextures[1])) {
        shutdown();
        return false;
    }
    const unsigned int indices[] = {0, 2, 1, 0, 3, 2, 4, 5, 6, 4, 6, 7, 0, 1, 5, 0, 5, 4,
                                    3, 7, 6, 3, 6, 2, 1, 2, 6, 1, 6, 5, 0, 4, 7, 0, 7, 3};
    GLint previousVao = 0, previousBuffer = 0;
    glGetIntegerv(GL_VERTEX_ARRAY_BINDING, &previousVao);
    glGetIntegerv(GL_ARRAY_BUFFER_BINDING, &previousBuffer);
    glGenVertexArrays(1, &vao);
    glGenBuffers(1, &vbo);
    glGenBuffers(1, &ebo);
    glGenBuffers(1, &materialVbo);
    glGenBuffers(1, &pageUvVbo);
    if (!vao || !vbo || !ebo || !materialVbo || !pageUvVbo) {
        shutdown();
        return false;
    }
    glBindVertexArray(vao);
    glBindBuffer(GL_ARRAY_BUFFER, vbo);
    glBufferData(GL_ARRAY_BUFFER, sizeof(cubeVertices) + pageFloatCount * sizeof(float), nullptr,
                 GL_DYNAMIC_DRAW);
    glBufferSubData(GL_ARRAY_BUFFER, 0, sizeof(cubeVertices), cubeVertices.data());
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, ebo);
    std::vector<unsigned int> meshIndices(std::begin(indices), std::end(indices));
    for (const unsigned int index : curveIndices)
        meshIndices.push_back(index + 8);
    for (const unsigned int index : pageIndices)
        meshIndices.push_back(index + 8);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, meshIndices.size() * sizeof(unsigned int),
                 meshIndices.data(), GL_STATIC_DRAW);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 3 * sizeof(float), nullptr);
    glEnableVertexAttribArray(0);
    std::vector<float> materialPositions(cubeVertices.begin(), cubeVertices.end());
    for (int ring = 0; ring <= curveSegments; ++ring) {
        for (int corner = 0; corner < 4; ++corner) {
            materialPositions.push_back(corner == 1 || corner == 2 ? 0.5f : -0.5f);
            materialPositions.push_back(float(ring) / curveSegments - 0.5f);
            materialPositions.push_back(corner >= 2 ? 0.5f : -0.5f);
        }
    }
    glBindBuffer(GL_ARRAY_BUFFER, materialVbo);
    glBufferData(GL_ARRAY_BUFFER, materialPositions.size() * sizeof(float),
                 materialPositions.data(), GL_STATIC_DRAW);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 3 * sizeof(float), nullptr);
    std::vector<float> pageUVs(8 * 2, 0.0f);
    for (int row = 0; row <= curveSegments; ++row) {
        for (int j = 0; j < pageRingSize; ++j) {
            const bool front = j <= pageSteps;
            const int column = front ? j : pageRingSize - 1 - j;
            pageUVs.push_back(float(column) / pageSteps);
            pageUVs.push_back(front ? 0.0f : 1.0f);
        }
    }
    glBindBuffer(GL_ARRAY_BUFFER, pageUvVbo);
    glBufferData(GL_ARRAY_BUFFER, pageUVs.size() * sizeof(float), pageUVs.data(), GL_STATIC_DRAW);
    glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, 2 * sizeof(float), nullptr);
    glBindVertexArray(static_cast<GLuint>(previousVao));
    glBindBuffer(GL_ARRAY_BUFFER, static_cast<GLuint>(previousBuffer));
    return true;
}

void Book::shutdown() {
    glDeleteTextures(static_cast<GLsizei>(pageTextures.size()), pageTextures.data());
    pageTextures.fill(0);
    if (pageUvVbo) glDeleteBuffers(1, &pageUvVbo);
    if (leatherTexture) glDeleteTextures(1, &leatherTexture);
    if (materialVbo) glDeleteBuffers(1, &materialVbo);
    if (ebo) glDeleteBuffers(1, &ebo);
    if (vbo) glDeleteBuffers(1, &vbo);
    if (vao) glDeleteVertexArrays(1, &vao);
    if (program) glDeleteProgram(program);
    program = vao = vbo = ebo = 0;
    materialVbo = leatherTexture = 0;
    pageUvVbo = 0;
    mvpLocation = colorLocation = -1;
    modelLocation = cameraLocation = leatherLocation = -1;
    materialSizeLocation = patternOffsetLocation = textureLocation = -1;
    pageTextureLocation = pagePrintLocation = pageSideLocation = -1;
}

float Book::pageBindingRing() const {
    if (equalPageThickness) return (firstPageRing + lastPageRing) * 0.5f;
    return glm::mix(float(firstPageRing), float(lastPageRing),
                    glm::clamp(lowerPageShare, 0.05f, 0.95f));
}

bool Book::pagePosesMatch() const {
    if (pagePoses.front().offsets[0].empty() || bakedBindingRing != pageBindingRing() ||
        bakedFixedSpine != fixedSpine ||
        (bookmarkEnabled && (bakedBookmarkScale != bookmarkScale ||
                             bakedBookmarkThicknessScale != bookmarkThicknessScale)))
        return false;
    float length = 0.0f;
    const auto frames = parts(length, 0.0f);
    for (size_t part = 0; part < frames.size(); ++part)
        for (int axis = 0; axis < 3; ++axis)
            if (glm::any(
                    glm::greaterThan(glm::abs(frames[part][axis] - bakedRestFrames[part][axis]),
                                     glm::vec4(0.000001f))))
                return false;
    return true;
}

bool Book::loadFixedPagePoses(float maximumAngle) {
    static_assert(paperLayers == book_pose_data::layerCount &&
                      paperNodes == book_pose_data::nodeCount,
                  "Rebuild the stored page poses after changing the paper resolution.");
    if (rotation != glm::vec3(0.0f) || spineTilt != 0.0f) return false;
    for (const auto &preset : book_pose_data::presets) {
        if (dimensions != glm::make_vec3(preset.dimensions.data()) ||
            coverScale != glm::make_vec2(preset.coverScale.data()) ||
            spineHeight != preset.spineHeight || maximumAngle != preset.maximumAngle ||
            bookmarkEnabled != preset.bookmark || pageBindingRing() != preset.bindingRing ||
            (bookmarkEnabled && bookmarkScale != preset.bookmarkScale) ||
            (bookmarkEnabled && !fixedSpine &&
             bookmarkThicknessScale != preset.bookmarkThicknessScale))
            continue;
        maximumOpeningAngle = preset.maximumAngle;
        size_t offset = 0;
        for (size_t pose = 0; pose < pagePoses.size(); ++pose) {
            pagePoses[pose].angle = pose == 0 ? preset.closedAngle : preset.maximumAngle;
            for (auto &packet : pagePoses[pose].offsets) {
                packet.resize(paperLayers * paperNodes);
                for (auto &point : packet) {
                    point = glm::vec2(preset.offsets[offset], preset.offsets[offset + 1]);
                    offset += 2;
                }
            }
        }
        return true;
    }
    return false;
}

void Book::prepareFixedPagePoses() {
    float length = 0.0f;
    bakedBindingRing = pageBindingRing();
    bakedBookmarkScale = bookmarkScale;
    bakedBookmarkThicknessScale = bookmarkThicknessScale;
    bakedFixedSpine = fixedSpine;
    bakedRestFrames = parts(length, 0.0f);
    const auto spine = bendBlock(bakedRestFrames[1], length);
    for (int p = 0; p < 2; ++p)
        bakedLayerGaps[p] = pageLayerGap(spine, bakedRestFrames, p, pageBindingRing());
    openingAngle = glm::clamp(openingAngle, pagePoses.front().angle, maximumOpeningAngle);
    for (auto &nodes : pageNodes)
        nodes.clear();
    refreshBakedPages();
    if (fixedSpine && !open) {
        openingAngle = minimumClosingAngle();
        refreshBakedPages();
    }
}

void Book::useFixedPagePoses(float maximumAngle, float sag) {
    maximumAngle = glm::clamp(maximumAngle, 1.0f, 180.0f);
    upperPageSag = glm::clamp(sag, 0.0f, 0.25f);
    if (loadFixedPagePoses(maximumAngle)) {
        prepareFixedPagePoses();
        return;
    }
    Book reference = *this;
    reference.pagePoses = {};
    reference.maximumOpeningAngle = 180.0f;
    reference.setOpen(true, false);
    const auto capture = [&]() {
        PagePose pose;
        pose.angle = reference.openingAngle;
        float length = 0.0f;
        const auto frames = reference.parts(length, pose.angle);
        for (int p = 0; p < 2; ++p) {
            const glm::vec3 along = glm::normalize(glm::vec3(frames[3 + p][0]));
            const glm::vec3 normal =
                glm::normalize(glm::vec3(frames[2 * p][1])) * (p == 0 ? 1.0f : -1.0f);
            pose.offsets[p].reserve(paperLayers * paperNodes);
            for (int layer = 0; layer < paperLayers; ++layer) {
                const glm::vec3 root = reference.pageNodes[p][layer * paperNodes];
                for (int node = 0; node < paperNodes; ++node) {
                    const glm::vec3 offset =
                        reference.pageNodes[p][layer * paperNodes + node] - root;
                    pose.offsets[p].emplace_back(glm::dot(offset, along), glm::dot(offset, normal));
                }
            }
        }
        return pose;
    };
    pagePoses.back() = capture();
    reference.setOpen(false);
    for (int frame = 0; frame < 240; ++frame)
        reference.update(1.0f / 60.0f);
    pagePoses.front() = capture();
    maximumOpeningAngle = glm::max(maximumAngle, pagePoses.front().angle + 0.001f);
    if (maximumOpeningAngle < 180.0f) {
        reference.setOpen(true);
        PagePose previous = pagePoses.front();
        while (reference.openingAngle < maximumOpeningAngle) {
            previous = capture();
            reference.update(1.0f / 60.0f);
        }
        pagePoses.back() = capture();
        const float blend =
            (maximumOpeningAngle - previous.angle) / (pagePoses.back().angle - previous.angle);
        for (int p = 0; p < 2; ++p)
            for (size_t i = 0; i < pagePoses.back().offsets[p].size(); ++i)
                pagePoses.back().offsets[p][i] =
                    glm::mix(previous.offsets[p][i], pagePoses.back().offsets[p][i], blend);
    }
    pagePoses.back().angle = maximumOpeningAngle;
    float length = 0.0f;
    const auto openFrames = parts(length, maximumOpeningAngle);
    const auto openSpine = bendBlock(openFrames[1], length);
    for (int p = 0; p < 2; ++p) {
        const glm::vec3 normal =
            glm::normalize(glm::vec3(openFrames[2 * p][1])) * (p == 0 ? 1.0f : -1.0f);
        const glm::vec3 root =
            bindingPoint(openSpine, float(p == 0 ? firstPageRing : lastPageRing));
        const float rootHeight = glm::dot(root - glm::vec3(openFrames[2 * p][3]), normal);
        const float contactHeight = glm::length(glm::vec3(openFrames[2 * p][1])) * 0.5f + 0.0008f;
        auto &offsets = pagePoses.back().offsets[p];
        for (int node = 1; node < paperNodes; ++node) {
            const float t = float(node) / (paperNodes - 1);
            const float gap = glm::max(0.0f, rootHeight + offsets[node].y - contactHeight);
            const float correction = gap * glm::smoothstep(0.35f, 1.0f, t);
            for (int layer = 0; layer < paperLayers; ++layer)
                offsets[layer * paperNodes + node].y -= correction;
        }
    }
    prepareFixedPagePoses();
}

std::array<std::vector<glm::vec2>, 2> Book::samplePagePose(float angle) const {
    const PagePose &a = pagePoses.front(), &b = pagePoses.back();
    const float t = glm::smoothstep(a.angle, b.angle, angle);
    std::array<std::vector<glm::vec2>, 2> offsets;
    for (int p = 0; p < 2; ++p) {
        offsets[p].resize(paperLayers * paperNodes);
        for (size_t i = 0; i < offsets[p].size(); ++i)
            offsets[p][i] =
                glm::mix(a.offsets[p][i], b.offsets[p][i], fixedSpine && p == 0 ? 0.0f : t);
    }
    const float sag = dimensions.x * 0.76f * upperPageSag * t;
    for (int node = 1; node < paperNodes - 1; ++node) {
        const float u = glm::min(float(node) / (0.75f * (paperNodes - 1)), 1.0f);
        const float belly = 16.0f * u * u * (1.0f - u) * (1.0f - u);
        const glm::vec2 displacement(-sag * belly, sag * belly);
        for (int layer = 0; layer < paperLayers; ++layer)
            offsets[1][layer * paperNodes + node] += displacement;
    }
    return offsets;
}

void Book::refreshBakedPages() const {
    float length = 0.0f;
    const auto frames = parts(length, openingAngle);
    if (!pageNodes[0].empty() && sameFrames(frames, pageFrames)) return;
    const auto spine = bendBlock(frames[1], length);
    const auto offsets = samplePagePose(openingAngle);
    std::array<PaperPacket, 2> packets;
    for (int p = 0; p < 2; ++p) {
        PaperPacket &packet = packets[p];
        pageNodes[p].resize(paperLayers * paperNodes);
        packet.nodes = &pageNodes[p];
        packet.along = glm::normalize(glm::vec3(frames[3 + p][0]));
        packet.normal = glm::normalize(glm::vec3(frames[2 * p][1])) * (p == 0 ? 1.0f : -1.0f);
        packet.spacing = glm::length(glm::vec3(frames[3 + p][0])) / (paperNodes - 1);
        packet.layerGap = bakedLayerGaps[p];
        for (int layer = 0; layer < paperLayers; ++layer) {
            packet.roots[layer] = bindingPoint(
                spine, glm::mix(float(p == 0 ? firstPageRing : lastPageRing),
                                float(pageBindingRing()), float(layer) / (paperLayers - 1)));
            for (int node = 0; node < paperNodes; ++node) {
                const int i = layer * paperNodes + node;
                const glm::vec2 offset = offsets[p][i];
                packet.point(layer, node) =
                    packet.roots[layer] + packet.along * offset.x + packet.normal * offset.y;
            }
            packet.point(layer, 0) = packet.roots[layer];
        }
    }
    if (fixedSpine) {
        if (bookmarkEnabled) {
            const auto bookmark =
                restingBookmark(packets[0], frames, bookmarkScale, bookmarkThicknessScale);
            bookmarkFrame = bookmark.transform();
            bookmarkClearance =
                bookmark.halfHeight + packets[1].layerGap * (paperLayers - 1) + 0.002f;
        }
        PaperPacket &upper = packets[1];
        const glm::vec3 center(frames[2][3]);
        const float surface = glm::length(glm::vec3(frames[2][1])) * 0.5f + 0.0008f;
        const float blend =
            glm::smoothstep(minimumClosingAngle(), maximumOpeningAngle, openingAngle);
        const float endGap =
            glm::dot(upper.point(0, paperNodes - 1) - center, upper.normal) - surface;
        const glm::vec3 down = -glm::normalize(glm::vec3(frames[0][1]));
        const float tipDrop = upper.spacing * (paperNodes - 1) * 0.02f;
        for (int layer = 0; layer < paperLayers; ++layer) {
            const glm::vec3 root = upper.roots[layer];
            const float rootHeight = glm::dot(root - center, upper.normal);
            for (int node = 1; node < paperNodes; ++node) {
                const float u = float(node) / (paperNodes - 1);
                const glm::vec3 closed =
                    root + upper.along * (upper.spacing * node) +
                    upper.normal * ((surface + layer * upper.layerGap - rootHeight) *
                                    glm::smoothstep(0.0f, 0.18f, u)) +
                    down * (tipDrop * glm::smoothstep(0.78f, 1.0f, u));
                const glm::vec3 curved = upper.point(layer, node) -
                                         upper.normal * (endGap * glm::smoothstep(0.35f, 1.0f, u));
                upper.point(layer, node) = glm::mix(closed, curved, blend);
            }
        }
    }
    correctBakedContacts(packets, frames, bookmarkEnabled, bookmarkScale, bookmarkThicknessScale,
                         fixedSpine);
    for (int p = 0; p < 2; ++p)
        makePageMesh(pageMeshes[p], packets[p], spine, p == 0 ? firstPageRing : lastPageRing,
                     pageBindingRing(), glm::vec3(frames[3 + p][2]) * 0.5f);
    if (bookmarkEnabled) {
        const BookmarkContact bookmark =
            restingBookmark(packets[0], frames, bookmarkScale, bookmarkThicknessScale);
        bookmarkFrame = bookmark.transform();
        bookmarkClearance = bookmark.halfHeight + packets[1].layerGap * (paperLayers - 1) + 0.002f;
    }
    pageFrames = frames;
    remainingRelaxations = 0;
}

void Book::setOpen(bool value, bool animate) {
    open = value;
    if (animate) return;
    closingContact = false;
    if (!open) refreshPages(0);
    openingAngle = open ? maximumOpeningAngle : minimumClosingAngle();
    requestedClosingAngle = openingAngle;
    for (auto &nodes : pageNodes)
        nodes.clear();
    refreshPages(0);
    refreshPages(settlingPaperIterations);
}

void Book::update(float deltaTime) {
    if (!pagePoses.front().offsets[0].empty() && !pagePosesMatch())
        useFixedPagePoses(maximumOpeningAngle, upperPageSag);
    deltaTime = glm::clamp(deltaTime, 0.0f, 0.1f);
    const float step = 110.0f * deltaTime;
    const float closedAngle = open ? 0.0f : minimumClosingAngle();
    const float target = open ? maximumOpeningAngle : 0.0f;
    const float requestedAngle = openingAngle + glm::clamp(target - openingAngle, -step, step);
    closingContact = !open && requestedAngle < closedAngle && deltaTime > 0.0f;
    requestedClosingAngle = requestedAngle;
    openingAngle = glm::max(closedAngle, requestedAngle);
    refreshPages(deltaTime > 0.0f ? paperIterationsPerFrame : 0);
}

float Book::minimumClosingAngle() const {
    if (pagePosesMatch() && !fixedSpine) return pagePoses.front().angle;
    if (!bookmarkEnabled) return 0.0f;
    const auto clearance = [&](float angle) {
        float length = 0.0f;
        const auto frames = parts(length, angle);
        const glm::vec3 inward = -glm::normalize(glm::vec3(frames[2][1]));
        float height = glm::dot(glm::vec3(bookmarkFrame[3]) - glm::vec3(frames[2][3]), inward);
        if (fixedSpine) {
            const float halfWidth = glm::length(glm::vec3(bookmarkFrame[0])) * 0.5f;
            const float halfHeight = glm::length(glm::vec3(bookmarkFrame[1])) * 0.5f;
            const float thickness = bakedLayerGaps[1] * (paperLayers - 1);
            const float padding = 0.0007f;
            height -= std::abs(glm::dot(glm::normalize(glm::vec3(bookmarkFrame[0])), inward)) *
                          (halfWidth + padding) +
                      std::abs(glm::dot(glm::normalize(glm::vec3(bookmarkFrame[1])), inward)) *
                          (halfHeight + padding) +
                      thickness + 0.0008f;
        }
        return height - glm::length(glm::vec3(frames[2][1])) * 0.5f;
    };
    const float required = fixedSpine ? 0.0f : bookmarkClearance;
    if (clearance(0.0f) >= required) return 0.0f;
    float low = 0.0f, high = 90.0f;
    for (int i = 0; i < 12; ++i) {
        const float middle = (low + high) * 0.5f;
        if (clearance(middle) < required)
            low = middle;
        else
            high = middle;
    }
    return high;
}

std::array<glm::mat4, 5> Book::parts(float &spineLength, float angle) const {
    glm::mat4 model = glm::translate(glm::mat4(1.0f), position);
    model = glm::rotate(model, glm::radians(rotation.x), glm::vec3(1, 0, 0));
    model = glm::rotate(model, glm::radians(rotation.y), glm::vec3(0, 1, 0));
    model = glm::rotate(model, glm::radians(rotation.z), glm::vec3(0, 0, 1));
    glm::mat4 spineFrame = glm::translate(
        model, glm::vec3((dimensions.y - dimensions.x) * 0.5f, -dimensions.y * 0.5f, 0.0f));
    spineFrame = glm::rotate(spineFrame, glm::radians(spineTilt), glm::vec3(0, 0, 1));
    const glm::vec3 hinge(-dimensions.y * 0.5f, spineHeight, 0);
    const glm::vec3 coverOffset(dimensions.x * 0.5f, -dimensions.y * 0.5f, 0);
    const glm::mat4 hingeFrame = glm::translate(spineFrame, hinge);
    const glm::mat4 closedCover = glm::translate(hingeFrame, coverOffset);

    const float upperInnerX = -0.40f * dimensions.x;
    const float coverWidth = coverScale.x * dimensions.x;
    const float coverDepth = coverScale.y * dimensions.z;
    const glm::vec3 coverSize(coverWidth, dimensions.y, coverDepth);
    const glm::vec3 upperCoverAlignment(upperInnerX + coverWidth * 0.5f, 0, 0);
    const glm::vec4 closedHinge = closedCover * glm::vec4(upperInnerX, dimensions.y * 0.5f, 0, 1);
    const float bottomX = (glm::inverse(model) * closedHinge).x;
    const glm::mat4 bottomCover =
        glm::translate(model, glm::vec3(bottomX + coverWidth * 0.5f, 0, 0));
    const glm::mat4 spinePivot =
        glm::translate(bottomCover, glm::vec3(-coverWidth * 0.5f, -dimensions.y * 0.5f, 0.0f));
    const glm::vec3 bottomEdge(spinePivot[3]);
    const glm::vec3 coverHinge(upperInnerX, dimensions.y * 0.5f, 0.0f);
    glm::mat4 coverHingeFrame = glm::translate(closedCover, coverHinge);
    if (!fixedSpine) {
        const glm::mat4 tiltedSpinePivot =
            glm::rotate(spinePivot, glm::radians(angle * 0.5f), glm::vec3(0, 0, 1));
        coverHingeFrame[3] = tiltedSpinePivot * glm::inverse(spinePivot) * coverHingeFrame[3];
    }
    const glm::mat4 openingFrame =
        glm::rotate(coverHingeFrame, glm::radians(angle), glm::vec3(0, 0, 1));
    const glm::mat4 movingCover = glm::translate(openingFrame, upperCoverAlignment - coverHinge);
    const glm::vec3 topEdge(coverHingeFrame[3]);
    const glm::vec3 spineSpan = topEdge - bottomEdge;
    const float halfArcAngle = glm::radians(30.0f);
    spineLength = glm::length(spineSpan) * curveSegments * std::sin(halfArcAngle / curveSegments) /
                  std::sin(halfArcAngle);
    const glm::vec3 lengthAxis(model[2]);
    const glm::vec3 inward = glm::cross(spineSpan, lengthAxis);
    const float inwardLength = glm::length(inward);
    const glm::vec3 spineThickness = inwardLength > 0.000001f
                                         ? inward * (dimensions.y / inwardLength)
                                         : glm::vec3(model[0]) * dimensions.y;
    const glm::mat4 spine(glm::vec4(spineThickness, 0.0f), glm::vec4(spineSpan, 0.0f),
                          glm::vec4(lengthAxis * coverDepth, 0.0f),
                          glm::vec4((bottomEdge + topEdge + spineThickness) * 0.5f, 1.0f));
    const glm::vec3 pageDepth = lengthAxis * (dimensions.z * 0.92f);
    const float pageWidth = dimensions.x * 0.76f;
    const auto paperFrame = [&](const glm::vec3 &axis) {
        return glm::mat4(glm::vec4(axis * pageWidth, 0), glm::vec4(0), glm::vec4(pageDepth, 0),
                         glm::vec4(0, 0, 0, 1));
    };
    return {glm::scale(bottomCover, coverSize), spine, glm::scale(movingCover, coverSize),
            paperFrame(glm::vec3(model[0])), paperFrame(glm::vec3(openingFrame[0]))};
}

void Book::refreshPages(int iterations) const {
    if (pagePosesMatch()) {
        refreshBakedPages();
        return;
    }
    float spineLength = 0.0f;
    const auto frames = parts(spineLength, openingAngle);
    const bool changed = pageNodes[0].empty() || !sameFrames(frames, pageFrames);
    if (!changed && (iterations == 0 || remainingRelaxations == 0)) return;
    const auto spine = bendBlock(frames[1], spineLength);
    float closedLength = 0.0f;
    const auto closedFrames = parts(closedLength, 0.0f);
    const auto closedSpine = bendBlock(closedFrames[1], closedLength);
    const bool initialize =
        pageNodes[0].empty() ||
        std::abs(glm::length(glm::vec3(frames[3][0])) - glm::length(glm::vec3(pageFrames[3][0]))) >
            0.000001f ||
        std::abs(glm::length(glm::vec3(frames[1][1])) - glm::length(glm::vec3(pageFrames[1][1]))) >
            0.000001f;
    std::array<PaperPacket, 2> packets;
    for (int p = 0; p < 2; ++p) {
        PaperPacket &packet = packets[p];
        packet.nodes = &pageNodes[p];
        packet.along = glm::normalize(glm::vec3(frames[3 + p][0]));
        packet.normal = glm::normalize(glm::vec3(frames[2 * p][1])) * (p == 0 ? 1.0f : -1.0f);
        packet.spacing = glm::length(glm::vec3(frames[3 + p][0])) / (paperNodes - 1);
        const int start = p == 0 ? firstPageRing : lastPageRing;
        packet.layerGap = pageLayerGap(closedSpine, closedFrames, p, pageBindingRing());
        if (initialize) pageNodes[p].resize(paperLayers * paperNodes);
        const glm::vec3 oldAlong =
            initialize ? packet.along : glm::normalize(glm::vec3(pageFrames[3 + p][0]));
        const glm::vec3 oldNormal =
            initialize ? packet.normal
                       : glm::normalize(glm::vec3(pageFrames[2 * p][1])) * (p == 0 ? 1.0f : -1.0f);
        for (int layer = 0; layer < paperLayers; ++layer) {
            packet.roots[layer] =
                bindingPoint(spine, glm::mix(float(start), float(pageBindingRing()),
                                             float(layer) / (paperLayers - 1)));
            const glm::vec3 oldRoot = initialize ? packet.roots[layer] : packet.point(layer, 0);
            for (int j = paperNodes - 1; j >= 0; --j) {
                if (initialize)
                    packet.point(layer, j) =
                        packet.roots[layer] + packet.along * (packet.spacing * j);
                else if (changed) {
                    const glm::vec3 offset = packet.point(layer, j) - oldRoot;
                    packet.point(layer, j) = packet.roots[layer] +
                                             packet.along * glm::dot(offset, oldAlong) +
                                             packet.normal * glm::dot(offset, oldNormal);
                }
            }
            packet.point(layer, 0) = packet.roots[layer];
        }
    }
    if (changed) remainingRelaxations = settlingPaperIterations;
    const int count = initialize
                          ? initialPaperIterations
                          : glm::min(remainingRelaxations,
                                     glm::max(iterations, changed ? paperIterationsPerFrame : 0));
    float requestedLength = 0.0f;
    const glm::mat4 closingCover =
        closingContact ? parts(requestedLength, requestedClosingAngle)[2] : frames[2];
    relaxPaper(packets, frames, count, closingContact ? &closingCover : nullptr, bookmarkEnabled,
               bookmarkScale, bookmarkThicknessScale);
    remainingRelaxations = glm::max(0, remainingRelaxations - count);
    for (int p = 0; p < 2; ++p)
        makePageMesh(pageMeshes[p], packets[p], spine, p == 0 ? firstPageRing : lastPageRing,
                     pageBindingRing(), glm::vec3(frames[3 + p][2]) * 0.5f);
    if (bookmarkEnabled) {
        const BookmarkContact bookmark =
            restingBookmark(packets[0], frames, bookmarkScale, bookmarkThicknessScale);
        bookmarkFrame = bookmark.transform();
        bookmarkClearance = bookmark.halfHeight + packets[1].layerGap * (paperLayers - 1) + 0.002f;
    }
    pageFrames = frames;
}

bool Book::handleClick(const glm::vec3 &rayStart, const glm::vec3 &rayEnd) {
    if (!hit(rayStart, rayEnd)) return false;
    toggle();
    return true;
}

glm::mat4 Book::displayTransform() const {
    if (!opensFromRight) return glm::mat4(1.0f);
    float length = 0.0f;
    const auto opened = parts(length, maximumOpeningAngle);
    const glm::vec3 across = glm::normalize(glm::vec3(opened[0][0]));
    const glm::vec3 center = (glm::vec3(opened[0][3]) + glm::vec3(opened[2][3])) * 0.5f;
    glm::mat4 mirror(1.0f);
    for (int column = 0; column < 3; ++column)
        for (int row = 0; row < 3; ++row)
            mirror[column][row] -= 2.0f * across[column] * across[row];
    mirror[3] = glm::vec4(2.0f * glm::dot(center, across) * across, 1.0f);
    return mirror;
}

bool Book::hit(const glm::vec3 &inputRayStart, const glm::vec3 &inputRayEnd,
               float *distance) const {
    const glm::mat4 inverseDisplay = glm::inverse(displayTransform());
    const glm::vec3 rayStart(inverseDisplay * glm::vec4(inputRayStart, 1.0f));
    const glm::vec3 rayEnd(inverseDisplay * glm::vec4(inputRayEnd, 1.0f));
    refreshPages(0);
    float nearest = std::numeric_limits<float>::infinity();
    float spineLength = 0.0f;
    const auto geometry = parts(spineLength, openingAngle);
    for (const size_t i : coverPartIndices) {
        const glm::mat4 &part = geometry[i];
        if (glm::determinant(part) == 0.0f) continue;
        const glm::mat4 inverse = glm::inverse(part);
        const glm::vec3 origin(inverse * glm::vec4(rayStart, 1));
        const glm::vec3 direction(inverse * glm::vec4(rayEnd - rayStart, 0));
        float enter = 0.0f, exit = 1.0f;
        for (int axis = 0; axis < 3; ++axis) {
            if (std::abs(direction[axis]) < 0.000001f) {
                if (std::abs(origin[axis]) > 0.5f) exit = -1.0f;
                continue;
            }
            const float a = (-0.5f - origin[axis]) / direction[axis];
            const float b = (0.5f - origin[axis]) / direction[axis];
            enter = glm::max(enter, glm::min(a, b));
            exit = glm::min(exit, glm::max(a, b));
        }
        if (enter <= exit) nearest = glm::min(nearest, enter);
    }
    const glm::vec3 direction = rayEnd - rayStart;
    const auto spine = bendBlock(geometry[1], spineLength);
    nearest = glm::min(nearest, meshHitFraction(spine, curveIndices, rayStart, direction));
    for (const auto &mesh : pageMeshes)
        nearest = glm::min(nearest, meshHitFraction(mesh, pageIndices, rayStart, direction));
    if (bookmarkEnabled)
        nearest = glm::min(nearest, bookmarkHitFraction(bookmarkFrame, rayStart, direction));
    if (distance) *distance = std::isfinite(nearest) ? nearest * glm::length(direction) : nearest;
    return std::isfinite(nearest);
}

void Book::draw(const glm::mat4 &viewProjection, const glm::vec3 &cameraPosition) const {
    if (!program) return;
    refreshPages(0);
    GLint previousProgram = 0, previousVao = 0, previousBuffer = 0;
    GLint previousFrontFace = GL_CCW;
    if (opensFromRight) {
        glGetIntegerv(GL_FRONT_FACE, &previousFrontFace);
        glFrontFace(previousFrontFace == GL_CCW ? GL_CW : GL_CCW);
    }
    GLint previousActiveTexture = 0, previousTexture = 0;
    glGetIntegerv(GL_CURRENT_PROGRAM, &previousProgram);
    glGetIntegerv(GL_VERTEX_ARRAY_BINDING, &previousVao);
    glGetIntegerv(GL_ARRAY_BUFFER_BINDING, &previousBuffer);
    glGetIntegerv(GL_ACTIVE_TEXTURE, &previousActiveTexture);
    glActiveTexture(GL_TEXTURE0);
    glGetIntegerv(GL_TEXTURE_BINDING_2D, &previousTexture);
    glBindTexture(GL_TEXTURE_2D, leatherTexture);
    glUseProgram(program);
    glUniform1i(textureLocation, 0);
    glUniform1i(pageTextureLocation, 0);
    glUniform1i(pagePrintLocation, GL_FALSE);
    glUniform3fv(cameraLocation, 1, glm::value_ptr(cameraPosition));
    glBindVertexArray(vao);
    glEnableVertexAttribArray(1);
    glDisableVertexAttribArray(2);
    float spineLength = 0.0f;
    const auto geometry = parts(spineLength, openingAngle);
    const glm::mat4 display = displayTransform();
    const glm::vec3 paperColor(0.96f, 0.93f, 0.84f);
    const GLuint pageTexture = pageImage == PageImage::SmallBook ? pageTextures[0]
                               : pageImage == PageImage::BigBook ? pageTextures[1]
                                                                 : 0;
    const glm::vec2 patternOffset(dimensions.x * 0.73f, dimensions.z * 1.91f);
    glUniform1i(leatherLocation, GL_TRUE);
    for (const size_t i : coverPartIndices) {
        const glm::mat4 model = display * geometry[i];
        const glm::mat4 mvp = viewProjection * model;
        const glm::vec3 materialSize(glm::length(glm::vec3(geometry[i][0])),
                                     glm::length(glm::vec3(geometry[i][1])),
                                     glm::length(glm::vec3(geometry[i][2])));
        const glm::vec2 offset = patternOffset + float(i) * glm::vec2(0.19f, 0.31f);
        glUniform3fv(materialSizeLocation, 1, glm::value_ptr(materialSize));
        glUniform2fv(patternOffsetLocation, 1, glm::value_ptr(offset));
        glUniformMatrix4fv(modelLocation, 1, GL_FALSE, glm::value_ptr(model));
        glUniform3fv(colorLocation, 1, glm::value_ptr(color));
        glUniformMatrix4fv(mvpLocation, 1, GL_FALSE, glm::value_ptr(mvp));
        glDrawElements(GL_TRIANGLES, 36, GL_UNSIGNED_INT, nullptr);
    }
    glBindBuffer(GL_ARRAY_BUFFER, vbo);
    const glm::mat4 curveMvp = viewProjection * display;
    glUniformMatrix4fv(mvpLocation, 1, GL_FALSE, glm::value_ptr(curveMvp));
    glUniformMatrix4fv(modelLocation, 1, GL_FALSE, glm::value_ptr(display));
    const auto drawCurve = [&](const auto &vertices, const glm::vec3 &material, int pageIndex) {
        glBufferSubData(GL_ARRAY_BUFFER, 24 * sizeof(float), vertices.size() * sizeof(float),
                        vertices.data());
        glUniform3fv(colorLocation, 1, glm::value_ptr(material));
        const bool isSpine = pageIndex < 0;
        glUniform1i(leatherLocation, isSpine ? GL_TRUE : GL_FALSE);
        if (!isSpine) glDisableVertexAttribArray(1);
        const size_t start = 36 + (isSpine ? 0 : curveIndices.size());
        constexpr size_t sideCount = curveSegments * pageRingSize * 6;
        constexpr size_t capCount = pageSteps * 6;
        const auto drawRange = [](size_t offset, size_t count) {
            glDrawElements(GL_TRIANGLES, static_cast<GLsizei>(count), GL_UNSIGNED_INT,
                           reinterpret_cast<const void *>(offset * sizeof(unsigned int)));
        };
        if (isSpine)
            drawRange(start, curveIndices.size());
        else {
            for (size_t row = 0; row < curveSegments; ++row) {
                const glm::vec3 edgeColor = paperEdgeColor * (row % 4 == 0 ? 0.965f : 1.0f);
                glUniform3fv(colorLocation, 1, glm::value_ptr(edgeColor));
                drawRange(start + row * pageRingSize * 6, pageRingSize * 6);
            }
            glUniform3fv(colorLocation, 1, glm::value_ptr(material));
            drawRange(start + sideCount, capCount);
            if (pageTexture) {
                glBindTexture(GL_TEXTURE_2D, pageTexture);
                glEnableVertexAttribArray(2);
                glUniform1i(pagePrintLocation, GL_TRUE);
                const float pageSide = pageIndex == 0 ? 1.0f : -1.0f;
                glUniform1f(pageSideLocation, opensFromRight ? -pageSide : pageSide);
            }
            drawRange(start + sideCount + capCount, capCount);
            glUniform1i(pagePrintLocation, GL_FALSE);
            glDisableVertexAttribArray(2);
        }
    };
    const auto spine = bendBlock(geometry[1], spineLength);
    const glm::vec3 spineSize(glm::length(glm::vec3(geometry[1][0])), spineLength,
                              glm::length(glm::vec3(geometry[1][2])));
    glUniform3fv(materialSizeLocation, 1, glm::value_ptr(spineSize));
    glUniform2fv(patternOffsetLocation, 1, glm::value_ptr(patternOffset));
    drawCurve(spine, color, -1);
    drawCurve(pageMeshes[0], paperColor, 0);
    drawCurve(pageMeshes[1], paperColor, 1);
    if (bookmarkEnabled) {
        const glm::vec3 bookmarkColor(0.66f, 0.44f, 0.20f);
        glUniform3fv(colorLocation, 1, glm::value_ptr(bookmarkColor));
        const auto ruler = setSquareParts(bookmarkFrame);
        for (size_t arm = 0; arm < ruler.size(); ++arm) {
            const glm::mat4 &part = ruler[arm];
            const auto vertices = setSquareVertices(part, arm);
            glBufferSubData(GL_ARRAY_BUFFER, sizeof(cubeVertices), sizeof(vertices),
                            vertices.data());
            const glm::mat4 model = display * part;
            const glm::mat4 mvp = viewProjection * model;
            glUniformMatrix4fv(modelLocation, 1, GL_FALSE, glm::value_ptr(model));
            glUniformMatrix4fv(mvpLocation, 1, GL_FALSE, glm::value_ptr(mvp));
            glDrawElementsBaseVertex(GL_TRIANGLES, 36, GL_UNSIGNED_INT, nullptr, 8);
        }
    }
    glBindBuffer(GL_ARRAY_BUFFER, static_cast<GLuint>(previousBuffer));
    glBindVertexArray(static_cast<GLuint>(previousVao));
    glUseProgram(static_cast<GLuint>(previousProgram));
    glBindTexture(GL_TEXTURE_2D, static_cast<GLuint>(previousTexture));
    glActiveTexture(static_cast<GLenum>(previousActiveTexture));
    if (opensFromRight) glFrontFace(static_cast<GLenum>(previousFrontFace));
}
