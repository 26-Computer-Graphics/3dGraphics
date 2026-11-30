#pragma once
#include <glad\glad.h>

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>

class ShaderProgram
{
public:
    // shader variables
    GLuint program; // shader program
    
    GLuint model; // model matrix uniform shader variable location
    GLuint view; // view matrix uniform shader variable location
    GLuint projection; //projection matrix uniform shader variable location
    GLuint segColor; //color uniform shader variable location
    GLuint isSingleColor; // where to use single color or not
    GLuint viewPos; // view point
    GLuint lightPos;
    GLuint specular;
    GLuint shininess;
    GLuint isMetal;
    GLuint farPlane;
    GLuint shadowMap;
    GLuint lightDir;
    GLuint spotInner;
    GLuint spotOuter;
    GLuint ambientStrength;
    GLuint diffuseStrength;

    void initShader(const char *vshader, const char *fshader);
    void setupShader()
    {
	glUseProgram(program);
	//initialize uniform variable from vertex shander
	model = glGetUniformLocation(program, "model");
	view = glGetUniformLocation(program, "view");
	projection = glGetUniformLocation(program, "projection");
	segColor = glGetUniformLocation(program, "segColor");
	isSingleColor = glGetUniformLocation(program, "isSingleColor");
	viewPos = glGetUniformLocation(program, "viewPos");
	lightPos = glGetUniformLocation(program, "lightPos");
	specular = glGetUniformLocation(program, "specular");
	shininess = glGetUniformLocation(program, "shininess");
	isMetal = glGetUniformLocation(program, "isMetal");
	farPlane = glGetUniformLocation(program, "farPlane");
	shadowMap = glGetUniformLocation(program, "shadowMap");
	lightDir = glGetUniformLocation(program, "lightDir");
	spotInner = glGetUniformLocation(program, "spotInner");
	spotOuter = glGetUniformLocation(program, "spotOuter");
	ambientStrength = glGetUniformLocation(program, "ambientStrength");
	diffuseStrength = glGetUniformLocation(program, "diffuseStrength");
    }

    void setModelMat(const glm::mat4 &Mat) {
	glUniformMatrix4fv(model, 1, GL_FALSE, glm::value_ptr(Mat));
    }
    
    void setViewMat(const glm::mat4 &Mat) {
	glUniformMatrix4fv(view, 1, GL_FALSE, glm::value_ptr(Mat));
    }

    void setProjMat(const glm::mat4 &Mat) {
	glUniformMatrix4fv(projection, 1, GL_FALSE, glm::value_ptr(Mat));
    }

    void setSegColor(const glm::vec3 &color) {
	glUniform3fv(segColor, 1, glm::value_ptr(color));
    }
    void setIsSingleColor(int i) {
	glUniform1i(isSingleColor, i);
    }
    void setViewPos(const glm::vec3 &vec) {
	glUniform3fv(viewPos, 1, glm::value_ptr(vec));
    }
    void setLightPos(const glm::vec3 &vec) {
	glUniform3fv(lightPos, 1, glm::value_ptr(vec));
    }
    void setFarPlane(float value) {
	glUniform1f(farPlane, value);
    }
    void setShadowMap(int unit) {
	glUniform1i(shadowMap, unit);
    }
    void setLightStrength(float ambient, float diffuse) {
	glUniform1f(ambientStrength, ambient);
	glUniform1f(diffuseStrength, diffuse);
    }
    void setSpot(const glm::vec3 &dir, float innerCos, float outerCos) {
	glUniform3fv(lightDir, 1, glm::value_ptr(dir));
	glUniform1f(spotInner, innerCos);
	glUniform1f(spotOuter, outerCos);
    }
    void setMaterial(float spec, float shin, bool metal) {
	glUniform1f(specular, spec);
	glUniform1f(shininess, shin);
	glUniform1i(isMetal, metal ? 1 : 0);
    }
};