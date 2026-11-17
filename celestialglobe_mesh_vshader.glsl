#version 330

layout (location = 0) in vec3 vPosition;
layout (location = 1) in vec3 vNormal;
layout (location = 2) in vec2 vTexCoord;

uniform mat4 model;
uniform mat4 view;
uniform mat4 projection;

out vec2 texCoord;
out vec3 fragPos;
out vec3 fragNormal;

void main()
{
	texCoord = vTexCoord;
	vec4 worldPos = model * vec4(vPosition, 1.0);
	fragPos = worldPos.xyz;
	fragNormal = mat3(transpose(inverse(model))) * vNormal;
	gl_Position = projection * view * worldPos;
}
