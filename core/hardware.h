#ifndef CORE_HARDWARE_HEADER
#define CORE_HARDWARE_HEADER

#include "config.h"


#ifdef VKBUILD

enum GPUFeatureSupport : u64
{
	GPU_FEATURE_SUPPORT_NONE = 0,
	GPU_FEATURE_SUPPORT_BASIC = 1,
	GPU_FEATURE_SUPPORT_ANISOTROPY = 1<<1,
};
// TODO add features to available bits and combine through bitwise or

struct SwapChainInfo
{
	VkSurfaceCapabilitiesKHR capabilities;
	vector<VkSurfaceFormatKHR> formats;
	vector<VkPresentModeKHR> modes;
};

enum GPUBufferFormat : u8
{
	GPU_BUFFER_FORMAT_SRGB,
	GPU_BUFFER_FORMAT_RGBA,
	GPU_BUFFER_FORMAT_FLOAT,
	GPU_BUFFER_FORMAT_DEPTH,
	GPU_BUFFER_FORMAT_COUNT
};

struct CommandBufferGFX
{
	VkCommandBuffer buffer;
	VkSemaphore ready,transferred;  // order matters, semaphores are to stay consecutively in memory
	VkFence processing;
};

struct CommandBufferTRF
{
	VkCommandBuffer buffer;
	VkFence processing;
};

struct GPUDevice
{
	// utility
	void select();

	// data
	VkPhysicalDevice gpu;
	VkPhysicalDeviceProperties properties;
	VkPhysicalDeviceFeatures features;
	vector<VkExtensionProperties> extensions;
	SwapChainInfo swapchain_info;
	set<u32> queues;
	s64 transfer_queue = -1;
	s64 graphical_queue = -1;
	s64 presentation_queue = -1;
	VkPhysicalDeviceMemoryProperties memory_properties;
	u64 supported = GPU_FEATURE_SUPPORT_NONE;
};

struct Hardware
{
	void detect(VkInstance instance,VkSurfaceKHR surface);
	vector<GPUDevice> gpus;
};

enum TextureType
{
	TEXTURE_TYPE_COLOUR_BUFFER,
	TEXTURE_TYPE_FLOAT_BUFFER,
	TEXTURE_TYPE_DEPTH_BUFFER,
};

struct GPU
{
	// formats
	VkFormat choose_texture_format(const vector<VkFormat>& fs,VkImageTiling tile,VkFormatFeatureFlags feat);

	// command buffers
	void setup_command_buffers();
	inline CommandBufferGFX* acquire_graphical_command_buffer() { return &cmd_buffers_gfx[active_buffer]; }
	inline CommandBufferTRF* acquire_transfer_command_buffer() { return &cmd_buffers_trf[active_buffer]; }

	// update
	void swap();
	void submit_transfer();
	void submit_graphics(VkSemaphore* ready);
	void submit(VkSemaphore* ready);
	void update();
	void blank_graphics();

	// utility
	static u32 choose_memory_type(VkMemoryPropertyFlags props,u32 type);
	void allocate_vram(VkDeviceMemory& mem,VkBuffer buf,VkMemoryPropertyFlags pflags);
	void allocate_vram(VkDeviceMemory& mem,VkImage img);
	void generate_buffer(VkBuffer& vbo,VkDeviceMemory& mem,size_t size,
						 VkBufferUsageFlags fusage,VkMemoryPropertyFlags fproperty);
	void generate_semaphore_binary(VkSemaphore* sem);
	void generate_fence(VkFence* fen);

	// resources
	void free(VkBuffer res);
	void free(VkImage res);
	void free(VkSampler res);
	void free(VkDeviceMemory res);
	void free(VkSwapchainKHR res);
	void free(VkShaderModule res);
	void free(VkPipeline res);
	void free(VkPipelineLayout res);
	void free(VkDescriptorPool res);
	void free(VkDescriptorSetLayout res);
	void free(VkRenderPass res);
	void free(VkImageView res);
	void free(VkFramebuffer res);
	void free_graphical(VkCommandBuffer* res);
	void free_transfer(VkCommandBuffer* res);
	void free(VkSemaphore res);
	void free(VkFence res);

	// vulkan object tracking in debug mode
#ifdef DEBUG
	void objname(VkSemaphore obj,const char* name);
	void objname(VkFence obj,const char* name);
	void objname(VkDeviceMemory obj,const char* name);
	void objname(VkBuffer obj,const char* name);
	void objname(VkImage obj,const char* name);
	void objname(VkImageView obj,const char* name);
	void objname(VkRenderPass obj,const char* name);
	void objname(VkPipeline obj,const char* name);
	void objname(VkDescriptorSetLayout obj,const char* name);
	void objname(VkSampler obj,const char* name);
	void objname(VkDescriptorSet obj,const char* name);
	void objname(VkFramebuffer obj,const char* name);
	void objname(VkPipelineLayout obj,const char* name);
#endif

	// state
	void expect_idle();
	void stop();

	// data
	// extension functions
	inline static PFN_vkSetDebugUtilsObjectNameEXT pfn_vkSetDebugUtilsObjectNameEXT = nullptr;

	// device
	GPUDevice* device_info;
	VkDevice gpu;
	VkQueue transfer_queue;
	VkQueue graphical_queue;
	VkQueue presentation_queue;

	// formats
	VkFormat formats[GPU_BUFFER_FORMAT_COUNT];

	// gpu commands
	VkCommandPool cmd_pool_gfx,cmd_pool_trf;
	CommandBufferGFX cmd_buffers_gfx[GPU_BUFFER_COUNT];
	CommandBufferTRF cmd_buffers_trf[GPU_BUFFER_COUNT];
	u8 active_buffer = 0;
};

inline GPU g_GPU;

#endif


#endif
