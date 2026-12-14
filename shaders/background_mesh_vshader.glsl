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
	vec4 worldPos = model * vec4(vPosition, 1.0);
	fragPos = worldPos.xyz;
	fragNormal = mat3(transpose(inverse(model))) * vNormal;
	texCoord = vTexCoord;
	material = int(vMaterial + 0.5);
	occlusion = vOcclusion;
	vec3 F = pictureFlatten(worldPos.xyz);
	gl_ClipDistance[0] = dot(clipPlane, vec4(worldPos.xyz, 1.0));
	gl_Position = projection * view * vec4(F, 1.0) * pictureScale(worldPos.xyz, F);
}
