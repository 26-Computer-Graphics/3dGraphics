#include "ShadowMap.h"
#include <glm/gtc/matrix_transform.hpp>

ShadowMap::~ShadowMap()
{
    if (depthCube) glDeleteTextures(1, &depthCube);
    if (fbo) glDeleteFramebuffers(1, &fbo);
}

void ShadowMap::init()
{
    glGenTextures(1, &depthCube);
    glBindTexture(GL_TEXTURE_CUBE_MAP, depthCube);
    for (int face = 0; face < 6; ++face)
        glTexImage2D(GL_TEXTURE_CUBE_MAP_POSITIVE_X + face, 0, GL_DEPTH_COMPONENT24, SIZE, SIZE, 0,
                     GL_DEPTH_COMPONENT, GL_FLOAT, nullptr);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_R, GL_CLAMP_TO_EDGE);

    glGenFramebuffers(1, &fbo);
    glBindFramebuffer(GL_FRAMEBUFFER, fbo);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_CUBE_MAP_POSITIVE_X, depthCube, 0);
    glDrawBuffer(GL_NONE);
    glReadBuffer(GL_NONE);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
}

void ShadowMap::render(const glm::vec3 &lightPos, ShaderProgram *depthShader, void (*drawScene)(ShaderProgram *))
{
    static const glm::vec3 dirs[6] = {
        glm::vec3(1, 0, 0), glm::vec3(-1, 0, 0), glm::vec3(0, 1, 0),
        glm::vec3(0, -1, 0), glm::vec3(0, 0, 1), glm::vec3(0, 0, -1) };
    static const glm::vec3 ups[6] = {
        glm::vec3(0, -1, 0), glm::vec3(0, -1, 0), glm::vec3(0, 0, 1),
        glm::vec3(0, 0, -1), glm::vec3(0, -1, 0), glm::vec3(0, -1, 0) };

    GLint viewport[4];
    glGetIntegerv(GL_VIEWPORT, viewport);

    glBindFramebuffer(GL_FRAMEBUFFER, fbo);
    glViewport(0, 0, SIZE, SIZE);
    glUseProgram(depthShader->program);
    depthShader->setProjMat(glm::perspective(glm::radians(90.0f), 1.0f, NEAR_PLANE, FAR_PLANE));
    depthShader->setLightPos(lightPos);
    depthShader->setFarPlane(FAR_PLANE);

    for (int face = 0; face < 6; ++face) {
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_CUBE_MAP_POSITIVE_X + face, depthCube, 0);
        glClear(GL_DEPTH_BUFFER_BIT);
        glUseProgram(depthShader->program);
        depthShader->setViewMat(glm::lookAt(lightPos, lightPos + dirs[face], ups[face]));
        drawScene(depthShader);
    }

    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glViewport(viewport[0], viewport[1], viewport[2], viewport[3]);
}

void ShadowMap::bindTexture(GLenum unit) const
{
    glActiveTexture(unit);
    glBindTexture(GL_TEXTURE_CUBE_MAP, depthCube);
    glActiveTexture(GL_TEXTURE0);
}
