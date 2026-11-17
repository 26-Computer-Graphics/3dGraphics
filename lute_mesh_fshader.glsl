#version 330

in vec3 fragPos;
in vec3 fragNormal;
out vec4 fColor;

uniform vec3 segColor;
uniform bool uRelief;
uniform vec3 lightPos;
uniform vec3 viewPos;
uniform float specular;
uniform float shininess;
uniform int isMetal;
uniform samplerCube shadowMap;
uniform float farPlane;

const float shadowBias = 0.03;

float shadowFactor(vec3 pos)
{
	vec3 lightToFrag = pos - lightPos;
	float closest = texture(shadowMap, lightToFrag).r * farPlane;
	float current = length(lightToFrag);
	return current - shadowBias > closest ? 1.0 : 0.0;
}

const float ambientStrength = 0.30;
const float diffuseStrength = 0.75;

void main()
{
	vec3 N = normalize(fragNormal);
	if (uRelief) {
		vec3 faceN = normalize(cross(dFdx(fragPos), dFdy(fragPos)));
		if (dot(faceN, N) < 0.0) faceN = -faceN;
		N = normalize(mix(N, faceN, 0.5));
	}
	vec3 L = normalize(lightPos - fragPos);
	vec3 V = normalize(viewPos - fragPos);
	if (dot(N, V) < 0.0) N = -N;
	vec3 H = normalize(L + V);

	float Kd = max(dot(N, L), 0.0);
	float Ks = Kd > 0.0 ? pow(max(dot(N, H), 0.0), max(shininess, 1.0)) : 0.0;
	vec3 specColor = isMetal == 1 ? segColor : vec3(1.0);

	float lit = 1.0 - shadowFactor(fragPos);
	vec3 color = ambientStrength * segColor + lit * (diffuseStrength * Kd * segColor + specular * Ks * specColor);
	fColor = vec4(color, 1.0);
}
