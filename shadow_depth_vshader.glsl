#version 330

layout (location = 0) in vec4 vPosition;

uniform mat4 model;
uniform mat4 view;
uniform mat4 projection;

out vec3 fragPos;

void main()
{
	vec4 worldPos = model * vPosition;
	fragPos = worldPos.xyz;
	gl_Position = projection * view * worldPos;
}
