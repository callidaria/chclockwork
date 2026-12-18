#version 450 core


layout(location = 0) in vec2 position;
layout(location = 1) in vec2 edge_coordinates;

layout(location = 0) out vec3 Position;
layout(location = 1) out vec2 EdgeCoordinates;


void main()
{
	Position = vec3(position,.0);  // TODO oh no...
	EdgeCoordinates = edge_coordinates;
	gl_Position = vec4(position,1.,1.);
}
