#version 450 core


layout(location = 0) in vec3 Position;

layout(location = 0) out vec4 result_colour;

// buffers
layout(set = 2,binding = 0) uniform samplerCube scap;

// constants
const float PI = 3.141592653;
const float DT = .0125;


void main()
{
	vec3 normal = normalize(Position);
	vec3 ortho = normalize(cross(vec3(0,0,1),normal));
	vec3 up = normalize(cross(normal,ortho));

	// stepping through the double-integral
	int samples = 0;
	vec3 result = vec3(.0);
	for (float i=.0;i<2.*PI;i+=DT)
	{
		for (float j=.0;j<.5*PI;j+=DT)
		{
			vec3 smp = ortho*cos(i)*sin(j)+up*sin(i)*sin(j)+normal*cos(j);
			result += texture(scap,smp).rgb*cos(j)*sin(j);
			samples++;
		}
	}
	result_colour = vec4(result*PI*(1./float(samples)),1.);
	result_colour = texture(scap,Position);
	//result_colour = vec4(Position,1);
}
