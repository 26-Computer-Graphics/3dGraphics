#version 330

in vec2 texCoord;
in vec3 fragPos;
in vec3 fragNormal;
out vec4 fColor;

uniform sampler2D carpetTex;
uniform vec3 lightPos;
uniform vec3 viewPos;
uniform samplerCube shadowMap;
uniform float farPlane;

const float ambientStrength = 0.30;
const float diffuseStrength = 0.75;
const float specularStrength = 0.05;
const float shininess = 8.0;
const float shadowBias = 0.03;

float shadowFactor(vec3 pos)
{
	vec3 lightToFrag = pos - lightPos;
	float closest = texture(shadowMap, lightToFrag).r * farPlane;
	float current = length(lightToFrag);
	return current - shadowBias > closest ? 1.0 : 0.0;
}

void main()
{
	vec3 baseColor = texture(carpetTex, texCoord).rgb;

	vec3 N = normalize(fragNormal);
	vec3 L = normalize(lightPos - fragPos);
	vec3 V = normalize(viewPos - fragPos);
	if (dot(N, V) < 0.0) N = -N;
	vec3 H = normalize(L + V);

	float Kd = max(dot(N, L), 0.0);
	float Ks = Kd > 0.0 ? pow(max(dot(N, H), 0.0), shininess) : 0.0;

	float lit = 1.0 - shadowFactor(fragPos);
	vec3 color = ambientStrength * baseColor + lit * (diffuseStrength * Kd * baseColor + specularStrength * Ks * vec3(1.0));
	fColor = vec4(color, 1.0);
}
