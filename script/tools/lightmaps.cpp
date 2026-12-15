#include "lightmaps.h"


/**
 *	TODO
 */
void Lightmap::irradiance_capture()
{
	// pipeline & batch
	ShaderPipeline* __Pipeline = g_Renderer.register_pipeline(
			"CubemapProj","./shader/vulkan/bin/cubemap_hdr.vert","./shader/vulkan/bin/cubemap_hdr.frag",
			TARGET_RESOLUTION_FULLSCREEN,RENDER_STAGE_CUBEMAP_CAPTURE,SPF_FLIPPED);
	GeometryBatch* __Batch = g_Renderer.register_geometry_batch("ForwardIrradiance",__Pipeline,1);

	// capture subject
	GeometryTuple* __CubemapBox = __Batch->add_geometry(Mesh::CUBEMAP_CUBE,CUBEMAP_CUBE_VERTEX_LENGTH,
														CUBEMAP_CUBE_FLOAT_STRIDE*sizeof(f32));
	__Batch->load();

	// cubemap texture
	ThreadedQueue<TextureDataTuple> __TupleQueue;
	Texture __Cubemap;
	TextureSource __Source = { .type = TEXTURE_SOURCE_TYPE_HDR };
	__Source.source.path = "./res/ibl/russia.hdr";
	Texture::load(&__Cubemap,__Source,TEXTURE_FORMAT_RGBu11,TEXTURE_FEATURE_SUPPRESS_MIPMAP_BIT,&__TupleQueue
				  DEBUG_PARAMETER("Irradiance Map for Capture"));
	TextureDataTuple& p_Tuple = __TupleQueue.tqueue.front();
	p_Tuple.gpu_upload();
	//__CubemapBox->ubo.attach_texture(0,p_Tuple.texture);
	__CubemapBox->ubo.dsets[1].link_result(0,p_Tuple.texture);

	// cube capture
	g_Renderer.capture_irradiance_map(vec3(0));
	// TODO also specify output destination for capture reuse

	// cleanup
	g_Renderer.unload(__Batch);
	g_Renderer.unload(__Pipeline);
	__Cubemap.vanish();
}
