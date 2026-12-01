#version 330

layout (location = 0) in vec3 vPosition;
layout (location = 1) in vec3 vNormal;
layout (location = 2) in vec2 vTexCoord;
layout (location = 3) in float vMaterial;
layout (location = 4) in float vOcclusion;

uniform mat4 model;
uniform mat4 view;
uniform mat4 projection;

out vec3 localPos;
out vec3 fragPos;
out vec3 fragNormal;
out vec2 texCoord;
flat out int material;
out float occlusion;

void main()
{
	localPos = vPosition;
	vec4 worldPos = model * vec4(vPosition, 1.0);
	fragPos = worldPos.xyz;
	fragNormal = mat3(transpose(inverse(model))) * vNormal;
	texCoord = vTexCoord;
	material = int(vMaterial + 0.5);
	occlusion = vOcclusion;
	gl_Position = projection * view * worldPos;
}
