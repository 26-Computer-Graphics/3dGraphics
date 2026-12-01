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
	gl_Position = projection * view * vec4(W, 1.0);
}
