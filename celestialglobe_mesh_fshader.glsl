#version 330

struct Material {
	vec3 color;
	float specular;
	float shininess;
};

in vec2 texCoord;
in vec3 fragPos;
in vec3 fragNormal;
out vec4 fColor;

uniform Material material;
uniform int useTexture;
uniform sampler2D tex;
uniform vec3 lightPos;
uniform vec3 viewPos;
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
	vec3 color = material.color;
	if (useTexture == 1)
		color *= texture(tex, texCoord).rgb;

	vec3 N = normalize(fragNormal);
	vec3 L = normalize(lightPos - fragPos);
	vec3 V = normalize(viewPos - fragPos);
	if (dot(N, V) < 0.0) N = -N;
	vec3 H = normalize(L + V);

	float Kd = max(dot(N, L), 0.0);
	float Ks = Kd > 0.0 ? pow(max(dot(N, H), 0.0), max(material.shininess, 1.0)) : 0.0;

	float lit = 1.0 - shadowFactor(fragPos);
	vec3 result = ambientStrength * color + lit * (diffuseStrength * Kd * color + material.specular * Ks * material.color);
	fColor = vec4(result, 1.0);
}
