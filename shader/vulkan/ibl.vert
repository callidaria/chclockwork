#version 450 core


layout(location = 0) in vec3 position;

layout(location = 0) out vec3 Position;

layout(set = 0,binding = 0) uniform ObjectTransformation
{
	mat4 view;
	mat4 proj;
} ot;


void main()
{
	Position = vec3(position.x,-position.z,position.y);
	mat4 ntrans_view = mat4(mat4(ot.view));
	vec4 out_position = ot.proj*ntrans_view*vec4(position,1.);
	gl_Position = out_position.xyww;
}
// TODO can be just skybox.vert, as that is identical to this file
