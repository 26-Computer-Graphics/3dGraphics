#version 330

in vec3 localPos;
out vec4 fColor;

uniform vec3 segColor;
uniform bool uRelief;

void main()
{
	float shade = 1.0;
	if (uRelief) {
		vec3 normal = normalize(cross(dFdx(localPos), dFdy(localPos)));
		shade = 0.72 + 0.28 * abs(dot(normal, normalize(vec3(1.0, 0.7, 1.0))));
	}
	fColor = vec4(segColor * shade, 1.0);
}
