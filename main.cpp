#include <glad/glad.h>
#include <GLFW/glfw3.h>
#include <iostream>
#include <cmath>
#include <vector>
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
#include "AnamorphCube.h"
#include "Floor.h"

int SCR_WIDTH = 800;
int SCR_HEIGHT = 600;

ShaderManager shaders;
Torquetum torq;
Lute lute;
CelestialGlobe globe;
Table table;
ShadowMap shadow;

glm::vec3 lightPos;
glm::vec3 lightDir;
Carpet carpet;
AnamorphCube skullCube;
Floor floorPlane;

float floorY = 0.0f;
glm::vec3 camPos(0.0f, 0.0f, 11.0f);
float camYaw = 0.0f;
float camPitch = -15.0f;
float eyeHeight = 0.0f;
bool crouching = false;

double lastMouseX = 0.0, lastMouseY = 0.0;
bool firstMouse = true;

const float STAND_HEIGHT = 4.4f;
const float CROUCH_HEIGHT = 1.6f;
const float HEIGHT_SPEED = 8.0f;
const float WALK_SPEED = 3.0f;
const float CROUCH_SPEED = 1.5f;
const float MOUSE_SENSITIVITY = 0.1f;
const float MIN_PITCH = -85.0f, MAX_PITCH = 85.0f;

const glm::vec3 LIGHT_OFFSET(-3.0f, 4.5f, 14.0f);
const glm::vec3 LIGHT_TARGET_OFFSET(0.0f, -0.6f, 0.0f);
const float SPOT_INNER = 40.0f;
const float SPOT_OUTER = 60.0f;
const float AMBIENT_STRENGTH = 0.30f;
const float DIFFUSE_STRENGTH = 0.9f;

const float ANAMORPH_RANGE = 25.0f;
const float ANAMORPH_BLEND = 45.0f;
const float ANAMORPH_BLEND_SPEED = 1.2f;
const float ANAMORPH_MIN_HEIGHT = 0.3f;
const float ANAMORPH_FLOOR_OFFSET = 0.005f;
const glm::vec3 ANAMORPH_FRONT_EYE(-1.5f, 1.3f, 4.5f);
float anamorphBlend = 1.0f;

struct Collider {
	glm::vec2 minXZ;
	glm::vec2 maxXZ;
};
std::vector<Collider> colliders;
const float PLAYER_RADIUS = 0.4f;
const float CARPET_MARGIN = 0.3f;

void init();
void display();
void drawShadowCasters(ShaderProgram *shader);
glm::vec3 eyePosition();
glm::vec3 viewDirection();
glm::vec3 anamorphEye();
float anamorphOffset();
bool isBlocked(const glm::vec3 &pos);
void processInput(GLFWwindow* window, float dt);

void framebuffer_size_callback(GLFWwindow* window, int width, int height);
void keyboard_callback(GLFWwindow* window, int key, int scancode, int action, int mods);
void mouse_button_callback(GLFWwindow* window, int button, int action, int mods);
void cursor_position_callback(GLFWwindow* window, double xpos, double ypos);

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
	glfwSetCursorPosCallback(window, cursor_position_callback);
	glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_DISABLED);

	if (!gladLoadGLLoader((GLADloadproc)glfwGetProcAddress)) {
		std::cout << "Failed to initialize GLAD" << std::endl;
		return -1;
	}

	init();

	double lastTime = glfwGetTime();
	while (!glfwWindowShouldClose(window)) {
		double now = glfwGetTime();
		float dt = static_cast<float>(now - lastTime);
		lastTime = now;
		processInput(window, dt);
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

	lightPos = table.topPoint(0.0f, 0.0f) + LIGHT_OFFSET;
	lightDir = glm::normalize(table.topPoint(0.0f, 0.0f) + LIGHT_TARGET_OFFSET - lightPos);

	floorY = glm::vec3(table.modelTransform * glm::vec4(0.0f, 0.0f, 0.0f, 1.0f)).y;
	floorPlane.topY = floorY;
	floorPlane.init();
	eyeHeight = STAND_HEIGHT;

	skullCube.init();
	skullCube.planeY = floorY + ANAMORPH_FLOOR_OFFSET;
	skullCube.center = glm::vec3(0.0f, floorY + skullCube.size * 0.5f, 4.0f);

	glm::vec3 tableCenter = table.topPoint(0.0f, 0.0f);
	glm::vec2 tableHalf(Table::WIDTH * 0.5f + CARPET_MARGIN, Table::DEPTH * 0.5f + CARPET_MARGIN);
	colliders.push_back({ glm::vec2(tableCenter.x, tableCenter.z) - tableHalf, glm::vec2(tableCenter.x, tableCenter.z) + tableHalf });
	glm::vec2 cubeHalf(skullCube.size * 0.5f);
	colliders.push_back({ glm::vec2(skullCube.center.x, skullCube.center.z) - cubeHalf, glm::vec2(skullCube.center.x, skullCube.center.z) + cubeHalf });

	shadow.init();
	shaders.setShadow(1, ShadowMap::FAR_PLANE);
	shaders.setSpot(lightDir, cosf(glm::radians(SPOT_INNER)), cosf(glm::radians(SPOT_OUTER)));
	shaders.setLightStrength(AMBIENT_STRENGTH, DIFFUSE_STRENGTH);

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

	glm::vec3 eye = eyePosition();
	glm::mat4 viewMat = glm::lookAt(eye, eye + viewDirection(), glm::vec3(0.0f, 1.0f, 0.0f));
	glm::mat4 projMat = glm::perspective(glm::radians(60.0f), (float)SCR_WIDTH / (float)SCR_HEIGHT, 0.1f, 60.0f);
	shaders.setCamera(viewMat, projMat);
	shaders.setLight(lightPos, eyePosition());

	torq.draw(&shaders.torquetum);
	lute.draw(&shaders.lute);
	globe.draw(&shaders.celestialGlobe);
	table.draw(&shaders.table);
	carpet.draw(&shaders.carpet);
	floorPlane.draw(&shaders.floor);

	skullCube.secretEye = anamorphEye();
	skullCube.draw(&shaders.anamorph);
}

float anamorphOffset()
{
	glm::vec3 eye = eyePosition();
	glm::vec3 c = skullCube.center;
	float yaw = glm::degrees(std::atan2(eye.x - c.x, eye.z - c.z));
	float side = (yaw >= 0.0f) ? 90.0f : -90.0f;
	return yaw - side;
}

glm::vec3 anamorphEye()
{
	glm::vec3 eye = eyePosition();
	glm::vec3 c = skullCube.center;
	float horiz = glm::max(glm::length(glm::vec2(eye.x - c.x, eye.z - c.z)), 0.5f);
	float offset = anamorphOffset();
	float side = (eye.x - c.x >= 0.0f) ? 90.0f : -90.0f;
	float eyeYaw = glm::radians(side + glm::clamp(offset, -ANAMORPH_RANGE, ANAMORPH_RANGE));
	float height = glm::max(eye.y, skullCube.planeY + skullCube.size + ANAMORPH_MIN_HEIGHT);
	glm::vec3 sideEye(c.x + horiz * sinf(eyeYaw), height, c.z + horiz * cosf(eyeYaw));
	glm::vec3 frontEye = c + ANAMORPH_FRONT_EYE;
	return glm::mix(sideEye, frontEye, anamorphBlend);
}

bool isBlocked(const glm::vec3 &pos)
{
	for (const Collider &box : colliders) {
		if (pos.x > box.minXZ.x - PLAYER_RADIUS && pos.x < box.maxXZ.x + PLAYER_RADIUS &&
			pos.z > box.minXZ.y - PLAYER_RADIUS && pos.z < box.maxXZ.y + PLAYER_RADIUS)
			return true;
	}
	return false;
}

glm::vec3 eyePosition()
{
	return glm::vec3(camPos.x, floorY + eyeHeight, camPos.z);
}

glm::vec3 viewDirection()
{
	float yaw = glm::radians(camYaw);
	float pitch = glm::radians(camPitch);
	return glm::vec3(cosf(pitch) * sinf(yaw), sinf(pitch), -cosf(pitch) * cosf(yaw));
}

void processInput(GLFWwindow* window, float dt)
{
	crouching = glfwGetKey(window, GLFW_KEY_LEFT_CONTROL) == GLFW_PRESS
		|| glfwGetKey(window, GLFW_KEY_RIGHT_CONTROL) == GLFW_PRESS;

	float targetHeight = crouching ? CROUCH_HEIGHT : STAND_HEIGHT;
	eyeHeight += (targetHeight - eyeHeight) * glm::min(1.0f, HEIGHT_SPEED * dt);

	float yaw = glm::radians(camYaw);
	glm::vec3 forward(sinf(yaw), 0.0f, -cosf(yaw));
	glm::vec3 right(cosf(yaw), 0.0f, sinf(yaw));

	glm::vec3 move(0.0f);
	if (glfwGetKey(window, GLFW_KEY_W) == GLFW_PRESS) move += forward;
	if (glfwGetKey(window, GLFW_KEY_S) == GLFW_PRESS) move -= forward;
	if (glfwGetKey(window, GLFW_KEY_D) == GLFW_PRESS) move += right;
	if (glfwGetKey(window, GLFW_KEY_A) == GLFW_PRESS) move -= right;

	if (glm::length(move) > 0.0f) {
		float speed = crouching ? CROUCH_SPEED : WALK_SPEED;
		glm::vec3 delta = glm::normalize(move) * speed * dt;
		float limit = floorPlane.halfSize - 0.5f;

		glm::vec3 next = camPos + glm::vec3(delta.x, 0.0f, 0.0f);
		next.x = glm::clamp(next.x, -limit, limit);
		if (!isBlocked(next)) camPos = next;

		next = camPos + glm::vec3(0.0f, 0.0f, delta.z);
		next.z = glm::clamp(next.z, -limit, limit);
		if (!isBlocked(next)) camPos = next;
	}

	float target = glm::smoothstep(ANAMORPH_RANGE, ANAMORPH_RANGE + ANAMORPH_BLEND, std::fabs(anamorphOffset()));
	float step = ANAMORPH_BLEND_SPEED * dt;
	anamorphBlend += glm::clamp(target - anamorphBlend, -step, step);
}

void keyboard_callback(GLFWwindow* window, int key, int scancode, int action, int mods)
{
	if (action != GLFW_PRESS) return;

	if (key == GLFW_KEY_ESCAPE)
		glfwSetWindowShouldClose(window, true);
}

void cursor_position_callback(GLFWwindow* window, double xpos, double ypos)
{
	if (firstMouse) {
		lastMouseX = xpos;
		lastMouseY = ypos;
		firstMouse = false;
	}
	camYaw += static_cast<float>(xpos - lastMouseX) * MOUSE_SENSITIVITY;
	camPitch -= static_cast<float>(ypos - lastMouseY) * MOUSE_SENSITIVITY;
	camPitch = glm::clamp(camPitch, MIN_PITCH, MAX_PITCH);
	lastMouseX = xpos;
	lastMouseY = ypos;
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
