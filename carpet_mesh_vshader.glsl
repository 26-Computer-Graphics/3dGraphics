#version 330

layout (location = 0) in vec4 vPosition;
layout (location = 1) in vec3 vNormal;
layout (location = 2) in vec2 vTexCoord;

uniform mat4 model;
uniform mat4 view;
uniform mat4 projection;

out vec2 texCoord;
out vec3 normal;

void main()
{
	texCoord = vTexCoord;
	normal = mat3(transpose(inverse(model))) * vNormal;
	gl_Position = projection * view * model * vPosition;
}
