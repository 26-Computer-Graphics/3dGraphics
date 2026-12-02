#include "background.h"
#include "book.h"
#include "globe.h"
#include "lute.h"
#include "pipe_bundle.h"
#include <glad/glad.h>
#include <GLFW/glfw3.h>
#include <glm/gtc/matrix_transform.hpp>
#include <cmath>
#include <functional>
#include <iostream>
#include <limits>
#include <vector>

namespace {
void activateObject(const std::vector<Book *> &books, Globe &globe,
                    const glm::vec3 &rayStart, const glm::vec3 &rayEnd) {
    float nearest = std::numeric_limits<float>::infinity();
    std::function<void()> selectedClick;
    const auto consider = [&](auto &object) {
        float distance = 0.0f;
        if (object.hit(rayStart, rayEnd, &distance) && distance < nearest) {
            nearest = distance;
            selectedClick = [&object, &rayStart, &rayEnd] {
                object.handleClick(rayStart, rayEnd);
            };
        }
    };
    for (Book *book : books) consider(*book);
    consider(globe);
    if (selectedClick) selectedClick();
}

struct OrbitCamera {
    glm::vec3 target{0.0f, -0.35f, -0.15f};
    float radius = 8.4f;
    float yaw = glm::radians(10.0f);
    float pitch = glm::radians(11.0f);
    double lastX = 0.0, lastY = 0.0;
    bool dragging = false;
    bool spacePressed = false;

    glm::vec3 forward() const {
        return glm::vec3(-std::cos(pitch) * std::sin(yaw), -std::sin(pitch),
                         -std::cos(pitch) * std::cos(yaw));
    }

    void zoom(double scrollY) {
        const float steps = glm::clamp(static_cast<float>(scrollY), -20.0f, 20.0f);
        radius = glm::clamp(radius * std::exp(-0.12f * steps), 0.6f, 30.0f);
    }

    void resetFrontView() {
        target = glm::vec3(0.0f, -0.35f, -0.15f);
        radius = 8.4f;
        yaw = 0.0f;
        pitch = 0.0f;
        dragging = false;
    }

    void update(GLFWwindow *window, float deltaTime) {
        const bool focused = glfwGetWindowAttrib(window, GLFW_FOCUSED) == GLFW_TRUE;
        const bool pressed = focused && glfwGetKey(window, GLFW_KEY_SPACE) == GLFW_PRESS;
        const bool reset = pressed && !spacePressed;
        spacePressed = pressed;
        if (reset) {
            resetFrontView();
            return;
        }
        updateDrag(window, focused);
        if (focused) updateMovement(window, deltaTime);
    }

    glm::vec3 position() const {
        return target - radius * forward();
    }

    glm::mat4 view() const {
        return glm::lookAt(position(), target, glm::vec3(0.0f, 1.0f, 0.0f));
    }

private:
    void updateDrag(GLFWwindow *window, bool focused) {
        double x = 0.0, y = 0.0;
        glfwGetCursorPos(window, &x, &y);
        const bool pressed =
            focused && glfwGetMouseButton(window, GLFW_MOUSE_BUTTON_LEFT) == GLFW_PRESS;
        if (pressed && dragging) {
            constexpr float sensitivity = 0.005f;
            yaw -= static_cast<float>(x - lastX) * sensitivity;
            pitch += static_cast<float>(y - lastY) * sensitivity;
            pitch = glm::clamp(pitch, glm::radians(-89.0f), glm::radians(89.0f));
            yaw = std::remainder(yaw, glm::radians(360.0f));
        }
        dragging = pressed;
        lastX = x;
        lastY = y;
    }

    void updateMovement(GLFWwindow *window, float deltaTime) {
        const glm::vec3 direction = forward();
        const glm::vec3 right(std::cos(yaw), 0.0f, -std::sin(yaw));
        glm::vec3 movement(0.0f);
        if (glfwGetKey(window, GLFW_KEY_W) == GLFW_PRESS) movement += direction;
        if (glfwGetKey(window, GLFW_KEY_S) == GLFW_PRESS) movement -= direction;
        if (glfwGetKey(window, GLFW_KEY_D) == GLFW_PRESS) movement += right;
        if (glfwGetKey(window, GLFW_KEY_A) == GLFW_PRESS) movement -= right;
        if (glm::dot(movement, movement) > 0.0f) {
            constexpr float moveSpeed = 2.5f;
            target += glm::normalize(movement) * moveSpeed * deltaTime;
        }
    }
};
}

int main() {
    if (!glfwInit()) {
        std::cerr << "GLFW initialization failed\n";
        return 1;
    }
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    glfwWindowHint(GLFW_SAMPLES, 4);
    GLFWwindow *window = glfwCreateWindow(900, 700, "The Ambassadors - Lute and Book", nullptr, nullptr);
    if (!window) {
        std::cerr << "Failed to create GLFW window\n";
        glfwTerminate();
        return 1;
    }
    glfwMakeContextCurrent(window);
    if (!gladLoadGLLoader(reinterpret_cast<GLADloadproc>(glfwGetProcAddress))) {
        std::cerr << "GLAD initialization failed\n";
        glfwDestroyWindow(window);
        glfwTerminate();
        return 1;
    }
    glEnable(GL_DEPTH_TEST);
    if (!Lute::initialize()) {
        std::cerr << "Failed to initialize Lute renderer\n";
        glfwDestroyWindow(window);
        glfwTerminate();
        return 1;
    }

    if (!Book::initialize()) {
        std::cerr << "Failed to initialize Book renderer\n";
        Lute::shutdown();
        glfwDestroyWindow(window);
        glfwTerminate();
        return 1;
    }

    if (!Background::initialize()) {
        std::cerr << "Failed to initialize background renderer\n";
        Book::shutdown();
        Lute::shutdown();
        glfwDestroyWindow(window);
        glfwTerminate();
        return 1;
    }

    if (!PipeBundle::initialize()) {
        std::cerr << "Failed to initialize PipeBundle renderer\n";
        Background::shutdown();
        Book::shutdown();
        Lute::shutdown();
        glfwDestroyWindow(window);
        glfwTerminate();
        return 1;
    }

    if (!Globe::initialize()) {
        std::cerr << "Failed to initialize Globe renderer\n";
        PipeBundle::shutdown();
        Background::shutdown();
        Book::shutdown();
        Lute::shutdown();
        glfwDestroyWindow(window);
        glfwTerminate();
        return 1;
    }

    Background background;
    Globe globe(glm::vec3(-2.30f, -0.42f, 0.10f));
    globe.rotation.z = -45.0f;
    PipeBundle pipes(glm::vec3(1.10f, -1.20f, 1.25f));
    pipes.rotation.y = -12.0f;
    Lute lute(glm::vec3(-0.65f, -0.71f, 0.0f), 0.70f);
    lute.rotation = glm::vec3(-80.0f, 0.0f, -55.0f);
    Book book(glm::vec3(1.25f, -1.155f, 0.13f));
    book.pageImage = Book::PageImage::SmallBook;
    book.bookmarkScale = 1.5f;
    book.bookmarkThicknessScale = 1.5f;
    book.lowerPageShare = 0.86296076f;
    book.fixedSpine = true;
    book.useFixedPagePoses(90.0f, 0.16f);
    Book largeBook(glm::vec3(-0.25f, -1.155f, 1.45f),
                   book.dimensions * glm::vec3(2.0f, 1.0f / 3.0f, 2.0f), false);
    largeBook.spineHeight = book.spineHeight / 3.0f;
    largeBook.coverScale = glm::vec2(0.78f, 0.94f);
    largeBook.color = glm::vec3(0.025f);
    largeBook.opensFromRight = true;
    largeBook.equalPageThickness = true;
    largeBook.pageImage = Book::PageImage::BigBook;
    largeBook.useFixedPagePoses(180.0f);
    largeBook.setOpen(true, false);
    const std::vector<Book *> books{&book, &largeBook};
    OrbitCamera camera;
    glfwSetWindowUserPointer(window, &camera);
    glfwSetScrollCallback(window, [](GLFWwindow *callbackWindow, double, double yOffset) {
        auto *orbitCamera = static_cast<OrbitCamera *>(glfwGetWindowUserPointer(callbackWindow));
        if (orbitCamera) orbitCamera->zoom(yOffset);
    });

    double previousTime = glfwGetTime();
    bool wasPressed = false;
    bool clickCandidate = false;
    glm::dvec2 pressPosition(0.0);
    while (!glfwWindowShouldClose(window)) {
        glfwPollEvents();
        const double currentTime = glfwGetTime();
        const double elapsed = glm::max(currentTime - previousTime, 0.0);
        const float deltaTime =
            glm::clamp(static_cast<float>(elapsed), 0.0f, 0.1f);
        previousTime = currentTime;
        camera.update(window, deltaTime);
        globe.update(static_cast<float>(elapsed));
        for (Book *object : books) object->update(deltaTime);
        glm::dvec2 cursor;
        glfwGetCursorPos(window, &cursor.x, &cursor.y);
        const bool focused = glfwGetWindowAttrib(window, GLFW_FOCUSED) == GLFW_TRUE;
        const bool pressed = glfwGetMouseButton(window, GLFW_MOUSE_BUTTON_LEFT) == GLFW_PRESS;
        if (pressed && !wasPressed) {
            pressPosition = cursor;
            clickCandidate = focused;
        }
        if (!focused || glm::distance(cursor, pressPosition) > 4.0) clickCandidate = false;
        const bool clicked = wasPressed && !pressed && clickCandidate;
        wasPressed = pressed;
        if (glfwGetKey(window, GLFW_KEY_ESCAPE) == GLFW_PRESS)
            glfwSetWindowShouldClose(window, true);

        int width = 0, height = 0;
        glfwGetFramebufferSize(window, &width, &height);
        if (width == 0 || height == 0) continue;
        glViewport(0, 0, width, height);
        glClearColor(0.035f, 0.065f, 0.045f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

        glm::mat4 projection =
            glm::perspective(glm::radians(45.0f),
                             static_cast<float>(width) / static_cast<float>(height), 0.1f, 100.0f);
        glm::mat4 view = camera.view();
        const glm::mat4 viewProjection = projection * view;
        if (clicked) {
            int windowWidth = 0, windowHeight = 0;
            glfwGetWindowSize(window, &windowWidth, &windowHeight);
            if (windowWidth > 0 && windowHeight > 0) {
                const float x = static_cast<float>(2.0 * cursor.x / windowWidth - 1.0);
                const float y = static_cast<float>(1.0 - 2.0 * cursor.y / windowHeight);
                const glm::mat4 inverse = glm::inverse(viewProjection);
                const glm::vec4 nearPoint = inverse * glm::vec4(x, y, -1.0f, 1.0f);
                const glm::vec4 farPoint = inverse * glm::vec4(x, y, 1.0f, 1.0f);
                activateObject(books, globe, glm::vec3(nearPoint) / nearPoint.w,
                               glm::vec3(farPoint) / farPoint.w);
            }
        }
        background.draw(viewProjection, camera.position());
        lute.draw(viewProjection, camera.position());
        pipes.draw(viewProjection, camera.position());
        globe.draw(viewProjection, camera.position());
        for (const Book *object : books) object->draw(viewProjection, camera.position());
        glfwSwapBuffers(window);
    }

    Globe::shutdown();
    PipeBundle::shutdown();
    Background::shutdown();
    Book::shutdown();
    Lute::shutdown();
    glfwDestroyWindow(window);
    glfwTerminate();
    return 0;
}
