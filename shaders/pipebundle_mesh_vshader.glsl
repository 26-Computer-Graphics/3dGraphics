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

uniform float flatten;
uniform vec3 pictureEye;
uniform vec4 picturePlane;
uniform float pictureDepth;
uniform vec4 clipPlane;

vec3 pictureFlatten(vec3 P)
{
	vec3 dir = P - pictureEye;
	float denom = dot(picturePlane.xyz, dir);
	if (flatten <= 0.0 || abs(denom) < 1e-5) return P;
	float t = -(dot(picturePlane.xyz, pictureEye) + picturePlane.w) / denom;
	float len = length(dir);
	float planeLen = len * t;
	vec3 Q = pictureEye + dir / len * (planeLen + pictureDepth * (len - planeLen));
	return mix(P, Q, flatten);
}

float pictureScale(vec3 P, vec3 F)
{
	if (flatten <= 0.0) return 1.0;
	float dp = max(dot(pictureEye - P, picturePlane.xyz), 0.001);
	float df = max(dot(pictureEye - F, picturePlane.xyz), 0.001);
	return dp / df;
}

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
	vec3 F = pictureFlatten(worldPos.xyz);
	gl_ClipDistance[0] = dot(clipPlane, vec4(worldPos.xyz, 1.0));
	gl_Position = projection * view * vec4(F, 1.0) * pictureScale(worldPos.xyz, F);
}
