#version 330

layout (location = 0) in vec4 vPosition;

uniform mat4 model;
uniform mat4 view;
uniform mat4 projection;
uniform vec4 clipPlane;

void main()
{
	vec4 worldPos = model * vec4(vPosition.xyz, 1.0);
	gl_ClipDistance[0] = dot(clipPlane, worldPos);
	gl_Position = projection * view * worldPos;
}
