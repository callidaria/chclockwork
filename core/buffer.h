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
	FRAMEBUFFER_FEATURE_GENERATE_MIPMAP = 1<<3,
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
	void record(u32 i=0,u8 ml=0);
	static void stop();
#ifndef VKBUILD
	void bind_colour_component(u8 channel,u8 i);
	void bind_depth_component(u8 channel);
#endif

	// utils
#ifdef VKBUILD
	VkImageView generate_cubemap_handle(u32 layer=0);
#endif
	void memory_readback_export(const char* path,u8 ch=0,u8 ml=0);

private:
	void _create_render_pass(RenderPass* rp);
	void _define_colour_component(u8 i,s16 rb);
	void _define_depth_component();

public:
	vector<VkImage> attachment_images;
	vector<__fbuffer_component> components;

private:
#ifdef VKBUILD
	// component attributes
	vector<VkDeviceMemory> m_AttachmentMemory;
	vector<VkClearValue> m_ClearValues;
	vector<VkFramebuffer> m_Framebuffers;
	vector<GPUBufferFormat> m_Formats;
	vector<FrameDimensions> m_MipExtents;
	VkRenderPassBeginInfo m_RPBeginInfo = {  };
	FramebufferFeatures m_Features;
	u32 m_Mipcount;
	u8 m_ImageCount;
	u8 m_ComponentCount = 0;
	u32 m_LayerCount = 1;
	u32 m_LayerStride;
	u32 m_ViewReferenceCount;
	u32 m_FramebufferCount;
	bool m_ResultBuffer = false;
#else
	u32 m_Buffer;
#endif

	DEBUG_NAME_DEF();
};


#endif
