#version 330

out vec4 fColor;

uniform vec3 segColor;

void main()
{
	fColor = vec4(segColor, 1.0);
}
