#version 330

in vec3 localPos;
in vec3 fragPos;
in vec3 fragNormal;
in float inner;
in float holeWall;
flat in int endFace;
in float contactShade;
out vec4 fColor;

uniform vec3 segColor;
uniform vec3 rimColor;
uniform float specular;
uniform float shininess;
uniform float radiusToLength;
uniform vec2 holes[7];
uniform int cutHoles;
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
	if (cutHoles == 1 && localPos.y > 0.0 && holeWall < 0.5) {
		for (int i = 0; i < 7; ++i) {
			vec2 d = vec2(localPos.x, (localPos.z - holes[i].x) / radiusToLength);
			if (dot(d, d) < holes[i].y * holes[i].y) discard;
		}
	}
	vec3 baseColor = cutHoles == 1 && endFace != 0 ? rimColor : segColor;

	vec3 N = normalize(fragNormal);
	if (!gl_FrontFacing) N = -N;
	vec3 L = normalize(lightPos - fragPos);
	vec3 V = normalize(viewPos - fragPos);
	vec3 H = normalize(L + V);

	float Kd = max(dot(N, L), 0.0);
	float Ks = Kd > 0.0 && inner < 0.5 ? pow(max(dot(N, H), 0.0), max(shininess, 1.0)) : 0.0;
	float cavity = mix(1.0, 0.28, inner);

	float lit = (1.0 - shadowFactor(fragPos)) * spotFactor(L) * cavity;
	vec3 color = ambientStrength * cavity * baseColor + lit * (diffuseStrength * Kd * baseColor + specular * Ks * vec3(1.0, 0.98, 0.94));
	fColor = vec4(color * contactShade, 1.0);
}
