#include "lightmaps.h"


/**
 *	TODO
 */
void Lightmap::irradiance_capture()
{
	COMM_AWT("preprocessing lightmaps");

	// capture utility
	g_Frame.update();
	g_Frame.clear();
	CameraCube __Camera = CameraCube(vec3(0));
	Cubebuffer __Buffer;
	RenderPass __RenderPass = {
		.formats = vector<GPUBufferFormat>{ GPU_BUFFER_FORMAT_RGB },
		.depth = false
	};
	__Buffer.setup(TARGET_RESOLUTION_SHADOWPROJ,&__RenderPass);

	// cube capture
	for (u8 i=0;i<6;i++)
	{
		__Buffer.record(i);
		__Buffer.stop(i);
	}

	// execute operations
	g_Frame.update();
	g_GPU.expect_idle();
	g_Frame.clear();

	// cleanup
	__Buffer.vanish();
	g_GPU.free(__RenderPass.render_pass);

	COMM_CNF();
}
