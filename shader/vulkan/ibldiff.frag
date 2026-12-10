#version 450 core


layout(location = 0) in vec2 EdgeCoordinates;

layout(location = 0) out vec4 pixelColour;


void main()
{
	pixelColour = vec4(EdgeCoordinates,0,1);
}
