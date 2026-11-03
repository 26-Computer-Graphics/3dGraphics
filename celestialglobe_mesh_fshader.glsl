#version 330

struct Material {
	vec3 color;
	float specular;
	float shininess;
};

in vec2 texCoord;
out vec4 fColor;

uniform Material material;
uniform int useTexture;
uniform sampler2D tex;

void main()
{
	vec3 color = material.color;
	if (useTexture == 1)
		color *= texture(tex, texCoord).rgb;
	fColor = vec4(color, 1.0);
}
