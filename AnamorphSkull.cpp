#include "AnamorphSkull.h"
#include <glm/gtc/type_ptr.hpp>
#include <glm/gtc/matrix_transform.hpp>

const glm::vec3 CHIN(0.0f, -0.038f, 0.3075f);

void AnamorphSkull::init()
{
    skull.init();
    skull.setTransform(floorPos, scale, yaw);
}

glm::vec3 AnamorphSkull::center() const
{
    return floorPos + glm::vec3(0.0f, HEIGHT * scale * 0.5f, 0.0f);
}

void AnamorphSkull::draw(ShaderProgram *shader)
{
    glUseProgram(shader->program);
    glUniform3fv(glGetUniformLocation(shader->program, "secretEye"), 1, glm::value_ptr(secretEye));
    glUniform1f(glGetUniformLocation(shader->program, "planeY"), planeY);
    glUniform1f(glGetUniformLocation(shader->program, "farDist"), glm::length(center() - secretEye) + LENGTH * scale);
    glUniform1f(glGetUniformLocation(shader->program, "depthSpread"), depthSpread);
    glUniform1f(glGetUniformLocation(shader->program, "anamorphAmount"), anamorphAmount);
    glm::vec3 pivot = center();
    glm::vec3 face(sinf(glm::radians(yaw)), 0.0f, cosf(glm::radians(yaw)));
    glm::vec3 side = glm::cross(glm::vec3(0.0f, 1.0f, 0.0f), face);
    glm::mat4 tilt = glm::translate(glm::mat4(1.0f), pivot) * glm::rotate(glm::mat4(1.0f), glm::radians(roll), glm::normalize(rollAxis)) * glm::rotate(glm::mat4(1.0f), glm::radians(pitch), side) * glm::translate(glm::mat4(1.0f), -pivot);
    glm::mat4 model = glm::translate(glm::mat4(1.0f), floorPos) * glm::rotate(glm::mat4(1.0f), glm::radians(yaw), glm::vec3(0.0f, 1.0f, 0.0f)) * glm::scale(glm::mat4(1.0f), glm::vec3(scale));
    glm::vec3 chin = glm::vec3(tilt * model * glm::vec4(CHIN, 1.0f));
    tilt = glm::translate(glm::mat4(1.0f), glm::vec3(floorPos.x, planeY, floorPos.z) - chin) * tilt;
    glUniformMatrix4fv(glGetUniformLocation(shader->program, "tilt"), 1, GL_FALSE, glm::value_ptr(tilt));
    skull.setTransform(floorPos, scale, yaw);
    skull.draw(shader->program);
}
