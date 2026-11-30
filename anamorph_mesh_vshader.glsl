#version 330

layout (location = 0) in vec4 vPosition;
layout (location = 1) in vec3 vNormal;

uniform mat4 model;
uniform mat4 view;
uniform mat4 projection;

uniform vec3 secretEye;
uniform float planeY;
uniform float farDist;
uniform float depthSpread;

out vec3 fragPos;
out vec3 fragNormal;

void main()
{
	vec3 P = (model * vPosition).xyz;
	vec3 toP = P - secretEye;
	float t = (planeY - secretEye.y) / toP.y;
	float lift = depthSpread * max(farDist - length(toP), 0.0);
	vec3 Q = secretEye + toP * t - normalize(toP) * lift;

	fragPos = Q;
	fragNormal = mat3(transpose(inverse(model))) * vNormal;
	gl_Position = projection * view * vec4(Q, 1.0);
}
