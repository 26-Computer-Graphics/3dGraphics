#version 330

in vec3 fragPos;
in vec3 localPos;
in vec3 fragNormal;
in vec2 texCoord;
flat in int material;
out vec4 fColor;

uniform vec3 viewPos;
uniform vec3 lampPos[6];
uniform vec3 lampColor;
uniform float floorY;
uniform float ambientStrength;

float hash(vec2 p)
{
	return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453);
}

float noise(vec2 p)
{
	vec2 i = floor(p);
	vec2 f = fract(p);
	vec2 u = f * f * (3.0 - 2.0 * f);
	return mix(mix(hash(i), hash(i + vec2(1.0, 0.0)), u.x), mix(hash(i + vec2(0.0, 1.0)), hash(i + vec2(1.0, 1.0)), u.x), u.y);
}

float capsule(vec2 p, vec2 a, vec2 b, float r)
{
	vec2 pa = p - a;
	vec2 ba = b - a;
	float h = clamp(dot(pa, ba) / dot(ba, ba), 0.0, 1.0);
	return length(pa - ba * h) - r;
}

vec3 exitSign(vec2 uv)
{
	vec2 p = vec2(uv.x * 2.15, uv.y);
	float aa = max(fwidth(p.x), 0.001);
	float d = 1e3;
	d = min(d, length(p - vec2(0.62, 0.78)) - 0.075);
	d = min(d, capsule(p, vec2(0.58, 0.66), vec2(0.50, 0.42), 0.055));
	d = min(d, capsule(p, vec2(0.57, 0.62), vec2(0.72, 0.55), 0.04));
	d = min(d, capsule(p, vec2(0.72, 0.55), vec2(0.82, 0.62), 0.04));
	d = min(d, capsule(p, vec2(0.57, 0.62), vec2(0.44, 0.52), 0.04));
	d = min(d, capsule(p, vec2(0.44, 0.52), vec2(0.36, 0.58), 0.04));
	d = min(d, capsule(p, vec2(0.50, 0.42), vec2(0.66, 0.30), 0.045));
	d = min(d, capsule(p, vec2(0.66, 0.30), vec2(0.68, 0.12), 0.045));
	d = min(d, capsule(p, vec2(0.50, 0.42), vec2(0.40, 0.26), 0.045));
	d = min(d, capsule(p, vec2(0.40, 0.26), vec2(0.24, 0.22), 0.045));
	vec2 door = abs(p - vec2(1.12, 0.5)) - vec2(0.17, 0.34);
	float doorOutline = abs(max(door.x, door.y)) - 0.035;
	d = min(d, doorOutline);
	d = min(d, capsule(p, vec2(1.45, 0.5), vec2(1.85, 0.5), 0.05));
	d = min(d, capsule(p, vec2(1.85, 0.5), vec2(1.72, 0.63), 0.045));
	d = min(d, capsule(p, vec2(1.85, 0.5), vec2(1.72, 0.37), 0.045));
	float figure = 1.0 - smoothstep(-aa, aa, d);
	vec3 green = vec3(0.0, 0.62, 0.30);
	return mix(green, vec3(1.0), figure) * 1.25;
}

float band(float x, float lo, float hi)
{
	float aa = max(fwidth(x), 0.0005);
	return smoothstep(lo - aa, lo + aa, x) * (1.0 - smoothstep(hi - aa, hi + aa, x));
}

vec3 wallColor(float h, vec2 along)
{
	vec3 damask = vec3(0.30, 0.035, 0.04);
	float n = noise(along * vec2(3.0, 3.0)) * 0.5 + noise(along * 11.0) * 0.25;
	vec2 cell = fract(along * vec2(0.9, 0.7)) - 0.5;
	float motif = smoothstep(0.30, 0.26, length(cell * vec2(1.0, 0.7)) + 0.06 * sin(atan(cell.y, cell.x) * 6.0));
	vec3 color = damask * (0.9 + 0.15 * n) * (1.0 + 0.12 * motif);
	vec3 dado = vec3(0.14, 0.03, 0.025) * (0.9 + 0.15 * n);
	color = mix(color, dado, 1.0 - smoothstep(2.55, 2.6, h));
	color = mix(color, vec3(0.36, 0.25, 0.10), band(h, 2.6, 2.75));
	color = mix(color, vec3(0.11, 0.06, 0.035), 1.0 - smoothstep(0.42, 0.45, h));
	return color;
}

vec3 floorColor(vec2 p)
{
	float plank = floor(p.x / 0.55);
	float offset = hash(vec2(plank, 3.0)) * 4.0;
	float board = floor((p.y + offset) / 3.2);
	float tone = hash(vec2(plank, board));
	float grain = noise(vec2(p.x * 30.0, p.y * 1.5 + plank * 7.0));
	vec3 color = mix(vec3(0.06, 0.035, 0.02), vec3(0.11, 0.06, 0.035), tone) * (0.8 + 0.35 * grain);
	float seamX = 1.0 - smoothstep(0.0, 0.015, min(fract(p.x / 0.55), 1.0 - fract(p.x / 0.55)) * 0.55);
	float seamY = 1.0 - smoothstep(0.0, 0.015, min(fract((p.y + offset) / 3.2), 1.0 - fract((p.y + offset) / 3.2)) * 3.2);
	return color * (1.0 - 0.6 * max(seamX, seamY));
}

void main()
{
	vec3 N = normalize(fragNormal);
	vec3 V = normalize(viewPos - fragPos);
	float h = fragPos.y - floorY;

	vec3 base;
	float specular = 0.05;
	float shininess = 16.0;
	if (material == 0) {
		vec2 along = vec2(abs(N.x) > 0.5 ? fragPos.z : fragPos.x, h);
		base = wallColor(h, along);
	} else if (material == 1) {
		base = floorColor(fragPos.xz);
		specular = 0.25;
		shininess = 48.0;
	} else if (material == 2) {
		base = vec3(0.32, 0.29, 0.25) * (0.9 + 0.1 * noise(fragPos.xz * 2.0));
	} else if (material == 3) {
		float patina = noise(localPos.xy * 4.0 + localPos.zz * 4.0);
		base = vec3(0.42, 0.29, 0.10) * (0.8 + 0.3 * patina);
		specular = 0.7;
		shininess = 40.0;
	} else if (material == 4) {
		fColor = vec4(lampColor * 1.15 + vec3(0.1), 1.0);
		return;
	} else if (material == 8) {
		fColor = vec4(exitSign(texCoord), 1.0);
		return;
	} else if (material == 9) {
		fColor = vec4(1.0);
		return;
	} else if (material == 10) {
		base = vec3(0.78, 0.78, 0.76);
		specular = 0.4;
		shininess = 48.0;
	} else if (material == 7) {
		vec2 p = texCoord;
		float n = noise(p * 6.0 + fragPos.zz) * 0.6 + noise(p * 23.0) * 0.4;
		vec2 c = p - vec2(0.5, 0.45);
		float figure = smoothstep(0.22, 0.12, length(c * vec2(1.6, 1.0)));
		base = mix(vec3(0.05, 0.045, 0.03), vec3(0.20, 0.13, 0.07), n * 0.6 + figure * 0.5);
		specular = 0.15;
		shininess = 32.0;
	} else if (material == 5) {
		fColor = vec4(vec3(0.2, 0.19, 0.18) * (0.9 + 0.1 * noise(fragPos.xy * 2.0)), 1.0);
		return;
	} else {
		base = vec3(0.16, 0.07, 0.04) * (0.85 + 0.2 * noise(texCoord * 6.0));
		specular = 0.2;
		shininess = 24.0;
	}

	vec3 color = base * ambientStrength * lampColor;
	{
		for (int i = 0; i < 6; ++i) {
			vec3 toLamp = lampPos[i] - fragPos;
			float d = length(toLamp);
			vec3 L = toLamp / d;
			float atten = 1.0 / (1.0 + 0.03 * d + 0.02 * d * d);
			float Kd = max(dot(N, L), 0.0);
			vec3 H = normalize(L + V);
			float Ks = Kd > 0.0 ? pow(max(dot(N, H), 0.0), shininess) : 0.0;
			color += lampColor * atten * (base * Kd * 0.9 + specular * Ks * 0.5);
		}
	}
	fColor = vec4(color, 1.0);
}
