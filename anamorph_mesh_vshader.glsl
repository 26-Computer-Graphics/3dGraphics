#version 330

layout (location = 0) in vec4 vPosition;
layout (location = 1) in vec3 vNormal;
layout (location = 2) in vec2 vTexCoord;

uniform mat4 model;
uniform mat4 view;
uniform mat4 projection;
uniform mat4 tilt;

uniform vec3 secretEye;
uniform float planeY;
uniform float farDist;
uniform float depthSpread;
uniform float anamorphAmount;

out vec2 texCoord;
out vec3 fragPos;
out vec3 fragNormal;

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
	vec3 P = (tilt * model * vPosition).xyz;
	P.y = max(P.y, planeY);
	vec3 toP = P - secretEye;
	float t = (planeY - secretEye.y) / toP.y;
	float lift = depthSpread * max(farDist - length(toP), 0.0);
	vec3 Q = secretEye + toP * t - normalize(toP) * lift;
	vec3 W = mix(P, Q, anamorphAmount);

	texCoord = vTexCoord;
	fragPos = W;
	fragNormal = mat3(tilt) * mat3(transpose(inverse(model))) * vNormal;
	vec3 F = pictureFlatten(W);
	gl_ClipDistance[0] = dot(clipPlane, vec4(W, 1.0));
	gl_Position = projection * view * vec4(F, 1.0) * pictureScale(W, F);
}
