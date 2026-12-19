#version 450 core


layout(location = 0) in vec3 Position;

layout(location = 0) out vec4 pixelColour;


void main()
{
	pixelColour = vec4(Position,1);
}
