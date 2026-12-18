#include "hardware.h"


#ifdef VKBUILD

/**
 *	select detected gpu
 */
void GPUDevice::select()
{
	COMM_ERR_COND(!supported,"selected gpu %s is not supported",properties.deviceName)
	COMM_LOG_FALLBACK("selecting gpu %s",properties.deviceName);
	g_GPU.device_info = this;

	// queue creation
	f32 __QueuePriority = 1.f;
	vector<VkDeviceQueueCreateInfo> __QueueInfos;
	__QueueInfos.reserve(queues.size());
	for (u32 __QueueID : queues)
	{
		__QueueInfos.push_back({  });
		__QueueInfos.back().sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO;
		__QueueInfos.back().queueFamilyIndex = __QueueID;
		__QueueInfos.back().queueCount = 1;
		__QueueInfos.back().pQueuePriorities = &__QueuePriority;
	}

	// device features
	VkPhysicalDeviceFeatures __DeviceFeatures = {  };  // TODO
	__DeviceFeatures.samplerAnisotropy = !!(supported&GPU_FEATURE_SUPPORT_ANISOTROPY);

	// device creation specifics
	VkDeviceCreateInfo __DeviceInfo = {  };
	__DeviceInfo.sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO;
	__DeviceInfo.queueCreateInfoCount = (u32)__QueueInfos.size();
	__DeviceInfo.pQueueCreateInfos = &__QueueInfos[0];
	__DeviceInfo.enabledExtensionCount = (u32)g_GPUExtensions.size();
	__DeviceInfo.ppEnabledExtensionNames = &g_GPUExtensions[0];
	__DeviceInfo.pEnabledFeatures = &__DeviceFeatures;

	// enable validation layers here as well for safety, even though it's deprecated
#ifdef DEBUG
	__DeviceInfo.enabledLayerCount = (u32)g_ValidationLayers.size();
	__DeviceInfo.ppEnabledLayerNames = &g_ValidationLayers[0];
#else
	__DeviceInfo.enabledLayerCount = 0;
#endif

	// create device
	VkResult __Result = vkCreateDevice(gpu,&__DeviceInfo,nullptr,&g_GPU.gpu);
	COMM_ERR_COND(__Result!=VK_SUCCESS,"could not create logical interface for gpu %s",properties.deviceName);

	// aquire queues
	vkGetDeviceQueue(g_GPU.gpu,transfer_queue,0,&g_GPU.transfer_queue);
	vkGetDeviceQueue(g_GPU.gpu,graphical_queue,0,&g_GPU.graphical_queue);
	vkGetDeviceQueue(g_GPU.gpu,presentation_queue,0,&g_GPU.presentation_queue);

	// command buffers
	g_GPU.setup_command_buffers();

	// choose formats
	g_GPU.formats[GPU_BUFFER_FORMAT_SRGB] = g_GPU.choose_texture_format(
			{ VK_FORMAT_B8G8R8A8_SRGB,VK_FORMAT_R8G8B8A8_SRGB },
			VK_IMAGE_TILING_OPTIMAL,VK_FORMAT_FEATURE_COLOR_ATTACHMENT_BIT
		);
	g_GPU.formats[GPU_BUFFER_FORMAT_RGBA] = g_GPU.choose_texture_format(
			{ VK_FORMAT_B8G8R8A8_UNORM,VK_FORMAT_R8G8B8A8_UNORM },
			VK_IMAGE_TILING_OPTIMAL,VK_FORMAT_FEATURE_COLOR_ATTACHMENT_BIT
		);
	g_GPU.formats[GPU_BUFFER_FORMAT_FLOAT] = g_GPU.choose_texture_format(
			{ VK_FORMAT_R16G16B16A16_SFLOAT },
			VK_IMAGE_TILING_OPTIMAL,VK_FORMAT_FEATURE_COLOR_ATTACHMENT_BIT
		);
	g_GPU.formats[GPU_BUFFER_FORMAT_DEPTH] = g_GPU.choose_texture_format(
			{ VK_FORMAT_D32_SFLOAT_S8_UINT,VK_FORMAT_D24_UNORM_S8_UINT, },
			VK_IMAGE_TILING_OPTIMAL,VK_FORMAT_FEATURE_DEPTH_STENCIL_ATTACHMENT_BIT
		);

	// correlate extension functions
#ifdef DEBUG
	GPU::pfn_vkSetDebugUtilsObjectNameEXT
			= (PFN_vkSetDebugUtilsObjectNameEXT)vkGetDeviceProcAddr(g_GPU.gpu,"vkSetDebugUtilsObjectNameEXT");
	COMM_LOG_COND(GPU::pfn_vkSetDebugUtilsObjectNameEXT!=nullptr,"successfully loaded gpu debug object naming")
	COMM_ERR_FALLBACK("could not load debug object naming, debug feature not supported");
#endif

	// execute setup swap for startup cmd buffer availability
	g_GPU.swap();
}

/**
 *	hardware detection routine
 *	\param instance: vulkan instance
 *	\param surface: target surface
 */
void Hardware::detect(VkInstance instance,VkSurfaceKHR surface)
{
	COMM_LOG("detecting available GPUs");
	u32 __GPUCount;
	vkEnumeratePhysicalDevices(instance,&__GPUCount,nullptr);
	COMM_ERR_COND(!__GPUCount,"no vulkan capable gpus found. use opengl version!")
	COMM_SCC_FALLBACK("found %u vulkan capable graphics card%s",__GPUCount,(__GPUCount>1)?"s":"");
	vector<VkPhysicalDevice> __PhysicalGPUs = vector<VkPhysicalDevice>(__GPUCount);
	gpus.resize(__GPUCount);
	vkEnumeratePhysicalDevices(instance,&__GPUCount,&__PhysicalGPUs[0]);
	// TODO the fallback macro should be using the pluralization macro once it's done

	// scanning available gpus for specifics
	gpus.resize(__GPUCount);
	for (u8 i=0;i<__GPUCount;i++)
	{
		gpus[i].gpu = __PhysicalGPUs[i];

		// get available queue families
		u32 __QueueCount = 0;
		vkGetPhysicalDeviceQueueFamilyProperties(gpus[i].gpu,&__QueueCount,nullptr);
		vector<VkQueueFamilyProperties> __Queues(__QueueCount);
		vkGetPhysicalDeviceQueueFamilyProperties(gpus[i].gpu,&__QueueCount,&__Queues[0]);

		// iterate queue families & extract ids based on utility
		vector<u32> __TransferQueues,__GraphicalQueues,__PresentationQueues;
		__TransferQueues.reserve(__QueueCount);
		__GraphicalQueues.reserve(__QueueCount);
		__PresentationQueues.reserve(__QueueCount);
		for (u32 j=0;j<__QueueCount;j++)
		{
			// check for presentation support
			VkBool32 __PresentingQueue = VK_FALSE;
			vkGetPhysicalDeviceSurfaceSupportKHR(gpus[i].gpu,j,surface,&__PresentingQueue);
			if (__PresentingQueue) __PresentationQueues.push_back(j);
			if (__Queues[j].queueFlags&VK_QUEUE_GRAPHICS_BIT) __GraphicalQueues.push_back(j);
			if (__Queues[j].queueFlags&VK_QUEUE_TRANSFER_BIT) __TransferQueues.push_back(j);
		}

		// assign appropriate queues to their respective tasks
		// this procedure should try to SPLIT graphics and transfer queue if supported by hardware, but
		// conversely it should also try to use a SINGLE queue for graphics and presentation to avoid overhead
		vector<u32> __JoinedGraphicalQueues,__UniqueTransferQueues;
		__JoinedGraphicalQueues.resize(__QueueCount);
		__UniqueTransferQueues.resize(__QueueCount);
		std::set_intersection(__GraphicalQueues.begin(),__GraphicalQueues.end(),
							  __PresentationQueues.begin(),__PresentationQueues.end(),
							  __JoinedGraphicalQueues.begin());
		std::set_difference(__TransferQueues.begin(),__TransferQueues.end(),
							__JoinedGraphicalQueues.begin(),__JoinedGraphicalQueues.end(),
							__UniqueTransferQueues.begin());

		// select graphical and presentation queue
		if (__JoinedGraphicalQueues.empty())
		{
			COMM_MSG(LOG_BLUE,"[INFO] failed to assign presentation and graphical queue to the same id");
			gpus[i].presentation_queue = (__PresentationQueues.empty())?__PresentationQueues[0]:-1;
			gpus[i].graphical_queue = (__GraphicalQueues.empty())?__GraphicalQueues[0]:-1;
		}
		for (u32 qid : __JoinedGraphicalQueues)
		{
			bool __PreferredWithoutTransfer = !(__Queues[qid].queueFlags&VK_QUEUE_TRANSFER_BIT);
			if (gpus[i].graphical_queue!=-1&&!__PreferredWithoutTransfer) continue;
			gpus[i].presentation_queue = qid;
			gpus[i].graphical_queue = qid;
			if (__PreferredWithoutTransfer) break;
		}

		// attempt to select a split transfer queue
		if (!__UniqueTransferQueues.empty()) gpus[i].transfer_queue = __UniqueTransferQueues[0];
		for (u32 qid : __TransferQueues)
		{
			bool __PreferredSplit = (qid!=gpus[i].presentation_queue)&&(qid!=gpus[i].graphical_queue);
			if (gpus[i].transfer_queue!=-1&&!__PreferredSplit) continue;
			gpus[i].transfer_queue = qid;
			if (__PreferredSplit) break;
		}
		// TODO mark gpus that fulfill the preferred assignment as preferred by the engine,
		//		this will be extremely useful to guide automatic device selection later

		// check for sufficient queue support
		if (gpus[i].transfer_queue!=-1&&gpus[i].graphical_queue!=-1&&gpus[i].presentation_queue!=-1)
		{
			gpus[i].queues = {
				(u32)gpus[i].transfer_queue,
				(u32)gpus[i].graphical_queue,
				(u32)gpus[i].presentation_queue,
			};
			gpus[i].supported = GPU_FEATURE_SUPPORT_BASIC;
		}

		// interrupt gpu read should queue support not be sufficient
		if (!gpus[i].supported)
		{
			COMM_ERR("interrupting GPU read at index %i due to insufficient queue support",i);
			continue;
		}

		// get available extensions
		u32 __ExtensionCount,__FormatCount,__ModeCount;
		vkEnumerateDeviceExtensionProperties(gpus[i].gpu,nullptr,&__ExtensionCount,nullptr);
		gpus[i].extensions.resize(__ExtensionCount);
		vkEnumerateDeviceExtensionProperties(gpus[i].gpu,nullptr,&__ExtensionCount,&gpus[i].extensions[0]);

		// get device specifics
		vkGetPhysicalDeviceProperties(gpus[i].gpu,&gpus[i].properties);
		vkGetPhysicalDeviceFeatures(gpus[i].gpu,&gpus[i].features);
		COMM_SCC("found supported GPU %s",gpus[i].properties.deviceName);
		COMM_LOG("(presentation: %ld, graphics: %ld, transfer: %ld)",
				 gpus[i].presentation_queue,gpus[i].graphical_queue,gpus[i].transfer_queue);
		// TODO later, read the capabilities of the selected device, allow to change it and change features

		// checking extension support
		set<string> __RequiredExtensions = set<string>(g_GPUExtensions.begin(),g_GPUExtensions.end());
		for (VkExtensionProperties& __Extension : gpus[i].extensions)
			__RequiredExtensions.erase(__Extension.extensionName);
		gpus[i].supported = (__RequiredExtensions.empty()*GPU_FEATURE_SUPPORT_BASIC)
				| (gpus[i].features.samplerAnisotropy*GPU_FEATURE_SUPPORT_ANISOTROPY);
		if (!(gpus[i].supported&GPU_FEATURE_SUPPORT_BASIC))
		{
			COMM_ERR("interrupting GPU read at index %i, the device is missing crucial extensions",i);
			continue;
		}

		// some info about gpu features
		COMM_MSG_COND(!(gpus[i].supported&GPU_FEATURE_SUPPORT_ANISOTROPY),
					  LOG_YELLOW,"Warning: anisotropy not supported by this gpu");

		// get swap chain format capabilities
		vkGetPhysicalDeviceSurfaceCapabilitiesKHR(gpus[i].gpu,surface,&gpus[i].swapchain_info.capabilities);
		vkGetPhysicalDeviceSurfaceFormatsKHR(gpus[i].gpu,surface,&__FormatCount,nullptr);
		if (!!__FormatCount)
		{
			gpus[i].swapchain_info.formats.resize(__FormatCount);
			vkGetPhysicalDeviceSurfaceFormatsKHR(gpus[i].gpu,surface,
												 &__FormatCount,&gpus[i].swapchain_info.formats[0]);
		}
		COMM_ERR_FALLBACK("no surface formats found for GPU %s",gpus[i].properties.deviceName);

		// get swap chain mode capabilities
		vkGetPhysicalDeviceSurfacePresentModesKHR(gpus[i].gpu,surface,&__ModeCount,nullptr);
		if (!!__ModeCount)
		{
			gpus[i].swapchain_info.modes.resize(__ModeCount);
			vkGetPhysicalDeviceSurfacePresentModesKHR(gpus[i].gpu,surface,
													  &__ModeCount,&gpus[i].swapchain_info.modes[0]);
		}
		COMM_ERR_FALLBACK("no presentation modes found for GPU %s",gpus[i].properties.deviceName);

		// get memory types
		vkGetPhysicalDeviceMemoryProperties(gpus[i].gpu,&gpus[i].memory_properties);
	}
}

/**
 *	choose most appropriate format from a priority list of formats, based on available device capabilities
 *	\param fs: list of requested formats, earlier formats in vector are preferred & have higher priority
 *	\param tile: image tiling, either texels laid out as optimal or linear
 *	\param feat: specifies usage & state features, required from the image
 *	\returns first available format from format list, respecting priority order
 */
VkFormat GPU::choose_texture_format(const vector<VkFormat>& fs,VkImageTiling tile,VkFormatFeatureFlags feat)
{
	for (VkFormat __Format : fs)
	{
		VkFormatProperties __Properties;
		vkGetPhysicalDeviceFormatProperties(device_info->gpu,__Format,&__Properties);
		if (tile==VK_IMAGE_TILING_LINEAR&&(__Properties.linearTilingFeatures&feat)==feat) return __Format;
		else if (tile==VK_IMAGE_TILING_OPTIMAL&&(__Properties.optimalTilingFeatures&feat)==feat) return __Format;
	}
	COMM_ERR("no format in list supports desired features");
	return {};
}

/**
 *	create command buffers & their signals
 */
void GPU::setup_command_buffers()
{
	// setup graphical command pool
	VkCommandPoolCreateInfo __CMDPoolInfo = {  };
	__CMDPoolInfo.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO;
	__CMDPoolInfo.flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT;
	__CMDPoolInfo.queueFamilyIndex = device_info->graphical_queue;
	VkResult __Result = vkCreateCommandPool(gpu,&__CMDPoolInfo,nullptr,&cmd_pool_gfx);
	COMM_ERR_COND(__Result!=VK_SUCCESS,"failed to create graphical command pool");

	// setup transfer command pool
	__CMDPoolInfo.queueFamilyIndex = device_info->transfer_queue;
	__Result = vkCreateCommandPool(gpu,&__CMDPoolInfo,nullptr,&cmd_pool_trf);
	COMM_ERR_COND(__Result!=VK_SUCCESS,"failed to create transfer command pool");
	// TODO consider only making a second pool if graphical_queue != transfer_queue

	// setup graphical command buffers
	VkCommandBuffer __CommandBuffers[GPU_BUFFER_COUNT];
	VkCommandBufferAllocateInfo __CMDBufferInfo = {  };
	__CMDBufferInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
	__CMDBufferInfo.commandPool = cmd_pool_gfx;
	__CMDBufferInfo.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
	__CMDBufferInfo.commandBufferCount = GPU_BUFFER_COUNT;
	__Result = vkAllocateCommandBuffers(gpu,&__CMDBufferInfo,__CommandBuffers);
	COMM_ERR_COND(__Result!=VK_SUCCESS,"failed to allocate graphical command buffers");
	for (u8 i=0;i<GPU_BUFFER_COUNT;i++) cmd_buffers_gfx[i].buffer = __CommandBuffers[i];
	// TODO pre-store certain usual commands as secondary... yeah some research in the future about this one

	// setup transfer command buffers
	VkCommandBuffer __TransferBuffers[GPU_BUFFER_COUNT];
	__CMDBufferInfo.commandPool = cmd_pool_trf;
	__CMDBufferInfo.commandBufferCount = GPU_BUFFER_COUNT;
	__Result = vkAllocateCommandBuffers(gpu,&__CMDBufferInfo,__TransferBuffers);
	COMM_ERR_COND(__Result!=VK_SUCCESS,"failed to allocate transfer command buffers");
	for (u8 i=0;i<GPU_BUFFER_COUNT;i++) cmd_buffers_trf[i].buffer = __TransferBuffers[i];

	// iterate buffer semaphore creations for graphics
	for (u8 i=0;i<GPU_BUFFER_COUNT;i++)
	{
		// create graphical command buffer semaphores
		generate_semaphore_binary(&cmd_buffers_gfx[i].ready);
		generate_semaphore_binary(&cmd_buffers_gfx[i].transferred);

		// create command buffer fences
		generate_fence(&cmd_buffers_gfx[i].processing);
		generate_fence(&cmd_buffers_trf[i].processing);
	}
}

/**
 *	swap command buffer, wait for availability & begin
 *	\param gpu: selected device
 *	\param buffer: next command buffer
 *	\param processing: host fence, blocking command buffer from starting over as long as it's still processing
 */
static inline void _swap_buffer(VkDevice& gpu,VkCommandBuffer& buffer,VkFence* processing)
{
	// host synchronization
	vkWaitForFences(gpu,1,processing,VK_TRUE,UINT64_MAX);
	vkResetFences(gpu,1,processing);
	vkResetCommandBuffer(buffer,0);

	// begin command buffer
	VkCommandBufferBeginInfo __CMDInfo = {  };
	__CMDInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
	__CMDInfo.flags = 0;
	__CMDInfo.pInheritanceInfo = nullptr;
	VkResult __Result = vkBeginCommandBuffer(buffer,&__CMDInfo);
	COMM_ERR_COND(__Result!=VK_SUCCESS,"issue while starting a command buffer");
}

/**
 *	swap both command buffer groups, transfer & graphics.
 */
void GPU::swap()
{
	_swap_buffer(gpu,cmd_buffers_trf[active_buffer].buffer,&cmd_buffers_trf[active_buffer].processing);
	_swap_buffer(gpu,cmd_buffers_gfx[active_buffer].buffer,&cmd_buffers_gfx[active_buffer].processing);
}

/**
 *	submit transfer queue
 */
void GPU::submit_transfer()
{
	// end recording
	VkResult __Result = vkEndCommandBuffer(cmd_buffers_trf[active_buffer].buffer);
	COMM_ERR_COND(__Result!=VK_SUCCESS,"failed to successfully finalize transfer command buffer");

	// submit to transfer queue
	VkSubmitInfo __SubmitInfo = {  };
	__SubmitInfo.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
	__SubmitInfo.waitSemaphoreCount = 0;
	__SubmitInfo.commandBufferCount = 1;
	__SubmitInfo.pCommandBuffers = &cmd_buffers_trf[active_buffer].buffer;
	__SubmitInfo.signalSemaphoreCount = 1;
	__SubmitInfo.pSignalSemaphores = &cmd_buffers_gfx[active_buffer].transferred;
	__Result = vkQueueSubmit(transfer_queue,1,&__SubmitInfo,cmd_buffers_trf[active_buffer].processing);
	COMM_ERR_COND(__Result!=VK_SUCCESS,"failed to submit transfer command buffer");
}

/**
 *	submit graphics queue, depending on transfer execution readyness
 *	\param ready: binary semaphore, signaling finalization of graphics queue processing
 */
void GPU::submit_graphics(VkSemaphore* ready)
{
	// end recording
	VkResult __Result = vkEndCommandBuffer(cmd_buffers_gfx[active_buffer].buffer);
	COMM_ERR_COND(__Result!=VK_SUCCESS,"failed to successfully finalize graphical command buffer");

	// submit to graphical queue
	VkPipelineStageFlags __GraphicalStageFlags[] = {
		VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,
		VK_PIPELINE_STAGE_VERTEX_INPUT_BIT,
	};
	VkSubmitInfo __SubmitInfo = {  };
	__SubmitInfo.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
	__SubmitInfo.waitSemaphoreCount = 2;
	__SubmitInfo.pWaitSemaphores = &cmd_buffers_gfx[active_buffer].ready;
	__SubmitInfo.pWaitDstStageMask = __GraphicalStageFlags;
	__SubmitInfo.commandBufferCount = 1;
	__SubmitInfo.pCommandBuffers = &cmd_buffers_gfx[active_buffer].buffer;
	__SubmitInfo.signalSemaphoreCount = 1;
	__SubmitInfo.pSignalSemaphores = ready;
	__Result = vkQueueSubmit(graphical_queue,1,&__SubmitInfo,cmd_buffers_gfx[active_buffer].processing);
	COMM_ERR_COND(__Result!=VK_SUCCESS,"failed to submit graphical command buffer");
}

/**
 *	submit both queues, graphics & transfer
 *	\param ready: ready semaphore, used for graphics submission
 */
void GPU::submit(VkSemaphore* ready)
{
	submit_transfer();
	submit_graphics(ready);
}

/**
 *	update, switch to next command buffer by index in ring
 */
void GPU::update()
{
	active_buffer = (active_buffer+1)%GPU_BUFFER_COUNT;
}

/**
 *	signal target frame readyness, but for submission cycles, where no target image is acquired
 */
void GPU::blank_graphics()
{
	VkSubmitInfo __SigInfo = {  };
	__SigInfo.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
	__SigInfo.signalSemaphoreCount = 1;
	__SigInfo.pSignalSemaphores = &cmd_buffers_gfx[active_buffer].ready;
	vkQueueSubmit(graphical_queue,1,&__SigInfo,VK_NULL_HANDLE);
}


// ----------------------------------------------------------------------------------------------------
// Utility

/**
 *	acquire appropriate memory type, based on required properties
 *	\param props: memory properties
 *	\param type: type bits, from acquired memory requirements
 *	\returns selected memory type index from memory_properties.memoryTypes array
 */
u32 GPU::choose_memory_type(VkMemoryPropertyFlags props,u32 type)
{
	u32 __MemoryIndex = 0;
	for (u32 i=0;i<g_GPU.device_info->memory_properties.memoryTypeCount;i++)
	{
		if ((type&(1<<__MemoryIndex))
			&&(g_GPU.device_info->memory_properties.memoryTypes[__MemoryIndex].propertyFlags&props)==props)
			return i;
		__MemoryIndex++;
	}
	COMM_ERR("failed to select memory by type. this is a fatal issue!");
	return 0;
}

/**
 *	allocate gpu memory for geometry & values
 *	\param mem: target memory handle
 *	\param buf: buffer to allocate memory for
 *	\param pflags: memory properties
 */
void GPU::allocate_vram(VkDeviceMemory& mem,VkBuffer buf,VkMemoryPropertyFlags pflags)
{
	// acquire memory requirements
	VkMemoryRequirements __MemoryRequirements;
	vkGetBufferMemoryRequirements(gpu,buf,&__MemoryRequirements);

	// allocation
	VkMemoryAllocateInfo __MemoryInfo = {  };
	__MemoryInfo.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
	__MemoryInfo.allocationSize = __MemoryRequirements.size;
	__MemoryInfo.memoryTypeIndex = GPU::choose_memory_type(pflags,__MemoryRequirements.memoryTypeBits);
	VkResult __Result = vkAllocateMemory(gpu,&__MemoryInfo,nullptr,&mem);
	COMM_ERR_COND(__Result!=VK_SUCCESS,"failed to allocate VRAM for geometry");
}

/**
 *	allocate gpu memory for images & textures
 *	\param mem: target memory handle
 *	\param img: image or texture to allocate memory for
 */
void GPU::allocate_vram(VkDeviceMemory& mem,VkImage img)
{
	// acquire memory requirements
	VkMemoryRequirements __MemoryRequirements;
	vkGetImageMemoryRequirements(gpu,img,&__MemoryRequirements);

	// allocation
	VkMemoryAllocateInfo __MemoryInfo = {  };
	__MemoryInfo.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
	__MemoryInfo.allocationSize = __MemoryRequirements.size;
	__MemoryInfo.memoryTypeIndex = GPU::choose_memory_type(VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT,
														   __MemoryRequirements.memoryTypeBits);
	VkResult __Result = vkAllocateMemory(gpu,&__MemoryInfo,nullptr,&mem);
	COMM_ERR_COND(__Result!=VK_SUCCESS,"failed to allocate VRAM for colour buffer");
}

/**
 *	generate buffer for values & geometry
 *	\param vbo: target buffer handle
 *	\param mem: target gpu memory handle
 *	\param size: buffer size in bytes
 *	\param fusage: buffer usage properties
 *	\param fproperty: memory properties
 */
void GPU::generate_buffer(VkBuffer& vbo,VkDeviceMemory& mem,size_t size,
						  VkBufferUsageFlags fusage,VkMemoryPropertyFlags fproperty)
{
	// vertex buffer
	VkBufferCreateInfo __BufferInfo = {  };
	__BufferInfo.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
	__BufferInfo.size = size;
	__BufferInfo.usage = fusage;
	__BufferInfo.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
	VkResult __Result = vkCreateBuffer(g_GPU.gpu,&__BufferInfo,nullptr,&vbo);
	COMM_ERR_COND(__Result!=VK_SUCCESS,"failed to create vertex buffer");

	// analyze memory type
	allocate_vram(mem,vbo,fproperty);
	vkBindBufferMemory(g_GPU.gpu,vbo,mem,0);
}

/**
 *	generate binary semaphore, signaling on queue execution progress on gpu only. no usage for cpu
 *	\param sem: target semaphore handle
 */
void GPU::generate_semaphore_binary(VkSemaphore* sem)
{
	VkSemaphoreCreateInfo __SemaphoreInfo = {  };
	__SemaphoreInfo.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO;
	VkResult __Result = vkCreateSemaphore(gpu,&__SemaphoreInfo,nullptr,sem);
	COMM_ERR_COND(__Result!=VK_SUCCESS,"failed to setup binary semaphore");
}

/**
 *	generate host fence, signaling readyness for cpu execution stages
 *	\param fen: target fence handle
 */
void GPU::generate_fence(VkFence* fen)
{
	VkFenceCreateInfo __FenceInfo = {  };
	__FenceInfo.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO;
	__FenceInfo.flags = VK_FENCE_CREATE_SIGNALED_BIT;
	VkResult __Result = vkCreateFence(gpu,&__FenceInfo,nullptr,fen);
	COMM_ERR_COND(__Result!=VK_SUCCESS,"failed to setup host fence");
}


// ----------------------------------------------------------------------------------------------------
// Destruction

/**
 *	free given gpu related resources
 *	\param res: resource of any supported type, that will be removed
 */
void GPU::free(VkBuffer res) { vkDestroyBuffer(gpu,res,nullptr); }
void GPU::free(VkImage res) { vkDestroyImage(gpu,res,nullptr); }
void GPU::free(VkSampler res) { vkDestroySampler(gpu,res,nullptr); }
void GPU::free(VkDeviceMemory res) { vkFreeMemory(gpu,res,nullptr); }
void GPU::free(VkSwapchainKHR res) { vkDestroySwapchainKHR(gpu,res,nullptr); }
void GPU::free(VkShaderModule res) { vkDestroyShaderModule(gpu,res,nullptr); }
void GPU::free(VkPipeline res) { vkDestroyPipeline(gpu,res,nullptr); }
void GPU::free(VkPipelineLayout res) { vkDestroyPipelineLayout(gpu,res,nullptr); }
void GPU::free(VkDescriptorPool res) { vkDestroyDescriptorPool(gpu,res,nullptr); }
void GPU::free(VkDescriptorSetLayout res) { vkDestroyDescriptorSetLayout(gpu,res,nullptr); }
void GPU::free(VkRenderPass res) { vkDestroyRenderPass(gpu,res,nullptr); }
void GPU::free(VkImageView res) { vkDestroyImageView(gpu,res,nullptr); }
void GPU::free(VkFramebuffer res) { vkDestroyFramebuffer(gpu,res,nullptr); }
void GPU::free_graphical(VkCommandBuffer* res) { vkFreeCommandBuffers(gpu,cmd_pool_gfx,1,res); }
void GPU::free_transfer(VkCommandBuffer* res) { vkFreeCommandBuffers(gpu,cmd_pool_trf,1,res); }
void GPU::free(VkSemaphore res) { vkDestroySemaphore(gpu,res,nullptr); }
void GPU::free(VkFence res) { vkDestroyFence(gpu,res,nullptr); }

/**
 *	wait until device is idle
 */
void GPU::expect_idle()
{
	vkDeviceWaitIdle(gpu);
}

/**
 *	free gpu from this process
 */
void GPU::stop()
{
	for (u8 i=0;i<GPU_BUFFER_COUNT;i++)
	{
		free(cmd_buffers_gfx[i].ready);
		free(cmd_buffers_gfx[i].transferred);
		free(cmd_buffers_gfx[i].processing);
		free(cmd_buffers_trf[i].processing);
	}
	vkDestroyCommandPool(gpu,cmd_pool_gfx,nullptr);
	vkDestroyCommandPool(gpu,cmd_pool_trf,nullptr);
	vkDestroyDevice(gpu,nullptr);
}


// ----------------------------------------------------------------------------------------------------
// Debug

#ifdef DEBUG

/**
 *	TODO
 */
inline void _name_device_object(VkObjectType type,u64 handle,const char* name)
{
	VkDebugUtilsObjectNameInfoEXT __NameInfo = {  };
	__NameInfo.sType = VK_STRUCTURE_TYPE_DEBUG_UTILS_OBJECT_NAME_INFO_EXT;
	__NameInfo.objectType = type;
	__NameInfo.objectHandle = handle;
	__NameInfo.pObjectName = name;
	VkResult __Result = GPU::pfn_vkSetDebugUtilsObjectNameEXT(g_GPU.gpu,&__NameInfo);
	COMM_ERR_COND(__Result!=VK_SUCCESS,"failed to name gpu object for debug logging purposes");
}

/**
 *	TODO
 */
void GPU::objname(VkSemaphore obj,const char* name)
		{ _name_device_object(VK_OBJECT_TYPE_SEMAPHORE,(u64)obj,name); }
void GPU::objname(VkFence obj,const char* name) { _name_device_object(VK_OBJECT_TYPE_FENCE,(u64)obj,name); }
void GPU::objname(VkDeviceMemory obj,const char* name)
		{ _name_device_object(VK_OBJECT_TYPE_DEVICE_MEMORY,(u64)obj,name); }
void GPU::objname(VkBuffer obj,const char* name) { _name_device_object(VK_OBJECT_TYPE_BUFFER,(u64)obj,name); }
void GPU::objname(VkImage obj,const char* name) { _name_device_object(VK_OBJECT_TYPE_IMAGE,(u64)obj,name); }
void GPU::objname(VkImageView obj,const char* name)
		{ _name_device_object(VK_OBJECT_TYPE_IMAGE_VIEW,(u64)obj,name); }
void GPU::objname(VkRenderPass obj,const char* name)
		{ _name_device_object(VK_OBJECT_TYPE_RENDER_PASS,(u64)obj,name); }
void GPU::objname(VkPipeline obj,const char* name)
		{ _name_device_object(VK_OBJECT_TYPE_PIPELINE,(u64)obj,name); }
void GPU::objname(VkDescriptorSetLayout obj,const char* name)
		{ _name_device_object(VK_OBJECT_TYPE_DESCRIPTOR_SET_LAYOUT,(u64)obj,name); }
void GPU::objname(VkSampler obj,const char* name) { _name_device_object(VK_OBJECT_TYPE_SAMPLER,(u64)obj,name); }
void GPU::objname(VkDescriptorSet obj,const char* name)
		{ _name_device_object(VK_OBJECT_TYPE_DESCRIPTOR_SET,(u64)obj,name); }
void GPU::objname(VkFramebuffer obj,const char* name)
		{ _name_device_object(VK_OBJECT_TYPE_FRAMEBUFFER,(u64)obj,name); }
void GPU::objname(VkPipelineLayout obj,const char* name)
		{ _name_device_object(VK_OBJECT_TYPE_PIPELINE_LAYOUT,(u64)obj,name); }

#endif


#endif
