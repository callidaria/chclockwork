#version 450 core


layout(location = 0) in vec2 position;
layout(location = 1) in vec2 edge_coordinates;

layout(location = 0) out vec3 Position;


void main()
{
	Position = vec3(position,.0);
	gl_Position = vec4(position,1.,1.);
}
