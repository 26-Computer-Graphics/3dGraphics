#include <glad/glad.h>
#include <GLFW/glfw3.h>
#include <iostream>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>
#include "ShaderManager.h"
#include "Torquetum.h"
#include "lute.h"
#include "CelestialGlobe.h"
#include "Table.h"
#include "ShadowMap.h"
#include "Carpet.h"

int SCR_WIDTH = 800;
int SCR_HEIGHT = 600;

ShaderManager shaders;
Torquetum torq;
Lute lute;
CelestialGlobe globe;
Table table;
ShadowMap shadow;

glm::vec3 lightPos;
Carpet carpet;

glm::vec3 atPoint(0.0f, -0.8f, 0.0f);
float camYaw = 7.0f;
float camPitch = 8.0f;
float camDist = 7.2f;

const float ROT_STEP = 3.0f;
const float ZOOM_STEP = 1.1f;
const float MIN_PITCH = -85.0f, MAX_PITCH = 85.0f;
const float MIN_DIST = 1.0f, MAX_DIST = 10.0f;

void init();
void display();
void drawShadowCasters(ShaderProgram *shader);
glm::vec3 eyePosition();

void framebuffer_size_callback(GLFWwindow* window, int width, int height);
void keyboard_callback(GLFWwindow* window, int key, int scancode, int action, int mods);
void mouse_button_callback(GLFWwindow* window, int button, int action, int mods);

int main(int argc, char** argv)
{
	if (!glfwInit()) {
		std::cout << "Failed to initialize GLFW" << std::endl;
		return -1;
	}
	glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
	glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
	glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);

	GLFWwindow* window = glfwCreateWindow(SCR_WIDTH, SCR_HEIGHT, "3dGraphics", NULL, NULL);
	if (window == NULL) {
		std::cout << "Failed to create GLFW window" << std::endl;
		glfwTerminate();
		return -1;
	}
	glfwMakeContextCurrent(window);
	glfwSetFramebufferSizeCallback(window, framebuffer_size_callback);
	glfwSetKeyCallback(window, keyboard_callback);
	glfwSetMouseButtonCallback(window, mouse_button_callback);

	if (!gladLoadGLLoader((GLADloadproc)glfwGetProcAddress)) {
		std::cout << "Failed to initialize GLAD" << std::endl;
		return -1;
	}

	init();

	while (!glfwWindowShouldClose(window)) {
		display();
		glfwSwapBuffers(window);
		glfwPollEvents();
	}

	shaders.release();
	glfwTerminate();
	return 0;
}

void init()
{
	shaders.init();

	table.init();
	table.modelTransform = glm::translate(glm::mat4(1.0f), glm::vec3(0.0f, -Table::TOP_Y, 0.0f));

	carpet.init();
	carpet.modelTransform = glm::translate(glm::mat4(1.0f), table.topPoint(0.0f, 0.0f));

	torq.init();
	torq.modelTransform = glm::translate(glm::mat4(1.0f), carpet.surfacePoint(0.8f, 0.17f));

	lute.init();
	lute.size = 0.4f;
	lute.rotation = glm::vec3(-70.0f, 0.0f, 90.0f);
	lute.position = table.shelfPoint(0.6f, 0.0f) + glm::vec3(0.0f, 0.7f * lute.size, 0.0f);

	globe.init();
	globe.setTransform(carpet.surfacePoint(-0.9f, 0.17f) + glm::vec3(0.0f, 0.86f * 0.45f, 0.0f), 0.45f);

	lightPos = table.topPoint(0.0f, 0.0f) + glm::vec3(0.0f, Table::TOP_H, 0.0f);

	shadow.init();
	shaders.setShadow(1, ShadowMap::FAR_PLANE);

	glEnable(GL_DEPTH_TEST);
	glClearColor(1.0f, 1.0f, 1.0f, 1.0f);
}

void drawShadowCasters(ShaderProgram *shader)
{
	torq.draw(shader);
	lute.draw(shader);
	globe.draw(shader);
	table.draw(shader);
	carpet.draw(shader);
}

void display()
{
	shadow.render(lightPos, &shaders.shadowDepth, drawShadowCasters);

	glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
	shadow.bindTexture(GL_TEXTURE1);

	glm::mat4 viewMat = glm::lookAt(eyePosition(), atPoint, glm::vec3(0.0f, 1.0f, 0.0f));
	glm::mat4 projMat = glm::perspective(glm::radians(45.0f), (float)SCR_WIDTH / (float)SCR_HEIGHT, 0.1f, 20.0f);
	shaders.setCamera(viewMat, projMat);
	shaders.setLight(lightPos, eyePosition());

	torq.draw(&shaders.torquetum);
	lute.draw(&shaders.lute);
	globe.draw(&shaders.celestialGlobe);
	table.draw(&shaders.table);
	carpet.draw(&shaders.carpet);
}

glm::vec3 eyePosition()
{
	float yaw = glm::radians(camYaw);
	float pitch = glm::radians(camPitch);
	glm::vec3 dir(cosf(pitch) * sinf(yaw), sinf(pitch), cosf(pitch) * cosf(yaw));
	return atPoint + camDist * dir;
}

void keyboard_callback(GLFWwindow* window, int key, int scancode, int action, int mods)
{
	if (action != GLFW_PRESS && action != GLFW_REPEAT) return;

	switch (key) {
	case GLFW_KEY_ESCAPE:
		glfwSetWindowShouldClose(window, true);
		break;
	case GLFW_KEY_LEFT:
		camYaw -= ROT_STEP;
		break;
	case GLFW_KEY_RIGHT:
		camYaw += ROT_STEP;
		break;
	case GLFW_KEY_UP:
		camPitch = glm::clamp(camPitch + ROT_STEP, MIN_PITCH, MAX_PITCH);
		break;
	case GLFW_KEY_DOWN:
		camPitch = glm::clamp(camPitch - ROT_STEP, MIN_PITCH, MAX_PITCH);
		break;
	case GLFW_KEY_Z:
		camDist = glm::clamp(camDist / ZOOM_STEP, MIN_DIST, MAX_DIST);
		break;
	case GLFW_KEY_X:
		camDist = glm::clamp(camDist * ZOOM_STEP, MIN_DIST, MAX_DIST);
		break;
	}
}

void mouse_button_callback(GLFWwindow* window, int button, int action, int mods)
{
	if (action != GLFW_PRESS) return;
}

void framebuffer_size_callback(GLFWwindow* window, int width, int height)
{
	SCR_WIDTH = width;
	SCR_HEIGHT = height;
	glViewport(0, 0, width, height);
}
