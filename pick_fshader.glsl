#version 330

out vec4 fColor;

uniform float pickId;

void main()
{
	fColor = vec4(pickId / 255.0, 0.0, 0.0, 1.0);
}
