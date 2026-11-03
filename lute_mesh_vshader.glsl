#version 330

layout (location = 0) in vec3 vPosition;

uniform mat4 model;
uniform mat4 view;
uniform mat4 projection;

out vec3 localPos;

void main()
{
	localPos = vPosition;
	gl_Position = projection * view * model * vec4(vPosition, 1.0);
}
