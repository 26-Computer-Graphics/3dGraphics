#version 330

in vec3 fragPos;
in vec2 pageUV;
in vec3 materialPosition;
out vec4 fColor;

uniform vec3 segColor;
uniform int pagePrint;
uniform sampler2D pageTexture;
uniform float pageSide;
uniform int uLeather;
uniform sampler2D uLeatherTexture;
uniform vec3 uMaterialSize;
uniform vec2 uPatternOffset;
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

void main()
{
	vec3 dx = dFdx(fragPos), dy = dFdy(fragPos);
	vec3 N = normalize(cross(dx, dy));
	vec3 L = normalize(lightPos - fragPos);
	vec3 V = normalize(viewPos - fragPos);
	if (dot(N, V) < 0.0) N = -N;

	vec3 base = segColor;
	float gloss = specular;
	float shine = shininess;
	if (uLeather == 1) {
		vec3 materialNormal = abs(cross(dFdx(materialPosition), dFdy(materialPosition)));
		vec2 uv, size;
		if (materialNormal.y >= max(materialNormal.x, materialNormal.z)) {
			uv = materialPosition.xz + 0.5;
			size = uMaterialSize.xz;
		} else if (materialNormal.x >= materialNormal.z) {
			uv = materialPosition.yz + 0.5;
			size = uMaterialSize.yz;
		} else {
			uv = materialPosition.xy + 0.5;
			size = uMaterialSize.xy;
		}
		vec2 grainUV = uv * size * 4.0 + uPatternOffset;
		vec4 grain = texture(uLeatherTexture, grainUV);
		float mottle = texture(uLeatherTexture, uv + uPatternOffset).a;
		vec2 du = dFdx(grainUV), dv = dFdy(grainUV);
		vec3 acrossY = cross(dy, N), acrossX = cross(N, dx);
		vec3 tangent = acrossY * du.x + acrossX * dv.x;
		vec3 bitangent = acrossY * du.y + acrossX * dv.y;
		float inverseScale = inversesqrt(max(max(dot(tangent, tangent), dot(bitangent, bitangent)), 1e-12));
		vec2 bump = (grain.rg * 2.0 - 1.0) * 1.6;
		N = normalize(N * sqrt(max(1.0 - dot(bump, bump), 0.01)) + inverseScale * (tangent * bump.x + bitangent * bump.y));
		base *= mix(0.80, 1.14, grain.b) * mix(0.90, 1.10, mottle);
		gloss = 0.12;
		shine = mix(12.0, 20.0, mottle);
	}
	if (pagePrint == 1) {
		vec4 artwork = texture(pageTexture, vec2(0.5 + 0.5 * pageSide * pageUV.x, pageUV.y));
		base *= mix(vec3(1.0), artwork.rgb, artwork.a);
	}
	vec3 H = normalize(L + V);
	float Kd = max(dot(N, L), 0.0);
	float Ks = Kd > 0.0 ? pow(max(dot(N, H), 0.0), max(shine, 1.0)) : 0.0;
	float lit = (1.0 - shadowFactor(fragPos)) * spotFactor(L);
	vec3 color = ambientStrength * base + lit * (diffuseStrength * Kd * base + gloss * Ks * vec3(1.0, 0.97, 0.93));
	fColor = vec4(color, 1.0);
}
