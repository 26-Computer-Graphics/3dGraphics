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
};