#version 330

in vec2 texCoord;
in vec3 fragPos;
in vec3 fragNormal;
flat in float handle;
out vec4 fColor;

uniform vec3 segColor;
uniform vec3 handleColor;
uniform sampler2D mapTexture;
uniform float specular;
uniform float shininess;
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

float lineCoverage(float distance, float halfWidth, float pixelWidth)
{
	float width = max(pixelWidth, 0.00001);
	return clamp((distance + halfWidth) / width + 0.5, 0.0, 1.0)
		 - clamp((distance - halfWidth) / width + 0.5, 0.0, 1.0);
}

void main()
{
	vec3 base = handleColor;
	if (handle < 0.5) {
		vec2 grid = texCoord * vec2(12.0, 6.0);
		vec2 distance = abs(fract(grid + 0.5) - 0.5);
		vec2 pixelWidth = fwidth(grid);
		float meridian = lineCoverage(distance.x, 0.006, pixelWidth.x);
		float parallel = lineCoverage(distance.y, 0.006, pixelWidth.y);
		float equator = lineCoverage(abs(grid.y - 3.0), 0.012, pixelWidth.y);
		float ink = max(0.60 * max(meridian, parallel), 0.75 * equator);
		base = mix(texture(mapTexture, texCoord).rgb, vec3(0.30, 0.20, 0.15), ink) * segColor;
	}

	vec3 N = normalize(fragNormal);
	vec3 L = normalize(lightPos - fragPos);
	vec3 V = normalize(viewPos - fragPos);
	if (dot(N, V) < 0.0) N = -N;
	vec3 H = normalize(L + V);

	float Kd = max(dot(N, L), 0.0);
	float Ks = Kd > 0.0 ? pow(max(dot(N, H), 0.0), max(shininess, 1.0)) : 0.0;
	float gloss = handle < 0.5 ? specular : specular * 2.0;

	float lit = (1.0 - shadowFactor(fragPos)) * spotFactor(L);
	vec3 color = ambientStrength * base + lit * (diffuseStrength * Kd * base + gloss * Ks * vec3(1.0));
	fColor = vec4(color, 1.0);
}
