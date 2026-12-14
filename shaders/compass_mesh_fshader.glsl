#version 330

in vec3 fragPos;
in vec3 fragNormal;
in float shade;
out vec4 fColor;

uniform vec3 segColor;
uniform vec3 lightPos;
uniform vec3 viewPos;
uniform vec3 lightDir;
uniform float spotInner;
uniform float spotOuter;
uniform samplerCube shadowMap;
uniform float farPlane;
uniform float ambientStrength;
uniform float diffuseStrength;

const float shadowBias = 0.03;

const vec3 pcfOffsets[20] = vec3[](
	vec3( 1,  1,  1), vec3( 1, -1,  1), vec3(-1, -1,  1), vec3(-1,  1,  1),
	vec3( 1,  1, -1), vec3( 1, -1, -1), vec3(-1, -1, -1), vec3(-1,  1, -1),
	vec3( 1,  1,  0), vec3( 1, -1,  0), vec3(-1, -1,  0), vec3(-1,  1,  0),
	vec3( 1,  0,  1), vec3(-1,  0,  1), vec3( 1,  0, -1), vec3(-1,  0, -1),
	vec3( 0,  1,  1), vec3( 0, -1,  1), vec3( 0, -1, -1), vec3( 0,  1, -1)
);

float shadowFactor(vec3 pos)
{
	vec3 lightToFrag = pos - lightPos;
	float current = length(lightToFrag);
	float diskRadius = (1.0 + length(viewPos - pos) / farPlane) / 40.0;
	float shadow = 0.0;
	for (int i = 0; i < 20; ++i) {
		float closest = texture(shadowMap, lightToFrag + pcfOffsets[i] * diskRadius).r * farPlane;
		if (current - shadowBias > closest) shadow += 1.0;
	}
	return shadow / 20.0;
}

float spotFactor(vec3 L)
{
	return clamp((dot(-L, normalize(lightDir)) - spotOuter) / (spotInner - spotOuter), 0.0, 1.0);
}

void main()
{
	vec3 N = normalize(fragNormal);
	vec3 L = normalize(lightPos - fragPos);
	vec3 V = normalize(viewPos - fragPos);
	if (dot(N, V) < 0.0) N = -N;
	vec3 H = normalize(L + V);

	vec3 base = segColor * shade;
	float Kd = max(dot(N, L), 0.0);
	float nDotH = max(dot(N, H), 0.0);
	float shine = Kd > 0.0 ? 0.95 * pow(nDotH, 80.0) + 0.32 * pow(nDotH, 12.0) : 0.0;
	vec3 metal = mix(segColor, vec3(1.0), 0.55) * shade;

	float lit = (1.0 - shadowFactor(fragPos)) * spotFactor(L);
	vec3 color = ambientStrength * base + lit * (diffuseStrength * Kd * base + shine * metal);
	fColor = vec4(color, 1.0);
}
