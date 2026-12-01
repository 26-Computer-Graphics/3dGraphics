#version 330

layout (location = 0) in vec3 vPosition;
layout (location = 1) in vec3 vNormal;
layout (location = 2) in float vInner;
layout (location = 3) in float vHoleOffset;
layout (location = 4) in float vContactShade;

uniform mat4 model;
uniform mat4 view;
uniform mat4 projection;
uniform float radiusToLength;

out vec3 localPos;
out vec3 fragPos;
out vec3 fragNormal;
out float inner;
out float holeWall;
flat out int endFace;
out float contactShade;

void main()
{
	localPos = vPosition;
	localPos.z += vHoleOffset * radiusToLength;
	vec4 worldPos = model * vec4(localPos, 1.0);
	fragPos = worldPos.xyz;
	vec3 normal = vNormal;
	holeWall = step(1.5, vInner);
	if (holeWall > 0.5) normal.z /= radiusToLength;
	fragNormal = transpose(inverse(mat3(model))) * normal;
	inner = min(vInner, 1.0);
	endFace = vInner < 0.5 && abs(vNormal.z) > 0.5 ? 1 : 0;
	contactShade = vContactShade;
	gl_Position = projection * view * worldPos;
}
