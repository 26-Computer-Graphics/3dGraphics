#version 330

in vec3 fragPos;
in vec3 fragNormal;
in vec3 localPos;
out vec4 fColor;

uniform vec3 uColor;
uniform float uOpacity;
uniform bool uRelief;
uniform float uSpecularStrength;
uniform float uShininess;
uniform bool uMetallic;
uniform int uWoodPart;
uniform vec2 uPegboxProfile;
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

float woodOcclusion()
{
	if (uWoodPart == 1) {
		float base = 1.0 - smoothstep(-0.5, -0.40, localPos.y);
		float top = smoothstep(0.42, 0.5, localPos.y);
		return 1.0 - 0.10 * base - 0.07 * top;
	}
	if (uWoodPart == 2) {
		float joint = 1.0 - smoothstep(0.0, 0.14, 0.5 - abs(localPos.y));
		return 1.0 - 0.08 * joint;
	}
	if (uWoodPart == 3 || uWoodPart == 4) {
		float inside = (uWoodPart == 3 ? -1.0 : 1.0) * localPos.x;
		float innerFace = smoothstep(0.40, 0.49, inside);
		float base = 1.0 - smoothstep(-0.5, -0.20, localPos.y);
		float root = smoothstep(0.37, 0.5, localPos.z);
		return 1.0 - 0.16 * innerFace * base - 0.08 * root;
	}
	if (uWoodPart == 5) {
		float halfWidth = uPegboxProfile.x + localPos.z * uPegboxProfile.y;
		float edge = 1.0 - smoothstep(0.0, 0.018, halfWidth - abs(localPos.x));
		float innerFace = smoothstep(0.004, 0.010, localPos.y);
		float root = 1.0 - smoothstep(0.0, 0.045, -localPos.z);
		return 1.0 - 0.18 * edge * innerFace - 0.08 * root;
	}
	return 1.0;
}

void main()
{
	if (uOpacity < 1.0 && !gl_FrontFacing) discard;
	vec3 faceN = normalize(cross(dFdx(fragPos), dFdy(fragPos)));
	vec3 N = length(fragNormal) > 0.001 ? normalize(fragNormal) : faceN;
	if (uRelief || uWoodPart != 0) N = faceN;
	vec3 L = normalize(lightPos - fragPos);
	vec3 V = normalize(viewPos - fragPos);
	if (dot(N, V) < 0.0) N = -N;
	vec3 H = normalize(L + V);

	vec3 base = uColor;
	if (uWoodPart != 0) base *= woodOcclusion();
	float Kd = max(dot(N, L), 0.0);
	float Ks = Kd > 0.0 ? pow(max(dot(N, H), 0.0), max(uShininess, 1.0)) : 0.0;
	vec3 specColor = uMetallic ? uColor / max(max(uColor.r, max(uColor.g, uColor.b)), 0.0001) : vec3(1.0, 0.98, 0.94);
	float diffuse = uMetallic ? diffuseStrength * 0.7 : diffuseStrength;

	float lit = (1.0 - shadowFactor(fragPos)) * spotFactor(L);
	vec3 color = ambientStrength * base + lit * (diffuse * Kd * base + uSpecularStrength * Ks * specColor);
	fColor = vec4(color, uOpacity);
}
