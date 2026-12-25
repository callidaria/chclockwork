#version 450 core


layout(location = 0) in vec3 Position;

layout(location = 0) out vec4 result_colour;

// surface condition for mip target
layout(set = 1,binding = 99) uniform SurfaceConditions
{
	float roughness;
} sc;

// captured scene
layout(set = 2,binding = 0) uniform samplerCube scap;

// constants
const float PI = 3.141592653;
const float VDCCLAMP = pow(2.,-32.);  // FIXME is this runtime? hopefully not, let's trust other people this time?
// TODO reuse this trick (e.g. forward depth merging)
const int SCOUNT = 2048;


void main()
{
	vec3 normal = normalize(Position);
	bool flipped = abs(normal.z)<.9999;
	vec3 up = vec3(int(!flipped),0,int(flipped));

	vec3 ntangent = normalize(cross(up,normal));
	vec3 nbitangent = cross(normal,ntangent);

	// precalculations
	float asq = pow(sc.roughness,4.);
	float lodmod = .5*float(sc.roughness!=.0);

	// iterate samplers
	vec3 colours = vec3(.0);
	float cmb_wangle = .0;
	for (int i=0;i<SCOUNT;i++)
	{
		// hammersley set from some smart book person, bitwise van der corput
		uint vdcorput = uint(i);
		vdcorput = (vdcorput<<16u)|(vdcorput>>16u);
		vdcorput = ((vdcorput&0x55555555u)<<1u)|((vdcorput&0xAAAAAAAAu)>>1u);
		vdcorput = ((vdcorput&0x33333333u)<<2u)|((vdcorput&0xCCCCCCCCu)>>2u);
		vdcorput = ((vdcorput&0x0F0F0F0Fu)<<4u)|((vdcorput&0xF0F0F0F0u)>>4u);
		vdcorput = ((vdcorput&0x00FF00FFu)<<8u)|((vdcorput&0xFF00FF00u)>>8u);
		vec2 hammersley = vec2(float(i)/float(SCOUNT),float(vdcorput)*VDCCLAMP);

		// lobe geometry cast
		float phi = 2.*PI*hammersley.x;
		vec2 theta = vec2(0,sqrt((1.-hammersley.y)/(1.+(asq-1.)*hammersley.y)));
		theta.x = sqrt(1.-pow(theta.y,2.));
		vec3 halfway = vec3(cos(phi)*theta.x,sin(phi)*theta.x,theta.y);
		vec3 lobecast = normalize(ntangent*halfway.x+nbitangent*halfway.y+normal*halfway.z);
		vec3 light_dir = normalize(2.*dot(normal,lobecast)*lobecast-normal);
		float dlgt_in = max(dot(normal,light_dir),.0);

		// complete sample & add weight
		colours += texture(scap,light_dir).rgb*dlgt_in;
		cmb_wangle += dlgt_in;
	}

	result_colour = vec4(colours/cmb_wangle,1.);
}
// FIXME found some more optimizations for this when writing the raytracer in the past. check it out!
