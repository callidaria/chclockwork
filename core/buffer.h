#ifndef CORE_BUFFER_HEADER
#define CORE_BUFFER_HEADER

#include "memory.h"


// ----------------------------------------------------------------------------------------------------
// Rendertarget

// settings for framebuffer creation
enum FramebufferFeatures : u8
{
	FRAMEBUFFER_FEATURE_STANDARD,
	FRAMEBUFFER_FEATURE_SKIP_RPGEN = 1,
	FRAMEBUFFER_FEATURE_CUBED_BUFFER = 1<<1,
	FRAMEBUFFER_FEATURE_BUFFER_READBACK = 1<<2,
};

// format tuple, important information for render pass creation
// usage: drop this as a new render stage in renderer, predefine formats & depth. then pass it in fb setup. done.
struct RenderPass
{
	VkRenderPass render_pass;
	const vector<GPUBufferFormat> formats;
	const bool depth;
};

// the actual rendertarget, colour buffer result from shader pipeline rasterization stage
class Framebuffer
{
public:
	Framebuffer() {  }
	void setup(TargetResolution res,RenderPass* rp DEBUG_PARAMETER_DEFAULT_DEF(string,gdname,"Some Framebuffer"),
			   FramebufferFeatures feat=FRAMEBUFFER_FEATURE_STANDARD,s16 result_buffer=-1);
	static void setup_result(RenderPass* rp,vector<Framebuffer>& fbs);
	void vanish();

	// usage
	void record(u32 i=0);
	static void stop(u32 i=0);
	void bind_colour_component(u8 channel,u8 i);
	void bind_depth_component(u8 channel);
	// TODO implement samplerCube image view handler generation from vkimage and allow only in case
	//		cubed buffer feature was enabled at setup call

private:
	void _create_render_pass(RenderPass* rp);
	void _define_colour_component(u8 i,VkFormat format,s16 rb);
	void _define_depth_component(u8 depth_channel);

public:
	vector<VkImage> attachment_images;
	vector<__fbuffer_component> components;

private:
#ifdef VKBUILD
	// component attributes
	vector<VkDeviceMemory> m_AttachmentMemory;
	vector<VkClearValue> m_ClearValues;
	vector<VkFramebuffer> m_Framebuffers;
	FrameDimensions* pm_FrameDimension;
	VkRenderPassBeginInfo m_RPBeginInfo = {  };
	FramebufferFeatures m_Features;
	u8 m_ComponentCount = 0;
	u32 m_LayerCount = 1;
	bool m_ResultBuffer = false;
#else
	u32 m_Buffer;
#endif

	DEBUG_NAME_DEF();
};


// this will utilize multiple framebuffers to project a scene to a surrounding cube
class Cubebuffer
{
public:
	// creation
	Cubebuffer() {  }
	void setup(TargetResolution res,RenderPass* rp DEBUG_PARAMETER_DEFAULT_DEF(string,gdname,"Some Cubebuffer"),
			   FramebufferFeatures feat=FRAMEBUFFER_FEATURE_STANDARD);
	void vanish();

	// function
	void record(u8 i);
	void stop(u8 i);
	void memory_readback();
	void write_capture(const char* path);

private:
	u32 m_Width,m_Height;
	size_t m_MemSize;
	Framebuffer m_Buffer;
	VkBuffer m_StagingBuffer;
	VkDeviceMemory m_StagingMemory;
	const u8 CAPTURE_CHANNELS = 4;
};


#endif
