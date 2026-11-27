#version 330

in vec2 texCoord;
in vec3 normal;
out vec4 fColor;

uniform sampler2D carpetTex;

void main()
{
	vec3 N = normalize(normal);
	if (!gl_FrontFacing) N = -N;
	float shade = 0.65 + 0.35 * max(dot(N, normalize(vec3(-0.4, 0.8, 0.6))), 0.0);
	fColor = vec4(texture(carpetTex, texCoord).rgb * shade, 1.0);
}
