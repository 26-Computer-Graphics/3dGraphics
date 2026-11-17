#version 330

layout (location = 0) in vec4 vPosition;
layout (location = 1) in vec3 vNormal;

uniform mat4 model;
uniform mat4 view;
uniform mat4 projection;

out vec3 fragPos;
out vec3 fragNormal;

void main()
{
	vec4 worldPos = model * vPosition;
	fragPos = worldPos.xyz;
	fragNormal = mat3(transpose(inverse(model))) * vNormal;
	gl_Position = projection * view * worldPos;
}
