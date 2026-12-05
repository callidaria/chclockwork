#include "lightmaps.h"


/**
 *	TODO
 */
void Lightmap::irradiance_capture()
{
	COMM_AWT("preprocessing lightmaps");

	// pipeline & batch
	lptr<ShaderPipeline> __Pipeline = g_Renderer.register_pipeline(
			"./shader/vulkan/bin/cubemap_hdr.vert","./shader/vulkan/bin/cubemap_hdr.frag",
			TARGET_RESOLUTION_FULLSCREEN,RENDER_STAGE_CUBEMAP_CAPTURE,SPF_FLIPPED);
	lptr<GeometryBatch> __Batch = g_Renderer.register_geometry_batch(__Pipeline,1);

	// capture subject
	GeometryTuple* __CubemapBox = __Batch->add_geometry(Mesh::CUBEMAP_CUBE,CUBEMAP_CUBE_VERTEX_LENGTH,
														CUBEMAP_CUBE_FLOAT_STRIDE*sizeof(f32));
	__Batch->load();

	// cubemap texture
	ThreadedQueue<TextureDataTuple> __TupleQueue;
	Texture __Cubemap;
	TextureSource __Source = { .type = TEXTURE_SOURCE_TYPE_HDR };
	__Source.source.path = "./res/hdr/russia.hdr";
	TextureDataTuple& p_Tuple = __TupleQueue.tqueue.front();
	p_Tuple.gpu_upload();
	__CubemapBox->ubo.attach_texture(0,p_Tuple.texture);
	p_Tuple.data[0].vanish();

	// cube capture
	g_Renderer.capture_irradiance_map(vec3(0));

	// cleanup
	// TODO

	COMM_CNF();
}
