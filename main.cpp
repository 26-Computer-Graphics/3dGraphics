#include <glad/glad.h>
#include <GLFW/glfw3.h>
#include <iostream>
#include <cstdio>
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
#include "AnamorphSkull.h"
#include "Quadrant.h"
#include "PolyhedralSundial.h"
#include "CylinderDial.h"
#include "book.h"
#include "globe.h"
#include "compass.h"
#include "pipe_bundle.h"
#include "background.h"
#include "Gallery.h"
#include "StandCamera.h"
#include "imgui.h"
#include "imgui_impl_glfw.h"
#include "imgui_impl_opengl3.h"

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
AnamorphSkull skull;
Quadrant quadrant;
PolyhedralSundial polySundial;
CylinderDial cylinderDial;
Book closedBook;
Book openBook;
Globe terrestrialGlobe;
Compass compass;
PipeBundle pipes;
Background background;
Gallery gallery;
StandCamera standCamera;

float floorY = 0.0f;
glm::vec3 camPos(0.0f, 0.0f, 10.0f);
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

const glm::vec3 LIGHT_OFFSET(-2.01f, 2.82f, 9.4f);
const glm::vec3 LIGHT_TARGET_OFFSET(0.0f, -0.6f, 0.0f);
const float SPOT_INNER = 40.0f;
const float SPOT_OUTER = 60.0f;
const float AMBIENT_STRENGTH = 0.30f;
const float DIFFUSE_STRENGTH = 0.9f;

const float ANAMORPH_LEFT = -25.0f;
const float ANAMORPH_RIGHT = 120.0f;
const float ANAMORPH_FADE_IN = 15.0f;
const float ANAMORPH_FADE_OUT = 45.0f;
const float ANAMORPH_FLOOR_OFFSET = 0.005f;
const float ANAMORPH_EYE_DISTANCE = 4.0f;
const float SKULL_FACE_ANGLE = 200.0f;
const float SKULL_BACK_ANGLE = 5.0f;
const float SKULL_ROLL = 20.0f;
const float SKULL_PITCH = 10.0f;
const float SKULL_SCALE = 1.1f;
const float SKULL_DEPTH = 0.05f;
const float SKULL_X = -1.2f;
const float QUADRANT_YAW = 30.0f;
const float SUNDIAL_YAW = 135.0f;
const float SUNDIAL_FALL = 100.43f;
const float PIPES_YAW = -40.0f;
const float LUTE_SIZE = 0.7f;
const float OPEN_BOOK_SCALE = 0.8f;
const float TORQUETUM_BASE_ANGLE = 15.0f;
const float TERRESTRIAL_GLOBE_TILT = -45.0f;
const float TERRESTRIAL_GLOBE_SCALE = 0.7f;
const float TERRESTRIAL_GLOBE_LIFT = 0.735f * TERRESTRIAL_GLOBE_SCALE;
const float CELESTIAL_GLOBE_SCALE = 0.45f * 1.3f * 1.2f;
const float GLOBE_HAND_SPEED = 60.0f;
const float COMPASS_SIZE = 0.9f;
const glm::vec3 COMPASS_ROTATION(-90.0f, 0.0f, 10.0f);
const float SKULL_Z = 2.6f;
float anamorphBlend = 1.0f;
float pictureDepthBlend = 0.0f;
glm::vec3 anamorphFrontEye(0.0f, 0.0f, ANAMORPH_EYE_DISTANCE);

struct Collider {
	glm::vec2 minXZ;
	glm::vec2 maxXZ;
};
std::vector<Collider> colliders;
const float PLAYER_RADIUS = 0.4f;
const char *UI_GLSL_VERSION = "#version 330";
const char *UI_FONT_PATH = "C:/Windows/Fonts/malgun.ttf";
const float UI_FONT_SIZE = 20.0f;
const float UI_SUBTITLE_SCALE = 0.72f;
const ImVec2 UI_MARGIN(16.0f, 16.0f);
const float UI_PANEL_ALPHA = 0.45f;
const float UI_INFO_WIDTH = 360.0f;
const ImVec4 UI_ACTION_COLOR(1.0f, 0.82f, 0.45f, 1.0f);
const float PICK_RANGE = 10.0f;

enum PickTarget {
	PICK_NONE,
	PICK_GLOBE,
	PICK_CYLINDER_DIAL,
	PICK_QUADRANT,
	PICK_SUNDIAL,
	PICK_TORQUETUM,
	PICK_TABLE,
	PICK_LUTE,
	PICK_CLOSED_BOOK,
	PICK_OPEN_BOOK,
	PICK_PIPES,
	PICK_TERRESTRIAL_GLOBE,
	PICK_COMPASS,
	PICK_SKULL,
	PICK_CAMERA,
	PICK_COUNT
};

struct ObjectInfo {
	const char *name;
	const char *original;
	const char *description;
};

const ObjectInfo OBJECT_INFO[PICK_COUNT] = {
	{ "", "", "" },
	{ "천구의", "Celestial Globe", "별자리를 구면에 새긴 천문 기구. 위 칸의 기구들과 함께 하늘의 질서와 학문을 상징한다." },
	{ "원통 해시계", "Cylinder Dial", "기둥에 드리운 바늘 그림자의 길이로 시각을 읽는 휴대용 해시계. 그림 속 날짜를 1533년 4월 11일 무렵으로 읽는 해석이 있다." },
	{ "사분의", "Quadrant", "사분원 모양의 눈금과 추로 태양이나 별의 고도를 재는 측정 기구." },
	{ "다면체 해시계", "Polyhedral Sundial", "여러 면에 해시계 눈금을 새긴 해시계. 그림 속에서는 면마다 서로 다른 시각을 가리킨다." },
	{ "토르케툼", "Torquetum", "천체 좌표를 서로 변환해 관측하던 중세의 천문 기구." },
	{ "탁자", "Table", "위 칸에는 하늘을 재는 기구, 아래 칸에는 음악과 학문의 물건이 놓여 하늘과 땅을 나눈다." },
	{ "류트", "Lute", "그림 속 류트는 줄 하나가 끊어져 있어 당시 종교적 불화를 상징한다고 해석된다." },
	{ "산술책", "Arithmetic Book", "상인을 위한 계산법 책. 자와 함께 놓여 세속의 학문을 나타낸다." },
	{ "찬송가집", "Hymnbook", "펼쳐진 루터파 찬송가집. 류트와 짝을 이루어 화합을 바라는 뜻으로 읽힌다." },
	{ "플루트 케이스", "Case of Flutes", "여러 개의 플루트를 담는 케이스. 그림 속에서는 한 자리가 비어 있다." },
	{ "지구의", "Terrestrial Globe", "아래 칸에 놓인 지구의. 댕트빌의 영지 폴리시가 표시되어 있다는 해석으로 유명하며, 땅 위의 세계를 나타낸다." },
	{ "컴퍼스", "Pair of Compasses", "거리를 옮겨 재고 원을 그리는 기하학 도구. 아래 칸의 책과 악기들과 함께 학문과 교양을 상징한다." },
	{ "해골", "Anamorphic Skull", "비스듬한 자리에서 보아야 제 모습이 드러나는 왜상 해골. 죽음을 기억하라(메멘토 모리)는 뜻을 담고 있다." },
	{ "스탠딩 카메라", "Stand Camera", "장면을 정면에서 비추는 광원. 그림 속 그림자가 뒤로 뻗는 방향을 재현한다." },
};

PickTarget hoveredObject = PICK_NONE;
const float CARPET_MARGIN = 0.3f;
const float BACKGROUND_FLOOR_Y = -2.45f;
const glm::vec2 MOVE_MIN(-8.5f, -1.4f);
const glm::vec2 MOVE_MAX(8.5f, 10.8f);
const float ROOM_FRAME_Z = 4.2f;
const float PICTURE_NEAR = 3.0f;
const float PICTURE_DEPTH = 0.04f;
const float PICTURE_BLEND_DISTANCE = 2.5f;
const float PICTURE_SIDE_MARGIN = 1.0f;
const float PICTURE_BLEND_SPEED = 1.2f;
const float PORTAL_CLOSE_DISTANCE = 0.5f;
const float GALLERY_START_OFFSET = 1.5f;

void init();
void display();
void initUI();
void drawUI();
PickTarget pickObject(const glm::mat4 &viewMat, const glm::mat4 &projMat, const glm::vec4 &clipPlane);
void interact(PickTarget target);
const char *actionLabel(PickTarget target);
void drawShadowCasters(ShaderProgram *shader);
void updateObjects(float dt);
glm::vec3 eyePosition();
glm::vec3 viewDirection();
float anamorphOffset();
glm::vec3 bearingDirection(float degrees);
bool isBlocked(const glm::vec3 &pos);
bool isWalkable(const glm::vec3 &pos);
bool hitsFrameEdge(const glm::vec3 &from, const glm::vec3 &to);
glm::vec3 roomEye();
void drawRoom(const glm::mat4 &viewMat, const glm::mat4 &projMat, const glm::vec3 &eye);
void drawGallery(const glm::mat4 &viewMat, const glm::mat4 &projMat, const glm::vec3 &eye);
void openPortal(bool fromGallery, bool close);
void closePortal();
float pictureFlatten();
float pictureDepthTarget();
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
	glfwWindowHint(GLFW_STENCIL_BITS, 8);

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
	initUI();
	ImGui_ImplGlfw_InitForOpenGL(window, true);
	ImGui_ImplOpenGL3_Init(UI_GLSL_VERSION);

	double lastTime = glfwGetTime();
	while (!glfwWindowShouldClose(window)) {
		double now = glfwGetTime();
		float dt = static_cast<float>(now - lastTime);
		lastTime = now;
		processInput(window, dt);
		updateObjects(dt);
		display();
		ImGui_ImplOpenGL3_NewFrame();
		ImGui_ImplGlfw_NewFrame();
		ImGui::NewFrame();
		drawUI();
		ImGui::Render();
		ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
		glfwSwapBuffers(window);
		glfwPollEvents();
	}

	Book::shutdown();
	Globe::shutdown();
	Compass::shutdown();
	Lute::shutdown();
	PipeBundle::shutdown();
	Background::shutdown();
	ImGui_ImplOpenGL3_Shutdown();
	ImGui_ImplGlfw_Shutdown();
	ImGui::DestroyContext();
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

	globe.init();
	globe.setTransform(carpet.surfacePoint(-1.15f, 0.17f) + glm::vec3(0.0f, 0.86f * CELESTIAL_GLOBE_SCALE, 0.0f), CELESTIAL_GLOBE_SCALE);

	cylinderDial.init();
	cylinderDial.setTransform(carpet.surfacePoint(-0.55f, 0.38f), 1.0f, 0.0f);

	quadrant.init();
	quadrant.setTransform(carpet.surfacePoint(-0.12f, 0.0f), 1.0f, QUADRANT_YAW);

	polySundial.tiltZ = SUNDIAL_FALL;
	polySundial.tiltX = 0.0f;
	polySundial.init();
	polySundial.setTransform(carpet.surfacePoint(0.32f, 0.38f), 1.0f, SUNDIAL_YAW);

	torq.init();
	torq.modelTransform = glm::translate(glm::mat4(1.0f), carpet.surfacePoint(1.0f, 0.1f));
	torq.baseAngle = TORQUETUM_BASE_ANGLE;

	Lute::initialize();
	lute.size = LUTE_SIZE;
	lute.rotation = glm::vec3(-84.96f, -8.65f, 120.38f);
	lute.position = table.shelfPoint(0.65f, -0.3f) + glm::vec3(0.0f, 0.7f * lute.size, 0.0f);

	Book::initialize();
	closedBook = Book(table.shelfPoint(-1.0f, 0.25f));
	closedBook.rotation = glm::vec3(0.0f, 12.0f, 0.0f);
	closedBook.pageImage = Book::PageImage::SmallBook;
	closedBook.bookmarkScale = 1.5f;
	closedBook.bookmarkThicknessScale = 1.5f;
	closedBook.lowerPageShare = 0.86296076f;
	closedBook.fixedSpine = true;
	closedBook.useFixedPagePoses(90.0f, 0.16f);
	openBook = Book(table.shelfPoint(0.55f, 0.304f), glm::vec3(0.62f, 0.012f, 0.84f) * OPEN_BOOK_SCALE, false);
	openBook.coverScale = glm::vec2(0.78f, 0.94f);
	openBook.spineHeight = 0.1f * OPEN_BOOK_SCALE;
	openBook.rotation = glm::vec3(0.0f, -6.0f, 0.0f);
	openBook.color = glm::vec3(0.025f);
	openBook.opensFromRight = true;
	openBook.equalPageThickness = true;
	openBook.pageImage = Book::PageImage::BigBook;
	openBook.useFixedPagePoses(180.0f, 0.0f);
	openBook.setOpen(true, false);

	Globe::initialize();
	terrestrialGlobe = Globe(table.shelfPoint(-0.95f, -0.45f) + glm::vec3(0.0f, TERRESTRIAL_GLOBE_LIFT, 0.0f));
	terrestrialGlobe.rotation.z = TERRESTRIAL_GLOBE_TILT;
	terrestrialGlobe.radius *= TERRESTRIAL_GLOBE_SCALE;

	Compass::initialize();
	compass = Compass(table.shelfPoint(-0.3f, 0.12f), COMPASS_SIZE);
	compass.rotation = COMPASS_ROTATION;

	PipeBundle::initialize();
	pipes = PipeBundle(table.shelfPoint(1.3f, 0.3f));
	pipes.rotation = glm::vec3(0.0f, PIPES_YAW, 0.0f);

	lightPos = table.topPoint(0.0f, 0.0f) + LIGHT_OFFSET;
	lightDir = glm::normalize(table.topPoint(0.0f, 0.0f) + LIGHT_TARGET_OFFSET - lightPos);

	floorY = glm::vec3(table.modelTransform * glm::vec4(0.0f, 0.0f, 0.0f, 1.0f)).y;
	eyeHeight = STAND_HEIGHT;

	Background::initialize();
	background = Background(glm::vec3(0.0f, floorY - BACKGROUND_FLOOR_Y, 0.0f));

	skull.floorPos = glm::vec3(SKULL_X, floorY, SKULL_Z);
	glm::vec3 toTable = table.topPoint(0.0f, 0.0f) - skull.floorPos;
	float tableBearing = glm::degrees(std::atan2(toTable.x, -toTable.z));
	anamorphFrontEye = bearingDirection(tableBearing + SKULL_BACK_ANGLE + 180.0f) * ANAMORPH_EYE_DISTANCE + glm::vec3(0.0f, CROUCH_HEIGHT - AnamorphSkull::HEIGHT * SKULL_SCALE * 0.5f, 0.0f);
	glm::vec3 face = bearingDirection(tableBearing + SKULL_FACE_ANGLE);
	skull.yaw = glm::degrees(std::atan2(face.x, face.z));
	skull.roll = SKULL_ROLL;
	skull.pitch = SKULL_PITCH;
	skull.rollAxis = anamorphFrontEye;
	skull.scale = SKULL_SCALE;
	skull.depthSpread = SKULL_DEPTH;
	skull.planeY = floorY + ANAMORPH_FLOOR_OFFSET;
	skull.init();

	glm::vec3 tableCenter = table.topPoint(0.0f, 0.0f);
	glm::vec2 tableHalf(Table::WIDTH * 0.5f + CARPET_MARGIN, Table::DEPTH * 0.5f + CARPET_MARGIN);
	colliders.push_back({ glm::vec2(tableCenter.x, tableCenter.z) - tableHalf, glm::vec2(tableCenter.x, tableCenter.z) + tableHalf });
	glm::vec2 skullHalf(AnamorphSkull::LENGTH * skull.scale * 0.5f);
	colliders.push_back({ glm::vec2(skull.floorPos.x, skull.floorPos.z) - skullHalf, glm::vec2(skull.floorPos.x, skull.floorPos.z) + skullHalf });

	gallery.floorY = floorY;
	gallery.frameZ = ROOM_FRAME_Z;
	gallery.init();
	standCamera.init(lightPos, lightDir, floorY);
	colliders.push_back({ standCamera.footprintMin(), standCamera.footprintMax() });
	camPos = glm::vec3(gallery.offset.x, 0.0f, gallery.backZ() - GALLERY_START_OFFSET);
	camYaw = 0.0f;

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
	glUseProgram(shader->program);
	globe.draw(shader->program);
	terrestrialGlobe.draw(shader);
	compass.draw(shader);
	table.draw(shader);
	carpet.draw(shader);
	quadrant.draw(shader->program);
	polySundial.draw(shader->program);
	cylinderDial.draw(shader->program);
	closedBook.draw(shader);
	openBook.draw(shader);
	pipes.draw(shader);
	background.draw(shader, false);
}

void updateObjects(float dt)
{
	closedBook.update(dt);
	openBook.update(dt);
	terrestrialGlobe.update(dt);
	compass.update(dt);
	torq.update(dt);
}

void interact(PickTarget target)
{
	switch (target) {
	case PICK_CYLINDER_DIAL: cylinderDial.turnNext(); break;
	case PICK_QUADRANT: quadrant.setPendulumEnabled(!quadrant.pendulumEnabled()); break;
	case PICK_SUNDIAL: polySundial.turnNext(); break;
	case PICK_CLOSED_BOOK: closedBook.toggle(); break;
	case PICK_OPEN_BOOK: openBook.toggle(); break;
	case PICK_TERRESTRIAL_GLOBE: terrestrialGlobe.startSpin(); break;
	case PICK_COMPASS: compass.startAnimation(); break;
	case PICK_TORQUETUM: torq.toggleSpin(); break;
	default: break;
	}
}

const char *actionLabel(PickTarget target)
{
	switch (target) {
	case PICK_CYLINDER_DIAL: return "바늘 돌리기";
	case PICK_QUADRANT: return quadrant.pendulumEnabled() ? "추 멈추기" : "추 흔들기";
	case PICK_SUNDIAL: return "다음 면으로 돌리기";
	case PICK_CLOSED_BOOK:
	case PICK_OPEN_BOOK: return "펼치기 / 덮기";
	case PICK_TERRESTRIAL_GLOBE: return "돌리기";
	case PICK_COMPASS: return "한 바퀴 돌리기";
	case PICK_TORQUETUM: return torq.isSpinning() ? "윗부분 멈추기" : "윗부분 돌리기";
	default: return nullptr;
	}
}

PickTarget pickObject(const glm::mat4 &viewMat, const glm::mat4 &projMat, const glm::vec4 &clipPlane)
{
	int cx = SCR_WIDTH / 2;
	int cy = SCR_HEIGHT / 2;
	glEnable(GL_SCISSOR_TEST);
	glScissor(cx, cy, 1, 1);
	glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
	glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

	ShaderProgram *pick = &shaders.pick;
	ShaderProgram *pickSkull = &shaders.pickSkull;
	for (ShaderProgram *p : { pick, pickSkull }) {
		glUseProgram(p->program);
		p->setViewMat(viewMat);
		p->setProjMat(projMat);
		glUniform4fv(glGetUniformLocation(p->program, "clipPlane"), 1, glm::value_ptr(clipPlane));
	}
	glEnable(GL_CLIP_DISTANCE0);
	GLint idLocation = glGetUniformLocation(pick->program, "pickId");
	auto mark = [&](PickTarget id) {
		glUseProgram(pick->program);
		glUniform1f(idLocation, static_cast<float>(id));
	};

	mark(PICK_NONE);
	background.draw(pick);
	gallery.drawRoomShell(pick);
	mark(PICK_TABLE);
	table.draw(pick);
	carpet.draw(pick);
	mark(PICK_GLOBE);
	globe.draw(pick->program);
	mark(PICK_TERRESTRIAL_GLOBE);
	terrestrialGlobe.draw(pick);
	mark(PICK_COMPASS);
	compass.draw(pick);
	mark(PICK_TORQUETUM);
	torq.draw(pick);
	mark(PICK_LUTE);
	lute.draw(pick);
	mark(PICK_CYLINDER_DIAL);
	cylinderDial.draw(pick->program);
	mark(PICK_QUADRANT);
	quadrant.draw(pick->program);
	mark(PICK_SUNDIAL);
	polySundial.draw(pick->program);
	mark(PICK_CLOSED_BOOK);
	closedBook.draw(pick);
	mark(PICK_OPEN_BOOK);
	openBook.draw(pick);
	mark(PICK_PIPES);
	pipes.draw(pick);
	mark(PICK_CAMERA);
	standCamera.draw(pick, pick);
	glUseProgram(pickSkull->program);
	glUniform1f(glGetUniformLocation(pickSkull->program, "pickId"), static_cast<float>(PICK_SKULL));
	skull.draw(pickSkull);

	unsigned char pixel[4] = { 0, 0, 0, 0 };
	float depth = 1.0f;
	glReadPixels(cx, cy, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, pixel);
	glReadPixels(cx, cy, 1, 1, GL_DEPTH_COMPONENT, GL_FLOAT, &depth);
	glDisable(GL_SCISSOR_TEST);
	glDisable(GL_CLIP_DISTANCE0);
	glClearColor(1.0f, 1.0f, 1.0f, 1.0f);

	const float nearPlane = 0.1f, farPlane = 60.0f;
	float ndc = depth * 2.0f - 1.0f;
	float distance = 2.0f * nearPlane * farPlane / (farPlane + nearPlane - ndc * (farPlane - nearPlane));
	if (pixel[0] >= PICK_COUNT || distance > PICK_RANGE) return PICK_NONE;
	return static_cast<PickTarget>(pixel[0]);
}

void drawRoom(const glm::mat4 &viewMat, const glm::mat4 &projMat, const glm::vec3 &eye)
{
	shaders.setCamera(viewMat, projMat);
	shaders.setLight(lightPos, eye);

	torq.draw(&shaders.torquetum);
	lute.draw(&shaders.lute);
	glUseProgram(shaders.celestialGlobe.program);
	globe.draw(shaders.celestialGlobe.program);
	terrestrialGlobe.draw(&shaders.terrestrialGlobe);
	compass.draw(&shaders.compass);
	table.draw(&shaders.table);
	carpet.draw(&shaders.carpet);

	glUseProgram(shaders.quadrant.program);
	quadrant.draw(shaders.quadrant.program);
	glUseProgram(shaders.polyhedralSundial.program);
	polySundial.draw(shaders.polyhedralSundial.program);
	glUseProgram(shaders.cylinderDial.program);
	cylinderDial.draw(shaders.cylinderDial.program);

	float pictureAmount = pictureFlatten();
	skull.secretEye = skull.center() + anamorphFrontEye;
	skull.anamorphAmount = glm::mix(anamorphBlend, 1.0f, pictureAmount);
	skull.draw(&shaders.anamorph);

	background.draw(&shaders.background);
	closedBook.draw(&shaders.book);
	openBook.draw(&shaders.book);
	pipes.draw(&shaders.pipeBundle);
	gallery.drawRoomShell(&shaders.gallery);
	standCamera.draw(&shaders.table, &shaders.gallery);
}

void drawGallery(const glm::mat4 &viewMat, const glm::mat4 &projMat, const glm::vec3 &eye)
{
	shaders.setCamera(viewMat, projMat);
	shaders.setLight(lightPos, eye);
	gallery.draw(&shaders.gallery);
}

void openPortal(bool fromGallery, bool close)
{
	glEnable(GL_STENCIL_TEST);
	glStencilMask(0xFF);
	glStencilFunc(GL_ALWAYS, 1, 0xFF);
	glStencilOp(GL_KEEP, GL_KEEP, GL_REPLACE);
	glColorMask(GL_FALSE, GL_FALSE, GL_FALSE, GL_FALSE);
	glDepthMask(GL_FALSE);
	gallery.drawOpening(&shaders.gallery, fromGallery, close);

	glStencilFunc(GL_EQUAL, 1, 0xFF);
	glStencilOp(GL_KEEP, GL_KEEP, GL_KEEP);
	glDepthMask(GL_TRUE);
	glDepthFunc(GL_ALWAYS);
	glDepthRange(1.0, 1.0);
	gallery.drawOpening(&shaders.gallery, fromGallery, close);
	glDepthRange(0.0, 1.0);
	glDepthFunc(GL_LESS);
	glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
	glEnable(GL_CLIP_DISTANCE0);
}

void closePortal()
{
	glDisable(GL_CLIP_DISTANCE0);
	glDisable(GL_STENCIL_TEST);
	shaders.setClip(glm::vec4(0.0f));
}

float pictureFlatten()
{
	if (!gallery.inGallery(eyePosition())) return 0.0f;
	return 1.0f - pictureDepthBlend;
}

float pictureDepthTarget()
{
	glm::vec3 eye = roomEye();
	float distance = eye.z - gallery.frameZ;
	float ahead = 1.0f - glm::smoothstep(PICTURE_NEAR, PICTURE_NEAR + PICTURE_BLEND_DISTANCE, distance);
	float inFront = 1.0f - glm::smoothstep(gallery.openingHalfWidth, gallery.openingHalfWidth + PICTURE_SIDE_MARGIN, std::fabs(eye.x));
	return ahead * inFront;
}

void display()
{
	shadow.render(lightPos, &shaders.shadowDepth, drawShadowCasters);
	shadow.bindTexture(GL_TEXTURE1);

	glm::vec3 eye = eyePosition();
	glm::mat4 viewMat = glm::lookAt(eye, eye + viewDirection(), glm::vec3(0.0f, 1.0f, 0.0f));
	glm::mat4 projMat = glm::perspective(glm::radians(60.0f), (float)SCR_WIDTH / (float)SCR_HEIGHT, 0.1f, 60.0f);
	glm::mat4 roomToGallery = glm::translate(glm::mat4(1.0f), gallery.offset);
	glm::vec3 pictureEye(0.0f, floorY + STAND_HEIGHT, gallery.frameZ + PICTURE_NEAR);
	glm::vec4 picturePlane(0.0f, 0.0f, 1.0f, -gallery.frameZ);
	glm::vec3 local = gallery.inGallery(eye) ? eye - gallery.offset : eye;
	bool close = std::fabs(local.z - gallery.frameZ) < PORTAL_CLOSE_DISTANCE && gallery.inOpening(local.x);

	shaders.setPicture(0.0f, pictureEye, picturePlane, PICTURE_DEPTH);
	hoveredObject = PICK_NONE;
	if (!gallery.inGallery(eye)) {
		hoveredObject = pickObject(viewMat, projMat, glm::vec4(0.0f));
	} else if (pictureFlatten() <= 0.0f) {
		glm::vec3 origin = roomEye();
		glm::vec3 dir = viewDirection();
		if (dir.z < 0.0f) {
			glm::vec3 hit = origin + dir * ((gallery.frameZ - origin.z) / dir.z);
			if (gallery.inOpening(hit.x) && hit.y > floorY && hit.y < floorY + gallery.openingHeight)
				hoveredObject = pickObject(viewMat * roomToGallery, projMat, gallery.roomClipPlane());
		}
	}
	glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT | GL_STENCIL_BUFFER_BIT);

	if (gallery.inGallery(eye)) {
		drawGallery(viewMat, projMat, eye);
		openPortal(true, close);
		shaders.setClip(gallery.roomClipPlane());
		shaders.setPicture(pictureFlatten(), pictureEye, picturePlane, PICTURE_DEPTH);
		drawRoom(viewMat * roomToGallery, projMat, eye - gallery.offset);
		shaders.setPicture(0.0f, pictureEye, picturePlane, PICTURE_DEPTH);
		closePortal();
	} else {
		drawRoom(viewMat, projMat, eye);
		if (eye.z < gallery.frameZ) {
			openPortal(false, close);
			shaders.setClip(gallery.galleryClipPlane());
			drawGallery(viewMat * glm::inverse(roomToGallery), projMat, eye + gallery.offset);
			closePortal();
		}
	}
}

float anamorphOffset()
{
	glm::vec3 eye = roomEye();
	glm::vec3 c = skull.center();
	return glm::degrees(std::atan2(eye.x - c.x, eye.z - c.z));
}

glm::vec3 bearingDirection(float degrees)
{
	float r = glm::radians(degrees);
	return glm::vec3(sinf(r), 0.0f, -cosf(r));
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

bool isWalkable(const glm::vec3 &pos)
{
	auto inside = [&pos](const glm::vec2 &lo, const glm::vec2 &hi) {
		return pos.x >= lo.x && pos.x <= hi.x && pos.z >= lo.y && pos.z <= hi.y;
	};
	if (!gallery.inGallery(pos)) return inside(MOVE_MIN, MOVE_MAX);
	float cx = gallery.offset.x;
	float doorHalf = gallery.openingHalfWidth - PLAYER_RADIUS;
	float galleryHalf = gallery.halfWidth - PLAYER_RADIUS;
	return inside(glm::vec2(cx - doorHalf, gallery.frameZ - 0.5f), glm::vec2(cx + doorHalf, gallery.frameZ + PLAYER_RADIUS + 0.1f))
		|| inside(glm::vec2(cx - galleryHalf, gallery.frameZ + PLAYER_RADIUS), glm::vec2(cx + galleryHalf, gallery.backZ() - PLAYER_RADIUS));
}

bool hitsFrameEdge(const glm::vec3 &from, const glm::vec3 &to)
{
	if (gallery.inGallery(from) || from.z >= gallery.frameZ || to.z < gallery.frameZ) return false;
	float x = std::fabs(to.x);
	return x >= gallery.openingHalfWidth - PLAYER_RADIUS && x < gallery.openingHalfWidth + PLAYER_RADIUS;
}

glm::vec3 roomEye()
{
	glm::vec3 eye = eyePosition();
	return gallery.inGallery(eye) ? eye - gallery.offset : eye;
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

	glm::vec3 before = camPos;
	if (glm::length(move) > 0.0f) {
		float speed = crouching ? CROUCH_SPEED : WALK_SPEED;
		glm::vec3 delta = glm::normalize(move) * speed * dt;
		glm::vec3 next = camPos + glm::vec3(delta.x, 0.0f, 0.0f);
		if (isWalkable(next) && !isBlocked(next)) camPos = next;

		next = camPos + glm::vec3(0.0f, 0.0f, delta.z);
		if (isWalkable(next) && !isBlocked(next) && !hitsFrameEdge(camPos, next)) camPos = next;
	}
	if (gallery.inGallery(before)) {
		glm::vec3 local = camPos - gallery.offset;
		if (local.z < gallery.frameZ && gallery.inOpening(local.x)) camPos = local;
	} else if (before.z < gallery.frameZ && camPos.z >= gallery.frameZ && gallery.inOpening(camPos.x)) {
		camPos += gallery.offset;
	}

	float depthTarget = gallery.inGallery(camPos) ? pictureDepthTarget() : 1.0f;
	float depthStep = PICTURE_BLEND_SPEED * dt;
	pictureDepthBlend += glm::clamp(depthTarget - pictureDepthBlend, -depthStep, depthStep);

	float zoneCenter = (ANAMORPH_LEFT + ANAMORPH_RIGHT) * 0.5f;
	float zoneHalf = (ANAMORPH_RIGHT - ANAMORPH_LEFT) * 0.5f;
	float fromCenter = std::remainder(anamorphOffset() - zoneCenter, 360.0f);
	float outside = std::fabs(fromCenter) - zoneHalf;
	anamorphBlend = 1.0f - glm::smoothstep(-ANAMORPH_FADE_IN, ANAMORPH_FADE_OUT, outside);

	if (hoveredObject == PICK_GLOBE) {
		if (glfwGetMouseButton(window, GLFW_MOUSE_BUTTON_LEFT) == GLFW_PRESS) globe.spin(-GLOBE_HAND_SPEED * dt);
		if (glfwGetMouseButton(window, GLFW_MOUSE_BUTTON_RIGHT) == GLFW_PRESS) globe.spin(GLOBE_HAND_SPEED * dt);
	}
}

void keyboard_callback(GLFWwindow* window, int key, int scancode, int action, int mods)
{
	if (action != GLFW_PRESS) return;

	if (key == GLFW_KEY_ESCAPE)
		glfwSetWindowShouldClose(window, true);
	if (key == GLFW_KEY_F && hoveredObject == PICK_GLOBE)
		globe.setAutoSpin(!globe.autoSpin());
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
	if (action == GLFW_PRESS && button == GLFW_MOUSE_BUTTON_LEFT)
		interact(hoveredObject);
}

void framebuffer_size_callback(GLFWwindow* window, int width, int height)
{
	SCR_WIDTH = width;
	SCR_HEIGHT = height;
	glViewport(0, 0, width, height);
}

void initUI()
{
	IMGUI_CHECKVERSION();
	ImGui::CreateContext();
	ImGuiIO &io = ImGui::GetIO();
	io.IniFilename = nullptr;
	io.ConfigFlags |= ImGuiConfigFlags_NoMouseCursorChange;
	ImGui::StyleColorsDark();
	ImGuiStyle &style = ImGui::GetStyle();
	style.WindowRounding = 6.0f;
	style.WindowBorderSize = 0.0f;
	style.WindowPadding = ImVec2(14.0f, 10.0f);

	if (FILE *f = std::fopen(UI_FONT_PATH, "rb")) {
		std::fclose(f);
		io.Fonts->AddFontFromFileTTF(UI_FONT_PATH, UI_FONT_SIZE);
	} else {
		ImFontConfig config;
		config.SizePixels = UI_FONT_SIZE;
		io.Fonts->AddFontDefault(&config);
	}
}

void drawUI()
{
	bool inGallery = gallery.inGallery(eyePosition());
	const char *place = inGallery ? "전시장" : "대사들의 방";
	const char *detail = inGallery ? "The National Gallery" : "Hans Holbein the Younger, The Ambassadors (1533)";

	ImGui::SetNextWindowPos(UI_MARGIN, ImGuiCond_Always);
	ImGui::SetNextWindowBgAlpha(UI_PANEL_ALPHA);
	ImGuiWindowFlags flags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoInputs
		| ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoFocusOnAppearing | ImGuiWindowFlags_NoNav;
	if (ImGui::Begin("##location", nullptr, flags)) {
		ImGui::TextUnformatted(place);
		ImGui::PushFont(nullptr, ImGui::GetStyle().FontSizeBase * UI_SUBTITLE_SCALE);
		ImGui::TextDisabled("%s", detail);
		ImGui::PopFont();
	}
	ImGui::End();

	ImGuiIO &io = ImGui::GetIO();
	ImVec2 center(io.DisplaySize.x * 0.5f, io.DisplaySize.y * 0.5f);
	ImDrawList *overlay = ImGui::GetForegroundDrawList();
	ImU32 dotColor = hoveredObject != PICK_NONE ? ImGui::GetColorU32(UI_ACTION_COLOR) : IM_COL32(255, 255, 255, 200);
	overlay->AddCircleFilled(center, 4.0f, IM_COL32(0, 0, 0, 140));
	overlay->AddCircleFilled(center, 2.5f, dotColor);

	if (hoveredObject == PICK_NONE) return;
	const ObjectInfo &info = OBJECT_INFO[hoveredObject];
	ImGui::SetNextWindowPos(ImVec2(io.DisplaySize.x - UI_MARGIN.x, UI_MARGIN.y), ImGuiCond_Always, ImVec2(1.0f, 0.0f));
	ImGui::SetNextWindowSize(ImVec2(UI_INFO_WIDTH, 0.0f), ImGuiCond_Always);
	ImGui::SetNextWindowBgAlpha(UI_PANEL_ALPHA);
	if (ImGui::Begin("##object", nullptr, flags)) {
		ImGui::TextUnformatted(info.name);
		ImGui::PushFont(nullptr, ImGui::GetStyle().FontSizeBase * UI_SUBTITLE_SCALE);
		ImGui::TextDisabled("%s", info.original);
		ImGui::PopFont();
		ImGui::Separator();
		ImGui::PushFont(nullptr, ImGui::GetStyle().FontSizeBase * 0.85f);
		ImGui::TextWrapped("%s", info.description);
		ImGui::PopFont();
		if (hoveredObject == PICK_GLOBE) {
			ImGui::Spacing();
			ImGui::TextColored(UI_ACTION_COLOR, "[F]  %s", globe.autoSpin() ? "자동 회전 멈추기" : "자동 회전 시키기");
			ImGui::TextColored(UI_ACTION_COLOR, "[좌/우 클릭 유지]  손으로 돌리기");
		} else if (const char *action = actionLabel(hoveredObject)) {
			ImGui::Spacing();
			ImGui::TextColored(UI_ACTION_COLOR, "[클릭]  %s", action);
		}
	}
	ImGui::End();
}
